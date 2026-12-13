#include "builder/steps.h"

#include "builder/fsutil.h"
#include "builder/parse.h"
#include "builder/proc.h"
#include "builder/sha256.h"
#include "builder/tools.h"
#include "app/i18n_mark.h"
#include "runtime/rom_import.h"
#include "runtime/zip.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include <cstring>
#include <filesystem>
#include <sys/stat.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#endif

namespace builder {

namespace {

#ifdef _WIN32
constexpr const char *kExe = ".exe";
#else
constexpr const char *kExe = "";
#endif

std::string env_or(const char *name, const char *fallback) {
    const char *v = std::getenv(name);
    return v && *v ? v : fallback;
}

// A program's run, its output into the log; a failure to start says why.
int run_logged(Ctx &ctx, Command cmd, const std::function<void(const std::string &)> &also = nullptr) {
    std::string line;
    for (const auto &a : cmd.args) line += (line.empty() ? "" : " ") + a;
    ctx.log("+ " + line);
    std::string error;
    const int code = run(
        cmd,
        [&](const std::string &l) {
            ctx.log(l);
            if (also) also(l);
        },
        ctx.cancel_flag(), &error);
    if (code == kNotStarted) ctx.log("builder: " + error);
    return code;
}

#ifdef _WIN32
std::wstring wide(const std::string &s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

// One HTTPS GET into `part` through WinHTTP (in every Windows, and Wine):
// the system's proxy settings, resumed with a Range when `part` has a start.
// 0 when done, else an error code for the log.
int winhttp_get(Ctx &ctx, const std::string &url, const std::string &part, int64_t total) {
    const std::wstring wurl = wide(url);
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof uc;
    wchar_t host[256], path[4096], extra[2048];
    uc.lpszHostName = host, uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path, uc.dwUrlPathLength = 4096;
    uc.lpszExtraInfo = extra, uc.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return (int)GetLastError();
    HINTERNET session = WinHttpOpen(L"daytona-builder", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) session = WinHttpOpen(L"daytona-builder", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return (int)GetLastError();
    WinHttpSetTimeouts(session, 30000, 30000, 30000, 60000);
    int result = 0;
    HINTERNET connect = WinHttpConnect(session, host, uc.nPort, 0);
    const std::wstring object = std::wstring(path) + extra;
    HINTERNET request = connect ? WinHttpOpenRequest(connect, L"GET", object.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                     uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)
                                : nullptr;
    int64_t have = std::max<int64_t>(0, file_size(part));
    std::wstring range;
    if (have > 0) range = L"Range: bytes=" + std::to_wstring(have) + L"-";
    if (!request || !WinHttpSendRequest(request, range.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : range.c_str(), (DWORD)-1L,
                                        WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, nullptr)) {
        result = (int)GetLastError();
    } else {
        DWORD status = 0, len = sizeof status;
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &len,
                            WINHTTP_NO_HEADER_INDEX);
        if (status == 416 && have == total) result = 0; // already whole
        else if (status != 200 && status != 206) result = (int)status;
        else {
            if (status == 200) have = 0; // the server sends it all again
            std::FILE *f = open_file(part, status == 206 ? "ab" : "wb");
            if (!f) result = -2;
            std::vector<char> buf(1 << 18);
            while (f && !result) {
                if (ctx.cancelled()) {
                    result = -3;
                    break;
                }
                DWORD n = 0;
                if (!WinHttpReadData(request, buf.data(), (DWORD)buf.size(), &n)) {
                    result = (int)GetLastError();
                    break;
                }
                if (n == 0) break;
                if (std::fwrite(buf.data(), 1, n, f) != n) result = -2;
                have += n;
                ctx.progress(float(double(have) / double(total)), megabytes(have, total));
            }
            if (f) std::fclose(f);
        }
    }
    if (request) WinHttpCloseHandle(request);
    if (connect) WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return result;
}
#else
std::string downloader(bool &wget) {
    std::string p = find_on_path("curl");
    wget = p.empty();
    if (wget) p = find_on_path("wget");
    return p;
}
#endif

// Downloads one archive into the cache, resumed if a part is there, checked
// against its size and SHA-256. Three tries.
bool fetch(Ctx &ctx, const Tool &t, const Layout &l, std::string &file) {
    make_dirs(l.downloads);
    file = join(l.downloads, archive_name(t));
    if (file_size(file) == t.size && sha256_file(file) == t.sha256) return true;
    remove_all(file);
    const std::string part = file + ".part";
#ifndef _WIN32
    bool wget = false;
    const std::string dl = downloader(wget);
    if (dl.empty()) return ctx.fail(TXN("Neither curl nor wget is installed: one of them is needed to download the tools."));
#endif
    for (int attempt = 1; attempt <= 3; ++attempt) {
        if (ctx.cancelled()) return false;
        if (file_size(part) > t.size) remove_all(part);
        if (file_size(part) != t.size) {
#ifdef _WIN32
            const int code = winhttp_get(ctx, t.url, part, t.size);
            if (ctx.cancelled()) return false;
#else
            Command c;
            if (wget) c.args = {dl, "-q", "-c", "-O", part, t.url};
            else c.args = {dl, "-L", "-f", "-sS", "--retry", "3", "--retry-delay", "3", "--connect-timeout", "30", "-C", "-",
                           "-o", part, t.url};
            c.tick = [&] {
                const int64_t have = std::max<int64_t>(0, file_size(part));
                ctx.progress(float(double(have) / double(t.size)), megabytes(have, t.size));
            };
            const int code = run_logged(ctx, c);
            if (code == kCancelled) return false;
            if (code == 33 || code == 36) remove_all(part); // curl: the server cannot resume it
#endif
            if (code != 0) {
                ctx.log("builder: download of " + std::string(t.name) + " failed (" + std::to_string(code) + "), try " +
                        std::to_string(attempt) + " of 3");
                std::this_thread::sleep_for(std::chrono::seconds(2));
                continue;
            }
        }
        const std::string got = sha256_file(part);
        if (got == t.sha256) return rename_path(part, file) || ctx.fail(TXN("Cannot write in %s."), l.tools);
        ctx.log("builder: " + std::string(t.name) + ": SHA-256 " + got + ", expected " + t.sha256);
        remove_all(part);
    }
    return ctx.fail(TXN("Could not download %s. Check the internet connection and press Build again."), t.name);
}

// Unpacks an archive into `dest` (made fresh): through a ".partial" folder
// renamed at the end, so an interrupted unpack is never taken as done.
bool ends_with(const std::string &s, const char *tail) {
    const size_t n = std::strlen(tail);
    return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
}

// A zip by the game's own reader (runtime/zip.h; every tool's zip is under
// 4 GB and 65535 files): no unzip program needed on any system.
bool unzip(Ctx &ctx, const std::string &archive, const std::string &into) {
    try {
        rt::Zip zip(archive, rt::ZipNames::full);
        const size_t count = zip.entries().size();
        size_t done = 0;
        for (const auto &[name, entry] : zip.entries()) {
            if (ctx.cancelled()) return false;
            if (name.find("..") != std::string::npos || name.empty() || name[0] == '/') continue;
            const std::string path = join(into, name);
            const size_t slash = path.rfind('/');
            if (slash != std::string::npos) make_dirs(path.substr(0, slash));
            const std::vector<uint8_t> data = zip.read(name);
            std::FILE *f = open_file(path, "wb");
            if (!f) return ctx.fail(TXN("Cannot write in %s."), path);
            const bool ok = data.empty() || std::fwrite(data.data(), 1, data.size(), f) == data.size();
            if (std::fclose(f) != 0 || !ok) return ctx.fail(TXN("Cannot write in %s."), path);
            if (++done % 64 == 0) ctx.progress(float(done) / float(count), std::to_string(done) + "/" + std::to_string(count));
        }
        return true;
    } catch (const std::exception &e) {
        ctx.log(std::string("builder: ") + e.what());
        return ctx.fail(TXN("Could not unpack %s."), archive);
    }
}

// Unpacks an archive into `dest` (made fresh): through a ".partial" folder
// renamed at the end, so an interrupted unpack is never taken as done. A
// zip by our own reader; a tar by the system's tar (CMake's own archive, a
// .tar.gz on Linux) or by CMake ("-E tar": xz too, whatever the system has).
bool unpack(Ctx &ctx, const std::string &archive, const std::string &dest, const std::string &inner, const std::string &cmake) {
    const std::string tmp = dest + ".partial";
    remove_all(tmp);
    remove_all(dest);
    if (!make_dirs(tmp)) return ctx.fail(TXN("Cannot write in %s."), tmp);
    ctx.detail("unpacking");
    if (ends_with(archive, ".zip")) {
        if (!unzip(ctx, archive, tmp)) {
            remove_all(tmp);
            return false;
        }
    } else {
        Command c;
        if (cmake.empty()) c.args = {"tar", "-xf", archive, "-C", tmp};
        else c.args = {cmake, "-E", "tar", "xf", archive}, c.cwd = tmp;
        const int code = run_logged(ctx, c);
        if (code != 0) {
            remove_all(tmp);
            return code == kCancelled ? false : ctx.fail(TXN("Could not unpack %s."), archive);
        }
    }
    if (inner.empty()) return rename_path(tmp, dest) || ctx.fail(TXN("Cannot write in %s."), dest);
    const bool ok = rename_path(join(tmp, inner), dest);
    remove_all(tmp);
    return ok || ctx.fail(TXN("Could not unpack %s."), archive);
}

// A tool ready in `dest`: downloaded, checked and unpacked once (its
// .builder-ok holds the archive's SHA-256).
bool ensure_tool(Ctx &ctx, const Tool &t, const Layout &l, const std::string &dest, const std::string &cmake) {
    const std::string stamp = join(dest, ".builder-ok");
    std::string have;
    if (read_text(stamp, have) && have == t.sha256) {
        ctx.log(std::string(t.name) + ": ready");
        return true;
    }
    ctx.log(std::string(t.name) + ": downloading " + t.url);
    std::string file;
    if (!fetch(ctx, t, l, file)) return false;
    if (!unpack(ctx, file, dest, t.inner, cmake)) return false;
    return write_text(stamp, t.sha256) || ctx.fail(TXN("Cannot write in %s."), l.tools);
}

std::string tool_dir(const Layout &l, const char *id) {
    const Tool *t = find_tool(host_tools(), id);
    if (!t) t = find_tool(android_tools(), id);
    return t ? join(l.tools, t->id) : std::string();
}

#ifdef __APPLE__
std::string cmake_exe(const Layout &l) { return join(tool_dir(l, "cmake"), "CMake.app/Contents/bin/cmake"); }
#else
std::string cmake_exe(const Layout &l) { return join(tool_dir(l, "cmake"), std::string("bin/cmake") + kExe); }
#endif
std::string ninja_exe(const Layout &l) { return join(tool_dir(l, "ninja"), std::string("ninja") + kExe); }
std::string java_exe(const Layout &l) { return join(tool_dir(l, "jdk"), std::string("bin/java") + kExe); }

#if !defined(_WIN32) && !defined(__APPLE__)
// Zig's compilers as programs CMake can be given (it takes one path per
// compiler, not "zig c++"); their caches under tools/.
bool write_zig_wrappers(Ctx &ctx, const Layout &l) {
    const std::string dir = join(l.tools, "zig-wrap");
    make_dirs(dir);
    const std::string zig = join(tool_dir(l, "zig"), "zig");
    for (const char *name : {"cc", "c++", "ar", "ranlib"}) {
        const std::string path = join(dir, name);
        const std::string text = "#!/bin/sh\nexec \"" + zig + "\" " + name + " \"$@\"\n";
        if (!write_text(path, text)) return ctx.fail(TXN("Cannot write in %s."), path);
        chmod(path.c_str(), 0755);
    }
    chmod(ninja_exe(l).c_str(), 0755);
    return true;
}
#endif

std::vector<std::pair<std::string, std::string>> build_env(const Plan &p, const Layout &l) {
    std::vector<std::pair<std::string, std::string>> env = {{"DAYTONA_COMMIT", p.commit}};
#ifdef _WIN32
    const std::string bin = join(tool_dir(l, "llvm-mingw"), "bin");
    env.push_back({"PATH", bin + ";" + join(tool_dir(l, "cmake"), "bin") + ";" + tool_dir(l, "ninja") + ";" + env_or("PATH", "")});
#elif !defined(__APPLE__)
    const std::string cache = join(l.tools, "zig-cache");
    env.push_back({"ZIG_GLOBAL_CACHE_DIR", cache});
    env.push_back({"ZIG_LOCAL_CACHE_DIR", cache});
#endif
    return env;
}

std::vector<std::string> configure_args(const Layout &l) {
    std::vector<std::string> a = {cmake_exe(l), "-S", l.source, "-B", l.build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
                                  "-DM2_ROMSET=daytona", "-DCMAKE_MAKE_PROGRAM=" + ninja_exe(l)};
#ifdef _WIN32
    const std::string bin = join(tool_dir(l, "llvm-mingw"), "bin");
    a.push_back("-DCMAKE_C_COMPILER=" + join(bin, "x86_64-w64-mingw32-clang.exe"));
    a.push_back("-DCMAKE_CXX_COMPILER=" + join(bin, "x86_64-w64-mingw32-clang++.exe"));
    a.push_back("-DCMAKE_RC_COMPILER=" + join(bin, "x86_64-w64-mingw32-windres.exe"));
#elif !defined(__APPLE__) // macOS: Apple's compiler, CMake finds it (and its SDK) by itself
    const std::string wrap = join(l.tools, "zig-wrap");
    a.push_back("-DCMAKE_C_COMPILER=" + join(wrap, "cc"));
    a.push_back("-DCMAKE_CXX_COMPILER=" + join(wrap, "c++"));
    a.push_back("-DCMAKE_AR=" + join(wrap, "ar"));
    a.push_back("-DCMAKE_RANLIB=" + join(wrap, "ranlib"));
    a.push_back("-DM2_SDL3_PREBUILT=" + join(l.source, "prebuilt/sdl3-linux-x86_64"));
#endif
    return a;
}

// Ninja's targets, its "[n/N]" as the step's progress.
bool build_targets(Ctx &ctx, const Plan &p, const Layout &l, const std::vector<std::string> &targets) {
    Command c;
    c.args = {cmake_exe(l), "--build", l.build, "--parallel", std::to_string(p.jobs), "--target"};
    for (const auto &t : targets) c.args.push_back(t);
    c.env = build_env(p, l);
    const int code = run_logged(ctx, c, [&](const std::string &line) {
        int done, total;
        if (ninja_progress(line, done, total)) ctx.progress(float(done) / float(total), std::to_string(done) + "/" + std::to_string(total));
    });
    return code == 0 || (code != kCancelled && ctx.fail(TXN("The compiler stopped with an error (the details are in the log).")));
}

bool configure(Ctx &ctx, const Plan &p, const Layout &l) {
    Command c;
    c.args = configure_args(l);
    c.env = build_env(p, l);
    const int code = run_logged(ctx, c);
    return code == 0 || (code != kCancelled && ctx.fail(TXN("CMake could not configure the build (the details are in the log).")));
}

std::string tool_path(const Layout &l, const char *name) { return join(l.build, std::string(name) + kExe); }

// What the generated code was made from: when the source or the ROM set
// changes it is made again, otherwise Build reuses it.
std::string gen_stamp(const Plan &p) { return "source=" + source_id(p) + "\nrom=" + sha256_file(p.rom) + "\n"; }

std::string rom_ext(const std::string &rom) {
    const size_t dot = rom.rfind('.');
    std::string ext = dot == std::string::npos ? ".zip" : rom.substr(dot);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return ext == ".7z" ? ".7z" : ".zip";
}

bool copy_if_changed(const std::string &from, const std::string &to) {
    if (file_size(from) == file_size(to) && sha256_file(from) == sha256_file(to)) return true;
    return copy_file(from, to);
}

// ---- the steps ----

#ifdef __APPLE__
// Apple's command line tools: the compiler and the SDK. Not downloaded here:
// macOS installs them (free, its own window, no Apple account), as
// scripts/macos-build.sh asks.
bool apple_tools(Ctx &ctx) {
    Command c;
    c.args = {"/usr/bin/xcode-select", "-p"};
    std::string where;
    if (run_logged(ctx, c, [&](const std::string &line) { where = line; }) == 0 && !where.empty() &&
        exists("/usr/bin/clang++")) {
        ctx.log("builder: Apple's command line tools: " + where);
        return true;
    }
    Command install;
    install.args = {"/usr/bin/xcode-select", "--install"};
    run_logged(ctx, install, [](const std::string &) {});
    return ctx.fail(TXN("Apple's command line tools are missing: macOS has opened a window to install them (free, "
                        "from Apple). When they are installed, press Build again."));
}
#endif

bool step_tools(Ctx &ctx, const Plan &p, const Layout &l) {
#ifdef __APPLE__
    if (!apple_tools(ctx)) return false;
#endif
    const auto &tools = host_tools();
    const Tool *cm = find_tool(tools, "cmake");
    if (!ensure_tool(ctx, *cm, l, join(l.tools, cm->id), "")) return false; // CMake first: it unpacks the rest
    for (const Tool &t : tools)
        if (&t != cm && !ensure_tool(ctx, t, l, join(l.tools, t.id), cmake_exe(l))) return false;
#ifdef __APPLE__
    chmod(ninja_exe(l).c_str(), 0755); // unpacked by our own zip reader, which keeps no modes
#elif !defined(_WIN32)
    if (!write_zig_wrappers(ctx, l)) return false;
#endif
    (void)p;
    return true;
}

bool step_source(Ctx &ctx, const Plan &p, const Layout &l) {
    if (!p.source_dir.empty()) {
        ctx.log("builder: the source folder " + p.source_dir + ", as it is");
        return true;
    }
    const std::string id = source_id(p);
    const std::string stamp = join(l.source, ".builder-pack");
    std::string have;
    if (read_text(stamp, have) && have == id) {
        ctx.log("builder: the source of " + id + " is ready");
        return true;
    }
    if (p.source_pack.empty() || !exists(p.source_pack)) return ctx.fail(TXN("This builder holds no source: download it again."));
    std::string archive = p.source_pack;
    if (p.pack_offset > 0 || p.pack_size >= 0) { // inside the builder's own file: copied out first
        make_dirs(l.downloads);
        archive = join(l.downloads, "daytona-source-" + p.version + ".tar.xz");
        std::FILE *in = open_file(p.source_pack, "rb"), *out = open_file(archive, "wb");
        bool ok = in && out;
        if (ok) {
#ifdef _WIN32
            ok = _fseeki64(in, p.pack_offset, SEEK_SET) == 0;
#else
            ok = fseeko(in, p.pack_offset, SEEK_SET) == 0;
#endif
            std::vector<char> buf(1 << 20);
            int64_t left = p.pack_size;
            while (ok && left > 0) {
                const size_t n = std::fread(buf.data(), 1, (size_t)std::min<int64_t>(left, (int64_t)buf.size()), in);
                if (n == 0 || std::fwrite(buf.data(), 1, n, out) != n) ok = false;
                left -= (int64_t)n;
            }
        }
        if (in) std::fclose(in);
        if (out && std::fclose(out) != 0) ok = false;
        if (!ok) return ctx.fail(TXN("Cannot write in %s."), archive);
    }
    if (!unpack(ctx, archive, l.source, "", cmake_exe(l))) return false;
    // A new source: built from scratch (the pack's files all carry its one
    // time, older than the last build's objects; Ninja would keep those).
    remove_all(l.build);
    if (archive != p.source_pack) remove_all(archive);
    return write_text(stamp, id) || ctx.fail(TXN("Cannot write in %s."), l.source);
}

bool step_recompilers(Ctx &ctx, const Plan &p, const Layout &l) {
    if (!configure(ctx, p, l)) return false;
    return build_targets(ctx, p, l, {"m2import", "m2recomp", "m2tgprecomp", "m2sndrecomp"});
}

bool step_import(Ctx &ctx, const Plan &p, const Layout &l) {
    std::string have;
    if (read_text(join(l.gen, ".builder-stamp"), have) && have == gen_stamp(p)) {
        ctx.log("builder: this ROM set is already imported and recompiled");
        ctx.detail("ready");
        return true;
    }
    Command c;
    c.args = {tool_path(l, "m2import"), p.rom, join(l.build, "rom_cache/daytona")};
    const int code = run_logged(ctx, c);
    if (code == 3 || code == 1)
        return ctx.fail(TXN("Your ROM set was rejected: the m2import line in the log names the file that is missing or wrong. "
                            "It must be MAME's \"daytona\" (Revision A, 1994)."));
    return code == 0 || (code != kCancelled && ctx.fail(TXN("The ROM import stopped with an error (the details are in the log).")));
}

bool step_recompile(Ctx &ctx, const Plan &p, const Layout &l) {
    const std::string stamp_path = join(l.gen, ".builder-stamp");
    const std::string stamp = gen_stamp(p);
    std::string have;
    if (read_text(stamp_path, have) && have == stamp) {
        ctx.detail("ready");
        return true;
    }
    const std::string cache = join(l.build, "rom_cache/daytona");
    const std::string i960 = join(l.gen, "daytona"), tgp = join(l.gen, "daytona_tgp"), snd = join(l.gen, "daytona_snd");
    remove_all(stamp_path);
    remove_all(i960);
    for (const auto &d : {i960, tgp, snd}) make_dirs(d);
    Command c;
    c.cwd = l.source; // the seeds' paths are the source's
    c.args = {tool_path(l, "m2recomp"), join(cache, "program.bin"), i960, "--seeds", "seeds/daytona.txt"};
    if (exists(join(l.source, "seeds/daytona_hooks.txt"))) c.args.insert(c.args.end(), {"--hooks", "seeds/daytona_hooks.txt"});
    ctx.progress(0.1f, "i960");
    int code = run_logged(ctx, c);
    if (code == 0) {
        ctx.progress(0.6f, "TGP");
        c.args = {tool_path(l, "m2tgprecomp"), join(cache, "tgp_program.bin"), join(tgp, "tgp_gen.cpp")};
        code = run_logged(ctx, c);
    }
    if (code == 0) {
        ctx.progress(0.8f, "68000");
        c.args = {tool_path(l, "m2sndrecomp"), join(cache, "sound_program.bin"), join(snd, "snd_gen.cpp")};
        code = run_logged(ctx, c);
    }
    if (code != 0) return code != kCancelled && ctx.fail(TXN("The recompiler stopped with an error (the details are in the log)."));
    return write_text(stamp_path, stamp) || ctx.fail(TXN("Cannot write in %s."), l.gen);
}

bool step_game(Ctx &ctx, const Plan &p, const Layout &l) {
    if (!configure(ctx, p, l)) return false; // picks up the generated sources
    return build_targets(ctx, p, l, {"daytona", "daytona_lang", "daytona_hires_kit"});
}

bool write_installed(const Plan &p, const Layout &l) {
    return write_text(join(l.root, ".builder-installed"),
                      "version=" + p.version + "\ncommit=" + p.commit + "\nid=" + source_id(p) + "\n");
}

bool step_install(Ctx &ctx, const Plan &p, const Layout &l) {
    make_dirs(l.game_dir);
    const std::string exe = std::string("daytona") + kExe;
    if (!copy_file(join(l.build, exe), l.game_exe)) return ctx.fail(TXN("Cannot copy the game to %s (is it running? Close it and press Build again)."), l.game_dir);
#ifndef _WIN32
    chmod(l.game_exe.c_str(), 0755);
#endif
    for (const char *dir : {"lang", "hires"})
        if (is_dir(join(l.build, dir)) && !copy_dir(join(l.build, dir), join(l.game_dir, dir)))
            return ctx.fail(TXN("Cannot write in %s."), l.game_dir);
    // the ROM set where the game looks first (roms/ beside it)
    make_dirs(join(l.game_dir, "roms"));
    if (!copy_if_changed(p.rom, join(l.game_dir, "roms/daytona" + rom_ext(p.rom))))
        return ctx.fail(TXN("Cannot write in %s."), l.game_dir);
    make_dirs(join(l.game_dir, "cars"));
    make_dirs(join(l.game_dir, "textures"));
#ifndef _WIN32
    copy_file(join(l.source, "platform/linux/daytona.png"), join(l.game_dir, "daytona.png")); // the shortcut's icon
#endif
    ctx.log("builder: the game is " + l.game_exe);
    return write_installed(p, l) || ctx.fail(TXN("Cannot write in %s."), l.root);
}

// ---- Android ----

std::string cmdline_tools(const Layout &l) { return join(l.sdk, "cmdline-tools/latest"); }

bool step_android_tools(Ctx &ctx, const Plan &, const Layout &l) {
    for (const Tool &t : android_tools()) {
        const std::string id = t.id;
        const std::string dest = id.rfind("cmdline-tools", 0) == 0 ? cmdline_tools(l) : join(l.tools, t.id);
        if (!ensure_tool(ctx, t, l, dest, cmake_exe(l))) return false;
    }
#ifndef _WIN32
    for (const char *bin : {"bin/java", "bin/javac", "bin/keytool"}) chmod(join(tool_dir(l, "jdk"), bin).c_str(), 0755);
#endif
    return true;
}

std::vector<std::pair<std::string, std::string>> android_env(const Plan &p, const Layout &l) {
    return {{"JAVA_HOME", tool_dir(l, "jdk")},
            {"ANDROID_HOME", l.sdk},
            {"ANDROID_SDK_ROOT", l.sdk},
            {"GRADLE_USER_HOME", join(l.android, "gradle-home")},
            // the debug signing key lives here: kept, or the next APK would not install over this one
            {"ANDROID_USER_HOME", join(l.android, "user-home")},
            {"DAYTONA_COMMIT", p.commit}};
}

Command sdkmanager(const Plan &p, const Layout &l, std::vector<std::string> args) {
    Command c;
    const std::string ct = cmdline_tools(l);
    c.args = {java_exe(l), "-Dcom.android.sdklib.toolsdir=" + ct, "-classpath", join(ct, "lib/sdkmanager-classpath.jar"),
              "com.android.sdklib.tool.sdkmanager.SdkManagerCli", "--sdk_root=" + l.sdk};
    c.args.insert(c.args.end(), args.begin(), args.end());
    c.env = android_env(p, l);
    return c;
}

bool sdk_ready(const Layout &l) {
    for (const char *f : {"platforms/android-36/android.jar", "build-tools/36.0.0/source.properties",
                          "ndk/28.2.13676358/source.properties", "cmake/3.31.6/source.properties", "platform-tools/source.properties"})
        if (!exists(join(l.sdk, f))) return false;
    return true;
}

bool step_android_sdk(Ctx &ctx, const Plan &p, const Layout &l) {
    if (sdk_ready(l)) {
        ctx.log("builder: the Android SDK packages are ready");
        return true;
    }
    if (!p.android_license) return ctx.fail(TXN("The Android SDK licence was not accepted."));
    // The player read and accepted the licence on the builder's screen: told to sdkmanager here.
    Command lic = sdkmanager(p, l, {"--licenses"});
    std::string yes;
    for (int i = 0; i < 32; ++i) yes += "y\n";
    lic.input = yes;
    int code = run_logged(ctx, lic);
    if (code == kCancelled) return false;
    Command install = sdkmanager(p, l, {"--install"});
    for (const auto &pkg : android_packages()) install.args.push_back(pkg);
    code = run_logged(ctx, install, [&](const std::string &line) {
        const int pc = percent(line);
        if (pc >= 0) ctx.progress(pc / 100.f, std::to_string(pc) + "%");
    });
    if (code != 0) return code != kCancelled && ctx.fail(TXN("The Android SDK could not be installed (the details are in the log)."));
    return sdk_ready(l) || ctx.fail(TXN("The Android SDK could not be installed (the details are in the log)."));
}

// The APK's bundle (scripts/docker-build-android.sh --bundle): the ROM set,
// the PC game's cars and textures, and their list.
bool make_bundle(Ctx &ctx, const Plan &p, const Layout &l, std::string &dir) {
    dir = join(l.android, "bundle");
    remove_all(dir);
    const std::string b = join(dir, "bundle");
    std::vector<std::string> files;
    make_dirs(join(b, "roms"));
    if (!copy_file(p.rom, join(b, "roms/daytona" + rom_ext(p.rom)))) return ctx.fail(TXN("Cannot write in %s."), b);
    files.push_back("roms/daytona" + rom_ext(p.rom));
    std::error_code ec;
    const std::string cars = join(l.game_dir, "cars");
    if (is_dir(cars))
        for (const auto &e : std::filesystem::directory_iterator(P(cars), ec)) {
            const std::string name = S(e.path().filename());
            if (e.is_directory() && exists(join(S(e.path()), "bodies.m2car"))) {
                copy_dir(S(e.path()), join(b, "cars/" + name));
                for (const auto &f : std::filesystem::recursive_directory_iterator(e.path(), ec))
                    if (f.is_regular_file()) files.push_back("cars/" + name + "/" + S(std::filesystem::relative(f.path(), e.path())));
            } else if (name == "game-car.png") {
                make_dirs(join(b, "cars"));
                copy_file(S(e.path()), join(b, "cars/game-car.png"));
                files.push_back("cars/game-car.png");
            }
        }
    const std::string tex = join(l.game_dir, "textures/hires.m2tex");
    if (exists(tex)) {
        make_dirs(join(b, "textures"));
        copy_file(tex, join(b, "textures/hires.m2tex"));
        files.push_back("textures/hires.m2tex");
    }
    std::sort(files.begin(), files.end());
    std::string list;
    for (const auto &f : files) list += f + "\n";
    if (!write_text(join(b, "manifest.txt"), list)) return ctx.fail(TXN("Cannot write in %s."), b);
    ctx.log("builder: the APK holds " + std::to_string(files.size()) + " of your files");
    return true;
}

bool step_android_build(Ctx &ctx, const Plan &p, const Layout &l) {
    std::string bundle;
    if (p.bundle && !make_bundle(ctx, p, l, bundle)) return false;
    const std::string g = tool_dir(l, "gradle");
    Command c;
    c.args = {java_exe(l), "-Xmx64m", "-Xms64m", "-javaagent:" + join(g, "lib/agents/gradle-instrumentation-agent-9.1.0.jar"),
              "-Dorg.gradle.appname=gradle", "-jar", join(g, "lib/gradle-gradle-cli-main-9.1.0.jar"), "--no-daemon",
              "--console=plain", "-p", join(l.source, "platform/mobile/android"), ":app:assembleDebug", "-Pm2RomSet=daytona",
              "-Pm2GenRoot=" + l.gen};
    if (!bundle.empty()) c.args.push_back("-Pm2Bundle=" + bundle);
    c.env = android_env(p, l);
    const int code = run_logged(ctx, c, [&](const std::string &line) {
        int done, total; // the native part's Ninja, when Gradle shows it
        if (ninja_progress(line, done, total)) ctx.progress(float(done) / float(total), std::to_string(done) + "/" + std::to_string(total));
        else if (line.rfind("> Task ", 0) == 0) ctx.detail(line.substr(7));
    });
    if (code != 0) return code != kCancelled && ctx.fail(TXN("Gradle stopped with an error (the details are in the log)."));
    const std::string apk = join(l.source, "platform/mobile/android/app/build/outputs/apk/debug/app-debug.apk");
    make_dirs(l.apk_dir);
    if (!copy_file(apk, l.apk)) return ctx.fail(TXN("Cannot write in %s."), l.apk_dir);
    if (!bundle.empty()) remove_all(bundle); // a copy of the ROM set: not left lying around
    ctx.log("builder: the APK is " + l.apk);
    return write_installed(p, l) || ctx.fail(TXN("Cannot write in %s."), l.root);
}

} // namespace

// Two test builders from one commit with changes ("a92a1b1+changes") differ
// by the pack's hash: the second unpacks its source and builds again.
std::string source_id(const Plan &p) {
    std::string id = p.version + "+" + p.commit;
    if (p.source_dir.empty() && !p.source_pack.empty() && exists(p.source_pack)) id += "+" + sha256_file(p.source_pack);
    return id;
}

bool read_installed(const std::string &root, Installed &out) {
    std::string text;
    if (!read_text(join(forward_slashes(root), ".builder-installed"), text)) return false;
    out = {};
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        if (key == "version") out.version = value;
        else if (key == "commit") out.commit = value;
        else if (key == "id") out.id = value;
    }
    return !out.id.empty();
}

// The plan's paths, written the way every tool reads them (forward_slashes).
static Plan tidy(Plan p) {
    for (std::string *path : {&p.root, &p.rom, &p.source_dir, &p.source_pack}) *path = forward_slashes(*path);
    return p;
}

Layout layout(const Plan &plan) {
    const Plan p = tidy(plan);
    Layout l;
    l.root = p.root;
    l.tools = join(p.root, "tools");
    l.downloads = join(l.tools, "downloads");
    l.source = p.source_dir.empty() ? join(p.root, "source") : p.source_dir;
    l.build = join(p.root, "build");
    l.gen = join(l.build, "gen");
    l.game_dir = join(p.root, "Daytona");
    l.game_exe = join(l.game_dir, std::string("daytona") + kExe);
    l.android = join(p.root, "android");
    l.sdk = join(l.android, "sdk");
    l.apk_dir = join(p.root, "Android");
    l.apk = join(l.apk_dir, "Daytona-" + p.version + ".apk");
    l.logs = join(p.root, "logs");
    return l;
}

void add_steps(Job &job, const Plan &plan) {
    const Plan p = tidy(plan);
    const Layout l = layout(p);
    job.add(TXN("Download the build tools"), [p, l](Ctx &c) { return step_tools(c, p, l); });
    job.add(TXN("Unpack the game's source"), [p, l](Ctx &c) { return step_source(c, p, l); });
    job.add(TXN("Build the recompilers"), [p, l](Ctx &c) { return step_recompilers(c, p, l); });
    job.add(TXN("Check and import your ROM set"), [p, l](Ctx &c) { return step_import(c, p, l); });
    job.add(TXN("Recompile the game (i960, TGP, sound)"), [p, l](Ctx &c) { return step_recompile(c, p, l); });
    if (p.pc) {
        job.add(TXN("Compile the game"), [p, l](Ctx &c) { return step_game(c, p, l); });
        job.add(TXN("Put the game in its folder"), [p, l](Ctx &c) { return step_install(c, p, l); });
    }
    if (p.android) {
        job.add(TXN("Download the Android tools"), [p, l](Ctx &c) { return step_android_tools(c, p, l); });
        job.add(TXN("Install the Android SDK"), [p, l](Ctx &c) { return step_android_sdk(c, p, l); });
        job.add(TXN("Compile the Android app (APK)"), [p, l](Ctx &c) { return step_android_build(c, p, l); });
    }
}

int default_jobs() {
    const int cores = std::max(1, SDL_GetNumLogicalCPUCores());
    const int ram_gb = std::max(1, SDL_GetSystemRAM() / 1024);
    return std::max(1, std::min(cores, ram_gb / 2));
}

std::string default_root() {
#ifdef _WIN32
    return "C:/DaytonaReborn";
#else
    return join(env_or("HOME", "."), "DaytonaReborn");
#endif
}

std::string identify_rom(const std::string &path, std::string &problem) {
    problem.clear();
    try {
        std::string first_problem;
        for (const char *set : {"daytona", "daytona93"}) {
            const auto checks = rt::check_rom_set(path, set);
            bool ok = !checks.empty();
            for (const auto &c : checks)
                if (!c.ok) {
                    ok = false;
                    if (first_problem.empty() && !std::strcmp(set, "daytona")) first_problem = c.file + ": " + c.problem;
                }
            if (ok) return set;
        }
        problem = first_problem;
    } catch (const std::exception &e) {
        problem = e.what();
    }
    return {};
}

} // namespace builder
