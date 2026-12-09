// Running the build's programs (CMake, Ninja, the recompilers, curl, Java)
// from the Daytona Builder: their output read line by line, the whole
// process tree stopped on Cancel, no console window on Windows.
//
// SDL's process API is not used: on Windows a program started without a
// console window ("background") always reports exit code 0 there, and the
// build needs the real one. Windows: CreateProcessW in a Job Object (Cancel
// ends every process in it: Ninja's compilers too). POSIX: fork and exec in
// a process group of its own (Cancel signals the group).
#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace builder {

struct Command {
    std::vector<std::string> args; // args[0]: the program, a path or a name looked up on PATH
    std::string cwd;               // empty: the builder's own
    std::vector<std::pair<std::string, std::string>> env; // set over the builder's environment
    std::string input;             // written to its standard input, which is then closed
    std::function<void()> tick;    // called about 10 times a second while it runs
};

constexpr int kNotStarted = -1000;
constexpr int kCancelled = -1001;

// Runs `cmd` to the end. Each line of its output (standard output and error
// together) goes to on_line. Returns its exit code; kNotStarted (the reason
// in *error); kCancelled once `cancel` turned true (the process tree is
// stopped first).
int run(const Command &cmd, const std::function<void(const std::string &)> &on_line, const std::atomic<bool> &cancel,
        std::string *error = nullptr);

// Starts a program on its own (the game) and does not wait for it.
bool launch(const std::vector<std::string> &args, const std::string &cwd, std::string *error = nullptr);

// The full path of a program found on PATH (Windows: also with .exe), or "".
std::string find_on_path(const std::string &name);

// Output chunks into lines: "\n", "\r\n", and a lone "\r" (progress bars
// redraw their line with it) each end one. Empty lines are dropped.
class LineSplitter {
  public:
    template <typename F> void feed(const char *data, size_t n, F &&emit) {
        for (size_t i = 0; i < n; ++i) {
            const char c = data[i];
            if (c == '\n' || c == '\r') {
                if (!line_.empty()) emit(line_);
                line_.clear();
            } else {
                line_ += c;
            }
        }
    }
    template <typename F> void finish(F &&emit) {
        if (!line_.empty()) emit(line_);
        line_.clear();
    }

  private:
    std::string line_;
};

// Windows' quoting of one argument for a command line (CommandLineToArgvW's
// rules: backslashes before a quote are doubled). Exposed for its test.
std::string quote_windows_arg(const std::string &arg);

} // namespace builder
