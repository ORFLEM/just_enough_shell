#pragma once

#include <algorithm>
#include "jes_lib/external_addons.hpp"
#include "jes_lib/plugin_api.hpp"
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <ctime>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <nlohmann/json.hpp>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>

extern char** environ;

namespace JES {
struct Jwindow {
    bool open = false;
    int tab = 0;
    JwindowAddons addons;
    bool inside_group=false;
    bool back_focused=false;
    int tab_count() const { return static_cast<int>(addons.pages.size()); }
    std::string_view group(int page) const {
        if (const auto* t=addons.at(page)) return t->group;
        return {};
    }
    std::vector<int> pages() const {
        std::vector<int> nav;
        const auto active_group=group(tab);
        if (inside_group && !active_group.empty()) {
            nav.push_back(-1);
            for (const int page:addons.pages) if (group(page)==active_group) nav.push_back(page);
        } else {
            for (const int page:addons.pages) {
                const auto g=group(page);
                if (g.empty() || !std::ranges::any_of(nav,[&](int p){return group(p)==g;})) nav.push_back(page);
            }
        }
        return nav;
    }
    const char* root_title(int i) const {
        if (i<0) return "← Назад";
        if (const auto* t=addons.at(i))
            return !inside_group && !t->group_title.empty()?t->group_title.c_str():t->title.c_str();
        return i==0 ? "About System" : "Lock Settings";
    }
    int tab_from_nav(int i) const {
        if (!inside_group && !group(i).empty() && group(i)==group(tab)) return tab;
        return i;
    }
    void refresh_addons() {
        const auto* old=addons.at(tab);
        const auto key=old ? old->key : std::string{};
        addons.refresh();
        if (!key.empty()) tab=std::max(0,addons.find(key));
        if (group(tab).empty()) inside_group=false;
        if (!inside_group) back_focused=false;
        addons.visible(open?tab:-1);
    }
    bool root_selected(int i) const {
        if (inside_group && back_focused) return i<0;
        return i>=0 && (i==tab || (!inside_group && !group(i).empty() && group(i)==group(tab)));
    }
    int nav_row(int page) const {
        const auto nav=pages();
        const auto it=std::ranges::find(nav,page);
        return it==nav.end()?0:static_cast<int>(it-nav.begin());
    }
    int cycle(bool backwards) const {
        auto nav=pages();
        if (nav.empty()) return tab;
        auto at=std::ranges::find_if(nav,[&](int p){return root_selected(p);});
        const auto n=nav.size(), i=at==nav.end()?std::size_t{0}:std::size_t(at-nav.begin());
        return nav[(i+(backwards?n-1:1))%n];
    }
    std::string jes_version() const {
        return "JES version:     Rolling Release [" JES_INSTALLED_CALVER "]";
    }
    std::string jes_plugin_api() const {
        return "JES Plugin API:  " + std::string(plugin_api::sandbox_version);
    }
    struct Row { std::string label, value; };
    std::array<Row, 8> rows{{{"System", "—"}, {"Kernel", "—"}, {"WM", "—"},
                             {"CPU", "—"}, {"GPU", "—"}, {"RAM", "—"}, {"Disk /", "—"},
                             {"Age", "—"}}};

