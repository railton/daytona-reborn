// The Online mode's server list at work: read from GitHub (the last one kept
// in the settings folder, else the one built in), each server's latency
// asked while the Online mode is on screen, and the one to play on: the
// player's pick, else the fastest. An address the player types stands beside
// the list ("Other").
#pragma once

#include "app/config.h"
#include "app/server_list.h"
#include "app/web_fetch.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace app {

class RelayLink;

class ServerPicker {
public:
    enum class State { None, Testing, Ok, Failed };
    struct Entry {
        servers::Server server;
        State state = State::None;
        int ms = -1; // round trip, when Ok
        std::unique_ptr<RelayLink> link; // its question (op=info) on its way
        uint64_t started = 0;
    };
    ServerPicker();
    ~ServerPicker();
    // The kept list, else the built-in one; the saved server follows it.
    void load(Config &cfg);
    // Each frame the Online mode is on screen, out of a room: the list read
    // (url "": never), the latencies, the fastest picked when none is saved.
    void poll(Config &cfg, const std::string &url);
    void stop() { fetch_.stop(); }
    const std::vector<Entry> &entries() const { return entries_; }
    void pick(Config &cfg, size_t i);
    // "Other": the address the player types, the last one typed to start with.
    void type_own(Config &cfg);
    void typed(Config &cfg, const std::string &address);
    // The player's own address is in use, or being typed (or there is no list).
    bool own(const Config &cfg) const;
    // No server yet: the list's are being asked; failed(): none answered.
    bool choosing(const Config &cfg) const { return !own(cfg) && cfg.online_server.empty(); }
    bool failed() const;
    // What the player reads for host:port: the list's name, else itself.
    std::string label(const std::string &address) const;
    // Diagnostics (a capture): as if the servers had answered, the first picked.
    void example(Config &cfg);

private:
    void use(Config &cfg, const std::vector<servers::Server> &list);
    std::vector<Entry> entries_;
    WebFetch fetch_;
    uint64_t next_fetch_ = 0, next_ping_ = 0; // SDL ticks
    bool own_ = false; // "Other" chosen, its address still empty
};

} // namespace app
