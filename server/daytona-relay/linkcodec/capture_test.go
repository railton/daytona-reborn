package linkcodec

import (
	"bufio"
	"bytes"
	"encoding/binary"
	"io"
	"os"
	"testing"
)

// TestCapture (LINKCODEC_CAPTURE=FILE, skipped without it): a captured
// session, kept outside the repository (it holds the game's data), through
// both formats: each player's frames as the relay composed them for it
// (down) and as its game sent them (up, in the second format with xrefs to
// the blocks received before), every one decoded back. The file: u32
// players, then per player u32 events and (u8 0 down / 1 up, u16 length,
// frame)*, in the order the relay saw them.
func TestCapture(t *testing.T) {
	path := os.Getenv("LINKCODEC_CAPTURE")
	if path == "" {
		t.Skip("LINKCODEC_CAPTURE not set")
	}
	f, err := os.Open(path)
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	r := bufio.NewReaderSize(f, 1<<20)
	var players uint32
	binary.Read(r, binary.LittleEndian, &players)
	type sum struct{ bytes, blocks int }
	var down1, down2, up1, up2, upX sum
	xrefs := 0
	for p := uint32(0); p < players; p++ {
		var events uint32
		binary.Read(r, binary.LittleEndian, &events)
		var d1e, d1d, d2e, d2d, u1e, u1d, u2e, u2d Codec
		d2e.V2, d2d.V2, u2e.V2, u2d.V2 = true, true, true, true
		sent := map[uint32][]byte{} // the relay's: down blocks by their number
		var seq uint32
		type recv struct {
			seq   uint32
			block []byte
		}
		var received []recv // the game's: the last blocks it received
		u2d.Lookup = func(s uint32) []byte { return sent[s] }
		for e := uint32(0); e < events; e++ {
			var kind uint8
			var n uint16
			binary.Read(r, binary.LittleEndian, &kind)
			binary.Read(r, binary.LittleEndian, &n)
			frame := make([]byte, n)
			if _, err := io.ReadFull(r, frame); err != nil {
				t.Fatal(err)
			}
			race := IsBlock(frame) && len(frame) == 1+8*Slot
			check := func(enc, dec *Codec, s *sum, m []byte) {
				back, err := dec.Decode(m)
				want := frame
				if frame[0] == 0xfc {
					want = make([]byte, len(frame))
					want[0], want[1] = frame[0], frame[1]
				}
				if err != nil || !bytes.Equal(back, want) {
					t.Fatalf("player %d event %d (%d bytes, kind %d): %v", p+1, e, n, m[0], err)
				}
				if race {
					s.bytes += len(m)
					s.blocks++
				}
			}
			if kind == 0 {
				check(&d1e, &d1d, &down1, d1e.Encode(nil, frame))
				check(&d2e, &d2d, &down2, d2e.Encode(nil, frame))
				if IsBlock(frame) {
					sent[seq] = append([]byte(nil), frame[1:]...)
					received = append(received, recv{seq, sent[seq]})
					if len(received) > 64 {
						received = received[1:]
					}
				}
				seq++
				continue
			}
			check(&u1e, &u1d, &up1, u1e.Encode(nil, frame))
			var m []byte
			if IsBlock(frame) {
				for i := len(received) - 1; i >= 0; i-- {
					b := received[i].block
					if len(b) == len(frame)-1 && bytes.Equal(b[:len(b)-Slot], frame[1+Slot:]) {
						m = u2e.EncodeXref(nil, frame, received[i].seq)
						xrefs++
						break
					}
				}
			}
			if m == nil {
				m = u2e.Encode(nil, frame)
			}
			check(&u2e, &u2d, &upX, m)
			if race && m[0] == kindBlockV2 {
				up2.bytes += len(m)
				up2.blocks++
			}
		}
	}
	avg := func(s sum) float64 { return float64(s.bytes) / float64(max(1, s.blocks)) }
	t.Logf("race blocks, bytes a message: down %.1f -> %.1f; up %.1f -> %.1f (xrefs %d, the others %.1f over %d)",
		avg(down1), avg(down2), avg(up1), avg(upX), xrefs, avg(up2), up2.blocks)
}
