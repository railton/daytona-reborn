package main

import (
	"bytes"
	"testing"

	"daytona-relay/linkcodec"
)

// The blocks composed for a player, kept for its xrefs: numbered as sent,
// found by number, the ones before a found one let go, at most maxSent.
func TestSentBlocks(t *testing.T) {
	c := &client{}
	c.udp, c.enc.V2 = true, true
	block := func(id byte) []byte {
		f := make([]byte, 1+8*linkcodec.Slot)
		f[0], f[1] = 1, id
		return f
	}
	token := make([]byte, 1+8*linkcodec.Slot)
	token[0] = 0xfc
	var seq uint32
	for i := 0; i < 10; i++ {
		c.keepSent(block(byte(i)))
		c.numberSent(seq)
		seq++
		c.keepSent(token) // a token: numbered, not kept
		c.numberSent(seq)
		seq++
	}
	if len(c.sent) != 10 {
		t.Fatalf("%d kept", len(c.sent))
	}
	if b := c.sentBlock(8); b == nil || b[0] != 4 {
		t.Fatalf("block 8: %v", b)
	}
	if len(c.sent) != 6 || c.sentBlock(6) != nil || c.sentBlock(9) != nil {
		t.Fatalf("the ones before 8 let go, a token never kept: %d left", len(c.sent))
	}
	for i := 0; i < maxSent+5; i++ {
		c.keepSent(block(byte(i)))
		c.numberSent(seq)
		seq++
	}
	if len(c.sent) != maxSent || !bytes.Equal(c.sentBlock(seq - 1)[:2], []byte{byte((maxSent + 4) % 256), 0}) {
		t.Fatalf("at most maxSent: %d", len(c.sent))
	}
	c2 := &client{} // the first format: nothing kept
	c2.udp = true
	c2.keepSent(block(1))
	c2.numberSent(0)
	if len(c2.sent) != 0 {
		t.Fatal("kept without the second format")
	}
}
