package main

import (
	"encoding/binary"
	"net"
	"testing"
	"time"

	"daytona-relay/linkcodec"
	"daytona-relay/proto"
)

// The server itself stopped for a moment (its host: paceLoop's tick late,
// stalled): every predecessor looks late, but their blocks wait in the
// sockets. No block of the server's own for stallHold, so the backlog goes on
// whole, in order; a predecessor really late gets the server's pace after it.
// Without that (held false) each player got a block with every car standing
// and its predecessor's first late block was taken in for it.
func TestServerStall(t *testing.T) {
	for _, held := range []bool{true, false} {
		s := newTestServer(t)
		s.star, s.paceAfter = true, defaultPaceAfter
		clk := &clock{t: time.Unix(1000, 0)}
		s.now = clk.now
		ring := []*client{fakeClient("A"), fakeClient("B"), fakeClient("C")}
		a, b, c := ring[0], ring[1], ring[2]
		s.join(a, proto.Hello{Op: "create", Room: "st", Game: "11"})
		s.join(b, proto.Hello{Op: "join", Room: "st", Game: "11"})
		s.join(c, proto.Hello{Op: "join", Room: "st", Game: "11"})
		s.begin(a)
		_, epoch := lastStatus(t, a)
		lastStatus(t, b)
		lastStatus(t, c)
		enc := map[*client]*linkcodec.Codec{a: {}, b: {}, c: {}}
		tick := byte(0)
		send := func(m *client) {
			f := make([]byte, 1+8*linkcodec.Slot)
			for i := 0; i < linkcodec.Slot; i++ {
				f[1+i] = tick
			}
			s.forward(m, proto.Frame{Type: proto.TypeData, Epoch: epoch, Payload: enc[m].Encode(nil, f)})
		}
		got := func(m *client) (n int) { // the messages queued for m, taken
			for {
				select {
				case <-m.out:
					n++
				default:
					return n
				}
			}
		}
		for i := 0; i < paceSteady+5; i++ { // a steady race
			tick++
			for _, m := range ring {
				send(m)
			}
			clk.add(framePeriod)
			s.paceTick()
			for _, m := range ring {
				if n := got(m); n != 1 {
					t.Fatalf("held %v, frame %d: %d messages to %s, want 1", held, i, n, m.name)
				}
			}
		}
		// the server stands still 250 ms, then its tick comes before its readers
		clk.add(250 * time.Millisecond)
		if held {
			s.stalled(250 * time.Millisecond)
		}
		s.paceTick()
		own := got(a) + got(b) + got(c)
		if held && own != 0 {
			t.Fatalf("after its own stall the server sent %d blocks itself, want 0", own)
		}
		if !held && own != 3 {
			t.Fatalf("without the hold: %d blocks of the server's own, 3 expected (the case this test is for)", own)
		}
		// A's and C's backlog (14 blocks each): to B and to A; B is really late
		for i := 0; i < 14; i++ {
			tick++
			send(a)
			send(c)
		}
		toA, toB := got(a), got(b)
		taken := a.race.absorbed.Load() + b.race.absorbed.Load()
		if held && (toA != 14 || toB != 14 || taken != 0) {
			t.Fatalf("the backlog: %d to A, %d to B, %d taken in; want 14, 14, 0", toA, toB, taken)
		}
		if !held && (toA != 13 || toB != 13 || taken != 2) {
			t.Fatalf("without the hold: %d to A, %d to B, %d taken in; 13, 13, 2 expected", toA, toB, taken)
		}
		if !held {
			continue
		}
		if n := got(c); n != 0 {
			t.Fatalf("%d to C before the hold was over", n)
		}
		clk.add(stallHold)
		s.paceTick()
		if n := got(c); n != 1 || c.race.paced.Load() != 1 {
			t.Fatalf("B really late: %d of the server's own to C after the hold, want 1", n)
		}
		if n := got(a) + got(b); n != 0 {
			t.Fatalf("%d of the server's own to A and B, their predecessors on time", n)
		}
		s.mu.Lock()
		r := s.rooms["st"]
		if r.stalls != 1 || r.stallMax != 250*time.Millisecond {
			t.Errorf("the race's log: %d stalls, longest %v", r.stalls, r.stallMax)
		}
		s.formRing(r)
		if r.stalls != 0 || r.stallMax != 0 {
			t.Error("a new race keeps the last one's stalls")
		}
		s.mu.Unlock()
	}
}

