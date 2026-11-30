// Android: the game's printf/fprintf messages ("daytona: ...") go to stdout
// and stderr, which Android discards. This sends both, a line at a time, to
// the system log under the tag "daytona" (adb logcat -s daytona), where the
// desktop builds write them to the terminal or the log file.
#pragma once

#ifdef SDL_PLATFORM_ANDROID
#include <android/log.h>
#include <unistd.h>

#include <cstdio>
#include <thread>

namespace app {

inline void stdio_to_logcat() {
    static bool started = false;
    if (started) return;
    int fds[2];
    if (pipe(fds) != 0) return;
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    dup2(fds[1], STDOUT_FILENO);
    dup2(fds[1], STDERR_FILENO);
    close(fds[1]);
    started = true;
    std::thread([fd = fds[0]] {
        char buf[1024];
        size_t used = 0;
        for (;;) {
            const ssize_t n = read(fd, buf + used, sizeof buf - 1 - used);
            if (n <= 0) break;
            used += size_t(n);
            size_t start = 0;
            for (size_t i = 0; i < used; ++i)
                if (buf[i] == '\n') {
                    buf[i] = 0;
                    __android_log_write(ANDROID_LOG_INFO, "daytona", buf + start);
                    start = i + 1;
                }
            if (start == 0 && used == sizeof buf - 1) { // a line longer than the buffer: in pieces
                buf[used] = 0;
                __android_log_write(ANDROID_LOG_INFO, "daytona", buf);
                used = 0;
            } else if (start > 0) {
                for (size_t i = start; i < used; ++i) buf[i - start] = buf[i];
                used -= start;
            }
        }
    }).detach();
}

} // namespace app
#endif
