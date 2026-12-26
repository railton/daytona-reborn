package main

// Numbered game data, by TCP and UDP (a game whose hello says udp=1).
//
// Every game message travels both ways at once: in its TCP D frame (a
// 4-byte sequence number, then the message) and in a UDP datagram that also
// repeats the previous ones. The receiver takes each number once, from
// whichever comes first, and delivers them in order. A datagram lost on the
// way is covered by the next one, a frame later, instead of by a TCP
// retransmission (at least a round trip); TCP stays the backstop, so with
// UDP blocked everything works as before. Numbers start again with each
// ring (epoch), on both sides.
//
// Datagrams (both ways):
//
//	'h' key            game -> relay: who this address is (its Status.Key); every 2 s
//	'd' epoch(4) n(1) n x [seq(4) len(2) message]   numbered messages, newest first
//	'n' epoch(4) n(1) n x seq(4)   the numbers missing at the receiver: sent again by UDP
//	'p' ...            game -> relay -> game: a probe, sent straight back to its address (Status.Echo)
//	'c' epoch(4) text  an "arrived=" control (Status.Echo): game -> relay -> every other racer
//
// The messages a player gets in one go (a frame's block and token) share one
// datagram, with the udpRepeat messages before them: built under the
// server's lock, sent once it is released (flushDatagrams).
//
// Spaced copies (DAYTONA_UDP_COPIES, frames): each group of messages is sent
// again that many frames after it first went, in the datagrams of that time.
// The repeats in the next datagrams travel within a few packets of the first
// one, so a burst of loss (a lossy line drops packets in runs: 4 on average
// in the measured model, often more) takes them together and the stream waits
// for TCP's retransmission, a round trip and more (250-350 ms from Brazil to
// Europe), every car stopped meanwhile. A copy sent 2, 5 and 9 frames later
// gets past a run of that length; the receiver takes each number once, so
// games of any version gain from it.
//
// Paths: a game may send its 'h' from several sockets (online version 15:
// two), each its own source port. A provider between Brazil and Europe
// spreads flows over its links by their ports, and one of them lost 19 % of
// the packets while the others lost 3-5 % (16 ports probed): a game on that
// link lost most of its race. The relay keeps up to maxPaths addresses a
// player said 'h' from (the ones silent for pathSilence forgotten) and sends
// the new messages and their repeats to the first one, the spaced copies to
// the second, so a message's copies travel on another link than its first
// sending, and the stream keeps one path's even timing.

// Asking again ('n'): a receiver with a gap in its numbers (a message lost
// with its repeats and copies) asks for them after nackDelay, again every
// nackEvery while the gap stays, and the sender sends them again from its
// last historyKeep messages (on the second path when there is one). TCP was
// the only way back for such a message, and a line's TCP alone could be
// 10-60 s behind (Brazil to Europe, a flow on a lossy link): the stream
// waited for it, every car of that player stopped. Games and relays that do
// not know 'n' ignore it.

// Probes ('p'): a game (online version 16) sends one through each of its
// sockets every 100 ms, and the relay sends it straight back. A probe lost
// either way is that socket's loss: a game whose socket loses clearly more
// than its other replaces it with a new one (another source port, another
// link of the provider's), before or during a race. A probe keeps its path
// known, as an 'h' does.

// Controls by UDP ('c'): a game's "arrived=" (it reached the start line and
// waits for the others) goes in its TCP C frame and in datagrams; a line's
// TCP alone could stall 20 s while UDP carried the race, and the others
// waited for the start until their 15 s were up. Only "arrived=": it may
// come twice, or late, and still mean the same.

import (
	"bytes"
	"encoding/binary"
	"errors"
	"log"
	"net"
	"strconv"
	"strings"
	"time"

	"daytona-relay/linkcodec"
	"daytona-relay/proto"
)

