#include "app/relay_link.h"
#include "app/i18n_mark.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX // windows.h's min and max macros break std::min and std::max (MSVC, clang-cl)
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using native_socket = SOCKET;
namespace {
int last_error() { return WSAGetLastError(); }
bool would_block(int e) { return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS || e == WSAEALREADY; }
void close_socket(long long s) { closesocket(native_socket(s)); }
bool set_nonblocking(long long s, bool on) {
    u_long v = on ? 1 : 0;
    return ioctlsocket(native_socket(s), FIONBIO, &v) == 0;
}
struct WsaInit {
    WsaInit() { WSADATA d; WSAStartup(MAKEWORD(2, 2), &d); }
    ~WsaInit() { WSACleanup(); }
};
void net_init() { static WsaInit init; }
constexpr int kNoSignal = 0;
bool valid(native_socket s) { return s != INVALID_SOCKET; }
} // namespace
#else
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
using native_socket = int;
namespace {
int last_error() { return errno; }
bool would_block(int e) { return e == EAGAIN || e == EWOULDBLOCK || e == EINPROGRESS || e == EALREADY; }
void close_socket(long long s) { ::close(native_socket(s)); }
bool set_nonblocking(long long s, bool on) {
    const int flags = fcntl(native_socket(s), F_GETFL, 0);
    return flags >= 0 && fcntl(native_socket(s), F_SETFL, on ? flags | O_NONBLOCK : flags & ~O_NONBLOCK) == 0;
}
void net_init() {}
#ifdef MSG_NOSIGNAL
constexpr int kNoSignal = MSG_NOSIGNAL;
#else
constexpr int kNoSignal = 0;
#endif
bool valid(native_socket s) { return s >= 0; }
} // namespace
#endif

namespace app {

namespace {
constexpr uint64_t kPingMs = 5000, kTimeoutMs = 30000, kConnectTimeoutMs = 10000;
constexpr size_t kMaxQueued = 4 << 20; // bytes waiting either way before giving up
// Numbered messages kept while an earlier one is missing: about 4 s of a race's (115 a second). A far
// server's TCP can stall that long after a loss; with 64 (half a second) everything UDP brought meanwhile
// was thrown away and had to come by TCP too.
constexpr size_t kMaxEarly = 1024;

// A refusal from the server: "code\ntext". The player reads this game's own
// text for the code, in their language; the server's text only for a code
// this version does not know.
std::string server_error(const std::string &payload) {
    const auto nl = payload.find('\n');
    const std::string code = nl == std::string::npos ? std::string() : payload.substr(0, nl);
    const std::string text = nl == std::string::npos ? payload : payload.substr(nl + 1);
    if (code == "not_found") return TXR("This room does not exist: is the code complete? Is its creator still connected?");
    if (code == "exists") return TXR("This room already exists.");
    if (code == "full") return TXR("This room is full.");
    if (code == "password") return TXR("Wrong server password.");
    if (code == "server_full") return TXR("The server is full: try again in a few minutes.");
    if (code == "too_many") return TXR("Too many connections to the server from your address.");
    if (code == "version") {
        const auto who = online::refusal_outdated(payload);
        if (who == online::Outdated::Game)
            return TXR("This server runs a newer version of the Online mode: update your game (git pull, or download the "
                       "source again) and build it again.");
        if (who == online::Outdated::Server)
            return TXR("This server runs an older version of the Online mode: whoever runs it needs to update it.");
        return TXR("This server is not compatible with this version of the game.");
    }
    if (code == "room") return TXR("Invalid room code.");
    if (code == "settings") return TXR("The server refused the room's settings.");
    if (code == "too_many_rooms") return TXR("Too many rooms open from your address.");
    if (code == "slow_down") return TXR("Too many failed attempts: wait a minute and try again.");
    if (code == "idle") return TXR("The room was closed: nobody raced in it for a long time.");
    if (code == "flood") return TXR("Disconnected by the server: your game sent too much data.");
    if (code == "game_version") {
        const auto who = online::refusal_outdated(payload);
        if (who == online::Outdated::Game)
            return TXR("This room was created by a newer version of the game: update yours (git pull, or download the "
                       "source again, and build it again) to join it.");
        if (who == online::Outdated::Room)
            return TXR("This room was created by an older version of the game: its creator needs to update to the latest "
                       "version.");
        return TXR("This room was created by another version of the game: every player needs the same version.");
    }
    return std::string(TXR("The server refused the connection: ")) + text;
}

constexpr double kFrameMs = 1000.0 / 57.524; // the game's frame: the spaced copies' unit

uint64_t now_ms() {
    return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

bool split_host_port(const std::string &s, std::string &host, std::string &port) {
    const auto colon = s.rfind(':');
    if (colon == std::string::npos || colon == 0) return false;
    host = s.substr(0, colon);
    port = s.substr(colon + 1);
    if (host.size() > 2 && host.front() == '[' && host.back() == ']') host = host.substr(1, host.size() - 2);
    return !host.empty() && !port.empty();
}

// Blocking: the name lookup, then each address with a time limit: kConnectTimeoutMs in three tries, each a new
// socket (another source port: a provider spreading flows over its links by port, a connection whose SYNs landed
// on a dead link never got through, from Brazil to Europe); a refusal moves on to the next address at once.
long long connect_to(const std::string &server, std::string &error) {
    std::string host, port;
    if (!split_host_port(server, host, port)) {
        error = TXR("Invalid server address.");
        return -1;
    }
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host.c_str(), port.c_str(), &hints, &res) != 0 || !res) {
        error = std::string(TXR("Server not found: ")) + host;
        return -1;
    }
    error = std::string(TXR("Cannot connect to the server (is it running? is its port open?): ")) + server;
    static constexpr long kTryMs[3] = {3000, 3000, 4000}; // kConnectTimeoutMs in all
    for (addrinfo *a = res; a; a = a->ai_next) {
        for (long try_ms : kTryMs) {
            native_socket s = ::socket(a->ai_family, a->ai_socktype, a->ai_protocol);
            if (!valid(s)) break;
            set_nonblocking(s, true);
            int r = ::connect(s, a->ai_addr, socklen_t(a->ai_addrlen));
            bool timed_out = false;
            if (r != 0 && would_block(last_error())) {
                fd_set w;
                FD_ZERO(&w);
                FD_SET(s, &w);
                timeval tv{};
                tv.tv_sec = decltype(tv.tv_sec)(try_ms / 1000); // the types differ by system (macOS: an int)
                tv.tv_usec = decltype(tv.tv_usec)((try_ms % 1000) * 1000);
                if (::select(int(s + 1), nullptr, &w, nullptr, &tv) > 0) {
                    int err = 0;
                    socklen_t len = sizeof err;
                    getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&err), &len);
                    r = err == 0 ? 0 : -1;
                } else {
                    r = -1;
                    timed_out = true;
                }
            }
            if (r == 0) {
                freeaddrinfo(res);
                int one = 1;
                setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char *>(&one), sizeof one);
#ifdef SO_NOSIGPIPE
                setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
                error.clear();
                return static_cast<long long>(s);
            }
            close_socket(static_cast<long long>(s));
            if (!timed_out) break; // refused: the next address
        }
    }
    freeaddrinfo(res);
    return -1;
}
} // namespace

