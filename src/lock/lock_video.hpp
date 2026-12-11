#pragma once

#include <vw/scene.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/eventfd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace JES {
// One per locker, not per output. Only the worker owns decoder processes.
// The event loop publishes requests and consumes immutable bitmap snapshots.
class LockVideo {
    using Clock = std::chrono::steady_clock;
    using Bitmap = std::shared_ptr<const vw::Bitmap>;
    using Path = std::filesystem::path;
    using Args = std::vector<std::string>;

    struct Fd {
        int value = -1;
        explicit Fd(int fd = -1) : value(fd) {}
        ~Fd() { if (value >= 0) close(value); }
        Fd(const Fd&) = delete;
        Fd& operator=(const Fd&) = delete;
    };

    class Child {
        Fd reader_;
        pid_t pid_ = -1;
    public:
        Child(Args args, int source) {
            int pipe[2]{-1,-1};
            if (pipe2(pipe, O_CLOEXEC) < 0) return;
            reader_.value = pipe[0];
            Fd writer(pipe[1]);
            // Child receives a pinned, seekable file, not a path or URL
            // that FFmpeg could reopen differently after validation.
            posix_spawn_file_actions_t actions;
            if (posix_spawn_file_actions_init(&actions)) return;
            int err = posix_spawn_file_actions_adddup2(&actions, writer.value, STDOUT_FILENO);
            if (!err) err = posix_spawn_file_actions_adddup2(&actions, source, 9);
            if (!err) err = posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
            if (!err) err = posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
            posix_spawnattr_t attr;
            const bool attr_ready = posix_spawnattr_init(&attr) == 0;
            if (!err && !attr_ready) err = EINVAL;
            sigset_t empty;
            sigemptyset(&empty);
            if (!err) err = posix_spawnattr_setsigmask(&attr, &empty);
            if (!err) err = posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK);
            std::vector<char*> argv;
            for (auto& arg : args) argv.push_back(arg.data());
            argv.push_back(nullptr);
            if (!err && posix_spawnp(&pid_, argv[0], &actions, &attr, argv.data(), environ)) pid_ = -1;
            if (attr_ready) posix_spawnattr_destroy(&attr);
            posix_spawn_file_actions_destroy(&actions);
        }
        ~Child() {
            if (pid_ <= 0) return;
            // Do not wait for an FFmpeg drain on suspend or unlock.
            int status;
            pid_t done;
            do { done = waitpid(pid_, &status, WNOHANG); } while (done < 0 && errno == EINTR);
            if (done == 0) {
                kill(pid_, SIGKILL);
                while (waitpid(pid_, nullptr, 0) < 0 && errno == EINTR) {}
            }
        }
        Child(const Child&) = delete;
        Child& operator=(const Child&) = delete;