const (
	maxDatagram      = 1200                    // bytes: under the usual path MTU, no fragmentation
	defaultRepeat    = 6                       // earlier messages repeated in each datagram (DAYTONA_UDP_REPEAT): 3 frames (a block and a token each; a joined one counts as two)
	maxOutOfStep     = 1024                    // numbers kept waiting for an earlier one: about 9 s of a game's messages
	defaultCopies    = "2,5,9"                 // DAYTONA_UDP_COPIES: frames after which a message goes again
	maxCopyDatagrams = 2                       // datagrams of copies added to one flush, at most (8 players: 2 frames fit in one)
	maxPaths         = 3                       // addresses kept a player (its sockets)
	pathSilence      = 4500 * time.Millisecond // an address without an 'h' that long is forgotten ('h' every 2 s)
	udpReadBuffer    = 2 << 20                 // bytes of datagrams waiting to be read: the usual 208 KB is under 0.1 s of 3 rooms
	udpRetry         = 20 * time.Millisecond   // after a failed read
	nackDelay        = 50 * time.Millisecond   // a gap this old is asked for (a copy 2 frames later had its chance)
	nackEvery        = 200 * time.Millisecond  // and again while it stays (a round trip from Brazil to Europe: 240 ms)
	nackMax          = 64                      // numbers asked for in one 'n'
	resendDatagrams  = 4                       // datagrams an 'n' is answered with, at most (on each of two paths)
	historyKeep      = 2048                    // messages a sender keeps to send again: about 18 s of a game's (a gap older is TCP's)
	nackGap          = 40 * time.Millisecond   // a player's 'n' answered once in this long at most (it asks every 200 ms)
	maxProbe         = 64                      // bytes of a 'p' sent back, at most
)

type udpState struct {
	udp       bool         // its hello said udp=1
	udpAddr   *net.UDPAddr // where its datagrams come from (its latest 'h'); nil: no UDP
	udpPaths  []udpPath    // every address it said 'h' from lately, udpAddr among them
	udpAlive  time.Time    // when a datagram of its last pushed its TCP read deadline on
	rxEpoch   uint32
	rxNext    uint32
	rxEarly   map[uint32]early // arrived before rxNext
	txEpoch   uint32
	txNext    uint32
	txRecent  [][]byte // the last messages sent by UDP, numbered, for repetition
	txPend    [][]byte // numbered messages for its next datagram (flushDatagrams)
	txGroups  []sentGroup
	txHist    map[uint32][]byte // the last historyKeep numbered messages sent, for an 'n'
	gapSince  time.Time         // when the gap at rxNext opened (zero: none)
	nackAt    time.Time         // the last 'n' sent
	resentAt  time.Time         // the last 'n' of the player's answered (one every nackGap)
	resends   int               // its 'n' answered: each on the next path (one may be dead one way)
	lastDgram time.Time         // its last 'd' (the race log's longest silence)
}

// udpPath: one of a player's datagram addresses, and its latest 'h'.
type udpPath struct {
	addr *net.UDPAddr
	seen time.Time
}

// sentGroup: messages sent together by UDP, for the spaced copies: when they
// first went and how many of the copies have gone.
type sentGroup struct {
	at   time.Time
	msgs [][]byte
	sent int
}

// early: a message that arrived before the ones before it, and whether by UDP.
type early struct {
	msg    []byte
	viaUDP bool
}

// datagram: one ready to send, outside the server's lock.
type datagram struct {
	to   *net.UDPAddr
	data []byte
}

// receiveNumbered takes message seq of c's (from TCP or UDP): once, in order.
// Caller holds s.mu.
func (s *server) receiveNumbered(c *client, epoch, seq uint32, msg []byte, viaUDP bool) {
	r := c.room
	if r == nil || epoch != r.epoch {
		return
	}
	if c.rxEarly == nil || c.rxEpoch != epoch {
		c.rxEpoch, c.rxNext, c.rxEarly, c.gapSince = epoch, 0, map[uint32]early{}, time.Time{}
	}
	switch {
	case seq < c.rxNext:
		return // had it
	case seq > c.rxNext:
		if _, had := c.rxEarly[seq]; !had && len(c.rxEarly) < maxOutOfStep {
			c.rxEarly[seq] = early{append([]byte(nil), msg...), viaUDP}
			if c.gapSince.IsZero() {
				c.gapSince = s.now()
			}
		}
		return
	}
	s.deliver(c, epoch, msg, viaUDP)
	for {
		e, ok := c.rxEarly[c.rxNext]
		if !ok {
			break
		}
		delete(c.rxEarly, c.rxNext)
		s.deliver(c, epoch, e.msg, e.viaUDP)
	}
	c.gapSince = time.Time{} // moved on: a gap still there is a new one
	if len(c.rxEarly) > 0 {
		c.gapSince = s.now()
	}
}

