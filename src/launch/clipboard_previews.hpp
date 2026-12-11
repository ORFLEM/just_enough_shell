#pragma once
#include <vw/vw.hpp>
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sstream>
#include <stop_token>
#include <string>
#include <sys/eventfd.h>
#include <sys/wait.h>
#include <thread>
#include <unordered_map>
#include <unistd.h>
#include <vector>

extern char** environ;
namespace JES {
struct ClipboardImage {
    vw::Bitmap bitmap, blur;
    float width = 0, height = 0;
    bool ready = false;
};

class ClipboardPreviews {
    using Clock = std::chrono::steady_clock;
    int fd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    std::mutex mutex_;
    std::condition_variable_any cv_;
    std::vector<std::string> seen_, wanted_;
    std::unordered_map<std::string, ClipboardImage> done_;
    std::string working_;
    std::stop_source cancel_;
    std::jthread worker_;

    static vw::Bitmap decode(const std::string& id, std::stop_token cancel) {
        if (id.empty() || id.find_first_not_of("0123456789") != id.npos) return {};
        int fds[2];
        if (pipe2(fds, O_CLOEXEC) != 0) return {};
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
        posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
        posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
        posix_spawnattr_t attr;
        posix_spawnattr_init(&attr);
        sigset_t empty;
        sigemptyset(&empty);
        posix_spawnattr_setsigmask(&attr, &empty);
        posix_spawnattr_setpgroup(&attr, 0);
        posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETPGROUP);
        char shell[] = "sh", option[] = "-c", argv0[] = "jes-clipboard-preview";
        // PAM keeps alpha; output goes directly into a small bounded RAM buffer.
        char script[] = R"SH(cliphist decode "$1" | ffmpeg -nostdin -v error -threads 1 -filter_threads 1 -i pipe:0 -an -sn -frames:v 1 -vf "scale=w='min(iw,498)':h='min(ih,150)':force_original_aspect_ratio=decrease" -pix_fmt rgba -threads 1 -c:v pam -f image2pipe pipe:1)SH";
        char* argv[]{shell, option, script, argv0, const_cast<char*>(id.c_str()), nullptr};
        pid_t pid = -1;
        const int error = posix_spawn(&pid, "/bin/sh", &actions, &attr, argv, environ);
        posix_spawn_file_actions_destroy(&actions);
        posix_spawnattr_destroy(&attr);
        close(fds[1]);
        if (error) { close(fds[0]); return {}; }
        const auto deadline = Clock::now() + std::chrono::seconds(4);
        std::string bytes;
        char buf[8192];
        bool eof = false;
        while (!cancel.stop_requested() && Clock::now() < deadline) {
            pollfd p{fds[0], POLLIN, 0};
            const int rc = poll(&p, 1, 25);
            if (rc < 0 && errno != EINTR) break;
            if (rc <= 0) continue;
            const auto n = read(fds[0], buf, sizeof buf);
            if (n <= 0) { eof = n == 0; break; }
            if (bytes.size() + n > 498U * 150U * 4U + 512U) break;
            bytes.append(buf, static_cast<size_t>(n));
        }
        close(fds[0]);
        int status = 0;
        pid_t child = waitpid(pid, &status, WNOHANG);
        if (!eof || cancel.stop_requested() || child == 0) {
            // At EOF the shell may need a moment to reap its pipeline.
            while (eof && !cancel.stop_requested() && child == 0 && Clock::now() < deadline) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                child = waitpid(pid, &status, WNOHANG);
            }
            if (child == 0) {
                kill(-pid, SIGKILL);
                do { child = waitpid(pid, &status, 0); } while (child < 0 && errno == EINTR);
            }
        }
        if (!eof || cancel.stop_requested() || child != pid || !WIFEXITED(status) || WEXITSTATUS(status)) return {};
        const auto end = bytes.find("ENDHDR\n");
        if (end == bytes.npos || end > 512 || !bytes.starts_with("P7\n")) return {};
        std::istringstream header(bytes.substr(3, end - 3));
        unsigned w = 0, h = 0, depth = 0, maxval = 0;
        for (std::string key, value; header >> key >> value;) {
            try {
                if (key == "WIDTH") w = std::stoul(value);
                if (key == "HEIGHT") h = std::stoul(value);
                if (key == "DEPTH") depth = std::stoul(value);
                if (key == "MAXVAL") maxval = std::stoul(value);
            } catch (...) { return {}; }
        }
        const auto start = end + 7;
        if (!w || !h || w > 498 || h > 150 || depth != 4 || maxval != 255 ||
            bytes.size() - start != w*h*4U) return {};
        auto pixels = std::make_shared<std::vector<std::uint32_t>>(w*h);
        for (std::size_t i = 0; i < pixels->size(); ++i) {
            const auto* p = reinterpret_cast<const unsigned char*>(bytes.data() + start + i*4);
            (*pixels)[i] = std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8 |
                           std::uint32_t(p[2]) << 16 | std::uint32_t(p[3]) << 24;
        }
        return {w,h,std::move(pixels)};
    }

    static vw::Bitmap blurred_cover(const vw::Bitmap& image) {
        if (image.empty()) return {};
        // The entire background is just 48×16 RGBA (3 KiB), not a 498×150 render target.
        constexpr int w = 48, h = 16;
        const double image_w = image.width, image_h = image.height;
        const double aspect = 498.0 / std::max(1.0, image_h);
        const double cw = std::min(image_w, image_h * aspect);
        const double ch = std::min(image_h, image_w / aspect);
        const double cx = (image_w-cw)/2, cy = (image_h-ch)/2;
        auto out = std::make_shared<std::vector<std::uint32_t>>(w*h);
        constexpr int weights[]{1,4,6,4,1};
        for (int y=0;y<h;++y) for (int x=0;x<w;++x) {
            unsigned channels[4]{};
            for (int ky=0;ky<5;++ky) for (int kx=0;kx<5;++kx) {
                const double u = std::clamp((x + 0.5 + (kx-2)*3.0)/w,0.0,1.0);
                const double v = std::clamp((y + 0.5 + (ky-2)*1.5)/h,0.0,1.0);
                const auto ix = std::min<unsigned>(image.width-1, unsigned(cx + u*cw));
                const auto iy = std::min<unsigned>(image.height-1, unsigned(cy + v*ch));
                const auto rgba = (*image.rgba)[iy*image.width + ix];
                const unsigned weight = weights[kx]*weights[ky];
                for (int c=0;c<4;++c) channels[c] += ((rgba>>(c*8))&255U)*weight;
            }
            auto& dst=(*out)[y*w+x];
            for (int c=0;c<4;++c) dst |= ((channels[c]+128U)>>8U) << (c*8);
        }
        return {w,h,std::move(out)};
    }

    void loop(std::stop_token stop) {
        while (!stop.stop_requested()) {
            std::string id;
            std::stop_token cancel;
            {
                std::unique_lock lock(mutex_);
                auto pending = [&] { return std::ranges::find_if(wanted_, [&](const auto& k) { return !done_.contains(k); }); };
                if (!cv_.wait(lock, stop, [&]{ return pending() != wanted_.end(); })) break;
                id = working_ = *pending();
                cancel_ = std::stop_source{};
                cancel = cancel_.get_token();
            }
            vw::Bitmap raster;
            try { raster = decode(id, cancel); } catch (...) {}
            vw::Bitmap blur;
            try { blur = blurred_cover(raster); } catch (...) {}
            const auto width = float(raster.width), height = float(raster.height);
            const bool ready = !raster.empty();
            std::lock_guard lock(mutex_);
            working_.clear();
            if (stop.stop_requested() || cancel.stop_requested() || std::ranges::find(wanted_, id) == wanted_.end()) continue;
            done_.insert_or_assign(id, ClipboardImage{std::move(raster),std::move(blur),width,height,ready});
            const std::uint64_t one = 1;
            if (fd_ >= 0) (void)write(fd_, &one, sizeof one);
        }
    }

public:
    ~ClipboardPreviews() {
        worker_.request_stop();
        reset();
        if (worker_.joinable()) worker_.join();
        if (fd_ >= 0) close(fd_);
    }
    int fd() const { return fd_; }
    void begin() { seen_.clear(); }
    ClipboardImage get(const std::string& id) {
        if (id.empty()) return {};
        if (seen_.size() < 12) seen_.push_back(id);
        std::lock_guard lock(mutex_);
        const auto it = done_.find(id);
        if (it == done_.end()) return {};
        return it->second;
    }
    void end() {
        {
            std::lock_guard lock(mutex_);
            if (wanted_ == seen_) return;
            wanted_ = seen_;
            std::erase_if(done_, [&](const auto& kv) { return std::ranges::find(wanted_, kv.first) == wanted_.end(); });
            if (!working_.empty() && std::ranges::find(wanted_, working_) == wanted_.end()) cancel_.request_stop();
        }
        if (!worker_.joinable() && !seen_.empty()) worker_ = std::jthread([this](std::stop_token stop) { loop(stop); });
        cv_.notify_one();
    }
    void reset() {
        std::lock_guard lock(mutex_);
        seen_.clear();
        wanted_.clear();
        done_.clear();
        cancel_.request_stop();
    }
};
}
