package linkcodec

// The second format (Codec.V2, the hello's codec=2; src/app/link_codec.cpp
// is the game's, byte for byte). Measured on captured races (4 and 8
// cabinets, and 4 at 240 ms round trip): a car's 448-byte slot changes ~23
// bytes a frame, in 54 of its 112 words; the slots past the room's players
// are exact copies of slots 34 to 71 blocks back at 240 ms (the ring passes
// them on); and the slots 1..7 a game sends are the slots 0..6 of a block
// the relay sent it. So:
//
//	0x03 block: id, then per slot one of
//	     0..16  the first format's XOR (encodeXOR)
//	     17     predicted: each 32-bit word (little-endian) from the same slot
//	            of the last two blocks (the previous one, or 2a-b for the
//	            words in linearWords), the residual zigzagged: a 16-bit mask
//	            (bit i: freqWords[i] not as predicted; bit 15: others), the
//	            varints of the set ones, then if bit 15 a count and
//	            (word index, varint)*, indexes ascending
//	     18     an exact copy: varint (k-1)*8+s, slot s of the block k back
//	            (1..histLen)
//	0x04 xref (a game to the relay): id, varint seq minus the last xref's,
//	     then slot 0 as above; the other slots are the block the relay sent
//	     numbered seq (Lookup), its slots 0..n-2
//	0x05 a block and the board's token after it (always the pair, measured,
//	     the token the block's length): the token's byte 1, then a 0x03's
//	     body (id, slots): one message a frame instead of two
//	0x06 the same with a 0x04's body (id, varint, slot 0)
//
// Each slot takes the smallest of the three (ties: copy, XOR, predicted).

import "encoding/binary"

const (
	kindBlockV2    = 3
	kindXref       = 4
	kindJoined     = 5
	kindJoinedXref = 6
	modePred       = 17
	modeCopy       = 18
	histLen        = 128  // blocks kept for exact copies (34 to 71 back measured at 240 ms)
	tableSize      = 4096 // exact copies' index, direct-mapped by hash
)

// The words predicted along their last motion (2a-b) rather than as the
// last value, and the 15 words most often not as predicted (the mask's
// bits): trained on a captured 4-cabinet race, checked on an 8-cabinet one.
var linearWords = [112]bool{2: true, 10: true, 15: true, 17: true, 23: true, 24: true, 25: true, 26: true,
	27: true, 29: true, 34: true, 35: true, 36: true, 37: true, 38: true, 39: true, 54: true, 55: true, 56: true}

var freqWords = [15]uint8{17, 22, 23, 24, 25, 26, 27, 29, 31, 34, 35, 36, 37, 38, 79}

var freqBit = func() (b [112]int8) {
	for i := range b {
		b[i] = -1
	}
	for i, w := range freqWords {
		b[w] = int8(i)
	}
	return
}()

type tableEntry struct {
	hash uint64
	abs  uint64 // the block's number (blocks pushed before it)
	slot uint8
	used bool
}

type v2State struct {
	ring    [histLen][]byte
	n       uint64 // blocks pushed
	table   [tableSize]tableEntry
	lastRef uint32 // the last xref's seq
}

func (c *Codec) state() *v2State {
	if c.v2 == nil {
		c.v2 = &v2State{}
	}
	return c.v2
}

func (v *v2State) reset() {
	for i := range v.ring {
		v.ring[i] = v.ring[i][:0]
	}
	v.n, v.lastRef = 0, 0
	v.table = [tableSize]tableEntry{}
}

func slotHash(s []byte) uint64 { // FNV-1a, 64 bits
	h := uint64(14695981039346656037)
	for _, b := range s {
		h ^= uint64(b)
		h *= 1099511628211
	}
	return h
}

func (v *v2State) push(block []byte) {
	i := v.n % histLen
	v.ring[i] = append(v.ring[i][:0], block...)
	for s := 0; s+Slot <= len(block) && s < 8*Slot; s += Slot { // a copy names slots 0..7 ((k-1)*8+s)
		h := slotHash(block[s : s+Slot])
		v.table[h%tableSize] = tableEntry{hash: h, abs: v.n, slot: uint8(s / Slot), used: true}
	}
	v.n++
}

// back: slot s of the block k back (1: the previous), nil if not kept.
func (v *v2State) back(k uint64, s int) []byte {
	if k < 1 || k > histLen || k > v.n {
		return nil
	}
	b := v.ring[(v.n-k)%histLen]
	if (s+1)*Slot > len(b) {
		return nil
	}
	return b[s*Slot : (s+1)*Slot]
}

// findCopy: a slot of the kept blocks equal to cur (the index's), as k and s.
func (v *v2State) findCopy(cur []byte) (uint64, int, bool) {
	h := slotHash(cur)
	e := v.table[h%tableSize]
	if !e.used || e.hash != h {
		return 0, 0, false
	}
	k := v.n - e.abs
	x := v.back(k, int(e.slot))
	if x == nil || string(x) != string(cur) {
		return 0, 0, false
	}
	return k, int(e.slot), true
}