// nacksDue: an 'n' to every player with a gap old enough: the numbers
// missing from rxNext up to the highest one waiting. Caller holds s.mu.
func (s *server) nacksDue(now time.Time) {
	if s.udpConn == nil {
		return
	}
	for _, r := range s.rooms {
		for _, c := range r.members {
			if c.udpAddr == nil || len(c.rxEarly) == 0 || c.gapSince.IsZero() ||
				now.Sub(c.gapSince) < nackDelay || now.Sub(c.nackAt) < nackEvery {
				continue
			}
			high := c.highestEarly()
			dg := []byte{'n', 0, 0, 0, 0, 0}
			binary.BigEndian.PutUint32(dg[1:], c.rxEpoch)
			for seq := c.rxNext; seq < high && dg[5] < nackMax; seq++ {
				if _, had := c.rxEarly[seq]; !had {
					dg = binary.BigEndian.AppendUint32(dg, seq)
					dg[5]++
				}
			}
			if dg[5] > 0 {
				c.nackAt = now
				c.race.asked.Add(int64(dg[5]))
				for _, to := range c.twoPaths(0) { // on two paths: an 'n' lost waited a round more (440 ms)
					s.udpExtra = append(s.udpExtra, datagram{to, dg})
				}
			}
		}
	}
}

// highestEarly: the largest number waiting in c.rxEarly.
func (c *client) highestEarly() uint32 {
	var h uint32
	for seq := range c.rxEarly {
		if seq > h {
			h = seq
		}
	}
	return h
}

// twoPaths: up to two of c's datagram paths, from its k-th in turn (its
// udpAddr alone when it has no other).
func (c *client) twoPaths(k int) []*net.UDPAddr {
	switch len(c.udpPaths) {
	case 0:
		return []*net.UDPAddr{c.udpAddr}
	case 1:
		return []*net.UDPAddr{c.udpPaths[0].addr}
	}
	n := len(c.udpPaths)
	return []*net.UDPAddr{c.udpPaths[k%n].addr, c.udpPaths[(k+1)%n].addr}
}

// firstPath: c's first datagram path (its udpAddr when it has that one only).
func (c *client) firstPath() *net.UDPAddr {
	if len(c.udpPaths) > 0 {
		return c.udpPaths[0].addr
	}
	return c.udpAddr
}

// resend: an 'n' from c: the messages it asks for, from c's history, in up
// to resendDatagrams datagrams, each on two of its paths (from the second,
// in turn for its next 'n': a path can lose one way while its 'h' still
// arrive; one path only, a resend lost waited 440 ms more, and a player
// whose two paths both lost was asked thousands of numbers a race). One 'n'
// answered every nackGap: at most 8 datagrams in 40 ms, to the player's own
// addresses. Caller holds s.mu.
func (s *server) resend(c *client, dg []byte) {
	now := s.now()
	if len(dg) < 6 || c.udpAddr == nil || binary.BigEndian.Uint32(dg[1:]) != c.txEpoch || now.Sub(c.resentAt) < nackGap {
		return
	}
	c.resentAt = now
	paths := c.twoPaths(1 + c.resends) // the second path first (the first carried what was lost)
	c.resends++
	var out []byte
	start := func() {
		out = []byte{'d', 0, 0, 0, 0, 0}
		binary.BigEndian.PutUint32(out[1:], c.txEpoch)
	}
	emit := func() {
		if out[5] > 0 {
			for _, to := range paths {
				s.udpExtra = append(s.udpExtra, datagram{to, out})
			}
			c.race.resent.Add(int64(out[5]))
		}
	}
	start()
	built := 0
	for i, p := 0, 6; i < int(dg[5]) && p+4 <= len(dg); i, p = i+1, p+4 {
		m := c.txHist[binary.BigEndian.Uint32(dg[p:])]
		if m == nil || len(m)+8 > maxDatagram {
			continue
		}
		if len(out)+2+len(m) > maxDatagram || out[5] == 255 {
			emit()
			if built++; built == resendDatagrams {
				return
			}
			start()
		}
		out = append(out, m[:4]...)
		out = binary.BigEndian.AppendUint16(out, uint16(len(m)-4))
		out = append(out, m[4:]...)
		out[5]++
	}
	emit()
}

