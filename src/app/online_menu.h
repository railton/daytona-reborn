// The home menu's Online screen: join a room with an invite code, or connect
// to a daytona-relay server, choose the room's race settings and create it
// (its invite code to pass on); then the room's players, until its owner
// starts the race.
#pragma once

#include "app/config.h"
#include "app/online.h"

#include <memory>
#include <string>
#include <vector>

struct ImFont;

namespace app {

class RelayLink;
class ServerPicker;

class OnlineMenu {
public:
    enum Action { Stay, Back, Connect, Leave, Resume, Begin, Settings };
    // picker: the server list and the choice (outlives this).
    explicit OnlineMenu(ServerPicker &picker);
    ~OnlineMenu();
    // link: the current room's connection, or null; racing: its game runs.
    Action draw(Config &cfg, const RelayLink *link, bool racing, const std::string &message);
    // After Connect: where, and how to introduce ourselves.
    const std::string &server() const { return server_; }
    const online::Hello &hello() const { return hello_; }
    // The room's password (its invite code holds it): set when the home
    // screen joins or creates one.
    const std::string &room_password() const { return room_password_; }
    void set_room_password(const std::string &password) { room_password_ = password; }
    // The saved name, server and password again (changed on the home screen).
    void reload() { init_ = false; auto_connect_ = false; }
    // The home screen's fonts (HomeMenu::display_font, body_font).
    void set_fonts(ImFont *display, ImFont *body) { display_ = display, body_ = body; }

private:
    ServerPicker &picker_;
    bool init_ = false;
    char name_[64] = {}, server_buf_[128] = {}, password_[64] = {}, invite_[256] = {};
    std::string server_, error_;
    online::Hello hello_;
    std::string room_password_; // the password of the room we are in (for its invite)
    bool copied_ = false;
    bool advanced_ = false;            // a phone: the room's other settings shown (Advanced)
    float scroll_ = 0;                 // a phone: the settings panel taller than the screen, scrolled by a drag
    // Create: the server asked for its defaults (Connect), then the room's settings
    std::unique_ptr<RelayLink> probe_; // the info request in flight
    std::string probed_;               // the server (and password) that answered; empty: not connected
    std::vector<int> choice_;          // per room option (room_options() in the .cpp), the value picked
    bool ask_password_ = false;        // the server asked for one (or one is saved): show its field
    bool newer_online_ = false;        // the server races with a newer game online version (game_online=)
    bool auto_connect_ = false;        // the saved server was asked when the screen opened
    ImFont *display_ = nullptr, *body_ = nullptr;
    // Outside a room: the room's settings, in the home screen's look.
    Action draw_settings(Config &cfg, const RelayLink *link, const std::string &message);
    // In a room (or connecting to one): its players, in the same look.
    Action draw_room(const online::Status &st, const std::string &code, bool connecting, const std::string &server,
                     bool racing, bool link_ready, const std::string &message);
    void load(const Config &cfg);
    void connect(const Config &cfg); // asks the saved server, or the address typed, for its defaults
    void connected(const Config &cfg, const std::vector<std::pair<std::string, std::string>> &defaults);
    std::string room_settings() const;
};

} // namespace app
