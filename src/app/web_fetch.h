// One HTTPS GET in a background thread, its answer kept as text: the update
// check's (app/update_check.h) and the server list's (app/server_list.h).
// The system's curl, run with SDL_CreateProcessWithProperties; on Android,
// which has none an app can count on, Java's own client (MainActivity.fetch).
// One request per start(); take() hands its result to the main thread once.
#pragma once

#include <SDL3/SDL.h>

#include <atomic>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace app {

class WebFetch {
public:
    struct Result {
        bool ok = false;   // an answer
        std::string text;  // when ok
        std::string error; // English, for the log, when not ok
    };
    ~WebFetch() { stop(); }
    // A request still running stopped (curl killed), its thread joined: at
    // exit, before SDL_Quit.
    void stop();
    // GET url (https only) in the background; false while one runs.
    bool start(const std::string &url);
    bool busy() const { return busy_; }
    // The finished request's result, once.
    std::optional<Result> take();

private:
    void run(std::string url);
    std::thread worker_;
    std::atomic<bool> busy_{false}, cancel_{false};
    std::mutex mutex_;
    std::optional<Result> result_;
    SDL_Process *process_ = nullptr; // under mutex_: killed when the game quits mid-request
};

} // namespace app
