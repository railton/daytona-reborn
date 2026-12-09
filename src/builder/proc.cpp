#include "builder/proc.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

namespace builder {

std::string quote_windows_arg(const std::string &arg) {
    if (!arg.empty() && arg.find_first_of(" \t\n\v\"") == std::string::npos) return arg;
    std::string out = "\"";
    size_t slashes = 0;
    for (char c : arg) {
        if (c == '\\') {
            ++slashes;
            continue;
        }
        if (c == '"') out.append(slashes * 2 + 1, '\\');
        else out.append(slashes, '\\');
        slashes = 0;
        out += c;
    }
    out.append(slashes * 2, '\\'); // before the closing quote
    out += '"';
    return out;
}

namespace {

using Clock = std::chrono::steady_clock;

#ifdef _WIN32

std::wstring wide(const std::string &s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

std::string narrow(const std::wstring &w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

std::string last_error(const char *what) {
    wchar_t *msg = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
                   GetLastError(), 0, (LPWSTR)&msg, 0, nullptr);
    std::string out = std::string(what) + ": " + (msg ? narrow(msg) : std::string("error"));
    if (msg) LocalFree(msg);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return out;
}

// The builder's environment with `over` set on top (names compared without
// case, as Windows does: "Path" is PATH), as CreateProcessW's block.
std::wstring environment_block(const std::vector<std::pair<std::string, std::string>> &over) {
    std::vector<std::wstring> vars;
    if (wchar_t *env = GetEnvironmentStringsW()) {
        for (const wchar_t *p = env; *p; p += wcslen(p) + 1) vars.emplace_back(p);
        FreeEnvironmentStringsW(env);
    }
    for (const auto &[name, value] : over) {
        const std::wstring wname = wide(name);
        std::erase_if(vars, [&](const std::wstring &v) {
            const size_t eq = v.find(L'=', 1);
            return eq != std::wstring::npos && eq == wname.size() && _wcsnicmp(v.c_str(), wname.c_str(), eq) == 0;
        });
        vars.push_back(wname + L"=" + wide(value));
    }
    std::wstring block;
    for (const auto &v : vars) block += v + L'\0';
    block += L'\0';
    return block;
}

std::wstring command_line(const std::vector<std::string> &args) {
    std::string line;
    for (const auto &a : args) {
        if (!line.empty()) line += ' ';
        line += quote_windows_arg(a);
    }
    return wide(line);
}

#else

std::vector<std::string> environment_list(const std::vector<std::pair<std::string, std::string>> &over) {
    std::vector<std::string> vars;
    for (char **e = environ; e && *e; ++e) vars.emplace_back(*e);
    for (const auto &[name, value] : over) {
        std::erase_if(vars, [&](const std::string &v) { return v.size() > name.size() && v.compare(0, name.size(), name) == 0 && v[name.size()] == '='; });
        vars.push_back(name + "=" + value);
    }
    return vars;
}

#endif

std::string program_path(const std::string &name) {
    if (name.find('/') != std::string::npos || name.find('\\') != std::string::npos) return name;
    const std::string found = find_on_path(name);
    return found.empty() ? name : found;
}

} // namespace

std::string find_on_path(const std::string &name) {
    const char *path = std::getenv("PATH");
    if (!path) return {};
#ifdef _WIN32
    const char sep = ';';
    const char *exts[] = {"", ".exe"};
#else
    const char sep = ':';
    const char *exts[] = {""};
#endif
    std::string dirs = path;
    size_t start = 0;
    while (start <= dirs.size()) {
        size_t end = dirs.find(sep, start);
        if (end == std::string::npos) end = dirs.size();
        std::string dir = dirs.substr(start, end - start);
        start = end + 1;
        if (dir.empty()) continue;
        for (const char *ext : exts) {
            const std::string file = dir + "/" + name + ext;
#ifdef _WIN32
            const DWORD attr = GetFileAttributesW(wide(file).c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) return file;
#else
            struct stat st;
            if (stat(file.c_str(), &st) == 0 && S_ISREG(st.st_mode) && access(file.c_str(), X_OK) == 0) return file;
#endif
        }
    }
    return {};
}

#ifdef _WIN32

int run(const Command &cmd, const std::function<void(const std::string &)> &on_line, const std::atomic<bool> &cancel,
        std::string *error) {
    if (cmd.args.empty()) return kNotStarted;
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE out_read = nullptr, out_write = nullptr, in_read = nullptr, in_write = nullptr;
    if (!CreatePipe(&out_read, &out_write, &sa, 0)) {
        if (error) *error = last_error("CreatePipe");
        return kNotStarted;
    }
    SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
    if (!cmd.input.empty()) {
        CreatePipe(&in_read, &in_write, &sa, 0);
        SetHandleInformation(in_write, HANDLE_FLAG_INHERIT, 0);
    } else {
        in_read = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    }
    // Every process it starts (Ninja's compilers) goes into the job: Cancel
    // ends them all, and so does the builder closing.
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits);

    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = in_read;
    si.hStdOutput = out_write;
    si.hStdError = out_write;
    PROCESS_INFORMATION pi{};
    std::wstring line = command_line({program_path(cmd.args[0])});
    for (size_t i = 1; i < cmd.args.size(); ++i) line += L" " + wide(quote_windows_arg(cmd.args[i]));
    std::wstring env = environment_block(cmd.env);
    const std::wstring cwd = wide(cmd.cwd);
    const BOOL ok = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE,
                                   CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED, env.data(),
                                   cwd.empty() ? nullptr : cwd.c_str(), &si, &pi);
    CloseHandle(out_write);
    if (in_read) CloseHandle(in_read);
    if (!ok) {
        if (error) *error = last_error(("cannot start " + cmd.args[0]).c_str());
        CloseHandle(out_read);
        if (in_write) CloseHandle(in_write);
        CloseHandle(job);
        return kNotStarted;
    }
    AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    if (in_write) {
        DWORD written = 0;
        WriteFile(in_write, cmd.input.data(), (DWORD)cmd.input.size(), &written, nullptr);
        CloseHandle(in_write);
    }

