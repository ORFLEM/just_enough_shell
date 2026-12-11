#pragma once

#include <array>
#include <cerrno>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <nlohmann/json.hpp>

namespace JES::lock_feed {
constexpr std::size_t limit = 4096;

inline std::filesystem::path path() {
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");
    if (!runtime || runtime[0] != '/') return {};
    return std::filesystem::path(runtime) / "jes-lock-glance.json";
}

inline std::string one_line(std::string text) {
    for (auto& ch : text)
        if (static_cast<unsigned char>(ch) < 0x20 || ch == 0x7f) ch = ' ';
    if (text.size() > 320) {
        std::size_t end = 320;
        while (end && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) --end;
        text.resize(end);
    }
    return text;
}

struct Snapshot {
    std::string weather, track, artist;
    bool playing = false;
    std::optional<std::int64_t> quiet_since_ms = {};
    bool operator==(const Snapshot&) const = default;
};

inline Snapshot read_snapshot() {
    const auto file = path();
    if (file.empty()) return {};
    const int fd = open(file.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return {};
    struct stat status{};
    std::array<char, limit> buffer{};
    ssize_t n = -1;
    if (fstat(fd, &status) == 0 && S_ISREG(status.st_mode) && status.st_uid == getuid() &&
        (status.st_mode & 077) == 0 && status.st_size > 0 && static_cast<std::uintmax_t>(status.st_size) < limit) {
        do { n = read(fd, buffer.data(), buffer.size()); } while (n < 0 && errno == EINTR);
    }
    close(fd);
    if (n <= 0 || static_cast<std::size_t>(n) >= buffer.size()) return {};
    const auto json = nlohmann::json::parse(buffer.data(), buffer.data() + n, nullptr, false);
    const auto get = [&](const char* key) {
        const auto item = json.find(key);
        return item != json.end() && item->is_string() ? one_line(item->get<std::string>()) : std::string{};
    };
    if (!json.is_object()) return {};
    Snapshot out{get("weather"), get("track"), get("artist"),
        json.contains("playing") && json["playing"].is_boolean() && json["playing"].get<bool>()};
    const auto quiet = json.find("quiet_since_ms");
    if (!out.playing && quiet != json.end() && quiet->is_number_integer() &&
        (!quiet->is_number_unsigned() || quiet->get<std::uint64_t>() <= std::uint64_t(std::numeric_limits<std::int64_t>::max()))) {
        const auto ms = quiet->get<std::int64_t>();
        if (ms >= 0) out.quiet_since_ms = ms;
    }
    return out;
}

inline void publish(const Snapshot& snapshot) {
    const auto target = path();
    if (target.empty()) return;
    auto tmp = target.string() + ".XXXXXX";
    nlohmann::json payload{
        {"weather", one_line(snapshot.weather)}, {"track", one_line(snapshot.track)},
        {"artist", one_line(snapshot.artist)}, {"playing", snapshot.playing}
    };
    if (!snapshot.playing && snapshot.quiet_since_ms)
        payload["quiet_since_ms"] = *snapshot.quiet_since_ms;
    const auto bytes = payload.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    if (bytes.size() >= limit) return;
    const int fd = mkostemp(tmp.data(), O_CLOEXEC);
    if (fd < 0) return;
    std::size_t written = 0;
    while (written < bytes.size()) {
        const auto n = write(fd, bytes.data() + written, bytes.size() - written);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        written += static_cast<std::size_t>(n);
    }
    const int result = close(fd);
    if (written != bytes.size() || result != 0 || rename(tmp.c_str(), target.c_str()) != 0) unlink(tmp.c_str());
}
}
