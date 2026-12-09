// What the Daytona Builder downloads, each pinned by version, size and
// SHA-256, from its official site: the compilers and build tools for the
// PC game, and for Android the JDK, the SDK's command-line tools and
// Gradle (the SDK's own packages come through its sdkmanager). Nothing is
// installed on the system: everything goes under the builder's folder.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace builder {

struct Tool {
    const char *id;      // its folder under tools/: "cmake-4.5.1"
    const char *name;    // shown: "CMake 4.5.1"
    const char *url;
    const char *sha256;
    int64_t size;        // bytes, for the progress bar
    const char *inner;   // the folder the archive holds it in ("" if none)
};

// Windows: llvm-mingw (Clang), CMake, Ninja. Linux: Zig (Clang with its own
// C and C++ libraries), CMake, Ninja.
const std::vector<Tool> &host_tools();
// The JDK, the Android SDK command-line tools, Gradle.
const std::vector<Tool> &android_tools();

// The Android SDK packages the Gradle project needs
// (platform/mobile/android/app/build.gradle; docker/android-build pins the same).
const std::vector<std::string> &android_packages();

const Tool *find_tool(const std::vector<Tool> &tools, const char *id);

// The archive's file name in the download cache (from its URL).
std::string archive_name(const Tool &t);

} // namespace builder
