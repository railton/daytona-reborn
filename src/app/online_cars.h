// Online: each player's custom car, told to the others of the race, so that
// they can draw it (when they have the same car installed: app::match_car).
// A control message to the room (RelayLink::send_control, as the standings):
//
//     car=CAR:FOLDER:ID    CAR the sender's CAR NUMBER (1..8, its place in
//                          the ring), FOLDER its cars/ folder's name
//                          (percent-encoded), ID its car_identity
//     car=CAR:             the game's own car
//
// Told when the ring forms (the others' choices are cleared with it: a new
// ring, a new epoch), when the player changes car, and again every 10 s for a
// message the ring formed too late for. The relay passes it as any control
// message (only the MASTER's course and gearbox are its own). What a modified
// game could claim is only what another player's car looks like on the
// others' screens.
#pragma once

#include "app/online.h"

#include <array>
#include <cstdio>
#include <string>

namespace app::online {

class CarChoices {
public:
    struct Choice {
        bool told = false;  // a message came from that player in this ring
        std::string folder; // "" the game's own car
        std::string id;
    };
    static constexpr unsigned kRepeatFrames = 575; // 10 s of the game's 57.5 frames

    // This player's car (folder "" for the game's own); told at the next own().
    void set_own(const std::string &folder, const std::string &id) {
        if (own_.told && folder == own_.folder && (folder.empty() || id == own_.id)) return;
        own_ = {true, folder, folder.empty() ? std::string() : id};
        since_ = kRepeatFrames; // at once
    }
    const Choice &own_choice() const { return own_; }

    // Once a frame in a formed ring: a message for the room, or empty.
    std::string own(int car) {
        if (car < 1 || car > 8 || !own_.told) return {};
        if (++since_ < kRepeatFrames) return {};
        since_ = 0;
        return message(car, own_.folder, own_.id);
    }

    // A message from another player; false if it is not a car message.
    bool receive(const std::string &text) {
        if (text.rfind("car=", 0) != 0) return false;
        Choice choice;
        int car = 0;
        if (!parse(text, car, choice)) return true; // ours, malformed: ignored
        choices_[car] = choice;
        return true;
    }

    // That player's choice in this ring (told false: none came yet).
    const Choice &of(int car) const {
        static const Choice none;
        return car >= 1 && car <= 8 ? choices_[car] : none;
    }

    // A new ring: the others' choices forgotten, this player's told again.
    void clear() {
        choices_.fill({});
        since_ = kRepeatFrames;
    }

    static std::string message(int car, const std::string &folder, const std::string &id) {
        std::string text = "car=" + std::to_string(car) + ":";
        if (!folder.empty()) text += percent_encode(folder) + ":" + id;
        return text;
    }

    // "car=CAR:" or "car=CAR:FOLDER:ID"; a folder's name with a separator or
    // "..", over 64 bytes, or an id not 16 hex digits is refused.
    static bool parse(const std::string &text, int &car, Choice &choice) {
        if (text.rfind("car=", 0) != 0 || text.size() < 6 || text[5] != ':') return false;
        if (text[4] < '1' || text[4] > '8') return false;
        car = text[4] - '0';
        choice = {true, {}, {}};
        const std::string rest = text.substr(6);
        if (rest.empty()) return true;
        const size_t colon = rest.rfind(':');
        if (colon == std::string::npos) return false;
        choice.folder = percent_decode(rest.substr(0, colon));
        choice.id = rest.substr(colon + 1);
        if (choice.folder.empty() || choice.folder.size() > 64 || choice.folder == "." || choice.folder == ".." ||
            choice.folder.find_first_of("/\\:") != std::string::npos)
            return false;
        if (choice.id.size() != 16 || choice.id.find_first_not_of("0123456789abcdef") != std::string::npos) return false;
        return true;
    }

private:
    Choice own_;
    unsigned since_ = kRepeatFrames;
    std::array<Choice, 9> choices_{};
};

} // namespace app::online