struct RelayLink::Connect {
    std::mutex mu;
    bool done = false, abandoned = false;
    long long sock = -1;
    std::string error;
};

RelayLink::RelayLink(const std::string &server, const online::Hello &hello)
    : server_(server), room_(hello.room), hello_(online::hello_line(hello)), hello_struct_(hello) {
    // all on by default; each switch, set to 0, turns one off (diagnostics,
    // docs/ONLINE-PROTOCOL.md, "Switches for diagnostics")
    if (const char *v = std::getenv("M2_PROTO_COALESCE")) coalesce_ = *v != '0';
    if (const char *v = std::getenv("M2_PROTO_RECONNECT")) may_reconnect_ = *v != '0';
    if (const char *v = std::getenv("M2_PROTO_UDP_REPEAT")) udp_repeat_ = std::max(0, std::atoi(v));
    if (const char *v = std::getenv("M2_PROTO_UDP_PATHS")) udp_paths_ = std::clamp(std::atoi(v), 1, 3);
    if (const char *v = std::getenv("M2_PROTO_UDP_DUP")) udp_dup_ = std::atoi(v) != 0;
    if (const char *v = std::getenv("M2_PROTO_UDP_PROBE")) probing_ = *v != '0';
    if (const char *v = std::getenv("M2_PROTO_UDP_COPIES")) {
        udp_copies_.clear();
        for (const char *p = v; *p;) {
            const int n = std::atoi(p);
            if (n > 0 && n <= 60 && (udp_copies_.empty() || n > udp_copies_.back())) udp_copies_.push_back(n);
            while (*p && *p != ',') ++p;
            if (*p == ',') ++p;
        }
    }
    const char *u = std::getenv("M2_PROTO_UDP");
    if (!(u && *u == '0') && hello.op != online::Hello::Op::Info) {
        udp_ = true;
        hello_struct_.udp = true;
    }
    const char *cd = std::getenv("M2_PROTO_CODEC"); // 1: the first format only
    if (!(cd && *cd == '1') && hello.op != online::Hello::Op::Info) hello_struct_.codec = 2;
    const char *xr = std::getenv("M2_PROTO_XREF"); // 0: no xref (the whole frame each time)
    xref_ok_ = !(xr && *xr == '0');
    const char *jn = std::getenv("M2_PROTO_JOIN"); // 0: a block and its token as two messages
    join_ok_ = !(jn && *jn == '0');
    hello_ = online::hello_line(hello_struct_);
    net_init();
    start_connect();
}

void RelayLink::start_connect() {
    if (connect_) {
        std::lock_guard<std::mutex> lock(connect_->mu);
        connect_->abandoned = true;
        if (connect_->done && connect_->sock >= 0) close_socket(connect_->sock), connect_->sock = -1;
    }
    connect_ = std::make_shared<Connect>();
    std::thread([c = connect_, server = server_] {
        std::string error;
        const long long s = connect_to(server, error);
        std::lock_guard<std::mutex> lock(c->mu);
        if (c->abandoned) {
            if (s >= 0) close_socket(s);
            return;
        }
        c->sock = s;
        c->error = error;
        c->done = true;
    }).detach();
}

void RelayLink::lost(const std::string &why) {
    const uint64_t now = now_ms();
    if (!reconnecting_) {
        // in a race; in the room too when the server keeps a place there (Status::lobby: from Brazil to Europe a
        // room's TCP flow could land on a dead link of the route, and a new connection takes another one)
        const bool keeps = state_ == State::Ready ? status_.resume : state_ == State::Waiting && status_.lobby;
        if (!(may_reconnect_ && keeps && !status_.key.empty())) {
            fail(why);
            return;
        }
        reconnecting_ = true;
        reconnect_until_ms_ = now + 25000; // the server keeps the place 35 s (10 s before the far-server relay: an older one refuses then)
        std::printf("relay: [%s] connection lost (%s), coming back into the %s\n", online::utc_now().c_str(), why.c_str(),
                    state_ == State::Ready ? "race" : "room");
    } else if (now > reconnect_until_ms_) {
        reconnecting_ = false;
        fail(why);
        return;
    }
    if (sock_ >= 0) close_socket(sock_);
    sock_ = -1;
    out_.clear();
    in_.clear();
    inbox_.clear();
    inbox_pos_ = 0;
    tx_codec_.reset(); // the relay starts its side of both streams again (star mode)
    rx_codec_.reset();
    rx_blocks_.clear();
    pending_block_.clear();
    xref_sent_ = false;
    tx_seq_ = rx_next_ = 0; // and its numbers (a new client there)
    tx_recent_.clear();
    tx_groups_.clear();
    tx_hist_.clear();
    udp_pend_.clear();
    rx_early_.clear();
    gap_since_ms_ = 0;
    udp_close();
    online::Hello back = hello_struct_;
    back.op = online::Hello::Op::Rejoin;
    back.key = status_.key;
    hello_ = online::hello_line(back);
    next_try_ms_ = now + 300;
    connect_.reset();
}

