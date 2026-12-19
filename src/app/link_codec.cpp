#include "app/link_codec.h"

#include <cstring>

namespace app::online {

namespace {
void put_var(std::string &out, size_t n) {
    while (n >= 0x80) {
        out += char(uint8_t(n) | 0x80);
        n >>= 7;
    }
    out += char(uint8_t(n));
}

bool get_var(const uint8_t *&p, const uint8_t *end, size_t &n) {
    n = 0;
    for (int shift = 0; shift < 28; shift += 7) {
        if (p == end) return false;
        const uint8_t c = *p++;
        n |= size_t(c & 0x7f) << shift;
        if (c < 0x80) return true;
    }
    return false;
}

// up to 32 bits (5 bytes): the second format's residuals and numbers
bool get_var32(const uint8_t *&p, const uint8_t *end, uint32_t &v) {
    uint64_t n = 0;
    for (int shift = 0; shift < 35; shift += 7) {
        if (p == end) return false;
        const uint8_t c = *p++;
        n |= uint64_t(c & 0x7f) << shift;
        if (c < 0x80) {
            if (n > 0xffffffffu) return false;
            v = uint32_t(n);
            return true;
        }
    }
    return false;
}

constexpr uint8_t kKindBlockV2 = 3, kKindXref = 4, kKindJoined = 5, kKindJoinedXref = 6, kModePred = 17, kModeCopy = 18;
constexpr size_t kWords = LinkCodec::kSlot / 4;

// The words predicted along their last motion (2a-b) rather than as the last
// value, and the 15 most often not as predicted (the mask's bits): trained on
// a captured 4-cabinet race, checked on an 8-cabinet one (linkcodec/v2.go).
constexpr uint8_t kLinear[] = {2, 10, 15, 17, 23, 24, 25, 26, 27, 29, 34, 35, 36, 37, 38, 39, 54, 55, 56};
constexpr uint8_t kFreq[15] = {17, 22, 23, 24, 25, 26, 27, 29, 31, 34, 35, 36, 37, 38, 79};

struct Tables {
    bool linear[kWords] = {};
    int8_t freq_bit[kWords];
    Tables() {
        for (uint8_t w : kLinear) linear[w] = true;
        for (auto &b : freq_bit) b = -1;
        for (int i = 0; i < 15; ++i) freq_bit[kFreq[i]] = int8_t(i);
    }
};
const Tables kTables;

uint64_t slot_hash(const uint8_t *s) { // FNV-1a, 64 bits
    uint64_t h = 14695981039346656037ull;
    for (size_t i = 0; i < LinkCodec::kSlot; ++i) {
        h ^= s[i];
        h *= 1099511628211ull;
    }
    return h;
}

uint32_t word(const uint8_t *s, size_t i) {
    return uint32_t(s[4 * i]) | uint32_t(s[4 * i + 1]) << 8 | uint32_t(s[4 * i + 2]) << 16 | uint32_t(s[4 * i + 3]) << 24;
}
uint32_t predict(size_t i, const uint8_t *p1, const uint8_t *p2) {
    return kTables.linear[i] ? 2 * word(p1, i) - word(p2, i) : word(p1, i);
}
uint32_t zigzag(uint32_t r) { return r << 1 ^ uint32_t(int32_t(r) >> 31); }
uint32_t unzigzag(uint32_t z) { return z >> 1 ^ (0u - (z & 1)); }
} // namespace

void LinkCodec::reset() {
    hist_[0].clear();
    hist_[1].clear();
    for (auto &b : ring_) b.clear();
    if (!table_.empty()) table_.assign(kTableSize, Entry{});
    n_ = 0;
    last_ref_ = 0;
}

const uint8_t *LinkCodec::ref(uint8_t r) const {
    if (r == 0 || r > 16) return nullptr;
    const auto &h = hist_[(r - 1) / 8];
    const size_t off = size_t((r - 1) % 8) * kSlot;
    return off + kSlot <= h.size() ? h.data() + off : nullptr;
}

void LinkCodec::push(const uint8_t *block, size_t n) {
    hist_[1].swap(hist_[0]);
    hist_[0].assign(block, block + n);
    if (!v2_) return;
    if (ring_.empty()) {
        ring_.resize(kHistLen);
        table_.assign(kTableSize, Entry{});
    }
    ring_[n_ % kHistLen].assign(block, block + n);
    for (size_t s = 0; s + kSlot <= n && s < 8 * kSlot; s += kSlot) { // a copy names slots 0..7 ((k-1)*8+s)
        const uint64_t h = slot_hash(block + s);
        table_[h % kTableSize] = Entry{h, n_, uint8_t(s / kSlot), true};
    }
    ++n_;
}

// One slot against the reference with the fewest differing bytes (same: the
// same slot of the previous block, tried first), as its number and
// (zero run, literals)*: a literal run ends at three zeros in a row, or zeros to the end.
void LinkCodec::encode_xor(const uint8_t *cur, uint8_t same, std::string &out) const {
    uint8_t best = 0;
    size_t best_n = kSlot + 1;
    auto consider = [&](uint8_t r) {
        size_t d = 0;
        if (r == 0) {
            for (size_t i = 0; i < kSlot; ++i) d += cur[i] != 0;
        } else if (const uint8_t *x = ref(r)) {
            for (size_t i = 0; i < kSlot; ++i) d += cur[i] != x[i];
        } else {
            return false;
        }
        if (d < best_n) best = r, best_n = d;
        return d == 0;
    };
    if (!(same <= 16 && consider(same)))
        for (uint8_t r = 0; r <= 16; ++r)
            if (r != same && consider(r)) break;
    out += char(best);
    const uint8_t *x = ref(best);
    auto at = [&](size_t i) { return uint8_t(x ? cur[i] ^ x[i] : cur[i]); };
    for (size_t i = 0; i < kSlot;) {
        size_t j = i;
        while (j < kSlot && at(j) == 0) ++j;
        put_var(out, j - i);
        i = j;
        while (j < kSlot) {
            if (at(j) == 0) {
                if (j + 2 < kSlot && at(j + 1) == 0 && at(j + 2) == 0) break;
                size_t k = j;
                while (k < kSlot && at(k) == 0) ++k;
                if (k == kSlot) break;
            }
            ++j;
        }
        put_var(out, j - i);
        for (; i < j; ++i) out += char(at(i));
    }
}

bool LinkCodec::decode_xor(const uint8_t *&p, const uint8_t *end, uint8_t r, std::vector<uint8_t> &block) const {
    if (r > 16) return false;
    const uint8_t *x = ref(r);
    if (r != 0 && !x) return false; // a reference this side does not have: the streams disagree
    for (size_t i = 0; i < kSlot;) {
        size_t zeros = 0, literals = 0;
        if (!get_var(p, end, zeros) || !get_var(p, end, literals)) return false;
        if (zeros > kSlot - i || literals > kSlot - i - zeros || size_t(end - p) < literals) return false;
        for (size_t k = 0; k < zeros; ++k) block.push_back(x ? x[i + k] : 0);
        i += zeros;
        for (size_t k = 0; k < literals; ++k) block.push_back(uint8_t(x ? p[k] ^ x[i + k] : p[k]));
        p += literals;
        i += literals;
    }
    return true;
}

const uint8_t *LinkCodec::slot_of(int h, size_t j) const {
    const auto &b = hist_[h];
    return (j + 1) * kSlot <= b.size() ? b.data() + j * kSlot : nullptr;
}

const uint8_t *LinkCodec::back(uint64_t k, size_t s) const {
    if (k < 1 || k > kHistLen || k > n_ || ring_.empty()) return nullptr;
    const auto &b = ring_[(n_ - k) % kHistLen];
    return (s + 1) * kSlot <= b.size() ? b.data() + s * kSlot : nullptr;
}

bool LinkCodec::find_copy(const uint8_t *cur, uint64_t &k, size_t &s) const {
    if (table_.empty()) return false;
    const uint64_t h = slot_hash(cur);
    const Entry &e = table_[h % kTableSize];
    if (!e.used || e.hash != h) return false;
    const uint8_t *x = back(n_ - e.abs, e.slot);
    if (!x || std::memcmp(x, cur, kSlot) != 0) return false;
    k = n_ - e.abs;
    s = e.slot;
    return true;
}

bool LinkCodec::encode_pred(const uint8_t *cur, size_t j, std::string &out) const {
    const uint8_t *p1 = slot_of(0, j), *p2 = slot_of(1, j);
    if (!p1 || !p2) return false;
    uint32_t res[kWords];
    uint16_t mask = 0;
    size_t others = 0;
    for (size_t i = 0; i < kWords; ++i) {
        res[i] = word(cur, i) - predict(i, p1, p2);
        if (res[i] == 0) continue;
        if (const int8_t b = kTables.freq_bit[i]; b >= 0) {
            mask |= uint16_t(1u << b);
        } else {
            mask |= 0x8000;
            ++others;
        }
    }
    out += char(kModePred);
    out += char(uint8_t(mask));
    out += char(uint8_t(mask >> 8));
    for (int b = 0; b < 15; ++b)
        if (mask & (1u << b)) put_var(out, zigzag(res[kFreq[b]]));
    if (others) {
        put_var(out, others);
        for (size_t i = 0; i < kWords; ++i)
            if (res[i] != 0 && kTables.freq_bit[i] < 0) {
                out += char(uint8_t(i));
                put_var(out, zigzag(res[i]));
            }
    }
    return true;
}

// Slot j as the smallest of an exact copy, the XOR and the prediction.
void LinkCodec::encode_slot(const uint8_t *cur, size_t j, std::string &out) const {
    std::string best, x, pr;
    uint64_t k = 0;
    size_t s = 0;
    if (find_copy(cur, k, s)) {
        best += char(kModeCopy);
        put_var(best, size_t((k - 1) * 8 + s));
    }
    encode_xor(cur, uint8_t(1 + j), x);
    if (best.empty() || x.size() < best.size()) best.swap(x);
    if (encode_pred(cur, j, pr) && pr.size() < best.size()) best.swap(pr);
    out += best;
}

bool LinkCodec::decode_slot(const uint8_t *&p, const uint8_t *end, size_t j, std::vector<uint8_t> &block) const {
    if (p == end) return false;
    const uint8_t mode = *p++;
    if (mode <= 16) return decode_xor(p, end, mode, block);
    if (mode == kModeCopy) {
        uint32_t v = 0;
        if (!get_var32(p, end, v)) return false;
        const uint8_t *x = back(uint64_t(v / 8) + 1, v % 8);
        if (!x) return false;
        block.insert(block.end(), x, x + kSlot);
        return true;
    }
    if (mode != kModePred) return false;
    const uint8_t *p1 = slot_of(0, j), *p2 = slot_of(1, j);
    if (!p1 || !p2 || end - p < 2) return false;
    const uint16_t mask = uint16_t(p[0] | p[1] << 8);
    p += 2;
    uint32_t res[kWords] = {};
    for (int b = 0; b < 15; ++b)
        if (mask & (1u << b)) {
            uint32_t z = 0;
            if (!get_var32(p, end, z)) return false;
            res[kFreq[b]] = unzigzag(z);
        }
    if (mask & 0x8000) {
        uint32_t count = 0;
        if (!get_var32(p, end, count) || count == 0 || count > kWords - 15) return false;
        int last = -1;
        for (; count > 0; --count) {
            if (p == end) return false;
            const int i = *p++;
            if (i >= int(kWords) || i <= last || kTables.freq_bit[i] >= 0) return false;
            last = i;
            uint32_t z = 0;
            if (!get_var32(p, end, z)) return false;
            res[i] = unzigzag(z);
        }
    }
    for (size_t i = 0; i < kWords; ++i) {
        const uint32_t w = predict(i, p1, p2) + res[i];
        for (int b = 0; b < 4; ++b) block.push_back(uint8_t(w >> (8 * b)));
    }
    return true;
}

void LinkCodec::encode(const uint8_t *f, size_t n, std::string &out) {
    if (n >= 2 && n <= 0xffff && f[0] == 0xfc) {
        out += char(1);
        out += char(uint8_t(n >> 8));
        out += char(uint8_t(n));
        out += char(f[1]);
        return;
    }
    if (n < 2 || f[0] > 8 || (n - 1) % kSlot != 0) {
        out += char(0);
        out.append(reinterpret_cast<const char *>(f), n);
        return;
    }
    out += char(v2_ ? kKindBlockV2 : 2);
    out += char(f[0]);
    const uint8_t *b = f + 1;
    const size_t len = n - 1;
    for (size_t off = 0; off < len; off += kSlot) {
        if (v2_) encode_slot(b + off, off / kSlot, out);
        else encode_xor(b + off, uint8_t(1 + off / kSlot), out);
    }
    push(b, len);
}

void LinkCodec::encode_xref(const uint8_t *f, size_t n, uint32_t seq, std::string &out) {
    out += char(kKindXref);
    out += char(f[0]);
    put_var(out, size_t(seq - last_ref_));
    last_ref_ = seq;
    encode_slot(f + 1, 0, out);
    push(f + 1, n - 1);
}

void LinkCodec::encode_joined(const uint8_t *f, size_t n, int64_t seq, uint8_t tok, std::string &out) {
    std::string m;
    if (seq >= 0) encode_xref(f, n, uint32_t(seq), m);
    else encode(f, n, m);
    out += char(seq >= 0 ? kKindJoinedXref : kKindJoined);
    out += char(tok);
    out.append(m, 1, std::string::npos);
}

bool LinkCodec::decode(const uint8_t *m, size_t n, std::string &out) {
    last_block_ = 0;
    if (n == 0) return false;
    if (m[0] == kKindJoined) { // the block, then its token (only the relay reads 0x06)
        if (!v2_ || n < 3) return false;
        std::string inner(1, char(kKindBlockV2));
        inner.append(reinterpret_cast<const char *>(m + 2), n - 2);
        const size_t at = out.size();
        if (!decode(reinterpret_cast<const uint8_t *>(inner.data()), inner.size(), out)) return false;
        std::string token(out.size() - at, '\0');
        token[0] = char(0xfc);
        token[1] = char(m[1]);
        out += token;
        return true;
    }
    const uint8_t *p = m + 1, *end = m + n;
    switch (m[0]) {
    case 0:
        if (n - 1 > kMaxFrame) return false;
        out.append(reinterpret_cast<const char *>(p), n - 1);
        return true;
    case 1: {
        if (n != 4) return false;
        const size_t len = size_t(m[1]) << 8 | m[2];
        if (len < 2 || len > kMaxFrame) return false;
        std::string token(len, '\0');
        token[0] = char(0xfc);
        token[1] = char(m[3]);
        out += token;
        return true;
    }
    case 2:
        if (v2_) return false;
        break;
    case kKindBlockV2:
        if (!v2_) return false;
        break;
    default: return false; // 0x04 (xref) only goes to the relay
    }
    if (p == end) return false;
    std::string frame(1, char(*p++));
    std::vector<uint8_t> block;
    for (size_t j = 0; p < end; ++j) {
        if (block.size() + kSlot > kMaxFrame) return false;
        if (v2_) {
            if (!decode_slot(p, end, j, block)) return false;
        } else {
            const uint8_t r = *p++;
            if (!decode_xor(p, end, r, block)) return false;
        }
    }
    if (block.empty()) return false;
    frame.append(reinterpret_cast<const char *>(block.data()), block.size());
    push(block.data(), block.size());
    out += frame;
    last_block_ = frame.size();
    return true;
}

} // namespace app::online
