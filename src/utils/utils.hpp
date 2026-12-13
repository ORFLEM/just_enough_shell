#pragma once
#include <filesystem>
#include <unistd.h>
#include <limits.h>
#include <string>
#include <thread>
#include <chrono>
#include <functional>
#include <cstdio>
#include <iostream>

#include <cerrno>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/prctl.h>
#include <sys/eventfd.h>
#include <cstdint>

namespace JES {

inline void wake_ui(int fd) {
    if (fd < 0) return;
    const std::uint64_t one = 1;
    ssize_t result;
    do { result = write(fd, &one, sizeof(one)); } while (result < 0 && errno == EINTR);
}


inline std::string exec_command(const std::string& cmd) {
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return "";
    char buffer[4096];
    std::string result;
    while (fgets(buffer, sizeof(buffer), pipe)) result += buffer;
    pclose(pipe);
    return result;
}

// Silence children launched from a GUI. Keep diagnostics in JES itself and
// avoid changing the daemon's process-wide descriptors.
inline bool quiet_child_stdio() {
    const int fd = open("/dev/null", O_RDWR | O_CLOEXEC);
    if (fd < 0) return false;
    bool ok = true;
    for (int target : {STDIN_FILENO, STDOUT_FILENO, STDERR_FILENO}) {
        if (target == fd) ok &= fcntl(target, F_SETFD, 0) == 0;
        else ok &= dup2(fd, target) >= 0;
    }
    if (fd > STDERR_FILENO) close(fd);
    return ok;
}

// Детач: fork → setsid → fork → внук (exec shell). Родитель ждёт первого ребёнка.
// PDEATHSIG(SIGTERM) на первом ребёнке — если внешний родитель умрёт до waitpid,
// ребёнок получит SIGTERM. Внук — независимый daemon, PDEATHSIG ему не ставим.
inline void exec_detached(const std::string& cmd, bool quiet = false) {
    sigset_t empty;
    sigemptyset(&empty);

    pid_t pid = fork();
    if (pid < 0) return;
    if (pid == 0) {
        // первый ребёнок: умрёт после fork, но получит сигнал, если родителя убьют
        prctl(PR_SET_PDEATHSIG, SIGTERM);
        if (getppid() == 1) _exit(0);
        setsid();
        sigprocmask(SIG_SETMASK, &empty, nullptr);

        pid_t pid2 = fork();
        if (pid2 < 0) _exit(1);
        if (pid2 > 0) _exit(0);

        // внук: независимый daemon
        sigprocmask(SIG_SETMASK, &empty, nullptr);
        if (quiet && !quiet_child_stdio()) _exit(126);
        execl("/bin/sh", "sh", "-c", cmd.c_str(), (char*)nullptr);
        _exit(127);
    }
    waitpid(pid, nullptr, 0);
}

inline std::string get_exe_dir() {
    char result[PATH_MAX];
    ssize_t count = readlink("/proc/self/exe", result, PATH_MAX);
    if (count != -1) {
        return std::filesystem::path(std::string(result, count)).parent_path().string();
    }
    return ".";
}

inline std::string get_scripts_path() {
    std::filesystem::path exe_dir = get_exe_dir();
    for (const auto& candidate : {exe_dir / "../share/my-widget/scripts",
                                  exe_dir / "share/my-widget/scripts",
                                  exe_dir / "../src/scripts", exe_dir / "../scripts"}) {
        std::error_code ec;
        if (std::filesystem::is_directory(candidate,ec)) return std::filesystem::canonical(candidate,ec).string();
    }
    return (exe_dir / "scripts").string();
}

inline std::jthread spawn_stream(const std::string& cmd,
                                  std::function<void(const std::string&)> on_line)
{
    return std::jthread([cmd, on_line](std::stop_token st) {
        const int stop_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
        if (stop_fd < 0) return;
        struct StopFd {
            int fd;
            ~StopFd() { close(fd); }
        } stop_event{stop_fd};
        std::stop_callback stop_wakeup(st, [stop_fd] { wake_ui(stop_fd); });
        if (st.stop_requested()) return;
        int pfd[2];
        if (pipe2(pfd, O_CLOEXEC) < 0) return;
        
        pid_t pid = fork();
        if (pid < 0) { close(pfd[0]); close(pfd[1]); return; }
        
        if (pid == 0) {
            setpgid(0, 0);
            prctl(PR_SET_PDEATHSIG, SIGTERM);
            if (getppid() == 1) _exit(1);
            sigset_t empty; sigemptyset(&empty);
            sigprocmask(SIG_SETMASK, &empty, nullptr);
            close(pfd[0]);
            dup2(pfd[1], STDOUT_FILENO);
            close(pfd[1]);
            execl("/bin/sh", "sh", "-c", cmd.c_str(), (char*)nullptr);
            _exit(127);
        }
        
        setpgid(pid, pid);
        close(pfd[1]);
        int fd = pfd[0];
        std::string buf;
        char chunk[4096];
        
        while (!st.stop_requested()) {
            pollfd fds[]{{fd, POLLIN, 0}, {stop_fd, POLLIN, 0}};
            const int result = poll(fds, 2, -1);
            if (result < 0 && errno == EINTR) continue;
            if (result < 0 || fds[1].revents || !(fds[0].revents & POLLIN)) break;
            
            ssize_t n = read(fd, chunk, sizeof(chunk));
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) break;
            
            buf.append(chunk, n);
            size_t pos;
            while ((pos = buf.find('\n')) != std::string::npos) {
                on_line(buf.substr(0, pos + 1));
                buf.erase(0, pos + 1);
            }
        }
        
        kill(-pid, SIGTERM);
        for (int i = 0; i < 5; ++i) {  // ← было 20, стало 5
            if (waitpid(pid, nullptr, WNOHANG) == pid) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        kill(-pid, SIGKILL);
        waitpid(pid, nullptr, 0);
        close(fd);
    });
}

} // namespace JES
