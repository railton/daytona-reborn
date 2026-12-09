// Files for the Daytona Builder, paths in UTF-8 everywhere (on Windows a
// user's folder can hold accents: std::filesystem gets them through u8).
#pragma once

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>

namespace builder {

std::filesystem::path P(const std::string &utf8);
std::string S(const std::filesystem::path &p);
// a + "/" + b
std::string join(const std::string &a, const std::string &b);
// Windows: '\\' as '/' (CMake reads "C:\\DaytonaReborn/tools" as an escape and
// fails; Windows itself takes either). Elsewhere: the path as it is.
std::string forward_slashes(std::string path);

std::FILE *open_file(const std::string &path, const char *mode);
bool read_text(const std::string &path, std::string &out);
// Through a temporary file and a rename: never half written.
bool write_text(const std::string &path, const std::string &text);

bool exists(const std::string &path);
bool is_dir(const std::string &path);
// -1 when it is not there
int64_t file_size(const std::string &path);
bool make_dirs(const std::string &path);
// Deletes a file or a whole folder; true when nothing is left.
bool remove_all(const std::string &path);
bool copy_file(const std::string &from, const std::string &to);
// The folder's files and folders into `to` (made), existing ones replaced.
bool copy_dir(const std::string &from, const std::string &to);
bool rename_path(const std::string &from, const std::string &to);
// Free bytes on the disk that holds `path` (or its nearest existing
// parent); -1 when unknown.
int64_t free_space(const std::string &path);

} // namespace builder
