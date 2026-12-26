package main

import (
	"encoding/binary"
	"net"
	"testing"
	"time"

	"daytona-relay/proto"
)

// A batch's messages share one datagram, newest first, with the udpRepeat
// messages sent before them.
func TestDatagramBatch(t *testing.T) {
	s := newTestServer(t)
	s.udpRepeat = 2
	c := fakeClient("A")
	c.udpAddr = &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 9}
	c.txEpoch = 5
	msg := func(seq uint32, body string) []byte {
		m := binary.BigEndian.AppendUint32(nil, seq)
		return append(m, body...)
	}
	seqs := func(dg []byte) (out []uint32) {
		if dg[0] != 'd' || binary.BigEndian.Uint32(dg[1:]) != 5 {
			t.Fatalf("header %v", dg[:6])
		}
		p := 6
		for i := 0; i < int(dg[5]); i++ {
			out = append(out, binary.BigEndian.Uint32(dg[p:]))
			p += 6 + int(binary.BigEndian.Uint16(dg[p+4:]))
		}
		if p != len(dg) {
			t.Fatalf("datagram of %d bytes, read %d", len(dg), p)
		}
		return out
	}
	batch := func(ms ...[]byte) []uint32 {
		c.txPend = ms
		dgs := s.buildDatagrams(c, nil)
		if len(dgs) != 1 {
			t.Fatalf("%d datagrams for one batch", len(dgs))
		}
		return seqs(dgs[0].data)
	}
	if got := batch(msg(0, "block"), msg(1, "token")); len(got) != 2 || got[0] != 1 || got[1] != 0 {
		t.Fatalf("first batch %v", got)
	}
	if got := batch(msg(2, "block"), msg(3, "token")); len(got) != 4 || got[0] != 3 || got[1] != 2 || got[2] != 1 || got[3] != 0 {
		t.Fatalf("second batch %v (want 3 2, then 1 0 repeated)", got)
	}
	// a joined message (a block and its token, the second format) counts as two: the same frames repeated
	s.udpRepeat = 4
	c.txRecent = nil
	joined := func(seq uint32) []byte { return msg(seq, "\x05joined") }
	batch(joined(10))
	batch(joined(11))
	if got := batch(joined(12)); len(got) != 3 || got[0] != 12 || got[1] != 11 || got[2] != 10 {
		t.Fatalf("joined %v (want 12, then 11 10 repeated)", got)
	}
	if got := batch(msg(13, "block"), msg(14, "token")); len(got) != 4 || got[2] != 12 || got[3] != 11 {
		t.Fatalf("after joined %v (want 14 13, then 12 11 repeated)", got)
	}
	if got := batch(joined(15)); len(got) != 4 || got[1] != 14 || got[2] != 13 || got[3] != 12 {
		t.Fatalf("mixed %v (want 15, then 14 13 12 repeated)", got)
	}
	s.udpRepeat = 0
	c.txRecent = nil
	if got := batch(msg(4, "block")); len(got) != 1 {
		t.Fatalf("no repetition: %v", got)
	}
	big := make([]byte, maxDatagram) // larger than a datagram: TCP alone
	c.txPend = [][]byte{msg(5, string(big)), msg(6, "token")}
	dgs := s.buildDatagrams(c, nil)
	if len(dgs) != 1 || len(seqs(dgs[0].data)) != 1 || seqs(dgs[0].data)[0] != 6 {
		t.Fatalf("an oversized message: %d datagrams", len(dgs))
	}
}

