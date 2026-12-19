// Online play: the communication board's transport through a daytona-relay
// server instead of TCP to the next cabinet (link_socket.h). One outgoing
// connection carries both directions: what this game sends goes to the
// server, which passes it to the next player of the room's ring; what the
// previous player sent comes back. No port to open on the player's router.
//
// The lines count as open (rx_open/tx_open) only while the room is complete,
// as a cabinet's cables are only joined when every cabinet is there; when the
// room changes, the ring starts again (a new epoch) and old data is dropped.
// Everything is non-blocking and polled from the main thread; only the name
// lookup and the connect run on a thread of their own.
#pragma once

#include "app/link_codec.h"
#include "app/online.h"
#include "runtime/comm_board.h"

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace app {

class RelayLink : public rt::LinkTransport {
public:
    // Info: the server answered Hello::Op::Info (info()); the connection is closed.
    enum class State { Connecting, Waiting, Ready, Failed, Info };

    // server: host:port (online::normalize_server).
    RelayLink(const std::string &server, const online::Hello &hello);
    ~RelayLink() override;
    RelayLink(const RelayLink &) = delete;
    RelayLink &operator=(const RelayLink &) = delete;

    // From another thread, while the game's own is held (Android pausing it): the server is told at once that
    // this player is gone (its TCP connection shut); the next poll() finds the link lost.
    void abort_now();
    void poll() override;
    bool rx_open() const override { return state_ == State::Ready; }
    bool tx_open() const override { return state_ == State::Ready; }
    int read(uint8_t *buf, int max) override;
    bool write(const uint8_t *buf, int n) override;
    void flush_now() override {
        if (state_ == State::Ready && !reconnecting_) flush();
    }

    State state() const { return state_; }
    const std::string &error() const { return error_; }
    // The server's refusal code (proto.go: "password", "full"...); empty for any other failure.
    const std::string &error_code() const { return error_code_; }
    // After a "version" or "game_version" refusal: who has to update (online::refusal_outdated).
    online::Outdated outdated() const { return outdated_; }
    const online::Status &status() const { return status_; } // the last the server sent
    const std::vector<std::pair<std::string, std::string>> &info() const { return info_; }
    // diagnostics: send() calls made, game messages (D frames) sent
    uint64_t sends() const { return sends_; }
    uint64_t udp_first() const { return udp_first_; } // messages UDP brought before TCP
    uint64_t udp_asked() const { return udp_asked_; }   // numbers asked for again ('n')
    uint64_t udp_resent() const { return udp_resent_; } // messages sent again on the relay's 'n'
    uint64_t udp_too_big() const { return udp_too_big_; } // messages larger than a datagram
    uint64_t udp_replaced() const { return udp_replaced_; } // sockets replaced, their link losing (probes)
    // probes sent and lost, through every socket this connection had (Status::echo)
    uint64_t probes_sent() const { return probes_sent_; }
    uint64_t probes_lost() const { return probes_lost_; }
    uint64_t messages() const { return messages_; }
    uint64_t xrefs() const { return xrefs_; }       // frames sent as an xref (the second format)
    uint64_t joined() const { return joined_; }     // messages of a block and its token (the second format)
    uint64_t tx_bytes() const { return tx_bytes_; } // game messages' bytes, before numbering and framing
    int codec() const { return tx_codec_.v2() ? 2 : 1; }
    uint32_t epoch() const { return epoch_; }                 // changes with every new ring
    const std::string &server() const { return server_; }
    const std::string &room() const { return room_; }
    // The games' own coordination (rt::online::CourseSync), outside the
    // arcade's link data: to every other player of the room; what they sent
    // since the last call. Only while the room is complete, this ring's only.
    void send_control(const std::string &text);
    // The room's owner starts a race with everyone in the room (Status::owner).
    void begin();
    std::vector<std::string> take_controls();

private:
    struct Connect; // the connect thread's result, shared with it
    std::shared_ptr<Connect> connect_;
    long long sock_ = -1;
    State state_ = State::Connecting;
    std::string error_, error_code_, server_, room_, hello_;
    online::Outdated outdated_ = online::Outdated::None;
    online::Status status_;
    std::vector<std::pair<std::string, std::string>> info_;
    uint32_t epoch_ = 0;
    std::string out_, in_, inbox_; // to the server; from it (unparsed); for the game
    std::vector<std::string> controls_;
    online::LinkCodec tx_codec_, rx_codec_; // this ring's wire frames, each way (app/link_codec.h)
    size_t inbox_pos_ = 0;
    uint64_t last_rx_ms_ = 0, last_tx_ms_ = 0;
    uint64_t sends_ = 0, messages_ = 0;
    bool coalesce_ = true; // game messages sent together, when the link says (flush_now; M2_PROTO_COALESCE=0: each at once)
    void fail(const std::string &why);
    // The connection dropped mid-race: come back with the key if the server
    // keeps places (Status::resume), the game's link kept open meanwhile.
    void lost(const std::string &why);
    void start_connect();
    online::Hello hello_struct_;
    // Numbered game data, by TCP and UDP (the relay's udp.go): each message
    // in its TCP frame and in a datagram repeating the last ones; received
    // once, in order, from whichever comes first.
    bool udp_ = false;
    // paths: udp_paths_ sockets (M2_PROTO_UDP_PATHS, 1-3; 2), each its own source port: the new messages through
    // the first, the spaced copies through the second (the relay's udp.go: a provider spreads flows over its
    // links by their ports, and one link lost 19 % of the packets where the others lost 3-5 %)
    std::vector<long long> udp_socks_;
    int udp_paths_ = 2;
    bool udp_dup_ = true; // new messages through the second socket too, at once (M2_PROTO_UDP_DUP)
    uint32_t tx_seq_ = 0, rx_next_ = 0;
    std::vector<std::string> tx_recent_; // numbered: seq(4) + message, sent by UDP, for repetition
    std::vector<std::string> udp_pend_;  // numbered, for the next datagram (udp_flush)
    int udp_repeat_ = 6;                 // earlier messages repeated in each datagram: 3 frames (M2_PROTO_UDP_REPEAT)
    // spaced copies (the relay's udp.go): each datagram's messages go again that many frames later, past a
    // burst of loss that takes the next datagrams' repeats with it (M2_PROTO_UDP_COPIES, "2,5,9"; 0: none)
    std::vector<int> udp_copies_{2, 5, 9};
    struct SentGroup {
        uint64_t at_ms;
        std::vector<std::string> messages;
        size_t sent;
    };
    std::vector<SentGroup> tx_groups_;
    // asking again (the relay's udp.go, 'n'): the last kHistoryKeep messages sent, numbered, for the relay's 'n';
    // the gap in the relay's numbers, since when, and the last 'n' sent
    static constexpr size_t kHistoryKeep = 2048; // about 18 s of messages (a gap older is TCP's)
    std::map<uint32_t, std::string> tx_hist_;
    uint64_t gap_since_ms_ = 0, nack_ms_ = 0, resent_ms_ = 0;
    size_t nack_turn_ = 0, resend_turn_ = 0; // the socket of the next 'n', of the next answer to one
    uint64_t udp_asked_ = 0, udp_resent_ = 0; // diagnostics: numbers asked for again, messages sent again
    uint64_t udp_too_big_ = 0;                // messages larger than a datagram
    void udp_resend(const uint8_t *p, size_t n);
    void udp_nack(uint64_t now);
    void udp_flush();
    struct Early {
        std::string message;
        bool by_udp;
    };
    std::map<uint32_t, Early> rx_early_; // arrived before rx_next_: at most kMaxEarly (about 9 s of messages)
    uint64_t udp_hello_ms_ = 0;
    uint64_t udp_received_ = 0, udp_first_ = 0; // diagnostics: datagram messages, delivered first by UDP
    // Probes (the relay's udp.go, 'p', Status::echo): one through each socket every kProbeMs, sent straight
    // back by the relay; each socket's last kProbeWindow answered or lost. A socket whose link loses clearly
    // more than the other's is replaced by a new one (another source port: a provider between Brazil and Europe
    // spreads flows over its links by port, and one lost 19 % where the others lost 3-5 %).
    static constexpr uint64_t kProbeMs = 100, kProbeLostMs = 1000;
    static constexpr size_t kProbeWindow = 100;
    struct PathStats {
        uint32_t id = 0;           // the probes' tag for this socket (sockets are replaced, ids are not reused)
        std::vector<uint8_t> runs; // the last kProbeWindow probes, 1: answered, 0: lost (oldest first)
        size_t lost = 0;           // of them
    };
    std::vector<PathStats> udp_stats_; // as udp_socks_
    struct Probe {
        uint32_t path;
        uint64_t sent_ms;
    };
    std::map<uint32_t, Probe> probes_; // sent, not answered yet, by number
    uint32_t probe_seq_ = 0, path_ids_ = 0;
    uint64_t probe_ms_ = 0, replaced_ms_ = 0;
    uint64_t probes_sent_ = 0, probes_lost_ = 0, udp_replaced_ = 0;
    int explored_ = 0; // sockets replaced with every one losing (another port tried; a few at most)
    struct Retired {
        long long sock;
        uint64_t close_ms;
    };
    std::vector<Retired> udp_retired_; // replaced sockets, still read until the relay forgets them (its 4.5 s)
    bool probing_ = true;              // M2_PROTO_UDP_PROBE=0: none, no socket replaced
    void probe_result(uint32_t path, bool answered);
    void udp_probe(uint64_t now);
    void udp_replace(size_t i, uint64_t now, const char *why);
    // "arrived=" also by UDP (Status::echo, the relay's 'c'): through two sockets, again 200 ms and 1 s later
    struct UdpControl {
        std::string datagram;
        uint64_t at_ms;
        int sent;
    };
    std::vector<UdpControl> udp_controls_;
    long long udp_socket(); // a new datagram socket connected to the server, -1: none
    void udp_open();
    void udp_add_path();
    void udp_close();
    void udp_poll();
    void numbered(uint32_t epoch, uint32_t seq, const std::string &message, bool by_udp);
    void deliver(const std::string &message, uint32_t seq);
    // the last blocks received (no id), by number, for an xref (the second format, Status::xref)
    struct RxBlock {
        uint32_t seq;
        std::string block;
    };
    static constexpr size_t kRxBlocks = 64;
    std::deque<RxBlock> rx_blocks_;
    bool xref_ok_ = true; // M2_PROTO_XREF=0: none
    bool join_ok_ = true; // M2_PROTO_JOIN=0: a block and its token as two messages
    std::string pending_block_; // a block written, waiting for its token (the second format joins them)
    uint32_t last_xref_ = 0;    // the block the last xref named: the next names it or a later one
    bool xref_sent_ = false;
    uint64_t joined_ = 0;
    void send_pending();
    void send_message(const uint8_t *buf, size_t n, int tok);
    uint64_t xrefs_ = 0, tx_bytes_ = 0;
    const RxBlock *xref_for(const uint8_t *buf, size_t n) const;
    bool reconnecting_ = false, may_reconnect_ = true;
    uint64_t reconnect_until_ms_ = 0, next_try_ms_ = 0;
    void refused(const std::string &payload); // an E frame: its code, then fail
    void flush();
    void receive();
    void frame(uint8_t type, uint32_t epoch, const std::string &payload);
};

} // namespace app
