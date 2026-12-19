// app::online::LinkCodec (src/app/link_codec.h): wire frames shaped as the
// comm board's (an id and 8 slots of 448 bytes, 0xFC tokens, FF/FE
// handshakes) survive the round trip; blocks that change little become
// small; malformed messages are refused without reading past their end.
// Synthetic data only (the real sessions were checked against captures
// outside the repository: no mismatch in 2, 4 and 8 cabinet sessions).

#include "app/link_codec.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {
int failures = 0;
void check(bool ok, const char *what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

using Frame = std::vector<uint8_t>;
constexpr size_t kSlot = app::online::LinkCodec::kSlot, kBlock = 1 + 8 * kSlot;

bool round_trip(app::online::LinkCodec &enc, app::online::LinkCodec &dec, const Frame &f, size_t *size = nullptr) {
    std::string m, out;
    enc.encode(f.data(), f.size(), m);
    if (size) *size = m.size();
    if (!dec.decode(reinterpret_cast<const uint8_t *>(m.data()), m.size(), out)) return false;
    Frame want = f;
    if (f.size() >= 2 && f[0] == 0xfc) std::fill(want.begin() + 2, want.end(), 0); // a token keeps bytes 0 and 1
    return out == std::string(want.begin(), want.end());
}
} // namespace

