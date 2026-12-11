#include "utils/utils.hpp"
#include "cava.hpp"
#include <iostream>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <string>
#include <chrono>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <sys/prctl.h>
#include <signal.h>
#include <poll.h>
#include <cerrno>

namespace JES {
namespace {

constexpr float kGamma = 0.88f;
constexpr float kNoiseFloor = 0.045f;
constexpr float kGain  = 1.12f;

constexpr float kAttackAlpha  = 0.75f;
constexpr float kReleaseAlpha = 0.20f;

constexpr float kSnapUpTarget    = 0.15f;
constexpr float kSnapUpCurrent   = 0.1f;
constexpr float kSnapDownTarget  = 0.015f;
constexpr float kSnapDownCurrent = 0.04f;

constexpr int kMaxRestarts      = 3;
constexpr int kRestartBackoffMs = 300;
constexpr int kPollTimeoutMs    = 200;
constexpr int kLogIntervalMs    = 1000;

static const char* kCavaStderrPath = "/tmp/jes_cava_stderr.log";

static const char* kCavaConfigTemplate = R"([general]
bars = %d
framerate = 60
sleep_timer = 0
[input]
method = pulse
[output]
method = raw
raw_target = %s
data_format = binary
bit_format = 8bit
channels = %s
[smoothing]
noise_reduction = 20
)";

pid_t spawn_cava(const std::string& config_path, const std::string& pid_path) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        // Своя process group: Ctrl+C в терминале не долетает до cava.
        setpgid(0, 0);
        // Если наш родитель умрёт — cava получит SIGTERM (defense-in-depth).
        prctl(PR_SET_PDEATHSIG, SIGTERM);
        if (getppid() == 1) _exit(1);
        // Разблокируем SIGTERM/SIGINT — иначе наш kill(SIGTERM) не долетит.
        sigset_t empty; sigemptyset(&empty);
        sigprocmask(SIG_SETMASK, &empty, nullptr);

        int err_fd = open(kCavaStderrPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (err_fd >= 0) {
            dup2(err_fd, STDERR_FILENO);
            close(err_fd);
        }
        execlp("cava", "cava", "-p", config_path.c_str(), nullptr);
        _exit(127);
    }
    std::ofstream pf(pid_path);
    if (pf) pf << pid;
    return pid;
}

bool write_config(const std::string& path, int bars, const std::string& fifo, CavaType type) {
    char buf[512];
    const int n = snprintf(buf, sizeof(buf), kCavaConfigTemplate, bars, fifo.c_str(),
                           type == CavaType::widespect ? "mono" : "stereo");
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(buf)) return false;
    std::ofstream cf(path);
    if (!cf) return false;
    cf.write(buf, n);
    return cf.good();
}

inline float quantize(float v, float max_h) {
    if (v <= 0.0f) return 0.0f;
    return std::max(1.0f, std::round(v * max_h));
}

std::string hex_dump(const uint8_t* p, size_t n) {
    static const char* hx = "0123456789abcdef";
    std::string out;
    out.reserve(n * 3);
    for (size_t i = 0; i < n; ++i) {
        out.push_back(hx[p[i] >> 4]);
        out.push_back(hx[p[i] & 0xF]);
        out.push_back(' ');
    }
    return out;
}

// Ждёт pid до ~1 сек, потом SIGKILL. Возвращает true, если ребёнок собран.
void reap_child(pid_t pid, const char* who) {
    if (pid <= 0) return;
    for (int i = 0; i < 20; ++i) {
        pid_t r = waitpid(pid, nullptr, WNOHANG);
        if (r == pid) return;
        if (r < 0 && errno == ECHILD) return;   // уже собран
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    std::cerr << "[cava] " << who << " didn't die on SIGTERM, sending SIGKILL\n";
    kill(pid, SIGKILL);
    waitpid(pid, nullptr, 0);
}

} // namespace

