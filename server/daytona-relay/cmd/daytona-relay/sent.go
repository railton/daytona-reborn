package main

import (
	"log"

	"daytona-relay/linkcodec"
)

// The blocks composed for a player, kept for the second format's xref
// (linkcodec/v2.go): its game sends its frame's slots 1..7 as the number of
// the block it received them in (they are always that block's slots 0..6,
// measured: 2996 frames of 3000, and 2969 at 240 ms round trip), and the
// server takes them back from here. Its game refers to the blocks in order,
// so only those numbered from the last one referred to are kept, at most
// maxSent (about 18 s of blocks: a game that far behind has dropped).

const maxSent = 1024

type sentBlock struct {
	seq   uint32
	block []byte // no id
}

// keepSent: frame (composed for c, just encoded) is a block to keep once
// numbered (sendData). Caller holds s.mu.
func (c *client) keepSent(frame []byte) {
	c.pendingSent = nil
	if !c.enc.V2 || !c.udp || !linkcodec.IsBlock(frame) {
		return
	}
	c.pendingSent = frame[1:]
}

// numberSent: the message numbered seq goes to c (sendData). Caller holds s.mu.
func (c *client) numberSent(seq uint32) {
	if c.pendingSent == nil {
		return
	}
	var buf []byte
	if len(c.sent) >= maxSent { // the oldest's buffer reused
		buf = c.sent[0].block[:0]
		c.sent = c.sent[1:]
	}
	c.sent = append(c.sent, sentBlock{seq, append(buf, c.pendingSent...)})
	c.pendingSent = nil
}

// sentBlock: the block numbered seq sent to c (its decoder's Lookup), nil if
// not kept; the ones before it are let go. Caller holds s.mu.
func (c *client) sentBlock(seq uint32) []byte {
	lo, hi := 0, len(c.sent)
	for lo < hi {
		mid := (lo + hi) / 2
		if c.sent[mid].seq < seq {
			lo = mid + 1
		} else {
			hi = mid
		}
	}
	if lo == len(c.sent) || c.sent[lo].seq != seq {
		log.Printf("%s: an xref to block %d, not kept (%d kept)", c.addr, seq, len(c.sent))
		return nil
	}
	b := c.sent[lo].block
	c.sent = c.sent[lo:]
	return b
}
