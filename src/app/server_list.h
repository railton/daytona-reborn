// The Online mode's servers: servers.json at the root of the project's
// GitHub repository, read by every game, so a server is added or moved by
// editing that file alone. No network here (app/server_picker.h), so all of
// it is unit-tested (tests/test_server_list.cpp).
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace app::servers {

struct Server {
    std::string name;    // "Brazil": what the player picks, and what is saved
    std::string address; // host:port (online::normalize_server)
};
constexpr size_t kMaxServers = 8, kMaxName = 24;

// {"servers": [{"name": "...", "address": "host[:port]"}, ...]}; other
// fields are ignored. An entry with no usable name or address, or a name
// already there, is left out; past kMaxServers, the rest too. nullopt: not
// such a list. An empty one is a list: no server.
std::optional<std::vector<Server>> parse(std::string_view json);

// The list's file in a GitHub repository (owner/name).
std::string url(std::string_view repo);

// The saved server, after the list was read. name: the one picked ("" for an
// address the player typed); address: where it is.
struct Saved {
    std::string name, address;
};
// A picked server follows the list (its address of now); gone from it,
// nothing is saved (the fastest is picked again). A typed address that is
// one of the list's becomes that server.
Saved follow(const std::vector<Server> &list, const Saved &saved);

// The list's entry with the lowest latency (ms, -1: no answer); -1: none.
int fastest(const std::vector<int> &latency_ms);

} // namespace app::servers