// Each batch goes again by UDP the DAYTONA_UDP_COPIES frames after it first
// went, in that moment's datagrams, and on its own when nothing new is sent
// then (copiesDue); a copy that does not fit stays due.
func TestSpacedCopies(t *testing.T) {
	s := newTestServer(t)
	clk := &clock{t: time.Unix(1000, 0)}
	s.now = clk.now
	s.udpRepeat = 0
	s.udpCopies = parseCopies("2,5")
	if len(s.udpCopies) != 2 || s.udpCopies[0] != 2*framePeriod {
		t.Fatalf("parseCopies: %v", s.udpCopies)
	}
	c := fakeClient("A")
	c.udpAddr = &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 9}
	msg := func(seq uint32, n int) []byte {
		return append(binary.BigEndian.AppendUint32(nil, seq), make([]byte, n)...)
	}
	count := func(dgs []datagram) (seqs []uint32) {
		for _, d := range dgs {
			p := 6
			for i := 0; i < int(d.data[5]); i++ {
				seqs = append(seqs, binary.BigEndian.Uint32(d.data[p:]))
				p += 6 + int(binary.BigEndian.Uint16(d.data[p+4:]))
			}
		}
		return seqs
	}
	send := func(ms ...[]byte) []uint32 {
		c.txPend = ms
		return count(s.buildDatagrams(c, nil))
	}
	if got := send(msg(0, 10)); len(got) != 1 {
		t.Fatalf("first: %v", got)
	}
	clk.add(framePeriod)
	if got := send(msg(1, 10)); len(got) != 1 || got[0] != 1 {
		t.Fatalf("a frame later, no copy yet: %v", got)
	}
	clk.add(framePeriod)
	if got := send(msg(2, 10)); len(got) != 2 || got[1] != 0 {
		t.Fatalf("2 frames later, 0's copy: %v", got)
	}
	clk.add(3 * framePeriod) // nothing new: copies due on their own (0's second, 1's first, 2's first)
	s.udpPending = s.udpPending[:0]
	s.copiesDue(clk.now())
	if len(s.udpPending) != 0 {
		t.Fatal("copiesDue: the client is in no room, none expected")
	}
	if got := send(); len(got) != 3 {
		t.Fatalf("copies with nothing new: %v", got)
	}
	// a quiet line: the oldest group's next copy (0's: none left) is not
	// due, a younger one's is (1's second, 5 frames after it went)
	s.udpConn = &net.UDPConn{}
	s.rooms["x"] = &room{members: []*client{c}}
	s.copiesDue(clk.now())
	if len(s.udpPending) != 0 {
		t.Fatal("copiesDue: nothing is due yet")
	}
	clk.add(framePeriod)
	c.txGroups = append([]sentGroup{{at: clk.now(), sent: 1}}, c.txGroups...) // an older one whose next copy is 5 frames away
	s.copiesDue(clk.now())
	if len(s.udpPending) != 1 {
		t.Fatal("copiesDue: a younger group's copy is due, the oldest's next not yet: the player not flushed")
	}
	c.txGroups = c.txGroups[1:]
	s.udpPending, s.udpConn = s.udpPending[:0], nil
	delete(s.rooms, "x")
	clk.add(9 * framePeriod)
	if got := send(); len(got) != 2 || len(c.txGroups) != 0 { // 1's and 2's second copies, then nothing kept
		t.Fatalf("last copies: %v, %d groups kept", got, len(c.txGroups))
	}
	// large messages: one a datagram, at most maxCopyDatagrams more; what does
	// not fit is not sent, the copy made all the same (no flood after a backlog)
	c.txGroups = nil
	big := maxDatagram - 30
	send(msg(10, big), msg(11, big), msg(12, big), msg(13, big)) // a backlog: one group
	clk.add(2 * framePeriod)
	if got := send(msg(14, big)); len(got) != 1+maxCopyDatagrams {
		t.Fatalf("large: %v", got)
	}
	if got := send(msg(15, big)); len(got) != 1 || got[0] != 15 { // the first copy done, none left over
		t.Fatalf("large, after its copy: %v", got)
	}
	for i := 0; i < 20; i++ { // the pace's ticks with nothing new: the second copy once, at 5 frames
		clk.add(framePeriod / 4)
		send()
	}
	clk.add(framePeriod)
	if got := send(); len(got) != 0 {
		t.Fatalf("nothing due between copies: %v", got)
	}
}

// TestPaths: a player's 'h' from several addresses: the new messages go to
// the first, the copies to the second; a silent one is forgotten, at most
// maxPaths kept, all forgotten when it leaves.
func TestPaths(t *testing.T) {
	s := newTestServer(t)
	clk := &clock{t: time.Unix(1000, 0)}
	s.now = clk.now
	s.udpRepeat, s.udpCopies = 0, parseCopies("2")
	c := fakeClient("A")
	addr := func(port int) *net.UDPAddr { return &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: port} }
	s.sawPath(c, addr(1), clk.now())
	s.sawPath(c, addr(2), clk.now())
	s.sawPath(c, addr(1), clk.now()) // again: still two
	if len(c.udpPaths) != 2 || len(s.udpByAddr) != 2 {
		t.Fatalf("%d paths, %d known", len(c.udpPaths), len(s.udpByAddr))
	}
	ports := map[int]int{}
	for i := 0; i < 6; i++ {
		c.txPend = [][]byte{binary.BigEndian.AppendUint32(nil, uint32(i))}
		for _, d := range s.buildDatagrams(c, nil) {
			ports[d.to.Port]++
		}
		clk.add(framePeriod)
	}
	if ports[1] != 6 || ports[2] != 6 { // 6 new on the first path; on the second each again, with the copies of 0-3 (2 frames later)
		t.Fatalf("datagrams by port: %v", ports)
	}
	clk.add(3 * time.Second)
	s.sawPath(c, addr(2), clk.now())
	clk.add(2 * time.Second) // 1 silent 5 s: forgotten at the next 'h'
	s.sawPath(c, addr(3), clk.now())
	if len(c.udpPaths) != 2 || s.udpByAddr[addr(1).String()] != nil {
		t.Fatalf("silent path kept: %v", c.udpPaths)
	}
	s.sawPath(c, addr(4), clk.now())
	clk.add(time.Second)
	s.sawPath(c, addr(5), clk.now()) // a fourth: the oldest goes
	if len(c.udpPaths) != maxPaths || len(s.udpByAddr) != maxPaths || c.udpAddr.Port != 5 {
		t.Fatalf("%d paths, %d known, latest %v", len(c.udpPaths), len(s.udpByAddr), c.udpAddr)
	}
	s.forgetAddr(c)
	if len(s.udpByAddr) != 0 || c.udpAddr != nil {
		t.Fatalf("%d known after forgetAddr", len(s.udpByAddr))
	}
}