RelayLink::~RelayLink() {
    if (sock_ >= 0 && !reconnecting_ && (state_ == State::Waiting || state_ == State::Ready)) {
        // leaving on purpose: out of a race the server keeps no place (an older server closes on it)
        out_.clear();
        online::append_frame(out_, online::kLeave, epoch_, nullptr, 0);
        ::send(native_socket(sock_), out_.data(), int(out_.size()), kNoSignal);
    }
    if (connect_) {
        std::lock_guard<std::mutex> lock(connect_->mu);
        connect_->abandoned = true;
        if (connect_->done && connect_->sock >= 0 && connect_->sock != sock_) close_socket(connect_->sock);
    }
    if (sock_ >= 0) close_socket(sock_);
    udp_close();
}

void RelayLink::fail(const std::string &why) {
    if (state_ == State::Failed) return;
    if (hello_struct_.op != online::Hello::Op::Info) // the log (a server's probe failing is no news)
        std::printf("relay: [%s] %s %s: %s\n", online::utc_now().c_str(),
                    state_ == State::Ready ? "connection to the race ended," : "connection failed,", server_.c_str(), why.c_str());
    state_ = State::Failed;
    error_ = why;
    if (sock_ >= 0) close_socket(sock_);
    sock_ = -1;
    inbox_.clear();
    inbox_pos_ = 0;
}

void RelayLink::refused(const std::string &payload) {
    const auto nl = payload.find('\n');
    error_code_ = nl == std::string::npos ? std::string() : payload.substr(0, nl);
    outdated_ = online::refusal_outdated(payload);
    fail(server_error(payload));
}

void RelayLink::abort_now() {
    const long long s = sock_;
#ifdef _WIN32
    if (s >= 0) ::shutdown(native_socket(s), SD_BOTH);
#else
    if (s >= 0) ::shutdown(native_socket(s), SHUT_RDWR);
#endif
}

void RelayLink::poll() {
    if (state_ == State::Failed || state_ == State::Info) return;
    const uint64_t now = now_ms();
    if (sock_ < 0) {
        if (reconnecting_) {
            if (now > reconnect_until_ms_) {
                lost(TXR("Connection to the server lost."));
                return;
            }
            if (!connect_) {
                if (now < next_try_ms_) return;
                start_connect();
            }
        }
        // a reference of our own: connect_.reset() below must not destroy the
        // mutex this lock holds (the connect thread may have let go of it)
        const std::shared_ptr<Connect> attempt = connect_;
        std::lock_guard<std::mutex> lock(attempt->mu);
        if (!connect_->done) return;
        if (connect_->sock < 0) {
            if (reconnecting_) { // try again shortly, until the deadline
                connect_.reset();
                next_try_ms_ = now + 500;
                return;
            }
            fail(connect_->error);
            return;
        }
        sock_ = connect_->sock;
        connect_->sock = -1;
        out_ = hello_ + out_;
        last_rx_ms_ = last_tx_ms_ = now;
        if (udp_) udp_open();
    }
    if (udp_) udp_poll();
#ifdef M2_TOUCH
    // a phone: in a room, a ping every 60 ms keeps its Wi-Fi awake (its power saving held the server's own
    // pings back ~45 ms between beacons: the room's screen read ~150 ms against ~105 in a race). The server
    // takes them and answers nothing; 16 frames a second against its 400.
    const uint64_t ping_ms = state_ == State::Waiting || state_ == State::Ready ? 60 : kPingMs;
#else
    const uint64_t ping_ms = kPingMs;
#endif
    // only on an idle line: with frames still queued (a blocked line) a ping adds nothing, and one was
    // queued each time the link was polled, up to 1000 a second, thousands that reached the server at once
    // when the line cleared, which disconnected the player as a flood
    if (out_.empty() && now - last_tx_ms_ >= ping_ms) online::append_frame(out_, online::kPing, 0, nullptr, 0);
    flush();
    if (state_ != State::Failed) receive();
    // the server pings every 2 s: in a race (or a room) that can come back, 5 s of silence is a drop
    const uint64_t silence =
        reconnecting_ || (state_ == State::Ready && status_.resume) || (state_ == State::Waiting && status_.lobby) ? 5000 : kTimeoutMs;
    if (state_ != State::Failed && sock_ >= 0 && now_ms() - last_rx_ms_ > silence) lost(TXR("The server stopped answering."));
}

