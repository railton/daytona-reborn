// A small JSON reader for the two answers the game reads from GitHub: the
// latest release (app/update_check.h) and the server list (app/server_list.h).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace app::json {

inline bool digit(char c) { return c >= '0' && c <= '9'; }

// Walks a value at a time: strings read, anything else skipped.
struct Json {
    std::string_view s;
    size_t i = 0;

    void ws() {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
    }
    static void utf8(std::string &out, uint32_t c) {
        if (c < 0x80) out += char(c);
        else if (c < 0x800) out += char(0xc0 | (c >> 6)), out += char(0x80 | (c & 0x3f));
        else if (c < 0x10000) out += char(0xe0 | (c >> 12)), out += char(0x80 | ((c >> 6) & 0x3f)), out += char(0x80 | (c & 0x3f));
        else
            out += char(0xf0 | (c >> 18)), out += char(0x80 | ((c >> 12) & 0x3f)), out += char(0x80 | ((c >> 6) & 0x3f)),
                out += char(0x80 | (c & 0x3f));
    }
    bool hex4(uint32_t &v) {
        if (s.size() - i < 4) return false;
        v = 0;
        for (int k = 0; k < 4; ++k) {
            const char c = s[i++];
            v <<= 4;
            if (digit(c)) v |= uint32_t(c - '0');
            else if (c >= 'a' && c <= 'f') v |= uint32_t(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= uint32_t(c - 'A' + 10);
            else return false;
        }
        return true;
    }
    // A string at i (its opening quote), unescaped into out.
    bool string(std::string &out) {
        if (i >= s.size() || s[i] != '"') return false;
        ++i;
        out.clear();
        while (i < s.size()) {
            const char c = s[i++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c != '\\') {
                out += c;
                continue;
            }
            if (i >= s.size()) return false;
            switch (s[i++]) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                uint32_t c1;
                if (!hex4(c1)) return false;
                if (c1 >= 0xd800 && c1 < 0xdc00 && s.substr(i, 2) == "\\u") { // a surrogate pair
                    i += 2;
                    uint32_t c2;
                    if (!hex4(c2) || c2 < 0xdc00 || c2 >= 0xe000) return false;
                    c1 = 0x10000 + ((c1 - 0xd800) << 10) + (c2 - 0xdc00);
                }
                utf8(out, c1);
                break;
            }
            default: return false;
            }
        }
        return false;
    }
    // Any value at i, skipped: strings (their brackets and quotes are text),
    // nested objects and arrays, numbers and literals.
    bool skip() {
        ws();
        if (i >= s.size()) return false;
        std::string scratch;
        if (s[i] == '"') return string(scratch);
        if (s[i] == '{' || s[i] == '[') {
            int depth = 0;
            while (i < s.size()) {
                const char c = s[i];
                if (c == '"') {
                    if (!string(scratch)) return false;
                    continue;
                }
                ++i;
                if (c == '{' || c == '[') ++depth;
                else if ((c == '}' || c == ']') && --depth == 0) return true;
            }
            return false;
        }
        const size_t from = i;
        while (i < s.size() && s[i] != ',' && s[i] != '}' && s[i] != ']' && s[i] != ' ' && s[i] != '\n' && s[i] != '\r' &&
               s[i] != '\t')
            ++i;
        return i > from;
    }
};

} // namespace app::json