// deliver: c's next message in order, counted in the log when it came first
// by UDP (a datagram lists the newest first, so a frame's block often waits
// for its token there: it counts too). Caller holds s.mu.
func (s *server) deliver(c *client, epoch uint32, msg []byte, viaUDP bool) {
	if viaUDP {
		c.race.inUDP.Add(1)
		if !s.star { // the plain ring queues msg as it is: not the datagram's buffer, read into again (serveUDP)
			msg = append([]byte(nil), msg...)
		}
	}
	s.forwardLocked(c, framed(epoch, msg))
	c.rxNext++
}

func framed(epoch uint32, msg []byte) proto.Frame {
	return proto.Frame{Type: proto.TypeData, Epoch: epoch, Payload: msg}
}

// sendData sends one game message to next: plain (TCP) or numbered (TCP and
// UDP). Caller holds s.mu.
func (s *server) sendData(next *client, f proto.Frame) {
	next.race.out.Add(1) // the log: messages to it, its queue at its longest (racelog.go)
	next.race.queued(len(next.out))
	if !next.udp {
		next.pendingSent = nil
		next.send(f)
		return
	}
	if next.txEpoch != f.Epoch {
		next.txEpoch, next.txNext, next.txRecent, next.txPend, next.txGroups = f.Epoch, 0, nil, nil, nil
		next.txHist = nil
		next.sent = next.sent[:0]
	}
	seq := next.txNext
	next.txNext++
	next.numberSent(seq)
	numbered := make([]byte, 4+len(f.Payload))
	binary.BigEndian.PutUint32(numbered, seq)
	copy(numbered[4:], f.Payload)
	next.send(proto.Frame{Type: proto.TypeData, Epoch: f.Epoch, Payload: numbered})
	if s.udpConn == nil || next.udpAddr == nil {
		return
	}
	if next.txHist == nil {
		next.txHist = map[uint32][]byte{}
	}
	next.txHist[seq] = numbered
	delete(next.txHist, seq-historyKeep)
	if len(next.txPend) == 0 {
		s.udpPending = append(s.udpPending, next)
	}
	next.txPend = append(next.txPend, numbered)
}