func zigzag(r uint32) uint32   { return r<<1 ^ uint32(int32(r)>>31) }
func unzigzag(z uint32) uint32 { return z>>1 ^ -(z & 1) }

func word(s []byte, i int) uint32 { return binary.LittleEndian.Uint32(s[4*i:]) }

func predict(i int, p1, p2 []byte) uint32 {
	if linearWords[i] {
		return 2*word(p1, i) - word(p2, i)
	}
	return word(p1, i)
}

// encodePred: slot j predicted from the same slot of the last two blocks;
// ok false if they do not both have it.
func (c *Codec) encodePred(out, cur []byte, j int) ([]byte, bool) {
	p1, p2 := c.slotOf(0, j), c.slotOf(1, j)
	if p1 == nil || p2 == nil {
		return out, false
	}
	var mask uint16
	var res [112]uint32
	others := 0
	for i := 0; i < 112; i++ {
		res[i] = word(cur, i) - predict(i, p1, p2)
		if res[i] == 0 {
			continue
		}
		if b := freqBit[i]; b >= 0 {
			mask |= 1 << b
		} else {
			mask |= 1 << 15
			others++
		}
	}
	out = append(out, modePred, byte(mask), byte(mask>>8))
	for b, w := range freqWords {
		if mask&(1<<b) != 0 {
			out = putVar32(out, zigzag(res[w]))
		}
	}
	if others > 0 {
		out = putVar(out, others)
		for i := 0; i < 112; i++ {
			if res[i] != 0 && freqBit[i] < 0 {
				out = append(out, byte(i))
				out = putVar32(out, zigzag(res[i]))
			}
		}
	}
	return out, true
}

// slotOf: slot j of the previous block (h 0) or the one before (h 1).
func (c *Codec) slotOf(h, j int) []byte {
	b := c.hist[h]
	if (j+1)*Slot > len(b) {
		return nil
	}
	return b[j*Slot : (j+1)*Slot]
}

// encodeSlot: slot j as the smallest of an exact copy, the XOR and the prediction.
func (c *Codec) encodeSlot(out, cur []byte, j int) []byte {
	start := len(out)
	var best []byte
	if k, s, ok := c.state().findCopy(cur); ok {
		best = putVar32([]byte{modeCopy}, uint32(k-1)*8+uint32(s))
	}
	x := c.encodeXOR(out, cur, byte(1+j))
	if best == nil || len(x)-start < len(best) {
		best = append(best[:0:0], x[start:]...)
	}
	if p, ok := c.encodePred(x[:start], cur, j); ok && len(p)-start < len(best) {
		best = append(best[:0:0], p[start:]...)
	}
	return append(out[:start], best...)
}

func (c *Codec) encodeV2(out, f []byte) []byte {
	out = append(out, kindBlockV2, f[0])
	b := f[1:]
	for off := 0; off < len(b); off += Slot {
		out = c.encodeSlot(out, b[off:off+Slot], off/Slot)
	}
	c.push(b)
	return out
}

// EncodeXref (V2, a game): frame f whose slots 1..n-1 are the slots 0..n-2
// of the block numbered seq received from the relay (the caller checked).
func (c *Codec) EncodeXref(out, f []byte, seq uint32) []byte {
	v := c.state()
	out = append(out, kindXref, f[0])
	out = putVar32(out, seq-v.lastRef)
	v.lastRef = seq
	out = c.encodeSlot(out, f[1:1+Slot], 0)
	c.push(f[1:])
	return out
}

func putVar32(out []byte, n uint32) []byte {
	for n >= 0x80 {
		out = append(out, byte(n)|0x80)
		n >>= 7
	}
	return append(out, byte(n))
}

// getVar32: a varint of up to 32 bits (5 bytes).
func getVar32(m []byte, p int) (uint32, int, bool) {
	var n uint64
	for shift := 0; shift < 35; shift += 7 {
		if p >= len(m) {
			return 0, p, false
		}
		b := m[p]
		p++
		n |= uint64(b&0x7f) << shift
		if b < 0x80 {
			if n > 0xffffffff {
				return 0, p, false
			}
			return uint32(n), p, true
		}
	}
	return 0, p, false
}

