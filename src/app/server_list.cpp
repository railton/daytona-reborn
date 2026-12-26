#include "app/server_list.h"
#include "app/json_reader.h"
#include "app/online.h"

#include <algorithm>

namespace app::servers {

namespace {

using json::Json;

// What a name may hold: any text but control characters.
bool shown(const std::string &text) {
    return !text.empty() && text.size() <= kMaxName && text.front() != ' ' &&
           std::none_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7f; });
}

bool take(Json &j, char c) {
    j.ws();
    if (j.i >= j.s.size() || j.s[j.i] != c) return false;
    ++j.i;
    return true;
}

// An object at j: each key goes to field(key), which reads its value.
template <class Field> bool object(Json &j, Field field) {
    if (!take(j, '{')) return false;
    if (take(j, '}')) return true;
    std::string key;
    do {
        j.ws();
        if (!j.string(key) || !take(j, ':')) return false;
        j.ws();
        if (!field(key)) return false;
    } while (take(j, ','));
    return take(j, '}');
}

bool text_or_skip(Json &j, std::string &out) {
    return j.i < j.s.size() && j.s[j.i] == '"' ? j.string(out) : j.skip();
}

} // namespace

std::optional<std::vector<Server>> parse(std::string_view text) {
    Json j{text};
    std::vector<Server> list;
    bool found = false;
    const auto entry = [&] {
        Server s;
        if (!object(j, [&](const std::string &key) {
                return key == "name" ? text_or_skip(j, s.name) : key == "address" ? text_or_skip(j, s.address) : j.skip();
            }))
            return false;
        const auto address = online::normalize_server(s.address);
        const bool known = std::any_of(list.begin(), list.end(), [&](const Server &o) { return o.name == s.name; });
        if (shown(s.name) && address && !known && list.size() < kMaxServers) list.push_back({s.name, *address});
        return true;
    };
    const bool ok = object(j, [&](const std::string &key) {
        if (key != "servers") return j.skip();
        if (found || !take(j, '[')) return false;
        found = true;
        if (take(j, ']')) return true;
        do {
            if (!entry()) return false;
        } while (take(j, ','));
        return take(j, ']');
    });
    j.ws();
    if (!ok || !found || j.i != text.size()) return std::nullopt;
    return list;
}

std::string url(std::string_view repo) {
    return "https://raw.githubusercontent.com/" + std::string(repo) + "/main/servers.json";
}

Saved follow(const std::vector<Server> &list, const Saved &saved) {
    if (!saved.name.empty()) {
        for (const auto &s : list)
            if (s.name == saved.name) return {s.name, s.address};
        return {};
    }
    if (const auto typed = online::normalize_server(saved.address))
        for (const auto &s : list)
            if (s.address == *typed) return {s.name, s.address};
    return saved;
}

int fastest(const std::vector<int> &latency_ms) {
    int best = -1;
    for (size_t i = 0; i < latency_ms.size(); ++i)
        if (latency_ms[i] >= 0 && (best < 0 || latency_ms[i] < latency_ms[size_t(best)])) best = int(i);
    return best;
}

} // namespace app::servers