    LineSplitter split;
    auto emit = [&](const std::string &l) { on_line(l); };
    char buf[8192];
    auto last_tick = Clock::now();
    bool exited = false, cancelled = false;
    while (true) {
        DWORD avail = 0;
        const BOOL alive_pipe = PeekNamedPipe(out_read, nullptr, 0, nullptr, &avail, nullptr);
        if (alive_pipe && avail > 0) {
            DWORD n = 0;
            if (ReadFile(out_read, buf, (DWORD)std::min<size_t>(sizeof buf, avail), &n, nullptr) && n > 0) split.feed(buf, n, emit);
            continue;
        }
        if (!alive_pipe || exited) break; // every writer closed, or the program ended and its output is read
        if (cancel) {
            TerminateJobObject(job, 1);
            cancelled = true;
            break;
        }
        exited = WaitForSingleObject(pi.hProcess, 15) == WAIT_OBJECT_0;
        if (cmd.tick && Clock::now() - last_tick > std::chrono::milliseconds(100)) {
            cmd.tick();
            last_tick = Clock::now();
        }
    }
    split.finish(emit);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(out_read);
    CloseHandle(job); // ends anything it left running (KILL_ON_JOB_CLOSE)
    return cancelled ? kCancelled : (int)code;
}

bool launch(const std::vector<std::string> &args, const std::string &cwd, std::string *error) {
    if (args.empty()) return false;
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    std::wstring line = command_line(args);
    const std::wstring dir = wide(cwd);
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NEW_PROCESS_GROUP, nullptr,
                        dir.empty() ? nullptr : dir.c_str(), &si, &pi)) {
        if (error) *error = last_error(("cannot start " + args[0]).c_str());
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

#else

int run(const Command &cmd, const std::function<void(const std::string &)> &on_line, const std::atomic<bool> &cancel,
        std::string *error) {
    if (cmd.args.empty()) return kNotStarted;
    const std::string program = program_path(cmd.args[0]);
    std::vector<std::string> env = environment_list(cmd.env);
    std::vector<char *> argv, envp;
    std::vector<std::string> args = cmd.args;
    args[0] = program;
    for (auto &a : args) argv.push_back(a.data());
    argv.push_back(nullptr);
    for (auto &e : env) envp.push_back(e.data());
    envp.push_back(nullptr);

    int out[2], in[2] = {-1, -1};
    if (pipe(out) != 0 || (!cmd.input.empty() && pipe(in) != 0)) {
        if (error) *error = std::string("pipe: ") + std::strerror(errno);
        return kNotStarted;
    }
    int report[2]; // exec's failure, told back to the parent
    if (pipe(report) != 0) {
        if (error) *error = std::string("pipe: ") + std::strerror(errno);
        return kNotStarted;
    }
    fcntl(report[1], F_SETFD, FD_CLOEXEC);
    const pid_t pid = fork();
    if (pid < 0) {
        if (error) *error = std::string("fork: ") + std::strerror(errno);
        return kNotStarted;
    }
    if (pid == 0) {
        setpgid(0, 0);
        if (in[0] >= 0) dup2(in[0], 0);
        else {
            const int null = open("/dev/null", O_RDONLY);
            if (null >= 0) dup2(null, 0);
        }
        dup2(out[1], 1);
        dup2(out[1], 2);
        close(out[0]);
        close(report[0]);
        if (in[1] >= 0) close(in[1]);
        if (!cmd.cwd.empty() && chdir(cmd.cwd.c_str()) != 0) {
            const int e = errno;
            (void)!write(report[1], &e, sizeof e);
            _exit(127);
        }
        execve(program.c_str(), argv.data(), envp.data());
        const int e = errno;
        (void)!write(report[1], &e, sizeof e);
        _exit(127);
    }
    setpgid(pid, pid);
    close(out[1]);
    close(report[1]);
    int exec_errno = 0;
    if (read(report[0], &exec_errno, sizeof exec_errno) == (ssize_t)sizeof exec_errno) {
        close(report[0]);
        close(out[0]);
        if (in[0] >= 0) close(in[0]), close(in[1]);
        waitpid(pid, nullptr, 0);
        if (error) *error = "cannot start " + cmd.args[0] + ": " + std::strerror(exec_errno);
        return kNotStarted;
    }
    close(report[0]);
    if (in[0] >= 0) {
        close(in[0]);
        size_t done = 0;
        while (done < cmd.input.size()) {
            const ssize_t n = write(in[1], cmd.input.data() + done, cmd.input.size() - done);
            if (n <= 0) break;
            done += (size_t)n;
        }
        close(in[1]);
    }

    LineSplitter split;
    auto emit = [&](const std::string &l) { on_line(l); };
    char buf[8192];
    auto last_tick = Clock::now();
    bool exited = false, cancelled = false;
    int status = 0;
    while (true) {
        pollfd p{out[0], POLLIN, 0};
        const int ready = poll(&p, 1, exited ? 0 : 15);
        if (ready > 0) {
            const ssize_t n = read(out[0], buf, sizeof buf);
            if (n > 0) {
                split.feed(buf, (size_t)n, emit);
                continue;
            }
            break; // every writer closed
        }
        if (exited) break; // ended, and nothing more to read now
        if (cancel) {
            kill(-pid, SIGTERM);
            for (int i = 0; i < 150 && waitpid(pid, &status, WNOHANG) == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
            kill(-pid, SIGKILL);
            cancelled = true;
            break;
        }
        if (waitpid(pid, &status, WNOHANG) == pid) exited = true;
        if (cmd.tick && Clock::now() - last_tick > std::chrono::milliseconds(100)) {
            cmd.tick();
            last_tick = Clock::now();
        }
    }
    split.finish(emit);
    close(out[0]);
    if (!exited) waitpid(pid, &status, 0);
    if (cancelled) return kCancelled;
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
    return 1;
}

bool launch(const std::vector<std::string> &args, const std::string &cwd, std::string *error) {
    if (args.empty()) return false;
    std::vector<std::string> a = args;
    a[0] = program_path(a[0]);
    std::vector<char *> argv;
    for (auto &s : a) argv.push_back(s.data());
    argv.push_back(nullptr);
    const pid_t pid = fork();
    if (pid < 0) {
        if (error) *error = std::string("fork: ") + std::strerror(errno);
        return false;
    }
    if (pid == 0) { // a grandchild of its own session: not the builder's child, not stopped with it
        setsid();
        if (fork() != 0) _exit(0);
        if (!cwd.empty() && chdir(cwd.c_str()) != 0) _exit(127);
        execv(argv[0], argv.data());
        _exit(127);
    }
    waitpid(pid, nullptr, 0);
    return true;
}

#endif

} // namespace builder