// decodeSlot: slot j (encodeSlot) appended to frame.
func (c *Codec) decodeSlot(m []byte, p, j int, frame []byte) ([]byte, int, error) {
	if p >= len(m) {
		return nil, p, ErrMalformed
	}
	mode := m[p]
	p++
	switch {
	case mode <= 16:
		return c.decodeXOR(m, p, mode, frame)
	case mode == modeCopy:
		v, q, ok := getVar32(m, p)
		if !ok {
			return nil, q, ErrMalformed
		}
		x := c.state().back(uint64(v/8)+1, int(v%8))
		if x == nil {
			return nil, q, ErrMalformed
		}
		return append(frame, x...), q, nil
	case mode == modePred:
		p1, p2 := c.slotOf(0, j), c.slotOf(1, j)
		if p1 == nil || p2 == nil || len(m)-p < 2 {
			return nil, p, ErrMalformed
		}
		mask := uint16(m[p]) | uint16(m[p+1])<<8
		p += 2
		var res [112]uint32
		for b, w := range freqWords {
			if mask&(1<<b) != 0 {
				z, q, ok := getVar32(m, p)
				if !ok {
					return nil, q, ErrMalformed
				}
				res[w], p = unzigzag(z), q
			}
		}
		if mask&(1<<15) != 0 {
			count, q, ok := getVar32(m, p)
			if !ok || count == 0 || count > 112-15 {
				return nil, q, ErrMalformed
			}
			p = q
			last := -1
			for ; count > 0; count-- {
				if p >= len(m) {
					return nil, p, ErrMalformed
				}
				i := int(m[p])
				p++
				if i >= 112 || i <= last || freqBit[i] >= 0 {
					return nil, p, ErrMalformed
				}
				last = i
				z, q, ok := getVar32(m, p)
				if !ok {
					return nil, q, ErrMalformed
				}
				res[i], p = unzigzag(z), q
			}
		}
		var s [Slot]byte
		for i := 0; i < 112; i++ {
			binary.LittleEndian.PutUint32(s[4*i:], predict(i, p1, p2)+res[i])
		}
		return append(frame, s[:]...), p, nil
	}
	return nil, p, ErrMalformed
}

func (c *Codec) decodeV2(m []byte) ([]byte, error) {
	if len(m) < 2 {
		return nil, ErrMalformed
	}
	frame := make([]byte, 1, 1+8*Slot)
	frame[0] = m[1]
	p := 2
	if m[0] == kindXref {
		d, q, ok := getVar32(m, p)
		if !ok || c.Lookup == nil {
			return nil, ErrMalformed
		}
		p = q
		seq := c.state().lastRef + d
		sent := c.Lookup(seq)
		if len(sent) < Slot || len(sent)%Slot != 0 {
			return nil, ErrMalformed
		}
		var err error
		if frame, p, err = c.decodeSlot(m, p, 0, frame); err != nil {
			return nil, err
		}
		if p != len(m) {
			return nil, ErrMalformed
		}
		c.v2.lastRef = seq
		frame = append(frame, sent[:len(sent)-Slot]...)
		c.push(frame[1:])
		return frame, nil
	}
	for j := 0; p < len(m); j++ {
		if len(frame)-1+Slot > MaxFrame {
			return nil, ErrMalformed
		}
		var err error
		if frame, p, err = c.decodeSlot(m, p, j, frame); err != nil {
			return nil, err
		}
	}
	if len(frame) == 1 {
		return nil, ErrMalformed
	}
	c.push(frame[1:])
	return frame, nil
}

// EncodeJoined (V2): block f and the token after it (its byte 1 tok, the
// block's length) as one message.
func (c *Codec) EncodeJoined(out, f []byte, tok byte) []byte {
	m := c.Encode(nil, f)
	return append(append(out, kindJoined, tok), m[1:]...)
}

// EncodeXrefJoined (V2, a game): EncodeXref and the token after it.
func (c *Codec) EncodeXrefJoined(out, f []byte, seq uint32, tok byte) []byte {
	m := c.EncodeXref(nil, f, seq)
	return append(append(out, kindJoinedXref, tok), m[1:]...)
}

// IsJoined: a message of a block and its token (0x05, 0x06).
func IsJoined(m []byte) bool { return len(m) > 0 && (m[0] == kindJoined || m[0] == kindJoinedXref) }

// IsToken: a comm-board token (0xFC), the second frame of a joined message.
func IsToken(f []byte) bool { return len(f) >= 2 && f[0] == 0xfc }

// DecodeFrames returns the frames of one message: one, or a block and its
// token (0x05, 0x06).
func (c *Codec) DecodeFrames(m []byte) ([][]byte, error) {
	if len(m) < 3 || (m[0] != kindJoined && m[0] != kindJoinedXref) {
		f, err := c.Decode(m)
		if err != nil {
			return nil, err
		}
		return [][]byte{f}, nil
	}
	if !c.V2 {
		return nil, ErrMalformed
	}
	inner := make([]byte, len(m)-1)
	inner[0] = kindBlockV2
	if m[0] == kindJoinedXref {
		inner[0] = kindXref
	}
	copy(inner[1:], m[2:])
	block, err := c.decodeV2(inner)
	if err != nil {
		return nil, err
	}
	token := make([]byte, len(block))
	token[0], token[1] = 0xfc, m[1]
	return [][]byte{block, token}, nil
}