// An owner dropped from the room with nobody else in it keeps its place, not
// the room: who joins meanwhile owns it and can start a race. An owner
// dropped out of a race keeps the room (the race goes on).
func TestOwnerAwayJoin(t *testing.T) {
	s := newTestServer(t)
	s.star = true
	a, b, c := fakeClient("A"), fakeClient("B"), fakeClient("C")
	s.join(a, proto.Hello{Op: "create", Room: "oj", Game: "8"})
	s.leave(a) // dropped: alone, still the owner
	r := s.rooms["oj"]
	if r == nil || !a.away || r.owner != a {
		t.Fatal("a lone owner dropped: its place not kept")
	}
	s.join(b, proto.Hello{Op: "join", Room: "oj", Game: "8"})
	s.join(c, proto.Hello{Op: "join", Room: "oj", Game: "8"})
	if r.owner != b {
		t.Fatalf("the room is %q's, not B's, the first to join it", r.owner.name)
	}
	if st, _ := lastStatus(t, b); !st.Owner {
		t.Fatal("B is not told it owns the room")
	}
	s.begin(b)
	if len(r.ring) != 2 {
		t.Fatalf("B started a race of %d, want 2 (B and C)", len(r.ring))
	}
	s.leave(b) // dropped out of the race: its place and the room kept
	d := fakeClient("D")
	s.join(d, proto.Hello{Op: "join", Room: "oj", Game: "8"})
	if r.owner != b {
		t.Fatal("an owner dropped out of a race lost the room to a newcomer")
	}
}

// Plain ring (DAYTONA_STAR=0): a message taken from a datagram and queued for
// a successor without UDP is a copy, not the datagram's buffer (serveUDP
// reads the next one into it).
func TestPlainRingDatagramCopied(t *testing.T) {
	s := newTestServer(t)
	s.star = false
	s.udpConn = &net.UDPConn{}
	a, b := fakeClient("A"), fakeClient("B")
	a.udp, a.ip = true, "127.0.0.1"
	s.join(a, proto.Hello{Op: "create", Room: "pr", Game: "16"})
	s.join(b, proto.Hello{Op: "join", Room: "pr", Game: "16"})
	s.begin(a)
	_, epoch := lastStatus(t, a)
	lastStatus(t, b)
	at := &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 1}
	s.mu.Lock()
	s.sawPath(a, at, s.now())
	buf := append(binary.BigEndian.AppendUint32([]byte{'d'}, epoch), 1, 0, 0, 0, 0, 0, 4, 'd', 'a', 't', 'a')
	s.datagram(buf, at)
	s.mu.Unlock()
	for i := range buf { // the next datagram read
		buf[i] = 'X'
	}
	select {
	case f := <-b.out:
		if string(f.Payload) != "data" {
			t.Fatalf("B's message is %q: the datagram's buffer, read into again", f.Payload)
		}
	default:
		t.Fatal("nothing passed on to B")
	}
}

// A socket's receive buffer can be read back (the start's log line).
func TestReadBuffer(t *testing.T) {
	uc, err := net.ListenUDP("udp", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Skip(err)
	}
	defer uc.Close()
	uc.SetReadBuffer(64 << 10)
	if n := readBuffer(uc); n != 0 && n < 64<<10 {
		t.Fatalf("receive buffer %d after asking for %d", n, 64<<10)
	}
}

// paceLoop sees its own tick late (here: the server's lock held 80 ms, as
// its processor taken away would) and counts it in the race running.
func TestPaceLoopSeesStall(t *testing.T) {
	s := newTestServer(t)
	s.star = true
	a, b := fakeClient("A"), fakeClient("B")
	s.join(a, proto.Hello{Op: "create", Room: "pl", Game: "8"})
	s.join(b, proto.Hello{Op: "join", Room: "pl", Game: "8"})
	s.begin(a)
	go s.paceLoop()
	time.Sleep(20 * time.Millisecond) // ticking
	s.mu.Lock()
	r := s.rooms["pl"]
	before := r.stalls
	time.Sleep(80 * time.Millisecond)
	s.mu.Unlock()
	for i := 0; i < 200; i++ {
		time.Sleep(5 * time.Millisecond)
		s.mu.Lock()
		n, longest := r.stalls, r.stallMax
		s.mu.Unlock()
		if n > before {
			if longest < 50*time.Millisecond {
				t.Fatalf("a stall of 80 ms counted as %v", longest)
			}
			return
		}
	}
	t.Fatal("the tick 80 ms late: no stall counted")
}
