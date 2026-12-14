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
// its datagrams to each in turn, so the repeats and copies of a message
// travel on different links.

import (
	"encoding/binary"
	"log"
	"net"
	"strconv"
	"strings"
	"time"

	"daytona-relay/proto"
)

const (
	maxDatagram      = 1200                    // bytes: under the usual path MTU, no fragmentation
	defaultRepeat    = 6                       // earlier messages repeated in each datagram (DAYTONA_UDP_REPEAT): 3 frames (a block and a token each)
	maxOutOfStep     = 512                     // numbers kept waiting for an earlier one: about 4.4 s of a game's messages
	defaultCopies    = "2,5,9"                 // DAYTONA_UDP_COPIES: frames after which a message goes again
	maxCopyDatagrams = 2                       // datagrams of copies added to one flush, at most (8 players: 2 frames fit in one)
	maxPaths         = 3                       // addresses kept a player (its sockets)
	pathSilence      = 4500 * time.Millisecond // an address without an 'h' that long is forgotten ('h' every 2 s)
)

type udpState struct {
	udp      bool         // its hello said udp=1
	udpAddr  *net.UDPAddr // where its datagrams come from (its latest 'h'); nil: no UDP
	udpPaths []udpPath    // every address it said 'h' from lately, udpAddr among them
	udpTurn  int          // the next path a datagram goes to
	udpAlive time.Time    // when a datagram of its last pushed its TCP read deadline on
	rxEpoch  uint32
	rxNext   uint32
	rxEarly  map[uint32]early // arrived before rxNext
	txEpoch  uint32
	txNext   uint32
	txRecent [][]byte // the last messages sent by UDP, numbered, for repetition
	txPend   [][]byte // numbered messages for its next datagram (flushDatagrams)
	txGroups []sentGroup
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
		c.rxEpoch, c.rxNext, c.rxEarly = epoch, 0, map[uint32]early{}
	}
	switch {
	case seq < c.rxNext:
		return // had it
	case seq > c.rxNext:
		if _, had := c.rxEarly[seq]; !had && len(c.rxEarly) < maxOutOfStep {
			c.rxEarly[seq] = early{append([]byte(nil), msg...), viaUDP}
		}
		return
	}
	s.deliver(c, epoch, msg, viaUDP)
	for {
		e, ok := c.rxEarly[c.rxNext]
		if !ok {
			return
		}
		delete(c.rxEarly, c.rxNext)
		s.deliver(c, epoch, e.msg, e.viaUDP)
	}
}

// deliver: c's next message in order, counted in the log when it came first
// by UDP (a datagram lists the newest first, so a frame's block often waits
// for its token there: it counts too). Caller holds s.mu.
func (s *server) deliver(c *client, epoch uint32, msg []byte, viaUDP bool) {
	if viaUDP {
		c.race.inUDP.Add(1)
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
		next.send(f)
		return
	}
	if next.txEpoch != f.Epoch {
		next.txEpoch, next.txNext, next.txRecent, next.txPend, next.txGroups = f.Epoch, 0, nil, nil, nil
	}
	seq := next.txNext
	next.txNext++
	numbered := make([]byte, 4+len(f.Payload))
	binary.BigEndian.PutUint32(numbered, seq)
	copy(numbered[4:], f.Payload)
	next.send(proto.Frame{Type: proto.TypeData, Epoch: f.Epoch, Payload: numbered})
	if s.udpConn == nil || next.udpAddr == nil {
		return
	}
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
	to := func() *net.UDPAddr { // the paths in turn
		if len(c.udpPaths) < 2 {
			return c.udpAddr
		}
		c.udpTurn = (c.udpTurn + 1) % len(c.udpPaths)
		return c.udpPaths[c.udpTurn].addr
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
			if dg[5] > 0 {
				out = append(out, datagram{to(), dg})
			}
			start()
			if !add(pend[i]) { // larger than a datagram: TCP alone carries it
				continue
			}
		}
	}
	for i := len(c.txRecent) - 1; len(pend) > 0 && i >= 0 && add(c.txRecent[i]); i-- {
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
			if add(grp.msgs[i]) {
				continue
			}
			if extra == maxCopyDatagrams {
				full = true
				break
			}
			if dg[5] > 0 {
				out = append(out, datagram{to(), dg})
				extra++
			}
			start()
			add(grp.msgs[i])
		}
		grp.sent += due
	}
	if dg[5] > 0 {
		out = append(out, datagram{to(), dg})
	}
	c.txRecent = append(c.txRecent, pend...)
	if n := len(c.txRecent) - s.udpRepeat; n > 0 {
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
			g := c.txGroups[0] // the oldest: the first due
			if g.sent < len(s.udpCopies) && now.Sub(g.at) >= s.udpCopies[g.sent]-framePeriod/2 {
				s.udpPending = append(s.udpPending, c)
			}
		}
	}
}

// takeDatagrams: every player's pending datagrams, built. Caller holds s.mu.
func (s *server) takeDatagrams() []datagram {
	var out []datagram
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
		s.udpByAddr[key] = c
	}
	c.udpAddr = addr
}

// serveUDP reads the games' datagrams (rate limited per player: guard.go).
func (s *server) serveUDP() {
	buf := make([]byte, 64*1024)
	for {
		n, addr, err := s.udpConn.ReadFromUDP(buf)
		if err != nil {
			log.Printf("udp: %v", err)
			return
		}
		if n < 1 {
			continue
		}
		dg := buf[:n]
		s.mu.Lock()
		switch dg[0] {
		case 'h': // a game's address: its key says who it is; only from that player's own address
			if m := s.byKey[string(dg[1:])]; m != nil && m.udp && m.room != nil && !m.away && addr.IP.String() == m.ip {
				s.sawPath(m, addr, s.now())
			}
		case 'd':
			if c := s.udpByAddr[addr.String()]; c != nil && c.udpAddr != nil && len(dg) >= 6 && c.dgram.allow(n, time.Now()) {
				if now := time.Now(); c.conn != nil && now.Sub(c.udpAlive) > time.Second {
					// its game is there: a stall of its TCP alone does not end the connection
					// (idleTimeout) while its datagrams carry the race
					c.udpAlive = now
					c.conn.SetReadDeadline(now.Add(idleTimeout))
				}
				epoch := binary.BigEndian.Uint32(dg[1:])
				count, p := int(dg[5]), 6
				for i := 0; i < count && p+6 <= len(dg); i++ {
					seq := binary.BigEndian.Uint32(dg[p:])
					l := int(binary.BigEndian.Uint16(dg[p+4:]))
					p += 6
					if p+l > len(dg) {
						break
					}
					s.receiveNumbered(c, epoch, seq, dg[p:p+l], true)
					p += l
				}
			}
		}
		dgs := s.takeDatagrams()
		s.mu.Unlock()
		s.sendDatagrams(dgs)
	}
}
