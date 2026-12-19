package linkcodec

import (
	"bufio"
	"bytes"
	"encoding/hex"
	"math/rand"
	"os"
	"strconv"
	"testing"
)

// The game's C++ codec (src/app/link_codec.cpp) wrote testdata/cpp_stream.txt
// from synthetic frames: "F<frame hex>" then "M<its message hex>". This codec
// must encode them to the same bytes and decode them back.
func TestSameAsTheGame(t *testing.T) {
	f, err := os.Open("testdata/cpp_stream.txt")
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	var enc, dec Codec
	sc := bufio.NewScanner(f)
	sc.Buffer(make([]byte, 1<<20), 1<<20)
	var frame []byte
	pairs := 0
	for sc.Scan() {
		line := sc.Text()
		b, err := hex.DecodeString(line[1:])
		if err != nil {
			t.Fatal(err)
		}
		switch line[0] {
		case 'F':
			frame = b
		case 'M':
			if got := enc.Encode(nil, frame); !bytes.Equal(got, b) {
				t.Fatalf("pair %d: Go encodes %d bytes, C++ %d", pairs, len(got), len(b))
			}
			back, err := dec.Decode(b)
			if err != nil {
				t.Fatalf("pair %d: %v", pairs, err)
			}
			want := frame
			if frame[0] == 0xfc { // a token keeps bytes 0 and 1
				want = make([]byte, len(frame))
				want[0], want[1] = frame[0], frame[1]
			}
			if !bytes.Equal(back, want) {
				t.Fatalf("pair %d: decoded frame differs", pairs)
			}
			pairs++
		}
	}
	if pairs != 12 {
		t.Fatalf("%d pairs", pairs)
	}
}

func TestRoundTripAndRefusals(t *testing.T) {
	rng := rand.New(rand.NewSource(3))
	var enc, dec Codec
	block := make([]byte, 1+8*Slot)
	block[0] = 3
	for i := 0; i < 300; i++ {
		copy(block[1+Slot:], block[1:1+7*Slot])
		for k := 0; k < 30; k++ {
			block[1+rng.Intn(150)] = byte(rng.Intn(256))
		}
		m := enc.Encode(nil, block)
		back, err := dec.Decode(m)
		if err != nil || !bytes.Equal(back, block) {
			t.Fatalf("frame %d: %v", i, err)
		}
	}
	var fresh Codec
	for _, m := range [][]byte{{}, {7}, {1, 0x0e, 1}, {1, 0, 0, 7}, {2, 3}, {2, 3, 17}, {2, 3, 1, 0, 0}} {
		if _, err := fresh.Decode(m); err == nil {
			t.Errorf("accepted %x", m)
		}
	}
}