// The messages written since the last flush (a frame's block and token)
// in one datagram, newest first, with the udp_repeat_ messages before them.
void RelayLink::udp_flush() {
    const uint64_t now = now_ms();
    auto due_copies = [&](const SentGroup &g) {
        size_t k = g.sent;
        while (k < udp_copies_.size() && double(now - g.at_ms) >= (udp_copies_[k] - 0.5) * kFrameMs) ++k;
        return k - g.sent;
    };
    // nothing new: the copies still go when due (the game held, a stall), at most once a ms (poll)
    if (udp_pend_.empty() && (tx_groups_.empty() || due_copies(tx_groups_.front()) == 0)) return;
    std::string dg;
    auto start = [&] {
        dg = "d";
        for (int i = 0; i < 4; ++i) dg += char(uint8_t(epoch_ >> (24 - 8 * i)));
        dg += '\0';
    };
    auto add = [&](const std::string &m) { // m: seq(4) + message
        if (dg.size() + 2 + m.size() > 1200 || uint8_t(dg[5]) == 255) return false;
        dg.append(m, 0, 4);
        dg += char(uint8_t((m.size() - 4) >> 8));
        dg += char(uint8_t(m.size() - 4));
        dg.append(m, 4, std::string::npos);
        dg[5] = char(uint8_t(dg[5]) + 1);
        return true;
    };
    // the new messages and their repeats through the first socket, the copies through the second (the relay's
    // udp.go: alternating between paths whose latencies differ made the stream itself uneven)
    size_t dest = 0;
    auto send = [&] {
        if (dest < udp_socks_.size() && dg[5] != 0)
            ::send(native_socket(udp_socks_[dest]), dg.data(), int(dg.size()), kNoSignal);
    };
    start();
    for (auto it = udp_pend_.rbegin(); it != udp_pend_.rend(); ++it)
        if (!add(*it)) {
            send();
            start();
            add(*it); // larger than a datagram: TCP alone carries it
        }
    for (auto it = tx_recent_.rbegin(); !udp_pend_.empty() && it != tx_recent_.rend() && add(*it); ++it) {}
    // the new messages again at once through the second socket, before its copies: a game whose first socket
    // landed on a link that loses (19 % from Brazil to Europe) got every lost message there a frame late, by the
    // next datagram's repeats, and the others saw its car stutter (78 % of the frames with a step, 93 % the rest)
    if (udp_dup_ && udp_socks_.size() > 1 && !udp_pend_.empty()) {
        send();
        start();
        dest = 1;
        for (auto it = udp_pend_.rbegin(); it != udp_pend_.rend() && add(*it); ++it) {}
    }
    // the spaced copies that are due (one even when two are: a late flush): in this datagram while they fit,
    // then in at most 2 more. A copy is best effort: what does not fit is not sent, the copy counted made all
    // the same (kept due, a group too large went again at every poll, once a ms)
    int extra = 0;
    bool full = false;
    for (auto &g : tx_groups_) {
        const size_t due = due_copies(g);
        for (size_t i = 0; due > 0 && !full && i < g.messages.size(); ++i) {
            if (udp_socks_.size() > 1 && dest == 0) { // the copies in their own datagrams, through the second
                send();
                start();
                dest = 1;
            }
            if (add(g.messages[i])) continue;
            if (extra == 2) {
                full = true;
                break;
            }
            if (dg[5] != 0) {
                send();
                ++extra;
            }
            start();
            add(g.messages[i]);
        }
        g.sent += due;
    }
    send();
    if (!udp_copies_.empty()) {
        tx_groups_.erase(std::remove_if(tx_groups_.begin(), tx_groups_.end(),
                                        [&](const SentGroup &g) { return g.sent >= udp_copies_.size(); }),
                         tx_groups_.end());
        if (!udp_pend_.empty()) tx_groups_.push_back(SentGroup{now, udp_pend_, 0});
    }
    for (auto &m : udp_pend_) tx_recent_.push_back(std::move(m));
    udp_pend_.clear();
    // as many frames repeated whether a frame's block and token went joined or not: a joined message
    // (the second format, kind 0x05 or 0x06 after the number) counts as two
    auto weight = [](const std::string &m) { return m.size() > 4 && (uint8_t(m[4]) == 5 || uint8_t(m[4]) == 6) ? 2 : 1; };
    size_t keep = tx_recent_.size();
    for (int w = 0; keep > 0 && w + weight(tx_recent_[keep - 1]) <= udp_repeat_; --keep) w += weight(tx_recent_[keep - 1]);
    tx_recent_.erase(tx_recent_.begin(), tx_recent_.begin() + ptrdiff_t(keep));
}

void RelayLink::flush() {
    if (sock_ < 0) return; // reconnecting: sent once back
    if (state_ == State::Ready && !reconnecting_) send_pending(); // the frame's token did not come with its block
    if (udp_) udp_flush();
    while (!out_.empty()) {
        const auto sent = ::send(native_socket(sock_), out_.data(), int(std::min<size_t>(out_.size(), 1 << 16)), kNoSignal);
        if (sent > 0) {
            ++sends_;
            out_.erase(0, size_t(sent));
            last_tx_ms_ = now_ms();
            continue;
        }
        if (sent < 0 && would_block(last_error())) break;
        lost(TXR("Connection to the server lost."));
        return;
    }
    if (out_.size() > kMaxQueued) fail(TXR("The connection to the server is too slow."));
}

void RelayLink::receive() {
    char buf[16384];
    for (;;) {
        const auto n = ::recv(native_socket(sock_), buf, int(sizeof buf), 0);
        if (n > 0) {
            in_.append(buf, size_t(n));
            last_rx_ms_ = now_ms();
            continue;
        }
        if (n < 0 && would_block(last_error())) break;
        // closed: an error frame may be what came last
        size_t pos = 0;
        while (in_.size() - pos >= online::kHeader) {
            const size_t len = size_t(uint8_t(in_[pos + 5])) << 8 | uint8_t(in_[pos + 6]);
            if (in_.size() - pos < online::kHeader + len) break;
            if (uint8_t(in_[pos]) == online::kError) {
                refused(in_.substr(pos + online::kHeader, len));
                return;
            }
            if (uint8_t(in_[pos]) == online::kInfo) { // the answer to op=info, then the server closes
                frame(online::kInfo, 0, in_.substr(pos + online::kHeader, len));
                return;
            }
            pos += online::kHeader + len;
        }
        lost(TXR("Connection to the server lost."));
        return;
    }
    size_t pos = 0;
    while (in_.size() - pos >= online::kHeader && state_ != State::Failed && state_ != State::Info) {
        const auto *p = reinterpret_cast<const uint8_t *>(in_.data() + pos);
        const size_t len = size_t(p[5]) << 8 | p[6];
        if (len > online::kMaxPayload) {
            fail(TXR("Invalid answer from the server."));
            return;
        }
        if (in_.size() - pos < online::kHeader + len) break;
        const uint32_t epoch = uint32_t(p[1]) << 24 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 8 | p[4];
        frame(p[0], epoch, in_.substr(pos + online::kHeader, len));
        // the frame may have lost the connection (a ping's answer flushed, the send failed):
        // lost() emptied in_ for the next one, so nothing more of it is read
        if (sock_ < 0) return;
        pos += online::kHeader + len;
    }
    if (state_ != State::Failed) in_.erase(0, pos);
    if (state_ == State::Info && sock_ >= 0) {
        close_socket(sock_);
        sock_ = -1;
    }
}

