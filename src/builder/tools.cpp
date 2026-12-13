#include "builder/tools.h"

#include <cstring>

namespace builder {

// Update a URL together with its SHA-256 and size. The Windows tools are
// those of scripts/windows-build.ps1, the macOS ones those of
// scripts/macos-build.sh (the compiler there is Apple's command line tools,
// installed by macOS itself: step_tools); the Android ones those of
// docker/android-build/Dockerfile (plus the JDK, Eclipse Temurin).
const std::vector<Tool> &host_tools() {
#ifdef _WIN32
    static const std::vector<Tool> tools = {
        {"llvm-mingw-20261117", "llvm-mingw 20261117 (Clang)",
         "https://github.com/mstorsjo/llvm-mingw/releases/download/20261117/llvm-mingw-20261117-ucrt-x86_64.zip",
         "4d002e330a0f703625aa5ccbc37e96f8f824413e163bfc7336774aabd2c3a412", 191082415, "llvm-mingw-20261117-ucrt-x86_64"},
        {"cmake-4.5.1", "CMake 4.5.1", "https://github.com/Kitware/CMake/releases/download/v4.5.1/cmake-4.5.1-windows-x86_64.zip",
         "bfe6eadb245dc8213e0d3feea316b520cb2aae92f5667ffd76059ba6b05c430c", 56581138, "cmake-4.5.1-windows-x86_64"},
        {"ninja-1.13.2", "Ninja 1.13.2", "https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip",
         "07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65", 291570, ""},
    };
#elif defined(__APPLE__)
    static const std::vector<Tool> tools = {
        {"cmake-4.5.1", "CMake 4.5.1", "https://github.com/Kitware/CMake/releases/download/v4.5.1/cmake-4.5.1-macos-universal.tar.gz",
         "e1fb288543e4eb2a410e385ecebc64323bda51f0205782f2b094ccd5d572ca2d", 92792874, "cmake-4.5.1-macos-universal"},
        {"ninja-1.13.2", "Ninja 1.13.2", "https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-mac.zip",
         "c99048673aa765960a99cf10c6ddb9f1fad506099ff0a0e137ad8960a88f321b", 314051, ""},
    };
#else
    static const std::vector<Tool> tools = {
        {"zig-0.17.1", "Zig 0.17.1 (Clang)", "https://ziglang.org/download/0.17.1/zig-x86_64-linux-0.17.1.tar.xz",
         "3581863e3cbcfd0fce0efc682ce7e9e93da96668a977791d356a26d2a7e9b17a", 57411036, "zig-x86_64-linux-0.17.1"},
        {"cmake-4.5.1", "CMake 4.5.1", "https://github.com/Kitware/CMake/releases/download/v4.5.1/cmake-4.5.1-linux-x86_64.tar.gz",
         "83b71181fb62b4fe8f26067a9321448572e7a43bd04ff6c7f54a24c33698f16d", 67009694, "cmake-4.5.1-linux-x86_64"},
        {"ninja-1.13.2", "Ninja 1.13.2", "https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-linux.zip",
         "5749cbc4e668273514150a80e387a957f933c6ed3f5f11e03fb30955e2bbead6", 134040, ""},
    };
#endif
    return tools;
}

const std::vector<Tool> &android_tools() {
#ifdef __APPLE__
    static const std::vector<Tool> none; // the APK is made on Windows or Linux (android_supported)
    return none;
#else
#ifdef _WIN32
    static const std::vector<Tool> tools = {
        {"jdk-17.0.21.1", "Java 17 (Eclipse Temurin)",
         "https://github.com/adoptium/temurin17-binaries/releases/download/jdk-17.0.21.1%2B2/OpenJDK17U-jdk_x64_windows_hotspot_17.0.21.1_2.zip",
         "eafba0944f777abdc74d5aad16049c9b5a1275b6ce99e2939ba9f7f3e6f08c87", 191150540, "jdk-17.0.21.1+2"},
        {"cmdline-tools-15859902", "Android SDK command-line tools",
         "https://dl.google.com/android/repository/commandlinetools-win-15859902_latest.zip",
         "90ae805d20434428bffcb699c290860f19bb5f66a67e6b330067e3de801fb04a", 155655386, "cmdline-tools"},
#else
    static const std::vector<Tool> tools = {
        {"jdk-17.0.21.1", "Java 17 (Eclipse Temurin)",
         "https://github.com/adoptium/temurin17-binaries/releases/download/jdk-17.0.21.1%2B2/OpenJDK17U-jdk_x64_linux_hotspot_17.0.21.1_2.tar.gz",
         "0b0ac5eab6db6abaec68c9913bcddb31321e5da411c45073d520d9c125e6f7b4", 193630735, "jdk-17.0.21.1+2"},
        {"cmdline-tools-15859902", "Android SDK command-line tools",
         "https://dl.google.com/android/repository/commandlinetools-linux-15859902_latest.zip",
         "4e4c464f145a7512b57d088ac6c278c03c9eea610886b35a5e0804e74eedf583", 181833628, "cmdline-tools"},
#endif
        {"gradle-9.1.0", "Gradle 9.1.0", "https://services.gradle.org/distributions/gradle-9.1.0-bin.zip",
         "a17ddd85a26b6a7f5ddb71ff8b05fc5104c0202c6e64782429790c933686c806", 134528013, "gradle-9.1.0"},
    };
    return tools;
#endif
}

const std::vector<std::string> &android_packages() {
    static const std::vector<std::string> p = {"platforms;android-36", "build-tools;36.0.0", "ndk;28.2.13676358",
                                               "cmake;3.31.6", "platform-tools"};
    return p;
}

const Tool *find_tool(const std::vector<Tool> &tools, const char *id) {
    for (const Tool &t : tools)
        if (!std::strncmp(t.id, id, std::strlen(id))) return &t;
    return nullptr;
}

std::string archive_name(const Tool &t) {
    std::string url = t.url;
    const size_t slash = url.rfind('/');
    std::string name = slash == std::string::npos ? url : url.substr(slash + 1);
    for (size_t p; (p = name.find("%2B")) != std::string::npos;) name.replace(p, 3, "+");
    return name;
}

} // namespace builder
