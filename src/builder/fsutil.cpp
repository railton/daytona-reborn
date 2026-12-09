#include "builder/fsutil.h"

#include <system_error>

#ifdef _WIN32
#include <cwchar>
#endif

namespace fs = std::filesystem;

namespace builder {

fs::path P(const std::string &utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }

std::string S(const fs::path &p) {
    const std::u8string u = p.generic_u8string();
    return std::string(u.begin(), u.end());
}

std::string join(const std::string &a, const std::string &b) {
    if (a.empty()) return b;
    if (a.back() == '/' || a.back() == '\\') return a + b;
    return a + "/" + b;
}

std::string forward_slashes(std::string path) {
#ifdef _WIN32
    for (char &c : path)
        if (c == '\\') c = '/';
#endif
    return path;
}

std::FILE *open_file(const std::string &path, const char *mode) {
#ifdef _WIN32
    const std::wstring wmode(mode, mode + std::char_traits<char>::length(mode));
    return _wfopen(P(path).c_str(), wmode.c_str());
#else
    return std::fopen(path.c_str(), mode);
#endif
}

bool read_text(const std::string &path, std::string &out) {
    std::FILE *f = open_file(path, "rb");
    if (!f) return false;
    out.clear();
    char buf[16384];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
    std::fclose(f);
    return true;
}

bool write_text(const std::string &path, const std::string &text) {
    const std::string tmp = path + ".tmp";
    std::FILE *f = open_file(tmp, "wb");
    if (!f) return false;
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (std::fclose(f) != 0 || !ok) return false;
    return rename_path(tmp, path);
}

bool exists(const std::string &path) {
    std::error_code ec;
    return fs::exists(P(path), ec);
}

bool is_dir(const std::string &path) {
    std::error_code ec;
    return fs::is_directory(P(path), ec);
}

int64_t file_size(const std::string &path) {
    std::error_code ec;
    const auto n = fs::file_size(P(path), ec);
    return ec ? -1 : (int64_t)n;
}

bool make_dirs(const std::string &path) {
    std::error_code ec;
    fs::create_directories(P(path), ec);
    return fs::is_directory(P(path), ec);
}

bool remove_all(const std::string &path) {
    std::error_code ec;
    fs::remove_all(P(path), ec);
    return !fs::exists(P(path), ec);
}

bool copy_file(const std::string &from, const std::string &to) {
    std::error_code ec;
    fs::copy_file(P(from), P(to), fs::copy_options::overwrite_existing, ec);
    return !ec;
}

bool copy_dir(const std::string &from, const std::string &to) {
    std::error_code ec;
    fs::create_directories(P(to), ec);
    fs::copy(P(from), P(to), fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    return !ec;
}

bool rename_path(const std::string &from, const std::string &to) {
    std::error_code ec;
    fs::rename(P(from), P(to), ec);
    if (!ec) return true;
    // Windows will not rename over a folder: clear it first
    fs::remove_all(P(to), ec);
    fs::rename(P(from), P(to), ec);
    return !ec;
}

int64_t free_space(const std::string &path) {
    std::error_code ec;
    fs::path p = P(path);
    while (!p.empty() && !fs::exists(p, ec)) {
        const fs::path parent = p.parent_path();
        if (parent == p) break;
        p = parent;
    }
    const auto info = fs::space(p.empty() ? fs::path(".") : p, ec);
    return ec ? -1 : (int64_t)info.available;
}

} // namespace builder
