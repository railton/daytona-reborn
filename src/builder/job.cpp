#include "builder/job.h"

#include "builder/fsutil.h"

#include <chrono>
#include <cstdio>
#include <ctime>

namespace builder {

namespace {
constexpr size_t kMaxLines = 100000;
}

void Ctx::log(const std::string &line) { job_.append(line); }

void Ctx::progress(float fraction, const std::string &detail) {
    std::lock_guard<std::mutex> lock(job_.mutex_);
    job_.views_[step_].progress = fraction;
    if (!detail.empty()) job_.views_[step_].detail = detail;
}

void Ctx::detail(const std::string &detail) {
    std::lock_guard<std::mutex> lock(job_.mutex_);
    job_.views_[step_].detail = detail;
}

bool Ctx::cancelled() const { return job_.cancel_; }
const std::atomic<bool> &Ctx::cancel_flag() const { return job_.cancel_; }

std::string format_message(const std::string &key, const std::string &arg) {
    std::string out = key;
    const size_t at = out.find("%s");
    if (at != std::string::npos) out.replace(at, 2, arg);
    return out;
}

bool Ctx::fail(const char *key, const std::string &arg) {
    {
        std::lock_guard<std::mutex> lock(job_.mutex_);
        if (job_.error_key_.empty()) job_.error_key_ = key, job_.error_arg_ = arg;
    }
    job_.append("builder: " + format_message(key, arg));
    return false;
}

Job::~Job() {
    cancel();
    if (thread_.joinable()) thread_.join();
}

void Job::add(const std::string &title, Work work) {
    StepView v;
    v.title = title;
    views_.push_back(v);
    work_.push_back(std::move(work));
}

void Job::start(const std::string &log_path) {
    log_path_ = log_path;
    started_ = running_ = true;
    thread_ = std::thread([this] { run(); });
}

void Job::cancel() { cancel_ = true; }

void Job::append(const std::string &line) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (log_.size() < kMaxLines) log_.push_back(line); // the file keeps everything
    else if (log_.size() == kMaxLines) log_.push_back("builder: (the rest is in the log file)");
    if (!log_path_.empty())
        if (std::FILE *f = open_file(log_path_, "ab")) {
            std::fwrite(line.data(), 1, line.size(), f);
            std::fputc('\n', f);
            std::fclose(f);
        }
}

void Job::run() {
    {
        char stamp[64];
        const std::time_t now = std::time(nullptr);
        std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", std::localtime(&now));
        append(std::string("builder: started ") + stamp);
    }
    bool ok = true;
    for (size_t i = 0; i < work_.size(); ++i) {
        if (cancel_) {
            ok = false;
            break;
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            views_[i].state = StepState::Running;
        }
        append("== " + views_[i].title);
        const auto t0 = std::chrono::steady_clock::now();
        Ctx ctx(*this, i);
        const bool step_ok = work_[i](ctx) && !cancel_;
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            views_[i].state = step_ok ? StepState::Done : StepState::Failed;
            views_[i].seconds = secs;
            if (step_ok) views_[i].progress = 1;
        }
        if (!step_ok) {
            ok = false;
            if (cancel_) append("builder: cancelled");
            break;
        }
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto &v : views_)
            if (v.state == StepState::Pending) v.state = StepState::Skipped;
        ok_ = ok;
    }
    append(ok ? "builder: finished" : "builder: stopped");
    finished_ = true;
    running_ = false;
}

std::vector<StepView> Job::steps() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return views_;
}

std::string Job::error() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return error_key_.empty() ? std::string() : format_message(error_key_, error_arg_);
}

void Job::error_parts(std::string &key, std::string &arg) const {
    std::lock_guard<std::mutex> lock(mutex_);
    key = error_key_, arg = error_arg_;
}

size_t Job::log_lines(size_t from, std::vector<std::string> &out) const {
    std::lock_guard<std::mutex> lock(mutex_);
    out.clear();
    for (size_t i = from; i < log_.size(); ++i) out.push_back(log_[i]);
    return log_.size();
}

std::string Job::log_text() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string s;
    for (const auto &l : log_) s += l + "\n";
    return s;
}

} // namespace builder
