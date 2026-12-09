// SHA-256 (FIPS 180-4), for checking the builder's downloads against the
// hashes pinned in builder/tools.cpp.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace builder {

class Sha256 {
  public:
    Sha256();
    void update(const void *data, size_t size);
    std::string hex(); // lowercase; finishes the hash

  private:
    void block(const uint8_t *p);
    uint32_t h_[8];
    uint8_t buf_[64];
    size_t used_ = 0;
    uint64_t total_ = 0;
};

std::string sha256_hex(const void *data, size_t size);
// The file's hash, or "" when it cannot be read.
std::string sha256_file(const std::string &path);

} // namespace builder