// buildDatagrams turns c's pending messages into datagrams (newest first,
// then the ones before them for repetition). Caller holds s.mu.
func (s *server) buildDatagrams(c *client, out []datagram) []datagram {
	pend := c.txPend
	c.txPend = nil
	if c.udpAddr == nil || (len(pend) == 0 && len(c.txGroups) == 0) {
		return out
	}
	var dg []byte
	// the new messages and their repeats on the first path, the copies on the
	// second: alternating every datagram between paths whose latencies differ
	// (218-256 ms, by port, from Brazil to Europe) made the stream itself
	// uneven, 8 % of the frames without new data with 8 players
	primary, secondary := c.udpAddr, (*net.UDPAddr)(nil)
	if len(c.udpPaths) > 0 {
		primary = c.udpPaths[0].addr
	}
	if len(c.udpPaths) > 1 {
		secondary = c.udpPaths[1].addr
	}
	dest := primary
	emit := func() {
		if dg[5] > 0 {
			out = append(out, datagram{dest, dg})
		}
	}
	start := func() {
		dg = []byte{'d', 0, 0, 0, 0, 0}
		binary.BigEndian.PutUint32(dg[1:], c.txEpoch)
	}
	add := func(m []byte) bool { // m: seq(4) + message
		if len(dg)+2+len(m) > maxDatagram || dg[5] == 255 {
			return false
		}
		dg = append(dg, m[:4]...)
		dg = binary.BigEndian.AppendUint16(dg, uint16(len(m)-4))
		dg = append(dg, m[4:]...)
		dg[5]++
		return true
	}
	start()
	for i := len(pend) - 1; i >= 0; i-- {
		if !add(pend[i]) {
			emit()
			start()
			if !add(pend[i]) { // larger than a datagram: TCP alone carries it
				continue
			}
		}
	}
	for i := len(c.txRecent) - 1; len(pend) > 0 && i >= 0 && add(c.txRecent[i]); i-- {
	}
	// the new messages again at once on the second path, before its copies:
	// a player whose first path landed on a link that loses (19 % from
	// Brazil to Europe) got every lost message a frame late, by the next
	// datagram's repeats, and the others saw its car stutter (78 % of the
	// frames with a step, the others' cars 93 %)
	if secondary != nil && s.udpDup && len(pend) > 0 {
		emit()
		start()
		dest = secondary
		for i := len(pend) - 1; i >= 0 && add(pend[i]); i-- {
		}
	}
	// the spaced copies that are due: in this datagram while they fit, then
	// in at most maxCopyDatagrams more. A copy is best effort: what does not
	// fit is not sent, and the copy counts as made all the same (kept due, a
	// backlog's group too large for the room was sent again at every flush,
	// the pace's ticks included: a flood of 12 Mbit/s to one player).
	extra, full := 0, false
	now := s.now()
	for g := range c.txGroups {
		grp := &c.txGroups[g]
		due := 0
		for k := grp.sent; k < len(s.udpCopies) && now.Sub(grp.at) >= s.udpCopies[k]-framePeriod/2; k++ {
			due = k + 1 - grp.sent // one copy even when two are due (a late flush)
		}
		for i := 0; due > 0 && !full && i < len(grp.msgs); i++ {
			if secondary != nil && dest != secondary { // the copies in their own datagrams, on the second path
				emit()
				start()
				dest = secondary
			}
			if add(grp.msgs[i]) {
				continue
			}
			if extra == maxCopyDatagrams {
				full = true
				break
			}
			if dg[5] > 0 {
				emit()
				extra++
			}
			start()
			add(grp.msgs[i])
		}
		grp.sent += due
	}
	emit()
	c.txRecent = append(c.txRecent, pend...)
	// as many frames repeated whether a frame's block and token went joined or not: a joined message
	// (linkcodec.EncodeJoined) counts as two
	weight, n := 0, len(c.txRecent)
	for n > 0 && weight+messageWeight(c.txRecent[n-1]) <= s.udpRepeat {
		weight += messageWeight(c.txRecent[n-1])
		n--
	}
	if n > 0 {
		c.txRecent = append(c.txRecent[:0], c.txRecent[n:]...)
	}
	if len(s.udpCopies) > 0 {
		keep := c.txGroups[:0]
		for _, g := range c.txGroups {
			if g.sent < len(s.udpCopies) {
				keep = append(keep, g)
			}
		}
		c.txGroups = keep
		if len(pend) > 0 {
			c.txGroups = append(c.txGroups, sentGroup{at: now, msgs: pend})
		}
	}
	return out
}

// parseCopies: DAYTONA_UDP_COPIES, frames after the first sending ("2,5,9";
// "" or "0": none), as durations in increasing order.
func parseCopies(v string) []time.Duration {
	var out []time.Duration
	for _, f := range strings.Split(v, ",") {
		n, err := strconv.Atoi(strings.TrimSpace(f))
		if err != nil || n <= 0 || n > 60 {
			continue
		}
		d := time.Duration(n) * framePeriod
		if len(out) == 0 || d > out[len(out)-1] {
			out = append(out, d)
		}
	}
	return out
}

// copiesDue: the players with spaced copies due and nothing new to send
// (their line quiet: a game stalled, a room between frames), so the copies
// still go (paceTick). Caller holds s.mu.
func (s *server) copiesDue(now time.Time) {
	if len(s.udpCopies) == 0 || s.udpConn == nil {
		return
	}
	for _, r := range s.rooms {
		for _, c := range r.members {
			if c.udpAddr == nil || len(c.txPend) > 0 || len(c.txGroups) == 0 {
				continue
			}
			for _, g := range c.txGroups { // any of them: a younger one's first copy is due before the oldest's next
				if g.sent < len(s.udpCopies) && now.Sub(g.at) >= s.udpCopies[g.sent]-framePeriod/2 {
					s.udpPending = append(s.udpPending, c)
					break
				}
			}
		}
	}
}