// TestNack: a gap in a player's numbers is asked for ('n') once nackDelay
// old, not again before nackEvery; an 'n' from a player gets the messages
// it asks for from its history.
func TestNack(t *testing.T) {
	s := newTestServer(t)
	clk := &clock{t: time.Unix(1000, 0)}
	s.now = clk.now
	uc, err := net.ListenUDP("udp", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer uc.Close()
	s.udpConn = uc
	a := fakeClient("A")
	a.udp = true
	s.join(a, proto.Hello{Op: "create", Game: "9", Room: "nk", UDP: true})
	s.mu.Lock()
	defer s.mu.Unlock()
	r := s.rooms["nk"]
	s.sawPath(a, &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 9}, clk.now())
	s.receiveNumbered(a, r.epoch, 0, []byte{1}, true)
	s.receiveNumbered(a, r.epoch, 3, []byte{1}, true) // 1 and 2 missing
	clk.add(20 * time.Millisecond)
	if s.nacksDue(clk.now()); len(s.udpExtra) != 0 {
		t.Fatal("asked before nackDelay")
	}
	clk.add(40 * time.Millisecond)
	s.nacksDue(clk.now())
	if len(s.udpExtra) != 1 || s.udpExtra[0].data[0] != 'n' || s.udpExtra[0].data[5] != 2 {
		t.Fatalf("no 'n' for 1 and 2: %v", s.udpExtra)
	}
	s.udpExtra = nil
	clk.add(100 * time.Millisecond)
	if s.nacksDue(clk.now()); len(s.udpExtra) != 0 {
		t.Fatal("asked again before nackEvery")
	}
	s.receiveNumbered(a, r.epoch, 1, []byte{1}, true)
	s.receiveNumbered(a, r.epoch, 2, []byte{1}, true)
	clk.add(time.Second)
	if s.nacksDue(clk.now()); len(s.udpExtra) != 0 || !a.gapSince.IsZero() {
		t.Fatal("asked with the gap filled")
	}
	// its 'n': messages 1 and 5 of the ones sent it (5 never sent: skipped)
	for i := 0; i < 3; i++ {
		s.sendData(a, proto.Frame{Type: proto.TypeData, Epoch: r.epoch, Payload: []byte{byte(i), 7}})
	}
	s.udpPending = nil
	n := []byte{'n', 0, 0, 0, 0, 2, 0, 0, 0, 1, 0, 0, 0, 5}
	binary.BigEndian.PutUint32(n[1:], r.epoch)
	s.resend(a, n)
	if len(s.udpExtra) != 1 || s.udpExtra[0].data[5] != 1 || binary.BigEndian.Uint32(s.udpExtra[0].data[6:]) != 1 {
		t.Fatalf("resent: %v", s.udpExtra)
	}
	if s.resend(a, n); len(s.udpExtra) != 1 {
		t.Fatal("a second 'n' at once answered")
	}
	clk.add(nackGap)
	if s.resend(a, n); len(s.udpExtra) != 2 {
		t.Fatal("an 'n' nackGap later not answered")
	}
}

// TestPathTaken: an address a NAT gives another player is no longer the
// first one's.
func TestPathTaken(t *testing.T) {
	s := newTestServer(t)
	clk := &clock{t: time.Unix(1000, 0)}
	s.now = clk.now
	a, b := fakeClient("A"), fakeClient("B")
	x := &net.UDPAddr{IP: net.IPv4(10, 0, 0, 1), Port: 1}
	y := &net.UDPAddr{IP: net.IPv4(10, 0, 0, 1), Port: 2}
	s.mu.Lock()
	defer s.mu.Unlock()
	s.sawPath(a, x, clk.now())
	s.sawPath(a, y, clk.now())
	s.sawPath(b, x, clk.now())
	if s.udpByAddr[x.String()] != b || len(a.udpPaths) != 1 || a.udpPaths[0].addr != y || a.udpAddr != y {
		t.Fatalf("A keeps the address B has now: %v %v", a.udpPaths, a.udpAddr)
	}
	s.sawPath(a, x, clk.now()) // and back
	if s.udpByAddr[x.String()] != a || len(b.udpPaths) != 0 || b.udpAddr != nil {
		t.Fatalf("B keeps it: %v %v", b.udpPaths, b.udpAddr)
	}
}