    static std::string value(const char* path, std::string_view key = {}) {
        std::ifstream file(path);
        for (std::string line; std::getline(file, line);) {
            if (!line.starts_with(key)) continue;
            const auto first = line.find_first_not_of(" \t:\"", key.size());
            if (first == std::string::npos) return {};
            const auto last = line.find_last_not_of(" \t\r\"");
            return line.substr(first, last - first + 1);
        }
        return {};
    }
    static std::string gpu() {
        std::error_code ec;
        for (std::filesystem::directory_iterator it("/sys/class/drm", ec), end; !ec && it != end; it.increment(ec)) {
            const auto name = it->path().filename().string();
            if (!name.starts_with("card") || name.size() == 4 ||
                name.find_first_not_of("0123456789", 4) != std::string::npos) continue;
            const auto base = it->path() / "device";
            const auto vendor = value((base / "vendor").c_str());
            const auto device = value((base / "device").c_str());
            if (vendor.empty() || device.empty()) continue;
            const std::string brand = vendor == "0x1002" ? "AMD" : vendor == "0x8086" ? "Intel" :
                                      vendor == "0x10de" ? "NVIDIA" : vendor;
            return brand + " · PCI " + device;
        }
        return {};
    }
    static std::string storage(double used, double total) {
        if (total <= 0.) return {};
        std::ostringstream s;
        s << std::fixed << std::setprecision(1) << std::max(0., used) << " / " << total << " GiB";
        return s.str();
    }
    static std::optional<std::int64_t> age_days(std::int64_t birth, std::int64_t now) {
        if (birth <= 0 || now < birth) return {};
        return (now - birth) / 86'400;
    }
    static std::optional<std::int64_t> root_age() {
        struct statx info{};
        if (statx(AT_FDCWD, "/", AT_STATX_SYNC_AS_STAT, STATX_BTIME, &info) != 0 ||
            !(info.stx_mask & STATX_BTIME)) return {};
        return age_days(info.stx_btime.tv_sec, std::time(nullptr));
    }
    void refresh(const std::string& wm) {
        const auto set = [&](std::size_t row, std::string v) {
            rows[row].value = v.empty() ? "—" : std::move(v);
        };
        struct utsname host{};
        const bool got_host = uname(&host) == 0;
        auto os = value("/etc/os-release", "PRETTY_NAME=");
        if (got_host && !os.empty()) os += std::string(" · ") + host.machine;
        set(0, std::move(os));
        set(1, got_host ? host.release : "");
        const char* desktop = std::getenv("XDG_CURRENT_DESKTOP");
        set(2, (wm.empty() || wm == "auto") ? (desktop ? desktop : "Wayland") : wm);
        auto cpu = value("/proc/cpuinfo", "model name");
        const auto logical = sysconf(_SC_NPROCESSORS_ONLN);
        if (!cpu.empty() && logical > 0) cpu += " · " + std::to_string(logical) + " threads";
        set(3, std::move(cpu));
        set(4, gpu_model_.empty() ? gpu() : gpu_model_);
        const auto total = value("/proc/meminfo", "MemTotal:");
        const auto available = value("/proc/meminfo", "MemAvailable:");
        const auto total_kib = std::strtoull(total.c_str(), nullptr, 10);
        const auto available_kib = std::strtoull(available.c_str(), nullptr, 10);
        constexpr double kib_in_gib = 1024. * 1024.;
        set(5, total_kib && !available.empty() && available_kib <= total_kib
            ? storage((total_kib - available_kib) / kib_in_gib, total_kib / kib_in_gib) : "");
        struct statvfs disk{};
        const bool got_disk = statvfs("/", &disk) == 0;
        constexpr double bytes_in_gib = 1024. * 1024. * 1024.;
        set(6, got_disk ? storage(double(disk.f_blocks - disk.f_bfree) * disk.f_frsize / bytes_in_gib,
                                  double(disk.f_blocks) * disk.f_frsize / bytes_in_gib) : "");
        const auto age = root_age();
        set(7, age ? std::to_string(*age) + " days" : "");
    }

    // Classic Fetch runs only on demand; draining, timeout and JSON parsing
    // are in a worker. No subprocess output or wait is done in the UI loop.
    void request_extras(const std::string& scripts_path) {
        if (scripts_path.empty() || !extras_done_.load(std::memory_order_acquire)) return;
        apply_extras();
        if (extras_worker_.joinable()) extras_worker_.join();
        const auto script = std::filesystem::path(scripts_path) / "fetch.sh";
        if (!script.is_absolute()) return;
        extras_done_.store(false, std::memory_order_relaxed);
        try {
            extras_worker_ = std::jthread([this, script](std::stop_token stop) {
                try { pending_extras_ = read_extras(script, stop); }
                catch (...) { pending_extras_.reset(); }
                extras_done_.store(true, std::memory_order_release);
            });
        } catch (...) {
            extras_done_.store(true, std::memory_order_release);
        }
    }

    void stop_extras() {
        if (extras_worker_.joinable()) {
            extras_worker_.request_stop();
            extras_worker_.join();
        }
        pending_extras_.reset();
    }

    bool apply_extras() {
        if (!extras_done_.load(std::memory_order_acquire) || !pending_extras_) return false;
        auto extras = std::move(*pending_extras_);
        pending_extras_.reset();
        bool changed = false;
        if (!extras.gpu.empty() && gpu_model_ != extras.gpu) {
            rows[4].value = gpu_model_ = std::move(extras.gpu);
            changed = true;
        }
        changed |= system_pkgs_ != extras.system || user_pkgs_ != extras.user;
        system_pkgs_ = std::move(extras.system);
        user_pkgs_ = std::move(extras.user);
        return changed;
    }

    const std::string& system_pkgs() const { return system_pkgs_; }
    const std::string& user_pkgs() const { return user_pkgs_; }
    const std::string& label(int i) const { return rows.at(i).label; }
    const std::string& data(int i) const { return rows.at(i).value; }

private:
    struct Extras { std::string gpu, system, user; };

