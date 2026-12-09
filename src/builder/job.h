// The Daytona Builder's work: a list of steps run one after the other on a
// thread of their own, each with its state, progress and a detail line the
// screen shows, and the whole output kept as a log (on screen and in
// logs/builder.log). Cancel stops the program running and the steps after.
#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace builder {

enum class StepState { Pending, Running, Done, Failed, Skipped };

struct StepView {
    std::string title; // English (translated when drawn)
    StepState state = StepState::Pending;
    float progress = -1; // 0..1, or -1: no measure (a spinner)
    std::string detail;  // "412/803", "120 / 250 MB"
    double seconds = 0;  // how long it ran
};

class Job;

// The key's %s replaced by arg.
std::string format_message(const std::string &key, const std::string &arg);

// What a step's work gets: its log, its progress, the Cancel flag.
class Ctx {
  public:
    Ctx(Job &job, size_t step) : job_(job), step_(step) {}
    void log(const std::string &line);
    void progress(float fraction, const std::string &detail = {});
    void detail(const std::string &detail);
    bool cancelled() const;
    const std::atomic<bool> &cancel_flag() const;
    // The step's failure: an English text (TXN-marked: the screen shows it
    // translated) whose %s, if any, is `arg` (a path, a tool's name).
    bool fail(const char *key, const std::string &arg = {});

  private:
    Job &job_;
    size_t step_;
};

class Job {
  public:
    using Work = std::function<bool(Ctx &)>; // false: the step failed (Ctx::fail says why)
    ~Job();
    void add(const std::string &title, Work work);
    // Starts the steps on a thread; the log also goes to log_path (appended).
    void start(const std::string &log_path);
    void cancel();
    bool running() const { return running_; }
    bool started() const { return started_; }
    bool succeeded() const { return finished_ && ok_; }
    bool finished() const { return finished_; }
    bool was_cancelled() const { return cancel_; }

    std::vector<StepView> steps() const;
    std::string error() const; // English, for the log
    // The failure as fail() gave it: the text's key and its argument.
    void error_parts(std::string &key, std::string &arg) const;
    // Lines from `from` on (the log only grows; on screen it stops at 100000 lines).
    size_t log_lines(size_t from, std::vector<std::string> &out) const;
    std::string log_text() const;

  private:
    friend class Ctx;
    void run();
    void append(const std::string &line);

    mutable std::mutex mutex_;
    std::vector<StepView> views_;
    std::vector<Work> work_;
    std::vector<std::string> log_;
    std::string error_key_, error_arg_;
    std::string log_path_;
    std::thread thread_;
    std::atomic<bool> cancel_{false}, running_{false}, finished_{false}, started_{false};
    bool ok_ = false;
};

} // namespace builder