void CavaRuntime::start(CavaData& data) {
    if (running.exchange(true)) return;

    thread = std::jthread([this, &data](std::stop_token st) {
        const char* xdg = std::getenv("XDG_RUNTIME_DIR");
        const std::string base = xdg ? xdg : "/tmp";
        const std::string uid  = std::to_string(getuid());
        fifo_path   = base + "/jes_cava_" + uid + ".fifo";
        config_path = base + "/jes_cava_" + uid + ".cfg";
        lock_path   = base + "/jes_cava_" + uid + ".lock";
        pid_path    = base + "/jes_cava_" + uid + ".pid";

            std::cerr << "[cava] thread started"
              << " uid=" << uid
              << " base=" << base
              << " fifo=" << fifo_path
              << "\n" << std::flush;

        auto fail = [this](const char* what) {
            std::cerr << "[cava] " << what << ": " << strerror(errno) << "\n";
            running = false;
        };

        int lock_fd = open(lock_path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0644);
        if (lock_fd < 0 || flock(lock_fd, LOCK_EX | LOCK_NB) < 0) {
            fail("lock failed");
            if (lock_fd >= 0) close(lock_fd);
            return;
        }

        unlink(fifo_path.c_str());

        if (mkfifo(fifo_path.c_str(), 0644) < 0) {
            fail("mkfifo"); close(lock_fd); return;
        }

        if (!write_config(config_path, bars_count, fifo_path, type)) {
            std::cerr << "[cava] cannot write config\n";
            unlink(fifo_path.c_str()); close(lock_fd);
            running = false; return;
        }

        pid_t cava_pid = spawn_cava(config_path, pid_path);
        if (cava_pid < 0) {
            std::cerr << "[cava] cannot spawn cava\n";
            unlink(fifo_path.c_str()); unlink(config_path.c_str());
            close(lock_fd); running = false; return;
        }
        
        int status = 0;
        if (waitpid(cava_pid, &status, WNOHANG) == cava_pid) {
            std::cerr << "[cava] failed to start (exited immediately with status " 
                      << WEXITSTATUS(status) << "). Check if 'cava' is installed and in PATH.\n";
            std::cerr << "[cava] stderr logged to: " << kCavaStderrPath << "\n";
            
            unlink(fifo_path.c_str()); 
            unlink(config_path.c_str());
            close(lock_fd); 
            running = false; 
            return;
        }

        // Holding both ends keeps the FIFO readable while Cava connects or restarts.
        int fifo_fd = open(fifo_path.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (fifo_fd < 0) {
            fail("cannot open FIFO");
            kill(cava_pid, SIGTERM); reap_child(cava_pid, "cava");
            unlink(fifo_path.c_str()); unlink(config_path.c_str());
            close(lock_fd); running = false; return;
        }

        const float  max_h       = static_cast<float>(max_bar_height_px);
        const size_t frame_bytes = static_cast<size_t>(bars_count);

        std::cerr << "[cava] started"
                  << " pid="         << cava_pid
                  << " bars="        << bars_count
                  << " channels=" << (type == CavaType::widespect ? "mono" : "stereo")
                  << " frame_bytes=" << frame_bytes
                  << " max_h="       << max_bar_height_px
                  << " config="      << config_path
                  << " fifo="        << fifo_path
                  << " cava_stderr=" << kCavaStderrPath
                  << "\n";

        std::vector<float>   prev_bars(bars_count, 0.0f);
        std::vector<float>   last_pushed;
        std::vector<uint8_t> acc;
        acc.reserve(frame_bytes * 8);

        uint8_t chunk[1024];
        int     restarts = 0;

        uint64_t read_calls = 0, read_bytes = 0, frames_total = 0;
        uint64_t publishes_total = 0, poll_timeouts = 0, poll_errors = 0;
        auto     last_log        = std::chrono::steady_clock::now();
        auto     last_read_at    = std::chrono::steady_clock::now();
        bool     dumped_first    = false;
        auto last_publication = std::chrono::steady_clock::time_point{};

        while (!st.stop_requested()) {
            const auto exited = waitpid(cava_pid, nullptr, WNOHANG);
            if (exited == cava_pid || (exited < 0 && errno == ECHILD)) {
                cava_pid = -1;
                if (++restarts > kMaxRestarts) {
                    std::cerr << "[cava] exited after " << kMaxRestarts
                              << " retries, see " << kCavaStderrPath << '\n';
                    break;
                }
                acc.clear();
                while (read(fifo_fd, chunk, sizeof(chunk)) > 0) {}
                std::this_thread::sleep_for(std::chrono::milliseconds(kRestartBackoffMs));
                if (st.stop_requested()) break;
                cava_pid = spawn_cava(config_path, pid_path);
                if (cava_pid < 0) break;
            }
            pollfd p{ fifo_fd, POLLIN, 0 };
            const int r = poll(&p, 1, kPollTimeoutMs);

            if (r < 0) {
                if (errno == EINTR) continue;
                ++poll_errors; fail("poll"); break;
            }
            if (r == 0) { ++poll_timeouts; goto maybe_log; }
            if (!(p.revents & (POLLIN | POLLHUP | POLLERR))) goto maybe_log;

            {
                const ssize_t n = read(fifo_fd, chunk, sizeof(chunk));

                if (n > 0) {
                    ++read_calls;
                    read_bytes += static_cast<uint64_t>(n);
                    last_read_at = std::chrono::steady_clock::now();
                    acc.insert(acc.end(), chunk, chunk + n);
                    if (!dumped_first) {
                        dumped_first = true;
                        const size_t show = std::min<size_t>(acc.size(), 80);
                        std::cerr << "[cava-log] first bytes (" << show
                                  << "): " << hex_dump(acc.data(), show) << "\n";
                    }
                } else if (n < 0 && errno != EAGAIN && errno != EINTR) {
                    fail("read FIFO");
                    break;
                }
            }

            {
                uint64_t frames_this_round = 0;
                while (acc.size() >= frame_bytes) {
                    for (int i = 0; i < bars_count; ++i) {
                        const float raw = acc[static_cast<size_t>(i)] / 255.0f;
                        const float signal = std::max(0.0f, (raw - kNoiseFloor) / (1.0f - kNoiseFloor));
                        float target = std::pow(signal, kGamma) * kGain;
                        if (target > 1.0f) target = 1.0f;

                        float& cur = prev_bars[i];
                        if (target < kSnapDownTarget && cur < kSnapDownCurrent) {
                            cur = 0.0f;
                        } else if (target > kSnapUpTarget && cur < kSnapUpCurrent) {
                            cur = target;
                        } else {
                            const float alpha = (target > cur) ? kAttackAlpha : kReleaseAlpha;
                            cur += (target - cur) * alpha;
                        }
                    }
                    acc.erase(acc.begin(), acc.begin() + frame_bytes);
                    ++frames_this_round;
                }
                frames_total += frames_this_round;
                if (frames_this_round == 0) goto maybe_log;
            }

            {
                std::vector<float> bars(bars_count);
                for (int i = 0; i < bars_count; ++i)
                    bars[i] = quantize(prev_bars[i], max_h);

                if (!(bars == last_pushed)) {
                    last_pushed = bars;
                    data.bars.store(std::make_shared<const std::vector<float>>(std::move(bars)));
                    ++publishes_total;
                    const auto published = std::chrono::steady_clock::now();
                    if (published - last_publication >= cava_activity_window) wake_ui(update_fd);
                    last_publication = published;
                }
                restarts = 0;
            }

        maybe_log:
            {
                auto now = std::chrono::steady_clock::now();
                const auto since_log = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_log).count();
                if (since_log < kLogIntervalMs) continue;

                // (комментированный лог — оставлен как в оригинале)

                read_calls = read_bytes = frames_total = 0;
                publishes_total = poll_timeouts = 0;
                last_log = now;
                (void)poll_errors;
                (void)last_read_at;
            }
        }

        // ── Cleanup ──
        // Явный SIGTERM + неблокирующий waitpid, иначе висим если cava не умирает.
        if (cava_pid > 0) {
            kill(cava_pid, SIGTERM);
            reap_child(cava_pid, "cava");
        }

        data.bars.store(nullptr);
        wake_ui(update_fd);
        close(fifo_fd);
        unlink(fifo_path.c_str());
        unlink(config_path.c_str());
        unlink(pid_path.c_str());
        close(lock_fd);
        std::cerr << "[cava] thread stopped\n";
        running = false;
    });
}

void CavaRuntime::stop() {
    if (thread.joinable()) { thread.request_stop(); thread.join(); }
}

} // namespace JES