int main() {
    std::mt19937 rng(7);
    app::online::LinkCodec enc, dec;

    // the link's handshake and odd frames go raw
    check(round_trip(enc, dec, Frame{0xff, 0x01, 0x00, 0x00}), "FF handshake");
    check(round_trip(enc, dec, Frame(kBlock, 0xfe)), "FE frame of a block's size");
    check(round_trip(enc, dec, Frame{0x03, 0x01, 0x02}), "a short frame");

    // a sender's blocks: a shift register of 8 slots, a few bytes of each changing a frame
    Frame block(kBlock, 0);
    block[0] = 2;
    size_t total = 0, frames = 0, largest = 0;
    for (int f = 0; f < 600; ++f) {
        for (int s = 7; s > 0; --s) // the slots move along, as the ring passes data on
            std::copy(block.begin() + 1 + (s - 1) * kSlot, block.begin() + 1 + s * kSlot, block.begin() + 1 + s * kSlot);
        for (int k = 0; k < 28; ++k) block[1 + rng() % 150] = uint8_t(rng()); // slot 0: this cabinet's ~28 changing bytes
        size_t n = 0;
        if (!round_trip(enc, dec, block, &n)) {
            check(false, "block round trip");
            break;
        }
        Frame token(kBlock, 0x55);
        token[0] = 0xfc;
        token[1] = uint8_t(f);
        size_t t = 0;
        if (!round_trip(enc, dec, token, &t)) {
            check(false, "token round trip");
            break;
        }
        check(t == 4, "a token is 4 bytes");
        if (f >= 2) total += n + t, ++frames, largest = std::max(largest, n);
    }
    std::printf("synthetic blocks: %.0f bytes a game frame (raw %zu), largest %zu\n", double(total) / frames, 2 * kBlock,
                largest);
    check(frames && total / frames < 400, "a block that changes little is small");

    // random noise (nothing to gain) still round-trips
    for (auto &b : block) b = uint8_t(rng());
    block[0] = 5;
    check(round_trip(enc, dec, block), "noise round trip");

    // a fresh codec on either side: the streams start again together (a new ring)
    enc.reset();
    dec.reset();
    check(round_trip(enc, dec, block), "after reset");

    // malformed messages: refused, nothing appended
    app::online::LinkCodec fresh;
    std::string out;
    std::string encoded;
    {
        app::online::LinkCodec e;
        e.encode(block.data(), block.size(), encoded);
        e.encode(block.data(), block.size(), encoded); // a second block referring to the first
    }
    const std::vector<std::string> bad = {
        std::string(),                     // empty
        std::string("\x07", 1),            // unknown kind
        std::string("\x01\x0e\x01", 3),    // token cut short
        std::string("\x01\x00\x00\x07", 4), // token of length 0
        std::string("\x02\x03", 2),        // a block with no slot
        std::string("\x02\x03\x11", 3),    // reference 17
        std::string("\x02\x03\x01\x00\x00", 5), // a reference to a block this side never had
        encoded.substr(0, encoded.size() / 3), // cut in the middle
    };
    for (const auto &m : bad) {
        const bool ok = fresh.decode(reinterpret_cast<const uint8_t *>(m.data()), m.size(), out);
        check(!ok && out.empty(), "malformed message refused");
    }
    // varint longer than the slot
    std::string huge("\x02\x03\x00\xff\xff\xff\x7f\x00", 8);
    check(!fresh.decode(reinterpret_cast<const uint8_t *>(huge.data()), huge.size(), out) && out.empty(),
          "a run past the slot refused");

    // the second format (set_v2): a relay's blocks to a game (4 cars moving along, the slots past them copies
    // of older blocks, as the ring passes them on) and the game's own frames (its car, then the slots 0..6 of
    // a block it received: an xref). LINKCODEC_WRITE_STREAM=FILE writes them for the relay's test
    // (linkcodec/testdata/cpp_stream_v2.txt: "Su" xref number, "Fd"/"Fu" frame, "Md"/"Mu" message, hex)
    {
        FILE *w = nullptr;
        if (const char *path = std::getenv("LINKCODEC_WRITE_STREAM")) w = std::fopen(path, "w");
        auto hex = [&](const char *tag, const void *data, size_t n) {
            if (!w) return;
            std::fputs(tag, w);
            for (size_t i = 0; i < n; ++i) std::fprintf(w, "%02x", static_cast<const uint8_t *>(data)[i]);
            std::fputc('\n', w);
        };
        app::online::LinkCodec down_enc, down_dec, up_enc;
        down_enc.set_v2(true);
        down_dec.set_v2(true);
        up_enc.set_v2(true);
        std::mt19937 r2(11);
        auto put32 = [](Frame &f, size_t at, uint32_t v) {
            for (int b = 0; b < 4; ++b) f[at + size_t(b)] = uint8_t(v >> (8 * b));
        };
        std::vector<Frame> sent;
        Frame cars(4 * kSlot, 0);
        for (auto &b : cars) b = uint8_t(r2() % 3 == 0 ? r2() : 0);
        Frame own(kSlot, 0);
        size_t down_total = 0, up_total = 0, frames2 = 0, xrefs = 0, joined = 0;
        bool exact = true;
        const int kFrames = w ? 16 : 300;
        for (int t = 0; t < kFrames; ++t) {
            for (size_t c = 0; c < 4; ++c) { // each car: a position moving at a speed, a counter, a few others
                put32(cars, c * kSlot + 92, uint32_t(1000 * (c + 1) + 37 * t * (c + 2)));
                put32(cars, c * kSlot + 100, uint32_t(500 + 11 * t));
                put32(cars, c * kSlot + 8, uint32_t(t) << 16);
                if (r2() % 4 == 0) cars[c * kSlot + 200 + r2() % 40] = uint8_t(r2());
            }
            Frame d(kBlock, 0);
            d[0] = 1;
            std::copy(cars.begin(), cars.end(), d.begin() + 1);
            for (size_t s = 4; s < 8; ++s) // the slots past the cars: slot s-4 of the block 5 back
                if (sent.size() >= 5)
                    std::copy_n(sent[sent.size() - 5].begin() + 1 + (s - 4) * kSlot, kSlot, d.begin() + 1 + s * kSlot);
            std::string m, back, want(d.begin(), d.end());
            if (t % 2) { // with the board's token after it: one message (0x05)
                down_enc.encode_joined(d.data(), d.size(), -1, uint8_t(t), m);
                if (w) std::fprintf(w, "Jd%d\n", t);
                std::string token(d.size(), '\0');
                token[0] = char(0xfc);
                token[1] = char(uint8_t(t));
                want += token;
                ++joined;
            } else {
                down_enc.encode(d.data(), d.size(), m);
            }
            hex("Fd", d.data(), d.size());
            hex("Md", m.data(), m.size());
            exact = exact && down_dec.decode(reinterpret_cast<const uint8_t *>(m.data()), m.size(), back) && back == want &&
                    down_dec.last_block_size() == d.size();
            sent.push_back(d);
            if (t >= 2) down_total += m.size(), ++frames2;

            put32(own, 92, uint32_t(7000 + 41 * t));
            put32(own, 8, uint32_t(t) << 16);
            Frame u(kBlock, 0);
            u[0] = 2;
            std::copy(own.begin(), own.end(), u.begin() + 1);
            std::string um;
            if (sent.size() >= 2) { // the game's slots 1..7: the block received two frames ago
                const Frame &rx = sent[sent.size() - 2];
                std::copy(rx.begin() + 1, rx.begin() + 1 + 7 * kSlot, u.begin() + 1 + kSlot);
                const uint32_t seq = uint32_t(sent.size() - 2);
                if (t % 3 == 0) { // and its token: 0x06
                    up_enc.encode_joined(u.data(), u.size(), seq, uint8_t(t), um);
                    if (w) std::fprintf(w, "Ju%d\n", t);
                    check(uint8_t(um[0]) == 6, "a joined xref is 0x06");
                } else {
                    up_enc.encode_xref(u.data(), u.size(), seq, um);
                }
                if (w) std::fprintf(w, "Su%u\n", seq);
                ++xrefs;
            } else {
                up_enc.encode(u.data(), u.size(), um);
            }
            hex("Fu", u.data(), u.size());
            hex("Mu", um.data(), um.size());
            if (t >= 2) up_total += um.size();
        }
        if (w) std::fclose(w);
        std::printf("second format: %.0f bytes a block down, %.0f up (%zu xrefs)\n", double(down_total) / frames2,
                    double(up_total) / frames2, xrefs);
        check(exact, "second format round trip");
        check(joined == size_t(kFrames / 2), "blocks joined with their token");
        check(down_total / frames2 < 200, "second format: blocks small");
        check(up_total / frames2 < 40, "second format: an xref is a slot's size");
        // a first-format message refused by a second-format decoder, and the other way round
        app::online::LinkCodec v1, v2d;
        v2d.set_v2(true);
        std::string m1, m2, o;
        v1.encode(sent.back().data(), sent.back().size(), m1);
        check(!v2d.decode(reinterpret_cast<const uint8_t *>(m1.data()), m1.size(), o) && o.empty(), "v2 refuses v1");
        app::online::LinkCodec v2e, v1d;
        v2e.set_v2(true);
        v2e.encode(sent.back().data(), sent.back().size(), m2);
        check(!v1d.decode(reinterpret_cast<const uint8_t *>(m2.data()), m2.size(), o) && o.empty(), "v1 refuses v2");
        // malformed second-format messages
        const std::vector<std::string> bad2 = {
            std::string("\x03\x01\x13", 3),         // mode 19
            std::string("\x03\x01\x12\x00", 4),     // a copy of a block never had
            std::string("\x03\x01\x11\x01\x00", 5), // predicted with no blocks before
            std::string("\x04\x01\x00\x00", 4),     // an xref: only the relay reads them
            m2.substr(0, m2.size() / 2),
        };
        for (const auto &m : bad2) {
            app::online::LinkCodec f2;
            f2.set_v2(true);
            check(!f2.decode(reinterpret_cast<const uint8_t *>(m.data()), m.size(), o) && o.empty(),
                  "malformed second-format message refused");
        }
    }

    std::puts(failures ? "link_codec FAILED" : "link_codec ok");
    return failures ? 1 : 0;
}