        template<class Current>
        ssize_t read_some(void* dst, std::size_t count, Clock::time_point deadline,
                          const Current& current) const {
            while (pid_ > 0 && current() && Clock::now() < deadline) {
                pollfd fd{reader_.value, POLLIN, 0};
                const int result = poll(&fd, 1, 25);
                if (result > 0) {
                    const auto n = read(reader_.value, dst, count);
                    if (n < 0 && errno == EINTR) continue;
                    return n;
                }
                if (result < 0 && errno != EINTR) return -1;
            }
            return -1;
        }
    };

    Fd updates_{eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK)};
    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    Path path_;
    bool active_ = false;
    Bitmap latest_, poster_;
    std::atomic_uint64_t generation_{0};
    std::jthread worker_{[this](std::stop_token stop) { work(stop); }};

    static std::string demuxer(const Path& path) {
        auto ext = path.extension().string();
        for (auto& c : ext) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (ext == ".mp4") return "mov";
        if (ext == ".webm" || ext == ".mkv") return "matroska";
        return {};
    }

    static Args input(std::string name, const std::string& format) {
        Args args{std::move(name), "-v", "error", "-f", format, "-protocol_whitelist", "file,pipe",
                  "-probesize", "8388608", "-analyzeduration", "1500000", "-max_alloc", "67108864"};
        // MOV's optional external data references are not allowed.
        if (format == "mov") args.insert(args.end(), {"-enable_drefs", "0", "-use_absolute_path", "0"});
        return args;
    }

    void signal_update() const noexcept {
        if (updates_.value < 0) return;
        const std::uint64_t one = 1;
        const auto written = write(updates_.value, &one, sizeof(one));
        (void)written; // EAGAIN means the already-readable counter is saturated.
    }

    template<class Current>
    std::pair<int,int> dimensions(int source, const std::string& format, const Current& current) {
        auto args = input("ffprobe", format);
        args.insert(args.end(), {"-i", "/proc/self/fd/9", "-select_streams", "v:0", "-show_entries",
                                 "stream=width,height:stream_side_data=rotation", "-of", "default=nw=1"});
        Child probe(std::move(args), source);
        const auto timeout = Clock::now() + std::chrono::seconds(4);
        std::string text;
        char chunk[128];
        for (;;) {
            const auto n = probe.read_some(chunk, sizeof(chunk), timeout, current);
            if (n < 0 || text.size() + static_cast<std::size_t>(n) > 1024) return {};
            if (n == 0) break;
            text.append(chunk, n);
        }
        int width = 0, height = 0, rotation = 0;
        std::istringstream lines(text);
        const auto parse = [](std::string_view line, std::string_view prefix, int& value) {
            if (!line.starts_with(prefix)) return;
            line.remove_prefix(prefix.size());
            const auto result = std::from_chars(line.data(), line.data()+line.size(), value);
            if (result.ec != std::errc{} || result.ptr != line.data()+line.size()) value = 0;
        };
        for (std::string line; std::getline(lines, line);) {
            parse(line, "width=", width);
            parse(line, "height=", height);
            parse(line, "rotation=", rotation);
        }
        if (width < 2 || height < 2 || width > 4096 || height > 4096 ||
            std::int64_t(width)*height > 4096LL*2304) return {};
        if (rotation % 180) std::swap(width, height);
        const double scale = std::min({1., 1280. / width, 720. / height});
        return {std::max(2, int(width*scale)/2*2), std::max(2, int(height*scale)/2*2)};
    }

    void decode(const Path& path, std::uint64_t request, std::stop_token stop) {
        const auto current = [&] { return !stop.stop_requested() && generation_.load() == request; };
        const auto format = demuxer(path);
        if (!path.is_absolute() || format.empty() || !current() ||
            path.native().find(char(0)) != std::string::npos) return;
        Fd opened(open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
        struct stat st{};
        if (opened.value < 0 || fstat(opened.value, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0) return;
        Fd source(fcntl(opened.value, F_DUPFD_CLOEXEC, 10));
        if (source.value < 0 || !current()) return;
        const auto [width, height] = dimensions(source.value, format, current);
        if (!width || !height || !current()) return;
        auto args = input("ffmpeg", format);
        args.insert(args.end(), {"-nostdin", "-threads", "2", "-filter_threads", "1",
            "-max_pixels", "9437184", "-stream_loop", "-1", "-i", "/proc/self/fd/9", "-map", "0:v:0",
            "-an", "-sn", "-dn", "-vf", "fps=15,scale="+std::to_string(width)+":"+std::to_string(height)+":flags=fast_bilinear",
            "-pix_fmt", "rgba", "-threads", "1", "-f", "rawvideo", "pipe:1"});
        Child ffmpeg(std::move(args), source.value);
        constexpr auto frame_period = std::chrono::microseconds(66667);
        const auto count = static_cast<std::size_t>(width) * height;
        std::array<std::shared_ptr<std::vector<std::uint32_t>>,4> buffers;
        while (current()) {
            auto slot = std::find_if(buffers.begin(), buffers.end(), [](const auto& ptr) { return !ptr || ptr.use_count() == 1; });
            if (slot == buffers.end()) {
                // Both outputs may still retain scene snapshots. Don't allocate
                // beyond the pool or hold the lock while waiting.
                std::unique_lock lock(mutex_);
                wake_.wait_for(lock, stop, frame_period, [&] { return !current(); });
                continue;
            }
            if (!*slot) *slot = std::make_shared<std::vector<std::uint32_t>>(count);
            auto* destination = reinterpret_cast<char*>((*slot)->data());
            auto remaining = count * sizeof(std::uint32_t);
            const auto deadline = Clock::now() + std::chrono::seconds(4);
            while (remaining > 0) {
                const auto n = ffmpeg.read_some(destination, remaining, deadline, current);
                if (n <= 0) return;
                destination += n;
                remaining -= static_cast<std::size_t>(n);
            }
            auto bitmap = std::make_shared<const vw::Bitmap>(vw::Bitmap{
                .width=static_cast<std::uint32_t>(width), .height=static_cast<std::uint32_t>(height), .rgba=*slot
            });
            std::unique_lock lock(mutex_);
            if (!current()) return;
            if (!poster_) poster_ = bitmap;
            latest_ = std::move(bitmap);
            signal_update();
            wake_.wait_for(lock, stop, frame_period, [&] { return !current(); });
        }
    }

    void work(std::stop_token stop) {
        std::uint64_t handled = 0;
        while (!stop.stop_requested()) {
            std::unique_lock lock(mutex_);
            if (!wake_.wait(lock, stop, [&] { return active_ && generation_.load() != handled; })) break;
            handled = generation_.load();
            auto path = path_;
            lock.unlock();
            decode(path, handled, stop);
            // After failure, leave the poster or static fallback and wait for
            // explicit wake/source change instead of respawning repeatedly.
        }
    }

public:
    LockVideo() = default;
    LockVideo(const LockVideo&) = delete;
    LockVideo& operator=(const LockVideo&) = delete;
    ~LockVideo() {
        worker_.request_stop();
        wake_.notify_all();
        // jthread joins before state/fd destruction; set() never joins.
    }
    void set(Path path, bool active) {
        active = active && !path.empty();
        {
            std::lock_guard lock(mutex_);
            if (path == path_ && active == active_) return;
            if (path != path_) poster_.reset();
            path_ = std::move(path);
            active_ = active;
            latest_.reset();
            ++generation_;
        }
        wake_.notify_all();
    }
    Bitmap frame() const {
        std::lock_guard lock(mutex_);
        return active_ ? (latest_ ? latest_ : poster_) : Bitmap{};
    }
    int fd() const noexcept { return updates_.value; }
    bool drain() const noexcept {
        std::uint64_t count{};
        return updates_.value >= 0 && read(updates_.value, &count, sizeof(count)) == sizeof(count);
    }
};
} // namespace JES