// takeDatagrams: every player's pending datagrams, built. Caller holds s.mu.
func (s *server) takeDatagrams() []datagram {
	out := s.udpExtra
	s.udpExtra = nil
	for _, c := range s.udpPending {
		out = s.buildDatagrams(c, out)
	}
	s.udpPending = s.udpPending[:0]
	return out
}

// sendDatagrams sends them; the caller does not hold s.mu.
func (s *server) sendDatagrams(dgs []datagram) {
	for _, d := range dgs {
		s.udpConn.WriteToUDP(d.data, d.to)
	}
}

// flushDatagrams builds and sends the pending datagrams. Takes s.mu.
func (s *server) flushDatagrams() {
	if s.udpConn == nil {
		return
	}
	s.mu.Lock()
	dgs := s.takeDatagrams()
	s.mu.Unlock()
	s.sendDatagrams(dgs)
}

// forgetAddr: c's datagram address is no longer c's. Caller holds s.mu.
func (s *server) forgetAddr(c *client) {
	if c.udpAddr != nil && s.udpByAddr[c.udpAddr.String()] == c {
		delete(s.udpByAddr, c.udpAddr.String())
	}
	for _, p := range c.udpPaths {
		if s.udpByAddr[p.addr.String()] == c {
			delete(s.udpByAddr, p.addr.String())
		}
	}
	c.udpAddr, c.udpPaths = nil, nil
}

// sawPath: an 'h' of c's from addr. A new address joins its paths (the
// oldest one dropped past maxPaths); the ones silent too long are forgotten.
// Caller holds s.mu.
func (s *server) sawPath(c *client, addr *net.UDPAddr, now time.Time) {
	key := addr.String()
	keep := c.udpPaths[:0]
	found := false
	for _, p := range c.udpPaths {
		switch {
		case p.addr.String() == key:
			p.seen, found = now, true
		case now.Sub(p.seen) > pathSilence:
			if s.udpByAddr[p.addr.String()] == c {
				delete(s.udpByAddr, p.addr.String())
			}
			continue
		}
		keep = append(keep, p)
	}
	c.udpPaths = keep
	if !found {
		if len(c.udpPaths) == maxPaths {
			old := 0
			for i, p := range c.udpPaths {
				if p.seen.Before(c.udpPaths[old].seen) {
					old = i
				}
			}
			if s.udpByAddr[c.udpPaths[old].addr.String()] == c {
				delete(s.udpByAddr, c.udpPaths[old].addr.String())
			}
			c.udpPaths = append(c.udpPaths[:old], c.udpPaths[old+1:]...)
		}
		c.udpPaths = append(c.udpPaths, udpPath{addr, now})
	}
	if o := s.udpByAddr[key]; o != nil && o != c { // the address was another player's (a NAT gave it again)
		for i, p := range o.udpPaths {
			if p.addr.String() == key {
				o.udpPaths = append(o.udpPaths[:i], o.udpPaths[i+1:]...)
				break
			}
		}
		if o.udpAddr != nil && o.udpAddr.String() == key {
			o.udpAddr = o.firstPath()
			if len(o.udpPaths) == 0 {
				o.udpAddr = nil
			}
		}
	}
	s.udpByAddr[key] = c
	c.udpAddr = addr
}

// pathSeen: a datagram of c's came from addr, one of its paths: still alive.
// Caller holds s.mu.
func (s *server) pathSeen(c *client, addr *net.UDPAddr) {
	key := addr.String()
	for i := range c.udpPaths {
		if c.udpPaths[i].addr.String() == key {
			c.udpPaths[i].seen = s.now()
		}
	}
}

// controlByUDP: a 'c' of c's, an "arrived=" of its race (as its TCP C frame,
// broadcast), to every other racer on two of its paths. Caller holds s.mu.
func (s *server) controlByUDP(c *client, dg []byte) {
	r := c.room
	if len(dg) < 6 || len(dg) > 5+256 || r == nil || binary.BigEndian.Uint32(dg[1:]) != r.epoch || r.inRing(c) == 0 ||
		!bytes.HasPrefix(dg[5:], []byte("arrived=")) {
		return
	}
	out := append([]byte(nil), dg...)
	for _, m := range r.ring {
		if m != c && m.udpAddr != nil && !m.away {
			for _, to := range m.twoPaths(0) {
				s.udpExtra = append(s.udpExtra, datagram{to, out})
			}
		}
	}
}