void RelayLink::frame(uint8_t type, uint32_t epoch, const std::string &payload) {
    switch (type) {
    case online::kError: refused(payload); break;
    case online::kInfo:
        info_ = online::parse_info(payload);
        state_ = State::Info;
        break;
    case online::kStatus:
        if (auto s = online::parse_status(payload)) {
            if (s->key != status_.key) udp_hello_ms_ = 0; // a new key (a rejoin): this address told at once
            status_ = *s;
            // the format this connection's data uses (the same for all its statuses): set before any data
            tx_codec_.set_v2(s->codec == 2);
            rx_codec_.set_v2(s->codec == 2);
            if (epoch != epoch_) { // a new ring: nothing of the old one carries over
                inbox_.clear();
                inbox_pos_ = 0;
                controls_.clear();
                tx_codec_.reset();
                rx_codec_.reset();
                rx_blocks_.clear();
                pending_block_.clear();
                xref_sent_ = false;
                tx_seq_ = rx_next_ = 0; // numbers start again with the ring
                tx_recent_.clear();
                tx_groups_.clear();
                tx_hist_.clear();
                udp_pend_.clear();
                rx_early_.clear();
                gap_since_ms_ = 0;
            }
            epoch_ = epoch;
            state_ = s->ready ? State::Ready : State::Waiting;
            if (reconnecting_) {
                reconnecting_ = false;
                std::printf("relay: [%s] back in the %s\n", online::utc_now().c_str(), s->ready ? "race" : "room");
            }
        }
        break;
    case online::kData: // one compressed wire frame of the previous player's
        if (udp_) { // numbered: seq(4), then the message
            if (payload.size() >= 4)
                numbered(epoch, uint32_t(uint8_t(payload[0])) << 24 | uint32_t(uint8_t(payload[1])) << 16 |
                                    uint32_t(uint8_t(payload[2])) << 8 | uint8_t(payload[3]),
                         payload.substr(4), false);
            break;
        }
        if (state_ == State::Ready && epoch == epoch_) {
            if (inbox_.size() - inbox_pos_ > kMaxQueued) fail(TXR("The game is not reading the data it receives."));
            else if (!rx_codec_.decode(reinterpret_cast<const uint8_t *>(payload.data()), payload.size(), inbox_))
                fail(TXR("Invalid data from another player: is everyone on the same version of the game?"));
        }
        break;
    case online::kPing: // the server measuring this player's latency: its stamp straight back
        if (!payload.empty()) {
            online::append_frame(out_, online::kPong, epoch, reinterpret_cast<const uint8_t *>(payload.data()), payload.size());
            flush();
        }
        break;
    case online::kControl:
        if (state_ == State::Ready && epoch == epoch_ && controls_.size() < 256) controls_.push_back(payload);
        break;
    default: break; // ping
    }
}

void RelayLink::send_control(const std::string &text) {
    if (state_ != State::Ready || text.empty() || text.size() > 256) return;
    online::append_frame(out_, online::kControl, epoch_, reinterpret_cast<const uint8_t *>(text.data()), text.size());
    // the start's word by UDP too: a line's TCP alone could stall 20 s while UDP carried the race, and the others
    // waited for the start until their 15 s were up. It may come twice, or late, and still mean the same.
    if (status_.echo && !udp_socks_.empty() && text.rfind("arrived=", 0) == 0) {
        std::string dg = "c";
        for (int i = 0; i < 4; ++i) dg += char(uint8_t(epoch_ >> (24 - 8 * i)));
        udp_controls_.push_back(UdpControl{dg + text, now_ms(), 0});
    }
    flush();
}

void RelayLink::begin() {
    if (sock_ < 0 || state_ == State::Failed || !status_.owner) return;
    online::append_frame(out_, online::kBegin, epoch_, nullptr, 0);
    flush();
}

std::vector<std::string> RelayLink::take_controls() {
    std::vector<std::string> out;
    out.swap(controls_);
    return out;
}

int RelayLink::read(uint8_t *buf, int max) {
    if (state_ != State::Ready) return state_ == State::Failed ? -1 : 0;
    const size_t avail = inbox_.size() - inbox_pos_;
    if (avail == 0 || max <= 0) return 0;
    const size_t n = std::min(avail, size_t(max));
    std::memcpy(buf, inbox_.data() + inbox_pos_, n);
    inbox_pos_ += n;
    if (inbox_pos_ == inbox_.size()) inbox_.clear(), inbox_pos_ = 0;
    else if (inbox_pos_ > (1u << 16)) inbox_.erase(0, inbox_pos_), inbox_pos_ = 0;
    return int(n);
}

// One wire frame of the comm board's a call (CommBoard::send_frame): one
// compressed message (app/link_codec.h).
// Numbered game data: the UDP socket, beside the TCP connection to the same
// address and port.
void RelayLink::udp_open() {
    udp_close();
    udp_add_path();
}

// One more datagram socket to the server (its own source port): the first at connecting, the others once the
// server's status says it keeps several addresses (Status::paths; an older one keeps the latest only, and the
// datagrams from the other sockets would be dropped).
void RelayLink::udp_add_path() {
    const long long u = udp_socket();
    if (u < 0) return;
    udp_socks_.push_back(u);
    udp_stats_.push_back(PathStats{++path_ids_, {}, 0});
    udp_hello_ms_ = 0; // told at once
}

long long RelayLink::udp_socket() {
    sockaddr_storage peer{};
    socklen_t len = sizeof peer;
    if (::getpeername(native_socket(sock_), reinterpret_cast<sockaddr *>(&peer), &len) != 0) return -1;
    native_socket u = ::socket(peer.ss_family, SOCK_DGRAM, 0);
    if (!valid(u)) return -1;
    set_nonblocking(static_cast<long long>(u), true);
    if (::connect(u, reinterpret_cast<sockaddr *>(&peer), len) != 0) {
        close_socket(static_cast<long long>(u));
        return -1;
    }
    return static_cast<long long>(u);
}

void RelayLink::udp_close() {
    for (long long u : udp_socks_) close_socket(u);
    for (const auto &r : udp_retired_) close_socket(r.sock);
    udp_socks_.clear();
    udp_stats_.clear();
    udp_retired_.clear();
    probes_.clear();
    udp_controls_.clear();
}

// A probe's outcome, for its socket's window (a socket replaced since: nothing).
void RelayLink::probe_result(uint32_t path, bool answered) {
    if (!answered) ++probes_lost_;
    for (auto &st : udp_stats_)
        if (st.id == path) {
            st.runs.push_back(answered ? 1 : 0);
            if (!answered) ++st.lost;
            if (st.runs.size() > kProbeWindow) {
                if (st.runs.front() == 0) --st.lost;
                st.runs.erase(st.runs.begin());
            }
        }
}

