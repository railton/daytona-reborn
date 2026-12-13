// The Daytona Builder's pieces that need no network or ROM set: SHA-256,
// Windows argument quoting, the output parsing (Ninja, percentages, adb),
// its settings file, the source pack's trailer, the folder layout, and
// running a program (output, exit code, Cancel, environment).
#include "builder/desktop.h"
#include "builder/fsutil.h"
#include "builder/parse.h"
#include "builder/proc.h"
#include "builder/sha256.h"
#include "builder/steps.h"
#include "builder/tools.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

int main() {
    using namespace builder;
    // FIPS 180-4 examples
    CHECK(sha256_hex("", 0) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256_hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    {
        const std::string two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
        CHECK(sha256_hex(two.data(), two.size()) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
        Sha256 s; // a million 'a', fed in uneven pieces
        const std::string a(1000, 'a');
        for (int i = 0; i < 1000; ++i) s.update(a.data(), 1000);
        CHECK(s.hex() == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    }

    // CommandLineToArgvW's rules
    CHECK(quote_windows_arg("plain") == "plain");
    CHECK(quote_windows_arg("") == "\"\"");
    CHECK(quote_windows_arg("C:/Program Files/x") == "\"C:/Program Files/x\"");
    CHECK(quote_windows_arg("a\"b") == "\"a\\\"b\"");
    CHECK(quote_windows_arg("dir with space\\") == "\"dir with space\\\\\"");
    CHECK(quote_windows_arg("platforms;android-36") == "platforms;android-36");

    {
        LineSplitter split;
        std::vector<std::string> lines;
        auto emit = [&](const std::string &l) { lines.push_back(l); };
        const char chunk[] = "one\r\ntw";
        split.feed(chunk, sizeof chunk - 1, emit);
        const char rest[] = "o\n 10%\r 20%\rlast";
        split.feed(rest, sizeof rest - 1, emit);
        split.finish(emit);
        CHECK(lines.size() == 5);
        CHECK(lines[0] == "one" && lines[1] == "two" && lines[2] == " 10%" && lines[3] == " 20%" && lines[4] == "last");
    }

    int done = 0, total = 0;
    CHECK(ninja_progress("[412/803] Building CXX object x.o", done, total) && done == 412 && total == 803);
    CHECK(!ninja_progress("[build] nothing", done, total));
    CHECK(!ninja_progress("[5/3] wrong", done, total));
    CHECK(!ninja_progress("x [1/2]", done, total));
    CHECK(percent("[=====      ] 45% Downloading x") == 45);
    CHECK(percent("no number % here") == -1);
    CHECK(percent("10% then 100%") == 100);
    CHECK(megabytes(120ll << 20, 250ll << 20) == "120 / 250 MB");

    {
        const auto phones = adb_devices("* daemon started successfully\nList of devices attached\nRQCW701Q29F\tdevice\n"
                                        "R58N\tunauthorized\r\n0123\tno permissions (missing udev rules?); see [http://x]\n\n");
        CHECK(phones.size() == 3);
        CHECK(phones[0].serial == "RQCW701Q29F" && phones[0].state == "device");
        CHECK(phones[1].state == "unauthorized");
        CHECK(phones[2].state == "no permissions");
        CHECK(adb_devices("List of devices attached\n\n").empty());
        CHECK(adb_devices("* daemon not running; starting now at tcp:5037\nADB server didn't ACK\n* failed to start daemon\n"
                          "error: cannot connect to daemon\n").empty());
    }

    {
        const auto v = Settings::parse("# c\nrom=C:/x y/daytona.zip\r\npc=1\nbad line\nandroid=0\n");
        CHECK(v.size() == 3 && v.at("rom") == "C:/x y/daytona.zip" && v.at("pc") == "1");
        CHECK(Settings::parse(Settings::format(v)) == v);
    }

    {
        unsigned char t[32] = {'D', 'T', 'N', 'S', 'R', 'C', '0', '1'};
        const uint64_t offset = 5000000, size = 123456;
        for (int i = 0; i < 8; ++i) t[8 + i] = uint8_t(offset >> (8 * i)), t[16 + i] = uint8_t(size >> (8 * i));
        std::copy(t, t + 8, t + 24);
        int64_t o = 0, s = 0;
        CHECK(read_trailer(t, (int64_t)(offset + size + 32), o, s) && o == 5000000 && s == 123456);
        CHECK(!read_trailer(t, (int64_t)(offset + size + 33), o, s)); // not at the end of this file
        t[0] = 'X';
        CHECK(!read_trailer(t, (int64_t)(offset + size + 32), o, s));
    }

    {
        Plan p;
        p.root = "/r";
        p.version = "0.29.0";
        const Layout l = layout(p);
        CHECK(l.source == "/r/source" && l.gen == "/r/build/gen" && l.apk == "/r/Android/Daytona-0.29.0.apk");
        p.source_dir = "/src";
        CHECK(layout(p).source == "/src");
        CHECK(default_jobs() >= 1);
#ifdef _WIN32
        // a folder picked in Windows' dialog: CMake must get no "C:\D" escape
        p.root = "C:\\Daytona Reborn\\x";
        CHECK(layout(p).tools == "C:/Daytona Reborn/x/tools");
        CHECK(forward_slashes("a\\b/c") == "a/b/c");
#else
        CHECK(forward_slashes("a\\b") == "a\\b"); // a backslash is a file name's character here
#endif
    }
    { // what an earlier build left: read back; another pack is another source
        const std::string dir = std::filesystem::temp_directory_path().string() + "/builder-test-" + std::to_string(std::rand());
        std::filesystem::create_directories(dir);
        Installed got;
        CHECK(!read_installed(dir, got));
        CHECK(write_text(dir + "/.builder-installed", "version=0.28.0\ncommit=a92a1b1\nid=0.28.0+a92a1b1+ab\n"));
        CHECK(read_installed(dir, got) && got.version == "0.28.0" && got.commit == "a92a1b1" && got.id == "0.28.0+a92a1b1+ab");
        Plan p;
        p.version = "0.28.0";
        p.commit = "a92a1b1+changes";
        p.source_pack = dir + "/pack";
        CHECK(write_text(p.source_pack, "one"));
        const std::string one = source_id(p);
        CHECK(write_text(p.source_pack, "two"));
        CHECK(one != source_id(p) && one.rfind("0.28.0+a92a1b1+changes+", 0) == 0);
        std::filesystem::remove_all(dir);
    }
    for (const auto *list : {&host_tools(), &android_tools()})
        for (const Tool &t : *list) {
            CHECK(std::string(t.sha256).size() == 64 && t.size > 0);
            CHECK(std::string(t.url).rfind("https://", 0) == 0);
        }
    CHECK(find_tool(host_tools(), "cmake") && find_tool(host_tools(), "ninja"));
    if (android_supported()) // macOS: no Android tools yet
        CHECK(archive_name(*find_tool(android_tools(), "jdk")).find("%2B") == std::string::npos);
    else
        CHECK(android_tools().empty());
    {
        std::string problem;
        CHECK(identify_rom("/no/such/daytona.zip", problem).empty() && !problem.empty());
    }

#ifndef _WIN32
    {
        std::atomic<bool> cancel{false};
        std::vector<std::string> lines;
        Command c;
        c.args = {"sh", "-c", "echo out; echo err 1>&2; printf 'x\\ry'; echo \"[$DTN_TEST]\"; read a; echo \"in:$a\"; exit 3"};
        c.env = {{"DTN_TEST", "set"}};
        c.input = "hello\n";
        int ticks = 0;
        c.tick = [&] { ++ticks; };
        const int code = run(c, [&](const std::string &l) { lines.push_back(l); }, cancel);
        CHECK(code == 3);
        CHECK(lines.size() == 5);
        CHECK(lines[0] == "out" && lines[1] == "err" && lines[2] == "x" && lines[3] == "y[set]" && lines[4] == "in:hello");

        std::string error;
        Command missing;
        missing.args = {"/no/such/program"};
        CHECK(run(missing, [](const std::string &) {}, cancel, &error) == kNotStarted && !error.empty());

        // Cancel stops the whole group: the shell and the sleep it started
        Command slow;
        slow.args = {"sh", "-c", "sleep 30 & sleep 30; echo never"};
        std::thread stop([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            cancel = true;
        });
        const auto t0 = std::chrono::steady_clock::now();
        lines.clear();
        CHECK(run(slow, [&](const std::string &l) { lines.push_back(l); }, cancel) == kCancelled);
        stop.join();
        CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(10));
        CHECK(lines.empty());
        CHECK(!find_on_path("sh").empty() && find_on_path("no-such-program-x").empty());
    }
#endif
    std::puts("builder ok");
    return 0;
}
