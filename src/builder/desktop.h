// The Daytona Builder's ties to the system: its saved choices, where its
// source is, opening a folder, a shortcut on the desktop.
#pragma once

#include <cstdint>
#include <map>
#include <string>

namespace builder {

// builder.ini in the builder's own preferences folder: the ROM set, the
// folder, the choices. key=value lines.
class Settings {
  public:
    void load();
    void save() const;
    std::string get(const std::string &key, const std::string &fallback = {}) const;
    bool flag(const std::string &key, bool fallback) const;
    void set(const std::string &key, const std::string &value) { values_[key] = value; }
    void set_flag(const std::string &key, bool v) { values_[key] = v ? "1" : "0"; }
    static std::map<std::string, std::string> parse(const std::string &text);
    static std::string format(const std::map<std::string, std::string> &values);

  private:
    std::string path() const;
    std::map<std::string, std::string> values_;
};

// Where the game's source is:
//  --source DIR      a source folder used as it is (development);
//  --source-pack F   a .tar.xz;
//  else daytona-source.tar.xz beside the builder (or in the AppImage's
//  share/daytona-builder/), else the one appended to the builder's own file
//  (the Windows .exe: a trailer at its end says where).
struct SourceRef {
    std::string dir, file;
    int64_t offset = 0, size = -1;
    bool found() const { return !dir.empty() || !file.empty(); }
};
SourceRef find_source(int argc, char **argv);

// The 32-byte trailer scripts/make-builder.sh writes after the appended
// pack: "DTNSRC01", offset and size (little-endian 64-bit), "DTNSRC01".
bool read_trailer(const unsigned char *tail32, int64_t file_size, int64_t &offset, int64_t &size);

bool open_folder(const std::string &path);
// "Daytona Reborn" on the desktop (Windows: a .lnk; Linux: a .desktop
// launcher there and in the applications menu). False with *error.
bool make_shortcut(const std::string &exe, const std::string &dir, std::string *error);

} // namespace builder