// Socket i replaced by a new one (another source port): its 'h' at once, the old one read 5 s more (the relay
// forgets an address silent 4.5 s; until then it may still send there).
void RelayLink::udp_replace(size_t i, uint64_t now, const char *why) {
    const long long u = udp_socket();
    if (u < 0) return;
    auto port = [](long long sock) {
        sockaddr_storage a{};
        socklen_t len = sizeof a;
        if (::getsockname(native_socket(sock), reinterpret_cast<sockaddr *>(&a), &len) != 0) return 0;
        return int(ntohs(a.ss_family == AF_INET6 ? reinterpret_cast<sockaddr_in6 *>(&a)->sin6_port
                                                 : reinterpret_cast<sockaddr_in *>(&a)->sin_port));
    };
    const int from = port(udp_socks_[i]), to = port(u);
    udp_retired_.push_back(Retired{udp_socks_[i], now + 5000});
    udp_socks_[i] = u;
    udp_stats_[i] = PathStats{++path_ids_, {}, 0};
    udp_hello_ms_ = 0;
    replaced_ms_ = now;
    ++udp_replaced_;
    std::printf("relay: [%s] datagram socket %zu (port %d) replaced by port %d: %s\n", online::utc_now().c_str(), i + 1, from,
                to, why);
}

// Probes (Status::echo): one through each socket every kProbeMs, a probe unanswered for kProbeLostMs lost; then a
// socket whose last kProbeWindow lost clearly more than the best other's (10 % or more, and 7 points more:
// 19 % against 3-5 % from Brazil to Europe; two sockets at 4 % differ that much about once in 100 windows) is
// replaced, one every 5 s at most. Every socket losing 15 % or more: the worst tried on another port, 4 times at
// most (a line that loses everywhere gains nothing from more). A socket with 30 probes lost and none answered
// while another's come back: at once.
void RelayLink::udp_probe(uint64_t now) {
    if (!probing_ || !status_.echo || status_.key.empty() || udp_socks_.empty() || reconnecting_ ||
        (state_ != State::Waiting && state_ != State::Ready))
        return;
    for (auto it = probes_.begin(); it != probes_.end();)
        if (now - it->second.sent_ms >= kProbeLostMs) {
            probe_result(it->second.path, false);
            it = probes_.erase(it);
        } else {
            ++it;
        }
    if (now - probe_ms_ >= kProbeMs && probes_.size() < 256) {
        probe_ms_ = now;
        for (size_t i = 0; i < udp_socks_.size(); ++i) {
            const uint32_t seq = ++probe_seq_, id = udp_stats_[i].id;
            std::string dg = "p";
            for (int k = 0; k < 4; ++k) dg += char(uint8_t(seq >> (24 - 8 * k)));
            for (int k = 0; k < 4; ++k) dg += char(uint8_t(id >> (24 - 8 * k)));
            ::send(native_socket(udp_socks_[i]), dg.data(), int(dg.size()), kNoSignal);
            probes_[seq] = Probe{id, now};
            ++probes_sent_;
        }
    }
    if (udp_socks_.size() < 2 || now - replaced_ms_ < 5000) return;
    auto loss = [](const PathStats &s) { return s.runs.empty() ? 0.0 : double(s.lost) / double(s.runs.size()); };
    size_t worst = 0;
    for (size_t i = 1; i < udp_stats_.size(); ++i)
        if (loss(udp_stats_[i]) > loss(udp_stats_[worst])) worst = i;
    const PathStats &w = udp_stats_[worst];
    double best = 1.0;
    bool best_full = false, other_answers = false;
    for (size_t i = 0; i < udp_stats_.size(); ++i) {
        if (i == worst) continue;
        const PathStats &o = udp_stats_[i];
        if (o.runs.size() >= kProbeWindow / 2 && loss(o) < best) best = loss(o), best_full = o.runs.size() >= kProbeWindow;
        if (o.lost < o.runs.size()) other_answers = true;
    }
    char why[96];
    if (w.runs.size() >= 30 && w.lost == w.runs.size() && other_answers) {
        std::snprintf(why, sizeof why, "none of its last %zu probes answered", w.runs.size());
        udp_replace(worst, now, why);
        return;
    }
    if (w.runs.size() < kProbeWindow || !best_full) return;
    const double lw = loss(w);
    if (lw >= 0.10 && lw - best >= 0.07) {
        std::snprintf(why, sizeof why, "%.0f %% of its probes lost, %.0f %% on the best other", 100 * lw, 100 * best);
        udp_replace(worst, now, why);
    } else if (best >= 0.15 && explored_ < 4) {
        ++explored_;
        std::snprintf(why, sizeof why, "every socket losing (%.0f %%, the best %.0f %%), another port tried", 100 * lw,
                      100 * best);
        udp_replace(worst, now, why);
    }
}

// An 'n' from the relay (its udp.go): the messages it asks for again, from tx_hist_, in up to 4 datagrams, each
// through two sockets (from the second, in turn for the next 'n': a path can lose one way only; through one, a
// resend lost waited 440 ms more); one 'n' answered every 40 ms at most.
void RelayLink::udp_resend(const uint8_t *p, size_t n) {
    const uint32_t epoch = uint32_t(p[1]) << 24 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 8 | p[4];
    const uint64_t now = now_ms();
    if (epoch != epoch_ || udp_socks_.empty() || now - resent_ms_ < 40) return;
    resent_ms_ = now;
    const size_t first = 1 + resend_turn_++;
    std::string dg;
    auto start = [&] {
        dg = "d";
        for (int i = 0; i < 4; ++i) dg += char(uint8_t(epoch_ >> (24 - 8 * i)));
        dg += '\0';
    };
    auto emit = [&] {
        if (dg[5] == 0) return;
        for (size_t k = 0; k < std::min<size_t>(2, udp_socks_.size()); ++k)
            ::send(native_socket(udp_socks_[(first + k) % udp_socks_.size()]), dg.data(), int(dg.size()), kNoSignal);
    };
    start();
    int built = 0;
    for (size_t i = 0, at = 6; i < p[5] && at + 4 <= n; ++i, at += 4) {
        const uint32_t seq = uint32_t(p[at]) << 24 | uint32_t(p[at + 1]) << 16 | uint32_t(p[at + 2]) << 8 | p[at + 3];
        const auto it = tx_hist_.find(seq);
        if (it == tx_hist_.end() || it->second.size() + 8 > 1200) continue;
        const std::string &m = it->second;
        if (dg.size() + 2 + m.size() > 1200 || uint8_t(dg[5]) == 255) {
            emit();
            if (++built == 4) return;
            start();
        }
        dg.append(m, 0, 4);
        dg += char(uint8_t((m.size() - 4) >> 8));
        dg += char(uint8_t(m.size() - 4));
        dg.append(m, 4, std::string::npos);
        dg[5] = char(uint8_t(dg[5]) + 1);
        ++udp_resent_;
    }
    emit();
}

