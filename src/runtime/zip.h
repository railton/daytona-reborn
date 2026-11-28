// Minimal ZIP reader for the user's ROM set: the central directory, stored
// and deflated members, CRC-32. No dependencies (inflate is RFC 1951 written
// here), so the game can import its ROMs with nothing but itself.
#pragma once

#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace rt {

struct ZipError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

uint32_t crc32(const uint8_t *data, size_t len, uint32_t crc = 0);

// How members are named: by their base name, folders dropped (the ROM set,
// whose files may sit in a folder), or by their full path inside the archive
// (the car import, which needs the folders; folder entries left out). With
// full names the path is UTF-8 (opened as such on Windows too).
enum class ZipNames { base, full };

class Zip {
public:
    // throws ZipError; zip64 archives (over 4 GB, or over 65535 members) are refused
    explicit Zip(const std::string &path, ZipNames names = ZipNames::base);
    struct Entry {
        uint32_t crc = 0, csize = 0, usize = 0, local = 0;
        uint16_t method = 0, flags = 0; // flags: the general purpose bits (bit 0: encrypted)
    };
    const std::map<std::string, Entry> &entries() const { return entries_; }
    bool has(const std::string &name) const { return entries_.count(name) != 0; }
    std::vector<uint8_t> read(const std::string &name) const; // decompressed; CRC checked against the directory

private:
    std::vector<uint8_t> data_;
    std::map<std::string, Entry> entries_;
};

// RFC 1951 raw deflate stream -> out (out.size() = expected length).
void inflate(const uint8_t *in, size_t in_len, std::vector<uint8_t> &out);

} // namespace rt
