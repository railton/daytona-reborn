#include "builder/desktop.h"

#include "builder/fsutil.h"
#include "builder/proc.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace builder {

std::map<std::string, std::string> Settings::parse(const std::string &text) {
    std::map<std::string, std::string> out;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        out[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return out;
}

std::string Settings::format(const std::map<std::string, std::string> &values) {
    std::string s = "# Daytona Builder\n";
    for (const auto &[k, v] : values) s += k + "=" + v + "\n";
    return s;
}

std::string Settings::path() const {
    char *pref = SDL_GetPrefPath(nullptr, "daytona-builder");
    std::string p = pref ? pref : "";
    SDL_free(pref);
    return p + "builder.ini";
}

void Settings::load() {
    std::string text;
    if (read_text(path(), text)) values_ = parse(text);
}

void Settings::save() const { write_text(path(), format(values_)); }

std::string Settings::get(const std::string &key, const std::string &fallback) const {
    const auto it = values_.find(key);
    return it == values_.end() ? fallback : it->second;
}

bool Settings::flag(const std::string &key, bool fallback) const {
    const auto it = values_.find(key);
    return it == values_.end() ? fallback : it->second == "1";
}

bool read_trailer(const unsigned char *t, int64_t file_size, int64_t &offset, int64_t &size) {
    static const char magic[] = "DTNSRC01";
    if (std::memcmp(t, magic, 8) != 0 || std::memcmp(t + 24, magic, 8) != 0) return false;
    uint64_t o = 0, s = 0;
    for (int i = 7; i >= 0; --i) o = o << 8 | t[8 + i], s = s << 8 | t[16 + i];
    if (s == 0 || o + s + 32 != (uint64_t)file_size) return false;
    offset = (int64_t)o, size = (int64_t)s;
    return true;
}

SourceRef find_source(int argc, char **argv) {
    SourceRef r;
    for (int i = 1; i + 1 < argc; ++i) {
        if (!std::strcmp(argv[i], "--source")) r.dir = argv[i + 1];
        if (!std::strcmp(argv[i], "--source-pack")) r.file = argv[i + 1];
    }
    if (r.found()) return r;
    const char *base = SDL_GetBasePath();
    const std::string here = base ? base : "";
    // beside it; the AppImage's usr/share; the macOS app's Contents/Resources
    // (SDL's base path inside an app bundle, or ../Resources from Contents/MacOS)
    for (const char *rel : {"daytona-source.tar.xz", "../share/daytona-builder/daytona-source.tar.xz",
                            "../Resources/daytona-source.tar.xz"})
        if (exists(here + rel)) {
            r.file = here + rel;
            return r;
        }
    // appended to the builder itself
    std::string self;
#ifdef _WIN32
    wchar_t buf[32768];
    const DWORD n = GetModuleFileNameW(nullptr, buf, 32768);
    if (n > 0 && n < 32768) {
        const int m = WideCharToMultiByte(CP_UTF8, 0, buf, (int)n, nullptr, 0, nullptr, nullptr);
        self.resize(m);
        WideCharToMultiByte(CP_UTF8, 0, buf, (int)n, self.data(), m, nullptr, nullptr);
    }
#else
    if (const char *appimage = std::getenv("APPIMAGE")) self = appimage;
    else {
        char buf[4096];
        const ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
        if (n > 0) self.assign(buf, (size_t)n);
    }
#endif
    const int64_t size = file_size(self);
    if (size > 32)
        if (std::FILE *f = open_file(self, "rb")) {
            unsigned char t[32];
#ifdef _WIN32
            const bool at = _fseeki64(f, size - 32, SEEK_SET) == 0;
#else
            const bool at = fseeko(f, size - 32, SEEK_SET) == 0;
#endif
            if (at && std::fread(t, 1, 32, f) == 32 && read_trailer(t, size, r.offset, r.size)) r.file = self;
            std::fclose(f);
        }
    return r;
}

bool open_folder(const std::string &path) {
    make_dirs(path);
    std::string url = "file://";
#ifdef _WIN32
    url += "/";
#endif
    url += S(P(path));
    return SDL_OpenURL(url.c_str());
}

#ifdef _WIN32
namespace {
std::string ps_quote(const std::string &s) { // a PowerShell single-quoted string
    std::string out = "'";
    for (char c : s) out += c == '\'' ? std::string("''") : std::string(1, c);
    return out + "'";
}
} // namespace
#endif

bool make_shortcut(const std::string &exe, const std::string &dir, std::string *error) {
#ifdef _WIN32
    std::string native_exe = exe, native_dir = dir;
    for (auto *s : {&native_exe, &native_dir})
        for (char &c : *s)
            if (c == '/') c = '\\';
    const std::string script = "$s=(New-Object -ComObject WScript.Shell).CreateShortcut([Environment]::GetFolderPath('Desktop')+'\\Daytona Reborn.lnk');"
                               "$s.TargetPath=" + ps_quote(native_exe) + ";$s.WorkingDirectory=" + ps_quote(native_dir) + ";$s.Save()";
    Command c;
    c.args = {"powershell.exe", "-NoProfile", "-NonInteractive", "-Command", script};
    std::atomic<bool> never{false};
    std::string out;
    const int code = run(c, [&](const std::string &l) { out += l + "\n"; }, never, error);
    if (code != 0 && error && error->empty()) *error = out.empty() ? "PowerShell failed" : out;
    return code == 0;
#elif defined(__APPLE__)
    // A small app on the desktop that starts the game in its folder (as
    // scripts/macos-build.sh makes): Finder cannot start a bare program.
    const char *home = std::getenv("HOME");
    if (!home) {
        if (error) *error = "no HOME";
        return false;
    }
    const std::string app = join(home, "Desktop/Daytona Reborn.app");
    // its icon: the builder's own (scripts/make-builder-macos.sh), in Contents/Resources
    const char *base = SDL_GetBasePath();
    const std::string here = base ? base : "";
    bool icon = false;
    for (const char *rel : {"daytona.icns", "../Resources/daytona.icns"})
        if (!icon && exists(here + rel)) {
            make_dirs(join(app, "Contents/Resources"));
            icon = copy_file(here + rel, join(app, "Contents/Resources/daytona.icns"));
        }
    const std::string plist =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\">\n<dict>\n"
        "    <key>CFBundleExecutable</key><string>start</string>\n"
        "    <key>CFBundleIdentifier</key><string>local.daytona-reborn.start</string>\n"
        "    <key>CFBundleName</key><string>Daytona Reborn</string>\n" +
        std::string(icon ? "    <key>CFBundleIconFile</key><string>daytona</string>\n" : "") +
        "    <key>CFBundlePackageType</key><string>APPL</string>\n"
        "    <key>NSHighResolutionCapable</key><true/>\n"
        "</dict>\n</plist>\n";
    auto quoted = [](const std::string &s) { // a shell single-quoted string
        std::string out = "'";
        for (char c : s) out += c == '\'' ? std::string("'\\''") : std::string(1, c);
        return out + "'";
    };
    const std::string start = join(app, "Contents/MacOS/start");
    make_dirs(join(app, "Contents/MacOS"));
    const bool ok = write_text(join(app, "Contents/Info.plist"), plist) &&
                    write_text(start, "#!/bin/sh\ncd " + quoted(dir) + " && exec " + quoted(exe) + " \"$@\"\n");
    chmod(start.c_str(), 0755);
    if (!ok && error) *error = "cannot write " + app;
    return ok;
#else
    const char *home = std::getenv("HOME");
    if (!home) {
        if (error) *error = "no HOME";
        return false;
    }
    const std::string text = "[Desktop Entry]\nType=Application\nName=Daytona Reborn\nExec=\"" + exe + "\"\nPath=" + dir +
                             "\nIcon=" + join(dir, "daytona.png") + "\nCategories=Game;\nTerminal=false\n";
    const std::string apps = join(home, ".local/share/applications");
    make_dirs(apps);
    bool ok = write_text(join(apps, "daytona-reborn.desktop"), text);
    // the desktop folder: XDG's user-dirs, else ~/Desktop
    std::string desk = join(home, "Desktop");
    std::string dirs;
    if (read_text(join(home, ".config/user-dirs.dirs"), dirs)) {
        const size_t at = dirs.find("XDG_DESKTOP_DIR=\"");
        if (at != std::string::npos) {
            const size_t s = at + 17, e = dirs.find('"', s);
            std::string v = dirs.substr(s, e - s);
            if (v.rfind("$HOME", 0) == 0) v = std::string(home) + v.substr(5);
            desk = v;
        }
    }
    if (is_dir(desk)) {
        const std::string link = join(desk, "daytona-reborn.desktop");
        ok = write_text(link, text) && ok;
        chmod(link.c_str(), 0755);
        if (!find_on_path("gio").empty()) { // GNOME: a launcher it may run
            Command c;
            c.args = {"gio", "set", link, "metadata::trusted", "true"};
            std::atomic<bool> never{false};
            run(c, [](const std::string &) {}, never);
        }
    }
    if (!ok && error) *error = "cannot write the launcher";
    return ok;
#endif
}

} // namespace builder
