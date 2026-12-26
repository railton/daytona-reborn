#include "app/server_picker.h"
#include "app/i18n_mark.h"
#include "app/online.h"
#include "app/relay_link.h"
#include "servers_builtin.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <fstream>
#include <iterator>

namespace app {

namespace {
constexpr uint64_t kFetchEvery = 15 * 60000, kPingEvery = 60000; // ms
// the list's names in the interface's language, when it has them (another name is shown as it is)
[[maybe_unused]] constexpr const char *kNames[] = {TXN("Brazil"), TXN("Europe"), TXN("North America"), TXN("Asia")};
std::string kept_path() { return Config::pref_dir() + "servers.json"; }
} // namespace

ServerPicker::ServerPicker() = default;
ServerPicker::~ServerPicker() = default;

void ServerPicker::load(Config &cfg) {
    std::ifstream f(kept_path(), std::ios::binary);
    const std::string kept{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    auto list = servers::parse(kept);
    if (!list) list = servers::parse(kBuiltinServers);
    if (list) use(cfg, *list);
}

void ServerPicker::use(Config &cfg, const std::vector<servers::Server> &list) {
    std::vector<Entry> entries;
    for (const auto &s : list) {
        Entry e;
        for (auto &old : entries_)
            if (old.server.address == s.address) e = std::move(old), old.server.address.clear();
        e.server = s;
        if (e.state == State::None) next_ping_ = 0; // a new one: asked now
        entries.push_back(std::move(e));
    }
    entries_ = std::move(entries);
    const auto now = servers::follow(list, {cfg.online_server_name, cfg.online_server});
    if (now.name == cfg.online_server_name && now.address == cfg.online_server) return;
    cfg.online_server_name = now.name;
    cfg.online_server = now.address;
    cfg.save();
}

void ServerPicker::poll(Config &cfg, const std::string &url) {
    const uint64_t now = SDL_GetTicks();
    if (!url.empty() && now >= next_fetch_ && fetch_.start(url)) next_fetch_ = now + kFetchEvery;
    if (const auto answer = fetch_.take()) {
        const auto list = answer->ok ? servers::parse(answer->text) : std::nullopt;
        if (list) {
            SDL_Log("Server list: %d servers", int(list->size()));
            std::ofstream(kept_path(), std::ios::binary | std::ios::trunc) << answer->text;
            use(cfg, *list);
        } else {
            SDL_Log("Server list: %s; the last one is used", answer->ok ? "not a list" : answer->error.c_str());
        }
    }
    if (now >= next_ping_) {
        next_ping_ = now + kPingEvery;
        for (auto &e : entries_) {
            if (e.link) continue;
            online::Hello info; // no name, no password: only the time it takes
            info.op = online::Hello::Op::Info;
            e.link = std::make_unique<RelayLink>(e.server.address, info);
            e.started = now;
            if (e.state == State::None) e.state = State::Testing;
        }
    }
    bool waiting = false;
    for (auto &e : entries_) {
        if (!e.link) continue;
        e.link->poll();
        const auto st = e.link->state();
        if (st == RelayLink::State::Info || st == RelayLink::State::Failed) {
            const bool ok = st == RelayLink::State::Info;
            e.state = ok ? State::Ok : State::Failed;
            e.ms = ok ? int((now - e.started) / 2) : -1; // the connection and the answer: two round trips
            e.link.reset();
        } else if (now - e.started < 2000) {
            waiting = true; // the fastest is known without the slow ones
        }
    }
    if (choosing(cfg) && !waiting) {
        std::vector<int> ms;
        for (const auto &e : entries_) ms.push_back(e.state == State::Ok ? e.ms : -1);
        if (const int best = servers::fastest(ms); best >= 0) pick(cfg, size_t(best));
    }
}

void ServerPicker::pick(Config &cfg, size_t i) {
    if (i >= entries_.size()) return;
    own_ = false;
    cfg.online_server_name = entries_[i].server.name;
    cfg.online_server = entries_[i].server.address;
    cfg.save();
}

void ServerPicker::type_own(Config &cfg) {
    own_ = true;
    typed(cfg, cfg.online_server_own);
}

void ServerPicker::typed(Config &cfg, const std::string &address) {
    own_ = true; // the field emptied: still the player's own
    cfg.online_server_name.clear();
    cfg.online_server = cfg.online_server_own = address;
    cfg.save();
}

bool ServerPicker::own(const Config &cfg) const {
    return entries_.empty() || own_ || (cfg.online_server_name.empty() && !cfg.online_server.empty());
}

bool ServerPicker::failed() const {
    return std::all_of(entries_.begin(), entries_.end(), [](const Entry &e) { return e.state == State::Failed; });
}

std::string ServerPicker::label(const std::string &address) const {
    for (const auto &e : entries_)
        if (e.server.address == address) return e.server.name;
    return address;
}

void ServerPicker::example(Config &cfg) {
    int ms = 32;
    for (auto &e : entries_) e.state = State::Ok, e.ms = ms, ms += 196;
    if (!entries_.empty()) {
        cfg.online_server_name = entries_[0].server.name;
        cfg.online_server = entries_[0].server.address;
    }
}

} // namespace app