// serveUDP reads the games' datagrams (rate limited per player: guard.go).
func (s *server) serveUDP() {
	buf := make([]byte, 64*1024)
	var logged time.Time // the last read error logged
	for {
		n, addr, err := s.udpConn.ReadFromUDP(buf)
		if errors.Is(err, net.ErrClosed) {
			return
		}
		if err != nil { // one failed read does not end UDP for every room
			if now := time.Now(); now.Sub(logged) >= time.Minute {
				log.Printf("udp: %v (reading goes on)", err)
				logged = now
			}
			time.Sleep(udpRetry)
			continue
		}
		if n < 1 {
			continue
		}
		s.mu.Lock()
		s.datagram(buf[:n], addr)
		dgs := s.takeDatagrams()
		s.mu.Unlock()
		s.sendDatagrams(dgs)
	}
}

// datagram: one of a game's datagrams, from addr. Caller holds s.mu.
func (s *server) datagram(dg []byte, addr *net.UDPAddr) {
	n := len(dg)
	switch dg[0] {
	case 'h': // a game's address: its key says who it is; only from that player's own address
		if m := s.byKey[string(dg[1:])]; m != nil && m.udp && m.room != nil && !m.away && addr.IP.String() == m.ip {
			s.sawPath(m, addr, s.now())
		}
	case 'p': // a probe: straight back (the game measures this socket's loss)
		if c := s.udpByAddr[addr.String()]; c != nil && c.udpAddr != nil && n <= maxProbe && c.dgram.allow(n, time.Now()) {
			s.pathSeen(c, addr)
			s.udpExtra = append(s.udpExtra, datagram{addr, append([]byte(nil), dg...)})
		}
	case 'c':
		if c := s.udpByAddr[addr.String()]; c != nil && c.udpAddr != nil && c.dgram.allow(n, time.Now()) {
			s.controlByUDP(c, dg)
		}
	case 'n':
		if c := s.udpByAddr[addr.String()]; c != nil && c.udpAddr != nil && c.dgram.allow(n, time.Now()) {
			s.resend(c, dg)
		}
	case 'd':
		if c := s.udpByAddr[addr.String()]; c != nil && c.udpAddr != nil && c.room != nil && len(dg) >= 6 &&
			binary.BigEndian.Uint32(dg[1:]) == c.room.epoch && c.dgram.allow(n, time.Now()) {
			now := time.Now()
			epoch := binary.BigEndian.Uint32(dg[1:])
			before := c.rxNext
			if c.rxEpoch != epoch {
				before = 0
			}
			fresh := false // a message not had yet: the game is there (a datagram sent again, or empty, is not)
			count, p := int(dg[5]), 6
			for i := 0; i < count && p+6 <= len(dg); i++ {
				seq := binary.BigEndian.Uint32(dg[p:])
				l := int(binary.BigEndian.Uint16(dg[p+4:]))
				p += 6
				if p+l > len(dg) {
					break
				}
				if seq >= before {
					fresh = true
				}
				s.receiveNumbered(c, epoch, seq, dg[p:p+l], true)
				p += l
			}
			if !fresh {
				break
			}
			if c.conn != nil && now.Sub(c.udpAlive) > time.Second {
				// its game is there: a stall of its TCP alone does not end the connection
				// (idleTimeout) while its datagrams carry the race
				c.udpAlive = now
				c.conn.SetReadDeadline(now.Add(idleTimeout))
			}
			s.pathSeen(c, addr) // a path its data comes by is alive, its 'h' lost or not
			if !c.lastDgram.IsZero() {
				c.race.udpSilence(now.Sub(c.lastDgram))
			}
			c.lastDgram = now
		}
	}
}

// messageWeight: the messages a numbered message counts for in the repeats,
// two for a block and its token joined (the second format), else one.
func messageWeight(numbered []byte) int {
	if len(numbered) > 4 && linkcodec.IsJoined(numbered[4:]) {
		return 2
	}
	return 1
}
