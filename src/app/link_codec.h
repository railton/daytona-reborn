// Online play: the comm board's wire frames, compressed for the relay.
//
// Measured on captured Daytona sessions (2, 4 and 8 cabinets): a frame is
// 3585 bytes (an id and 8 slots of 448 bytes, one per cabinet of the ring),
// two a game frame (the block and the MASTER's 0xFC token), so 3.3 Mbit/s a
// player each way; but only 1 to 6% of a block changes from one game frame
// to the next. Each frame becomes one message against the sender's last two
// blocks (the race: 135 / 251 / 463 bytes a game frame with 2 / 4 / 8
// cabinets instead of 7170):
//
//   0x00 raw:   the frame as it is (link handshake FF/FE, anything unknown)
//   0x01 token: u16 length, byte 1 (the board reads only bytes 0 and 1 of a
//               0xFC token; the rest decodes as zeros)
//   0x02 block: id, then per 448-byte slot: a reference (0 zeros, 1..8 that
//               slot of the previous block, 9..16 of the one before) and the
//               XOR against it as (varint zero run, varint literal count,
//               literals)*
//
// One codec a direction a ring: TCP keeps the order, and the state starts
// again with each new ring (RelayLink's epoch). The relay only passes bytes.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace app::online {

// The second format (set_v2, the hello's codec=2 granted by the relay's
// status), measured on captured races: a car's slot changes ~23 bytes a frame
// in 54 of its 112 words; the slots past the room's players are exact copies
// of slots 34 to 71 blocks back at 240 ms; and the slots 1..7 a game sends
// are the slots 0..6 of a block the relay sent it:
//
//   0x03 block: id, then per slot one of
//        0..16  the first format's XOR
//        17     predicted: each 32-bit little-endian word from the same slot
//               of the last two blocks (the previous value, or 2a-b for the
//               words kLinear marks), the residual zigzagged: a 16-bit mask
//               (bit i: kFreq[i] not as predicted; bit 15: others), the varints
//               of the set ones, then if bit 15 a count and (word, varint)*
//        18     an exact copy: varint (k-1)*8+s, slot s of the block k back
//   0x04 xref (a game to the relay, the status's xref=1): id, varint seq minus
//        the last xref's, then slot 0 as above; the others are the block
//        received numbered seq, its slots 0..n-2
//   0x05 a block and the board's token after it (always the pair, measured,
//        the token the block's length): the token's byte 1, then a 0x03's
//        body: one message a frame instead of two
//   0x06 the same with a 0x04's body (a game to the relay)
//
// Each slot takes the smallest of the three (ties: copy, XOR, predicted). The
// relay's linkcodec/v2.go is the same, byte for byte (its TestSameAsTheGame).
class LinkCodec {
public:
    void reset();
    void set_v2(bool on) { v2_ = on; }
    bool v2() const { return v2_; }
    // Appends the message for one wire frame.
    void encode(const uint8_t *frame, size_t n, std::string &out);
    // V2: frame's slots 1..n-1 are the slots 0..n-2 of the block received
    // numbered seq (the caller checked): a 0x04 message.
    void encode_xref(const uint8_t *frame, size_t n, uint32_t seq, std::string &out);
    // V2: a block and the token after it (its byte 1 tok, the block's length) as one
    // message (0x05; with seq >= 0 an xref, 0x06).
    void encode_joined(const uint8_t *frame, size_t n, int64_t seq, uint8_t tok, std::string &out);
    // The block's size (with its id) the last decode appended first, 0: none (a token, a raw frame).
    size_t last_block_size() const { return last_block_; }
    // Appends the frame of one message; false: malformed (out unchanged).
    bool decode(const uint8_t *message, size_t n, std::string &out);

    static constexpr size_t kSlot = 0x1c0, kMaxFrame = 0x4000;
    static constexpr size_t kHistLen = 128, kTableSize = 4096;

private:
    std::vector<uint8_t> hist_[2]; // the sender's previous block (no id), the one before
    bool v2_ = false;
    // V2: the last kHistLen blocks, n_ pushed; the exact copies' index (by hash, direct-mapped)
    struct Entry {
        uint64_t hash = 0, abs = 0;
        uint8_t slot = 0;
        bool used = false;
    };
    std::vector<std::vector<uint8_t>> ring_;
    std::vector<Entry> table_;
    uint64_t n_ = 0;
    uint32_t last_ref_ = 0;
    size_t last_block_ = 0;
    const uint8_t *ref(uint8_t r) const;
    void push(const uint8_t *block, size_t n);
    void encode_xor(const uint8_t *cur, uint8_t same, std::string &out) const;
    bool decode_xor(const uint8_t *&p, const uint8_t *end, uint8_t r, std::vector<uint8_t> &block) const;
    const uint8_t *slot_of(int h, size_t j) const;
    const uint8_t *back(uint64_t k, size_t s) const;
    bool find_copy(const uint8_t *cur, uint64_t &k, size_t &s) const;
    bool encode_pred(const uint8_t *cur, size_t j, std::string &out) const;
    void encode_slot(const uint8_t *cur, size_t j, std::string &out) const;
    bool decode_slot(const uint8_t *&p, const uint8_t *end, size_t j, std::vector<uint8_t> &block) const;
};

} // namespace app::online