// The second format: the game's C++ codec wrote testdata/cpp_stream_v2.txt
// (tests/test_link_codec.cpp, LINKCODEC_WRITE_STREAM): a relay's blocks to a
// game ("d") and that game's frames ("u", with xrefs to the blocks sent).
// This codec must encode them to the same bytes and decode them back.
func TestSameAsTheGameV2(t *testing.T) {
	f, err := os.Open("testdata/cpp_stream_v2.txt")
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	var downEnc, downDec, upEnc, upDec Codec
	for _, c := range []*Codec{&downEnc, &downDec, &upEnc, &upDec} {
		c.V2 = true
	}
	var sent [][]byte
	upDec.Lookup = func(seq uint32) []byte {
		if int(seq) < len(sent) {
			return sent[seq][1:]
		}
		return nil
	}
	sc := bufio.NewScanner(f)
	sc.Buffer(make([]byte, 1<<20), 1<<20)
	var frame []byte
	xref, hasXref := uint32(0), false
	tok, hasTok := byte(0), false
	pairs, xrefs, joined := 0, 0, 0
	for sc.Scan() {
		line := sc.Text()
		if line[0] == 'J' { // a block and its token: one message
			n, err := strconv.ParseUint(line[2:], 10, 8)
			if err != nil {
				t.Fatal(err)
			}
			tok, hasTok = byte(n), true
			continue
		}
		if line[0] == 'S' {
			n, err := strconv.ParseUint(line[2:], 10, 32)
			if err != nil {
				t.Fatal(err)
			}
			xref, hasXref = uint32(n), true
			continue
		}
		b, err := hex.DecodeString(line[2:])
		if err != nil {
			t.Fatal(err)
		}
		if line[0] == 'F' {
			frame = b
			continue
		}
		enc, dec := &downEnc, &downDec
		if line[1] == 'u' {
			enc, dec = &upEnc, &upDec
		}
		var got []byte
		switch {
		case line[1] == 'u' && hasXref && hasTok:
			got = enc.EncodeXrefJoined(nil, frame, xref, tok)
		case line[1] == 'u' && hasXref:
			got = enc.EncodeXref(nil, frame, xref)
		case hasTok:
			got = enc.EncodeJoined(nil, frame, tok)
		default:
			got = enc.Encode(nil, frame)
		}
		if hasXref && line[1] == 'u' {
			xrefs++
		}
		if !bytes.Equal(got, b) {
			t.Fatalf("pair %d (%c): Go encodes %d bytes, C++ %d", pairs, line[1], len(got), len(b))
		}
		back, err := dec.DecodeFrames(b)
		want := [][]byte{frame}
		if hasTok {
			token := make([]byte, len(frame))
			token[0], token[1] = 0xfc, tok
			want = append(want, token)
			joined++
		}
		if err != nil || len(back) != len(want) || !bytes.Equal(back[0], frame) || (hasTok && !bytes.Equal(back[1], want[1])) {
			t.Fatalf("pair %d (%c): decoded frames differ (%v)", pairs, line[1], err)
		}
		hasXref, hasTok = false, false
		if line[1] == 'd' {
			sent = append(sent, frame)
		}
		pairs++
	}
	if pairs != 32 || xrefs != 15 || joined != 13 {
		t.Fatalf("%d pairs, %d xrefs, %d joined", pairs, xrefs, joined)
	}
}

func TestV2Refusals(t *testing.T) {
	for _, m := range [][]byte{{3, 1, 19}, {3, 1, 18, 0}, {3, 1, 17, 1, 0}, {4, 1, 0, 0}, {2, 3, 0, 0, 0}} {
		c := Codec{V2: true}
		if _, err := c.Decode(m); err == nil {
			t.Errorf("accepted %x", m)
		}
	}
	var v1 Codec
	if _, err := v1.Decode([]byte{3, 1, 0, 0}); err == nil {
		t.Error("a first-format decoder accepted a second-format block")
	}
	if _, err := v1.DecodeFrames([]byte{5, 7, 1, 0, 0}); err == nil {
		t.Error("a first-format decoder accepted a joined message")
	}
	for _, m := range [][]byte{{5}, {5, 7}, {5, 7, 1, 19}, {6, 7, 1, 0, 0}} {
		c := Codec{V2: true}
		if _, err := c.DecodeFrames(m); err == nil {
			t.Errorf("accepted %x", m)
		}
	}
}

// A block and its token joined come back as the two frames, the decoder's
// history moved on by the block only.
func TestJoined(t *testing.T) {
	enc, dec := Codec{V2: true}, Codec{V2: true}
	block := make([]byte, 1+8*Slot)
	block[0] = 1
	for i := 0; i < 3; i++ {
		block[1+i*Slot+92] = byte(i + 1)
		m := enc.EncodeJoined(nil, block, byte(0x40+i))
		if m[0] != kindJoined || m[1] != byte(0x40+i) {
			t.Fatalf("header %x", m[:2])
		}
		frames, err := dec.DecodeFrames(m)
		if err != nil || len(frames) != 2 || !bytes.Equal(frames[0], block) {
			t.Fatalf("frame %d: %v", i, err)
		}
		if tok := frames[1]; len(tok) != len(block) || tok[0] != 0xfc || tok[1] != byte(0x40+i) || bytes.Count(tok[2:], []byte{0}) != len(tok)-2 {
			t.Fatalf("frame %d: token %x", i, tok[:4])
		}
		alone, err := dec.DecodeFrames(enc.Encode(nil, block))
		if err != nil || len(alone) != 1 || !bytes.Equal(alone[0], block) {
			t.Fatalf("frame %d: a block alone after a joined one: %v", i, err)
		}
	}
}
