#include "app/report.h"
#include "app/config.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <fstream>
#include <iterator>

namespace app::report {

std::string log_file() { // as the system writes a path: no "build-daytona/../"
    const auto path = std::filesystem::u8path(Config::logs_dir() + Config::log_name() + ".log").lexically_normal().make_preferred().u8string();
    return {path.begin(), path.end()};
}
std::string previous_log_name() { return Config::log_name() + ".1.log"; }

bool open_issue() {
    const std::string repo = DAYTONA_UPDATE_REPO;
    if (repo.empty()) return false;
    const std::string url = "https://github.com/" + repo + "/issues/new";
    if (SDL_OpenURL(url.c_str())) return true;
    SDL_Log("Could not open %s: %s", url.c_str(), SDL_GetError());
    return false;
}

bool open_logs_folder() {
    const std::string folder = Config::logs_dir();
    std::string url = "file://";
    if (!folder.empty() && folder[0] != '/') url += "/"; // Windows: file:///C:/...
    for (const char c : folder) url += c == '\\' ? '/' : c;
    return SDL_OpenURL(url.c_str());
}

std::string tail(std::string text, size_t most) {
    if (text.size() <= most) return text;
    text.erase(0, text.size() - most);
    const size_t line = text.find('\n');
    return line == std::string::npos ? text : text.substr(line + 1);
}

bool copy_logs() {
    constexpr size_t kMost = 30000; // each: an issue's text holds 65536 characters
    std::string out;
    for (const std::string &name : {previous_log_name(), Config::log_name() + ".log"}) {
        std::ifstream f(std::filesystem::u8path(Config::logs_dir() + name), std::ios::binary);
        if (!f) continue;
        out += "--- " + name + "\n" + tail({std::istreambuf_iterator<char>(f), {}}, kMost) + "\n";
    }
    return !out.empty() && SDL_SetClipboardText(out.c_str());
}

} // namespace app::report
