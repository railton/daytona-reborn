// Reading the build tools' output for the Daytona Builder's screen: Ninja's
// "[n/N]", a percentage, adb's device list. Header-only, unit-tested
// (tests/test_builder.cpp).
#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace builder {

// Ninja's progress prefix "[412/803] Building CXX object ...".
inline bool ninja_progress(const std::string &line, int &done, int &total) {
    if (line.size() < 5 || line[0] != '[') return false;
    char *end = nullptr;
    const long d = std::strtol(line.c_str() + 1, &end, 10);
    if (!end || *end != '/') return false;
    const long t = std::strtol(end + 1, &end, 10);
    if (!end || *end != ']' || t <= 0 || d < 0 || d > t) return false;
    done = (int)d, total = (int)t;
    return true;
}

// The last "NN%" on a line (sdkmanager's "[===    ] 45% Downloading ..."), or -1.
inline int percent(const std::string &line) {
    int found = -1;
    for (size_t i = line.find('%'); i != std::string::npos; i = line.find('%', i + 1)) {
        size_t s = i;
        while (s > 0 && line[s - 1] >= '0' && line[s - 1] <= '9') --s;
        if (s == i) continue;
        const int v = std::atoi(line.c_str() + s);
        if (v >= 0 && v <= 100) found = v;
    }
    return found;
}

// "120 / 250 MB"
inline std::string megabytes(long long have, long long total) {
    char b[64];
    if (total > 0) std::snprintf(b, sizeof b, "%lld / %lld MB", have >> 20, total >> 20);
    else std::snprintf(b, sizeof b, "%lld MB", have >> 20);
    return b;
}

// `adb devices`: each phone's serial and state ("device": ready,
// "unauthorized": its "Allow USB debugging?" not answered yet, "no
// permissions" on Linux without the udev rule, "offline").
struct Phone {
    std::string serial, state;
};
// The phones in `adb devices` output: only the lines after its "List of
// devices attached" header, each "SERIAL<tab>STATE" (the server's own
// messages, "* daemon started", "ADB server didn't ACK", are not phones).
inline std::vector<Phone> adb_devices(const std::string &output) {
    std::vector<Phone> out;
    size_t start = 0;
    bool listing = false;
    while (start < output.size()) {
        size_t end = output.find('\n', start);
        if (end == std::string::npos) end = output.size();
        std::string line = output.substr(start, end - start);
        start = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.rfind("List of devices", 0) == 0) {
            listing = true;
            continue;
        }
        if (!listing || line.empty() || line[0] == '*') continue;
        const size_t tab = line.find('\t');
        if (tab == std::string::npos || tab == 0) continue;
        const size_t state = line.find_first_not_of("\t ", tab);
        if (state == std::string::npos) continue;
        Phone p{line.substr(0, tab), line.substr(state)};
        // "no permissions (user in plugdev group; ...)": keep the words that tell
        if (p.state.rfind("no permissions", 0) == 0) p.state = "no permissions";
        out.push_back(p);
    }
    return out;
}

} // namespace builder