    static std::optional<Extras> parse_extras(const std::string& raw) {
        using Json = nlohmann::json;
        const auto json = Json::parse(raw, nullptr, false);
        if (!json.is_object()) return {};
        Extras out;
        const auto gpu = json.find("gpu");
        if (gpu != json.end() && gpu->is_object()) {
            const auto model = gpu->find("model");
            if (model != gpu->end() && model->is_string()) {
                const auto& text = model->get_ref<const std::string&>();
                if (!text.empty() && text.size() <= 512 && text != "null") out.gpu = text;
            }
        }
        const auto packages = json.find("packages");
        if (packages == json.end() || !packages->is_array()) return out;
        for (const auto& pkg : *packages) {
            if (!pkg.is_object()) continue;
            const auto scope = pkg.find("scope"), manager = pkg.find("manager"), count = pkg.find("count");
            if (scope == pkg.end() || manager == pkg.end() || count == pkg.end() ||
                !scope->is_string() || !manager->is_string() || !count->is_number_integer()) continue;
            const auto& pm = manager->get_ref<const std::string&>();
            if (pm.empty() || pm.size() > 32 || pm.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != pm.npos) continue;
            auto* target = *scope == "system" ? &out.system : *scope == "user" ? &out.user : nullptr;
            if (!target || target->size() >= 512) continue;
            const auto number = count->get<std::int64_t>();
            if (number < 0 || number > 100'000'000) continue;
            if (!target->empty()) *target += ", ";
            *target += std::to_string(number) + " [" + pm + "]";
        }
        return out;
    }

    static std::optional<Extras> read_extras(const std::filesystem::path& script, std::stop_token stop) {
        if (::access(script.c_str(), X_OK) != 0 || stop.stop_requested()) return {};
        int fds[2];
        if (pipe2(fds, O_CLOEXEC) != 0) return {};
        posix_spawn_file_actions_t io{};
        if (posix_spawn_file_actions_init(&io) != 0) {
            ::close(fds[0]); ::close(fds[1]);
            return {};
        }
        posix_spawnattr_t attrs{};
        const int initialized_attrs = posix_spawnattr_init(&attrs);
        sigset_t empty;
        sigemptyset(&empty);
        std::string executable = script.string();
        char* const argv[] = {executable.data(), nullptr};
        pid_t pid = -1;
        const bool spawned = initialized_attrs == 0 &&
            posix_spawn_file_actions_adddup2(&io, fds[1], STDOUT_FILENO) == 0 &&
            posix_spawn_file_actions_addopen(&io, STDIN_FILENO, "/dev/null", O_RDONLY, 0) == 0 &&
            posix_spawn_file_actions_addopen(&io, STDERR_FILENO, "/dev/null", O_WRONLY, 0) == 0 &&
            posix_spawnattr_setpgroup(&attrs, 0) == 0 &&
            posix_spawnattr_setsigmask(&attrs, &empty) == 0 &&
            posix_spawnattr_setflags(&attrs, POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGMASK) == 0 &&
            posix_spawn(&pid, argv[0], &io, &attrs, argv, environ) == 0;
        if (initialized_attrs == 0) posix_spawnattr_destroy(&attrs);
        posix_spawn_file_actions_destroy(&io);
        ::close(fds[1]);
        if (!spawned) { ::close(fds[0]); return {}; }

        struct Child {
            pid_t pid;
            int fd;
            ~Child() {
                ::close(fd);
                if (pid <= 0) return;
                // The script's helper processes share its private group.
                ::kill(-pid, SIGKILL);
                while (::waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {}
            }
        } child{pid, fds[0]};

        constexpr std::size_t limit = 64 * 1024;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(8);
        std::string output;
        bool at_eof = false;
        while (!stop.stop_requested() && std::chrono::steady_clock::now() < deadline) {
            if (at_eof) {
                int status = 0;
                const auto done = ::waitpid(child.pid, &status, WNOHANG);
                if (done == child.pid) {
                    child.pid = -1;
                    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return parse_extras(output);
                    return {};
                }
                if (done < 0 && errno != EINTR) { child.pid = -1; return {}; }
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
                continue;
            }
            pollfd ready{child.fd, POLLIN, 0};
            const int polled = ::poll(&ready, 1, 50);
            if (polled < 0) { if (errno == EINTR) continue; return {}; }
            if (!polled) continue;
            std::array<char,4096> buf{};
            const auto n = ::read(child.fd, buf.data(), buf.size());
            if (n < 0 && errno == EINTR) continue;
            if (n < 0 || output.size() + static_cast<std::size_t>(n) > limit) return {};
            if (!n) at_eof = true;
            else output.append(buf.data(), static_cast<std::size_t>(n));
        }
        return {};
    }

    std::string gpu_model_, system_pkgs_, user_pkgs_;
    std::optional<Extras> pending_extras_;
    std::atomic_bool extras_done_{true};
    // Destroy the worker before destroying the data it publishes into.
    std::jthread extras_worker_;
};
}