// A probe ('p') goes straight back to its address, and keeps its path known;
// an "arrived=" by UDP ('c') goes to every other racer, on two of its paths;
// any other control, or one of another epoch, does not.
func TestProbeAndControl(t *testing.T) {
	s := newTestServer(t)
	s.star = true
	s.udpConn = &net.UDPConn{} // only its presence is looked at here
	a, b := fakeClient("A"), fakeClient("B")
	a.udp, b.udp = true, true
	a.ip, b.ip = "127.0.0.1", "127.0.0.1"
	s.join(a, proto.Hello{Op: "create", Room: "pc", Game: "16"})
	s.join(b, proto.Hello{Op: "join", Room: "pc", Game: "16"})
	s.begin(a)
	st, _ := lastStatus(t, a)
	if !st.Echo || !st.Lobby {
		t.Fatalf("status without echo or lobby: %+v", st)
	}
	addr := func(port int) *net.UDPAddr { return &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: port} }
	s.mu.Lock()
	defer s.mu.Unlock()
	s.sawPath(a, addr(1), s.now())
	s.sawPath(b, addr(2), s.now())
	s.sawPath(b, addr(3), s.now())
	s.datagram([]byte("p\x00\x00\x00\x07\x01"), addr(1))
	if dgs := s.takeDatagrams(); len(dgs) != 1 || dgs[0].to.Port != 1 || string(dgs[0].data) != "p\x00\x00\x00\x07\x01" {
		t.Fatalf("probe answer: %+v", dgs)
	}
	s.datagram([]byte("p from nobody"), addr(9))
	if dgs := s.takeDatagrams(); len(dgs) != 0 {
		t.Fatalf("a stranger's probe answered: %+v", dgs)
	}
	epoch := s.rooms["pc"].epoch
	ctl := func(text string, e uint32) []byte {
		return append(binary.BigEndian.AppendUint32([]byte{'c'}, e), text...)
	}
	s.datagram(ctl("arrived=1:1", epoch), addr(1))
	dgs := s.takeDatagrams()
	if len(dgs) != 2 || dgs[0].to.Port == dgs[1].to.Port || string(dgs[0].data[5:]) != "arrived=1:1" {
		t.Fatalf("arrived= by UDP: %+v", dgs)
	}
	for _, d := range dgs {
		if d.to.Port != 2 && d.to.Port != 3 {
			t.Fatalf("arrived= sent to %v", d.to)
		}
	}
	s.datagram(ctl("course=2", epoch), addr(1))
	s.datagram(ctl("arrived=1:1", epoch+1), addr(1))
	if dgs := s.takeDatagrams(); len(dgs) != 0 {
		t.Fatalf("other controls by UDP: %+v", dgs)
	}
}

// A datagram keeps its sender's connection open only with a message not had
// yet: one sent again, of another epoch or empty does not.
func TestDatagramAlive(t *testing.T) {
	s := newTestServer(t)
	s.udpConn = &net.UDPConn{}
	a, b := fakeClient("A"), fakeClient("B")
	a.udp, b.udp = true, true
	a.ip = "127.0.0.1"
	s.join(a, proto.Hello{Op: "create", Room: "al", Game: "16"})
	s.join(b, proto.Hello{Op: "join", Room: "al", Game: "16"})
	s.begin(a)
	at := &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 1}
	s.mu.Lock()
	defer s.mu.Unlock()
	s.sawPath(a, at, s.now())
	epoch := s.rooms["al"].epoch
	dg := func(e uint32, seqs ...uint32) []byte {
		out := append(binary.BigEndian.AppendUint32([]byte{'d'}, e), byte(len(seqs)))
		for _, q := range seqs {
			out = binary.BigEndian.AppendUint16(binary.BigEndian.AppendUint32(out, q), 1)
			out = append(out, 'x')
		}
		return out
	}
	s.datagram(dg(epoch, 0), at)
	if a.lastDgram.IsZero() || a.rxNext != 1 {
		t.Fatalf("a new message: last %v next %d", a.lastDgram, a.rxNext)
	}
	a.lastDgram = time.Time{}
	s.datagram(dg(epoch, 0), at)   // had it
	s.datagram(dg(epoch+1, 5), at) // another epoch
	s.datagram(dg(epoch), at)      // empty
	if !a.lastDgram.IsZero() {
		t.Fatal("a datagram with nothing new kept the connection alive")
	}
	s.datagram(dg(epoch, 3), at) // early: the game is there, a gap before it
	if a.lastDgram.IsZero() {
		t.Fatal("an early message did not count")
	}
}