// A gap in the relay's numbers (a message lost with its repeats and copies) asked for again: an 'n' once it is
// 50 ms old, again every 200 ms while it stays (TCP was the only way back, and a line's TCP alone could be
// 10-60 s behind).
void RelayLink::udp_nack(uint64_t now) {
    if (rx_early_.empty() || gap_since_ms_ == 0 || now - gap_since_ms_ < 50 || now - nack_ms_ < 200) return;
    std::string dg = "n";
    for (int i = 0; i < 4; ++i) dg += char(uint8_t(epoch_ >> (24 - 8 * i)));
    dg += '\0';
    const uint32_t high = rx_early_.rbegin()->first;
    for (uint32_t seq = rx_next_; seq < high && uint8_t(dg[5]) < 64; ++seq) {
        if (rx_early_.count(seq)) continue;
        for (int i = 0; i < 4; ++i) dg += char(uint8_t(seq >> (24 - 8 * i)));
        dg[5] = char(uint8_t(dg[5]) + 1);
        ++udp_asked_;
    }
    if (dg[5] == 0) return;
    for (size_t k = 0; k < std::min<size_t>(2, udp_socks_.size()); ++k) // through two: one lost waited a round more
        ::send(native_socket(udp_socks_[(nack_turn_ + k) % udp_socks_.size()]), dg.data(), int(dg.size()), kNoSignal);
    ++nack_turn_;
    nack_ms_ = now;
}

void RelayLink::udp_poll() {
    if (udp_socks_.empty()) return;
    if (int(udp_socks_.size()) < std::min(udp_paths_, status_.paths)) udp_add_path();
    const uint64_t now = now_ms();
    if (!status_.key.empty() && now - udp_hello_ms_ >= 2000) { // who these addresses are (and the NAT kept open)
        const std::string h = "h" + status_.key;
        for (long long u : udp_socks_) ::send(native_socket(u), h.data(), int(h.size()), kNoSignal);
        udp_hello_ms_ = now;
    }
    // "arrived=" by UDP: at once, 200 ms and 1 s later, through two sockets
    for (auto &c : udp_controls_) {
        static constexpr uint64_t kAfter[3] = {0, 200, 1000};
        if (c.sent < 3 && now - c.at_ms >= kAfter[c.sent]) {
            for (size_t k = 0; k < std::min<size_t>(2, udp_socks_.size()); ++k)
                ::send(native_socket(udp_socks_[k]), c.datagram.data(), int(c.datagram.size()), kNoSignal);
            ++c.sent;
        }
    }
    udp_controls_.erase(std::remove_if(udp_controls_.begin(), udp_controls_.end(), [](const UdpControl &c) { return c.sent >= 3; }),
                        udp_controls_.end());
    udp_retired_.erase(std::remove_if(udp_retired_.begin(), udp_retired_.end(),
                                      [&](const Retired &r) {
                                          if (now < r.close_ms) return false;
                                          close_socket(r.sock);
                                          return true;
                                      }),
                       udp_retired_.end());
    char buf[2048];
    auto read_from = [&](long long u) {
        for (;;) {
            const auto n = ::recv(native_socket(u), buf, int(sizeof buf), 0);
            if (n <= 0) break;
            const auto *p = reinterpret_cast<const uint8_t *>(buf);
            if (buf[0] == 'n' && n >= 6) {
                udp_resend(p, size_t(n));
                continue;
            }
            if (buf[0] == 'p' && n >= 9) { // a probe back: its socket's link works both ways
                const uint32_t seq = uint32_t(p[1]) << 24 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 8 | p[4];
                const auto it = probes_.find(seq);
                if (it != probes_.end()) {
                    probe_result(it->second.path, true);
                    probes_.erase(it);
                }
                continue;
            }
            if (buf[0] == 'c' && n > 5) { // another game's "arrived=" (the relay passes no other by UDP)
                const uint32_t epoch = uint32_t(p[1]) << 24 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 8 | p[4];
                std::string text(buf + 5, size_t(n) - 5);
                if (state_ == State::Ready && epoch == epoch_ && text.rfind("arrived=", 0) == 0 && controls_.size() < 256)
                    controls_.push_back(std::move(text));
                continue;
            }
            if (buf[0] != 'd' || n < 6) continue;
            const uint32_t epoch = uint32_t(p[1]) << 24 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 8 | p[4];
            size_t at = 6;
            bool fresh = false; // a message not had yet (one sent again, an empty or old datagram, is no sign of life)
            for (int i = 0; i < p[5] && at + 6 <= size_t(n); ++i) {
                const uint32_t seq = uint32_t(p[at]) << 24 | uint32_t(p[at + 1]) << 16 | uint32_t(p[at + 2]) << 8 | p[at + 3];
                const size_t l = size_t(p[at + 4]) << 8 | p[at + 5];
                at += 6;
                if (at + l > size_t(n)) break;
                if (epoch == epoch_ && seq >= rx_next_) fresh = true;
                numbered(epoch, seq, std::string(buf + at, l), true);
                at += l;
            }
            // the server is there: a stall of its TCP alone (5 s from Brazil to Europe, a flow on a lossy link)
            // no longer ends the connection while its datagrams carry the race
            if (fresh) last_rx_ms_ = now;
        }
    };
    for (long long u : udp_socks_) read_from(u);
    for (const auto &r : udp_retired_) read_from(r.sock);
    udp_probe(now);
    udp_nack(now_ms());
}

