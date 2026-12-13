// The Daytona Builder's recipe: the steps from the player's ROM set to the
// game in a folder (and, for Android, an APK), the same ones
// scripts/recompile.py and scripts/docker-build-android.sh take, without
// Python, git or Docker. Everything lives under one folder (Layout).
#pragma once

#include "builder/job.h"

#include <cstdint>
#include <string>

namespace builder {

struct Plan {
    std::string root;        // the builder's folder (tools, source, build, the game)
    std::string rom;         // the player's ROM set (MAME's "daytona", .zip or .7z)
    std::string source_dir;  // a source folder used as it is (development), else:
    std::string source_pack; // the sources as a .tar.xz: a file, or the builder itself
    int64_t pack_offset = 0, pack_size = -1; // where in that file (-1: all of it)
    std::string version, commit; // the game's, shown in it; the pack's identity
    bool pc = true;          // the game for this computer
    bool android = false;    // the APK
    bool bundle = true;      // the ROM set, cars and textures inside the APK
    bool android_license = false; // the Android SDK licence, accepted on screen
    int jobs = 4;            // compilers at once
};

struct Layout {
    std::string root, tools, downloads, source, build, gen, game_dir, game_exe, android, sdk, apk_dir, apk, logs;
};

Layout layout(const Plan &plan);
// Fills the job with the plan's steps.
void add_steps(Job &job, const Plan &plan);

// Whether this system's builder makes the APK: Windows and Linux; macOS not
// yet (its Java, Android tools and NDK are not pinned).
#ifdef __APPLE__
constexpr bool android_supported() { return false; }
#else
constexpr bool android_supported() { return true; }
#endif

// Compilers at once for this machine: one per logical core, at most one
// per 2 GB of memory (one generated file needs about that), at least one.
int default_jobs();

// The folder the builder suggests: C:\DaytonaReborn on Windows (short, no
// accents or spaces from the user's name: the Android NDK breaks on long
// paths), ~/DaytonaReborn on Linux.
std::string default_root();

// What the ROM set is: "daytona" (Revision A, the one the builder makes),
// "daytona93" (Deluxe '93), or "" with `problem` (English) naming the
// first missing or wrong file.
std::string identify_rom(const std::string &path, std::string &problem);

// The source's identity: the version, the commit and the pack's SHA-256 (the
// file holding it: the builder itself on Windows), so two builders of one
// commit with changes differ too.
std::string source_id(const Plan &plan);

// What a finished build left in the builder's folder (<root>/.builder-installed,
// written when the game or the APK is in place): the builder that made it.
// A builder with another source_id offers to update it.
struct Installed {
    std::string version, commit, id;
};
bool read_installed(const std::string &root, Installed &out); // false: nothing built there

} // namespace builder
