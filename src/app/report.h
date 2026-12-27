// Reporting a problem: the game's log (Config::logs_dir) and the project's
// page of issues on GitHub (DAYTONA_UPDATE_REPO). For the About screen's Help
// tab and Settings > Advanced > Game > Logs. A phone's log is copied to the
// clipboard, to paste into the issue: its file managers do not show the
// app's folder (a computer connected by USB does).
#pragma once

#include <string>

namespace app::report {

std::string log_file();                 // this session's log, with its folder
std::string previous_log_name();        // the session before's, without the folder
bool open_issue();                      // the page of a new issue, in the browser
bool open_logs_folder();                // in the system's file manager
bool copy_logs();                       // the session before's and this one's, their ends, to the clipboard
std::string tail(std::string text, size_t most); // its last whole lines, at most that many bytes

} // namespace app::report