// A numbered message, from TCP or UDP: once, in order.
void RelayLink::numbered(uint32_t epoch, uint32_t seq, const std::string &message, bool by_udp) {
    if (state_ != State::Ready || epoch != epoch_ || reconnecting_) return;
    if (by_udp) ++udp_received_;
    if (seq < rx_next_) return; // had it
    if (seq > rx_next_) {
        if (rx_early_.size() < kMaxEarly) rx_early_.emplace(seq, Early{message, by_udp}); // the first copy kept
        if (gap_since_ms_ == 0) gap_since_ms_ = now_ms();
        return;
    }
    if (by_udp) ++udp_first_;
    deliver(message, rx_next_);
    ++rx_next_;
    for (auto it = rx_early_.find(rx_next_); it != rx_early_.end() && state_ == State::Ready; it = rx_early_.find(rx_next_)) {
        if (it->second.by_udp) ++udp_first_; // a datagram lists the newest first: a block waits for its token
        deliver(it->second.message, rx_next_);
        rx_early_.erase(it);
        ++rx_next_;
    }
    gap_since_ms_ = rx_early_.empty() ? 0 : now_ms(); // moved on: a gap still there is a new one
}

void RelayLink::deliver(const std::string &m, uint32_t seq) {
    const size_t at = inbox_.size();
    if (inbox_.size() - inbox_pos_ > kMaxQueued) fail(TXR("The game is not reading the data it receives."));
    else if (!rx_codec_.decode(reinterpret_cast<const uint8_t *>(m.data()), m.size(), inbox_))
        fail(TXR("Invalid data from another player: is everyone on the same version of the game?"));
    else if (status_.xref && xref_ok_ && rx_codec_.v2()) { // a block: kept for an xref (write)
        const size_t n = rx_codec_.last_block_size();
        constexpr size_t kSlot = online::LinkCodec::kSlot;
        if (n >= 1 + 2 * kSlot) {
            if (rx_blocks_.size() >= kRxBlocks) rx_blocks_.pop_front();
            rx_blocks_.push_back(RxBlock{seq, std::string(inbox_, at + 1, n - 1)});
        }
    }
}

// An xref for the frame the game sends (the second format, Status::xref): the
// received block whose slots 0..n-2 its slots 1..n-1 are, the newest first.
const RelayLink::RxBlock *RelayLink::xref_for(const uint8_t *buf, size_t n) const {
    constexpr size_t kSlot = online::LinkCodec::kSlot;
    if (rx_blocks_.empty() || n < 1 + 2 * kSlot || buf[0] > 8 || (n - 1) % kSlot != 0) return nullptr;
    // the oldest match not before the last xref: the references never go back, as the relay drops the blocks
    // before each one (sent.go); the newest first, a block equal to an older one (the server's own repeats)
    // could have named it and left a later frame's block dropped
    for (const auto &b : rx_blocks_)
        if ((!xref_sent_ || int32_t(b.seq - last_xref_) >= 0) && b.block.size() == n - 1 &&
            std::memcmp(b.block.data(), buf + 1 + kSlot, n - 1 - kSlot) == 0)
            return &b;
    return nullptr;
}

bool RelayLink::write(const uint8_t *buf, int n) {
    if (state_ != State::Ready) return false;
    if (reconnecting_) return true; // dropped while away: the codecs start again once back
    if (n <= 0 || size_t(n) > online::LinkCodec::kMaxFrame) return n == 0;
    // the second format: a block waits for the board's token after it (the same send), the pair one message
    if (join_ok_ && coalesce_ && tx_codec_.v2()) {
        constexpr size_t kSlot = online::LinkCodec::kSlot;
        const bool block = n >= 2 && buf[0] <= 8 && size_t(n - 1) % kSlot == 0;
        const bool token = n >= 2 && buf[0] == 0xfc;
        if (token && !pending_block_.empty() && size_t(n) == pending_block_.size()) {
            const std::string b = std::move(pending_block_);
            pending_block_.clear();
            send_message(reinterpret_cast<const uint8_t *>(b.data()), b.size(), int(buf[1]));
            return state_ == State::Ready;
        }
        send_pending();
        if (state_ != State::Ready) return false;
        if (block) {
            pending_block_.assign(reinterpret_cast<const char *>(buf), size_t(n));
            return state_ == State::Ready;
        }
    }
    send_message(buf, size_t(n), -1);
    return state_ == State::Ready;
}

// A block that waited for a token and none came: alone.
void RelayLink::send_pending() {
    if (pending_block_.empty()) return;
    const std::string b = std::move(pending_block_);
    pending_block_.clear();
    send_message(reinterpret_cast<const uint8_t *>(b.data()), b.size(), -1);
}

// One game message: a frame (with tok >= 0, a block and its token), encoded, numbered, queued.
void RelayLink::send_message(const uint8_t *buf, size_t n, int tok) {
    std::string message;
    const RxBlock *x = status_.xref && xref_ok_ && tx_codec_.v2() ? xref_for(buf, n) : nullptr;
    if (tok >= 0) {
        tx_codec_.encode_joined(buf, n, x ? int64_t(x->seq) : -1, uint8_t(tok), message);
        ++joined_;
    } else if (x) {
        tx_codec_.encode_xref(buf, n, x->seq, message);
    } else {
        tx_codec_.encode(buf, n, message);
    }
    if (x) ++xrefs_, last_xref_ = x->seq, xref_sent_ = true;
    tx_bytes_ += message.size();
    if (udp_) {
        std::string numbered(4, '\0');
        for (int i = 0; i < 4; ++i) numbered[size_t(i)] = char(uint8_t(tx_seq_ >> (24 - 8 * i)));
        ++tx_seq_;
        numbered += message;
        online::append_frame(out_, online::kData, epoch_, reinterpret_cast<const uint8_t *>(numbered.data()), numbered.size());
        if (!udp_socks_.empty()) {
            if (numbered.size() + 8 > 1200) ++udp_too_big_;
            tx_hist_[tx_seq_ - 1] = numbered; // kept for an 'n' (udp_poll)
            if (tx_hist_.size() > kHistoryKeep) tx_hist_.erase(tx_hist_.begin());
            udp_pend_.push_back(std::move(numbered)); // its datagram goes with the flush (udp_flush)
        }
    } else {
        online::append_frame(out_, online::kData, epoch_, reinterpret_cast<const uint8_t *>(message.data()), message.size());
    }
    ++messages_;
    if (!coalesce_) flush(); // coalesced: at the next poll (the board polls at least once a ms while the game waits)
}

} // namespace app
