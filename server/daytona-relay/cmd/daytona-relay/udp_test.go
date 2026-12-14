package main

import (
	"encoding/binary"
	"net"
	"testing"
	"time"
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
	clk.add(10 * framePeriod)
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

// TestPaths: a player's 'h' from several addresses: its datagrams go to each
// in turn; a silent one is forgotten, at most maxPaths kept, all forgotten
// when it leaves.
func TestPaths(t *testing.T) {
	s := newTestServer(t)
	clk := &clock{t: time.Unix(1000, 0)}
	s.now = clk.now
	s.udpRepeat, s.udpCopies = 0, nil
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
	}
	if ports[1] != 3 || ports[2] != 3 {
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
