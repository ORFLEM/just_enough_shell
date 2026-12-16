#include <sdbus-c++/sdbus-c++.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace {
using namespace std::chrono_literals;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
constexpr std::string_view mprisPrefix = "org.mpris.MediaPlayer2.";
constexpr auto mprisPath = "/org/mpris/MediaPlayer2";
constexpr auto playerInterface = "org.mpris.MediaPlayer2.Player";
constexpr auto musicName = "org.jes.Music";
constexpr auto musicPath = "/org/jes/Music";
constexpr auto dbusName = "org.freedesktop.DBus";
constexpr auto dbusPath = "/org/freedesktop/DBus";
volatile std::sig_atomic_t stopping = 0;

volatile std::sig_atomic_t wakeFd = -1;

void stop(int) {
    const auto savedErrno = errno;
    stopping = 1;
    if (wakeFd >= 0) {
        const char byte = 0;
        (void)::write(wakeFd, &byte, 1);
    }
    errno = savedErrno;
}

struct ShutdownWake {
    int fd[2]{-1, -1};
    struct sigaction oldInt{}, oldTerm{};
    ShutdownWake() {
        if (pipe2(fd, O_CLOEXEC | O_NONBLOCK) == 0) wakeFd = fd[1];
        struct sigaction action{};
        action.sa_handler = stop;
        sigemptyset(&action.sa_mask);
        sigaction(SIGTERM, &action, &oldTerm);
        sigaction(SIGINT, &action, &oldInt);
    }
    ~ShutdownWake() {
        sigaction(SIGTERM, &oldTerm, nullptr);
        sigaction(SIGINT, &oldInt, nullptr);
        wakeFd = -1;
        if (fd[0] >= 0) ::close(fd[0]);
        if (fd[1] >= 0) ::close(fd[1]);
    }
};

#ifdef JES_SDBUS_CPP_V2
using BusName = sdbus::ServiceName;
#define JES_SDBUS_MATCH_SLOT , sdbus::return_slot
#else
using BusName = std::string;
#define JES_SDBUS_MATCH_SLOT
#endif

auto busProxy(sdbus::IConnection& bus) {
    return sdbus::createProxy(bus, BusName{dbusName}, sdbus::ObjectPath{dbusPath});
}
auto playerProxy(sdbus::IConnection& bus, const std::string& player) {
    return sdbus::createProxy(bus, BusName{std::string(mprisPrefix) + player},
                              sdbus::ObjectPath{mprisPath});
}

auto epochMillis() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

fs::path cacheDirectory() {
    if (const auto* p = std::getenv("XDG_CACHE_HOME"); p && *p)
        return fs::path{p}.is_absolute() ? fs::path{p} : fs::path{};
    if (const auto* p = std::getenv("HOME"); p && *p)
        return fs::path{p} / ".cache";
    return {};
}

bool pathExists(const fs::path& path) {
    std::error_code ec;
    return fs::exists(path, ec);
}

bool write(const fs::path& path, std::string_view value) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(value.data(), static_cast<std::streamsize>(value.size()));
    out.close();
    return bool(out);
}

std::optional<std::string> base64Decode(std::string_view data) {
    constexpr std::string_view alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string clean;
    clean.reserve(data.size());
    for (char c : data)
        if (c != '\r' && c != '\n') clean += c;
    if (clean.size() % 4) return std::nullopt;
    std::string output;
    output.reserve(clean.size() / 4 * 3);
    for (std::size_t i = 0; i < clean.size(); i += 4) {
        const auto a = alphabet.find(clean[i]), b = alphabet.find(clean[i + 1]);
        if (a == alphabet.npos || b == alphabet.npos) return std::nullopt;
        output += static_cast<char>((a << 2) | (b >> 4));
        if (clean[i + 2] == '=')
            return i + 4 == clean.size() && clean[i + 3] == '='
                ? std::optional{std::move(output)} : std::nullopt;
        const auto c = alphabet.find(clean[i + 2]);
        if (c == alphabet.npos) return std::nullopt;
        output += static_cast<char>((b << 4) | (c >> 2));
        if (clean[i + 3] == '=')
            return i + 4 == clean.size() ? std::optional{std::move(output)} : std::nullopt;
        const auto d = alphabet.find(clean[i + 3]);
        if (d == alphabet.npos) return std::nullopt;
        output += static_cast<char>((c << 6) | d);
    }
    return output;
}

std::string fileUrlPath(std::string_view url) {
    // MPRIS artwork uses file URLs. Like Go's URL.Path, discard authority,
    // query and fragment, preserve '+', then decode escaped path bytes.
    auto afterScheme = url.substr(7);
    auto endpoint = afterScheme.find_first_of("/?#");
    if (endpoint == afterScheme.npos || afterScheme[endpoint] != '/') return {};
    auto escaped = afterScheme.substr(endpoint);
    escaped = escaped.substr(0, escaped.find_first_of("?#"));
    auto hex = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string path;
    for (std::size_t i = 0; i < escaped.size(); ++i) {
        if (escaped[i] != '%') { path += escaped[i]; continue; }
        if (i + 2 >= escaped.size()) return std::string(afterScheme);
        const int hi = hex(escaped[i + 1]), lo = hex(escaped[i + 2]);
        if (hi < 0 || lo < 0) return std::string(afterScheme);
        path += static_cast<char>(hi * 16 + lo);
        i += 2;
    }
    return path;
}

bool download(std::string location, std::string path) {
    // No shell interpolation. Keep the existing curl artwork transport.
    char program[] = "curl", silent[] = "-s", output[] = "-o", optionsEnd[] = "--";
    char* args[] = {program, silent, output, path.data(), optionsEnd, location.data(), nullptr};
    pid_t pid;
    if (posix_spawnp(&pid, program, nullptr, nullptr, args, environ) != 0) return false;
    int status{};
    pid_t result;
    do {
        result = waitpid(pid, &status, 0);
        if (result < 0 && errno == EINTR && stopping) {
            kill(pid, SIGTERM);
        }
    } while (result < 0 && errno == EINTR);
    return result == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

struct Player {
    std::string name, status;
};

std::optional<std::string> playbackStatus(sdbus::IConnection& bus, const std::string& player) {
    try {
        auto value = playerProxy(bus, player)->getProperty("PlaybackStatus").onInterface(playerInterface);
        if (value.containsValueOfType<std::string>()) return value.get<std::string>();
    } catch (const sdbus::Error&) {}
    return std::nullopt;
}

std::vector<Player> activePlayers(sdbus::IConnection& bus) {
    std::vector<std::string> names;
    try {
        busProxy(bus)->callMethod("ListNames").onInterface(dbusName).storeResultsTo(names);
    } catch (const sdbus::Error&) { return {}; }

    std::vector<Player> result;
    for (const auto& full : names) {
        if (!full.starts_with(mprisPrefix)) continue;
        auto name = full.substr(mprisPrefix.size());
        if (auto status = playbackStatus(bus, name); status && *status != "Stopped")
            result.push_back({std::move(name), std::move(*status)});
    }
    return result;
}

struct Metadata { std::string artist, title, artUrl; };

Metadata metadata(sdbus::IConnection& bus, const std::string& player) {
    Metadata result;
    using Props = std::map<std::string, sdbus::Variant>;
    try {
        auto value = playerProxy(bus, player)->getProperty("Metadata").onInterface(playerInterface);
        if (!value.containsValueOfType<Props>()) return result;
        const auto props = value.get<Props>();
        const auto copyString = [&](const char* key, std::string& out) {
            if (const auto i = props.find(key);
                i != props.end() && i->second.containsValueOfType<std::string>())
                out = i->second.get<std::string>();
        };
        copyString("xesam:title", result.title);
        copyString("mpris:artUrl", result.artUrl);
        if (const auto i = props.find("xesam:artist");
            i != props.end() && i->second.containsValueOfType<std::vector<std::string>>()) {
            const auto artists = i->second.get<std::vector<std::string>>();
            if (!artists.empty()) result.artist = artists.front();
        } else {
            copyString("xesam:artist", result.artist);
        }
    } catch (const sdbus::Error&) {}
    return result;
}

class Music {
public:
    explicit Music(sdbus::IConnection& bus) : bus_(bus) {
        const auto cache = cacheDirectory();
        artFile_ = cache / "JES/jes_music_art/cover.img";
        stateFile_ = cache / "music-daemon/state.json";
        std::error_code ec;
        fs::create_directories(artFile_.parent_path(), ec);
        fs::create_directories(stateFile_.parent_path(), ec);
    }

    void cli(std::string_view command) {
        const auto players = activePlayers(bus_);
        auto current = cachedPlayer();
        if (command == "next-player" || command == "prev-player") {
            if (players.size() <= 1) return;
            const auto it = std::ranges::find(players, current, &Player::name);
            const auto index = it == players.end() ? -1 : it - players.begin();
            const auto size = static_cast<std::ptrdiff_t>(players.size());
            const auto next = command == "next-player" ? (index + 1) % size
                                                      : (index - 1 + size) % size;
            savePlayer(players[next].name);
            try {
                auto source = sdbus::createObject(bus_, sdbus::ObjectPath{musicPath});
                source->emitSignal("PlayerSwitched").onInterface(musicName);
            } catch (const sdbus::Error&) {}
            return;
        }
        const char* method = command == "play-pause" ? "PlayPause"
                           : command == "next" ? "Next"
                           : command == "previous" ? "Previous" : nullptr;
        if (!method || current.empty()) return;
        if (!playbackStatus(bus_, current)) {
            for (const auto& p : players) {
                if (p.name != current && playbackStatus(bus_, p.name)) {
                    current = p.name;
                    savePlayer(current);
                    break;
                }
            }
        }
        if (!playbackStatus(bus_, current)) return;
        try {
            playerProxy(bus_, current)->callMethod(method).onInterface(playerInterface);
        } catch (const sdbus::Error&) {}
    }

    int daemon() {
        ShutdownWake shutdown;
        const auto deadline = Clock::now() + 10s;
        for (;;) {
            if (stopping) return 0;
            try {
                std::uint32_t reply{};
                busProxy(bus_)->callMethod("RequestName").onInterface(dbusName)
                    .withArguments(std::string(musicName), std::uint32_t{4}).storeResultsTo(reply);
                // DBUS_NAME_FLAG_DO_NOT_QUEUE and DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER.
                if (reply == 1) break;
            } catch (const sdbus::Error&) {}
            if (Clock::now() >= deadline) {
                std::cerr << "org.jes.Music is still owned after retries, exiting with code 2\n";
                return 2;
            }
            std::this_thread::sleep_for(300ms);
        }

        std::optional<Clock::time_point> refresh;
        const auto schedule = [&](const sdbus::Message&) { refresh = Clock::now() + 50ms; };
        auto properties = bus_.addMatch(
            "type='signal',interface='org.freedesktop.DBus.Properties',"
            "member='PropertiesChanged',path='/org/mpris/MediaPlayer2'", schedule JES_SDBUS_MATCH_SLOT);
        auto switched = bus_.addMatch(
            "type='signal',interface='org.jes.Music',member='PlayerSwitched'", schedule JES_SDBUS_MATCH_SLOT);
        // arg0namespace matches the name itself and dot-separated descendants.
        auto names = bus_.addMatch(
            "type='signal',sender='org.freedesktop.DBus',interface='org.freedesktop.DBus',"
            "member='NameOwnerChanged',arg0namespace='org.mpris.MediaPlayer2'", schedule JES_SDBUS_MATCH_SLOT);

        fetch();
        while (!stopping) {
#ifdef JES_SDBUS_CPP_V2
            if (bus_.processPendingEvent()) continue;
#else
            if (bus_.processPendingRequest()) continue;
#endif
            if (refresh && Clock::now() >= *refresh) {
                refresh.reset();
                fetch();
                continue;
            }
            const auto info = bus_.getEventLoopPollData();
            auto timeout = info.getPollTimeout();
            if (refresh) {
                const auto untilRefresh = static_cast<int>(std::max(0ms,
                    std::chrono::ceil<std::chrono::milliseconds>(*refresh - Clock::now())).count());
                timeout = timeout < 0 ? untilRefresh : std::min(timeout, untilRefresh);
            }
            if (shutdown.fd[0] < 0) timeout = timeout < 0 ? 100 : std::min(timeout, 100);
            pollfd watched[]{{info.fd, info.events, 0}, {shutdown.fd[0], POLLIN, 0}};
            const auto rc = poll(watched, 2, timeout);
            if ((rc < 0 && errno != EINTR) ||
                (rc > 0 && (watched[0].revents & (POLLERR | POLLHUP | POLLNVAL))))
                break;
        }
        return 0;
    }

private:
    std::string cachedPlayer() const {
        std::ifstream input(stateFile_);
        std::string value((std::istreambuf_iterator<char>(input)), {});
        const auto begin = value.find_first_not_of(" \t\r\n\v\f");
        if (begin == value.npos) return {};
        return value.substr(begin, value.find_last_not_of(" \t\r\n\v\f") - begin + 1);
    }

    void savePlayer(const std::string& p) const { write(stateFile_, p); }

    std::pair<std::string, bool> processArt(const std::string& url) const {
        if (url.empty()) return {"", !lastArt_.empty()};
        if (url.starts_with("data:image/")) {
            if (url == lastUrl_) return {lastArt_, false};
            if (const auto comma = url.find(','); comma != url.npos)
                if (auto decoded = base64Decode(std::string_view{url}.substr(comma + 1));
                    decoded && write(artFile_, *decoded))
                    return {artFile_.string(), true};
            return {"", !lastArt_.empty()};
        }
        if (url.starts_with("file://")) {
            if (auto path = fileUrlPath(url); !path.empty() && pathExists(fs::path{path}))
                return {path, path != lastArt_};
            return {"", !lastArt_.empty()};
        }
        if (pathExists(fs::path{url})) return {url, url != lastArt_};
        if (url.starts_with("http://") || url.starts_with("https://")) {
            if (url == lastUrl_) return {lastArt_, false};
            if (download(url, artFile_.string())) return {artFile_.string(), true};
        }
        return {"", !lastArt_.empty()};
    }

    void emit(const Metadata& m, const std::string& art, bool playing, const std::string& player) const {
        const nlohmann::ordered_json event{{"artist", m.artist}, {"title", m.title}, {"art", art},
            {"status", playing ? "󰏤" : "󰐊"}, {"playing", playing}, {"player", player}, {"ver", version_}};
        std::cout << event.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace) << std::endl;
    }

    void fetch() {
        const auto players = activePlayers(bus_);
        if (players.empty()) {
            savePlayer("");
            if (!lastArt_.empty()) version_ = epochMillis();
            lastArt_.clear();
            lastUrl_.clear();
            lastPlayer_.clear();
            lastMeta_ = {};
            emit(Metadata{"", "No media", ""}, "", false, "");
            return;
        }

        const auto cached = cachedPlayer();
        auto chosen = std::ranges::find(players, "Playing", &Player::status);
        if (chosen == players.end()) chosen = std::ranges::find(players, cached, &Player::name);
        if (chosen == players.end()) chosen = players.begin();
        const auto& current = chosen->name;
        if (current != cached) savePlayer(current);
        const bool playing = chosen->status == "Playing";

        auto meta = metadata(bus_, current);
        // Some players briefly send blank metadata while they keep playing.
        if (playing && current == lastPlayer_) {
            if (meta.title.empty()) meta.title = lastMeta_.title;
            if (meta.artist.empty()) meta.artist = lastMeta_.artist;
            if (meta.artUrl.empty()) meta.artUrl = lastUrl_;
        }
        const auto [art, changed] = processArt(meta.artUrl);
        if (changed) {
            lastArt_ = art;
            lastUrl_ = meta.artUrl;
            version_ = epochMillis();
        }
        lastPlayer_ = current;
        lastMeta_ = meta;
        emit(meta, art, playing, current.substr(0, current.find('.')));
    }

    sdbus::IConnection& bus_;
    fs::path artFile_, stateFile_;
    std::string lastArt_, lastUrl_, lastPlayer_;
    Metadata lastMeta_;
    std::int64_t version_ = epochMillis();
};
} // namespace

int main(int argc, char** argv) {
    std::unique_ptr<sdbus::IConnection> bus;
    try {
        bus = sdbus::createSessionBusConnection();
    } catch (const sdbus::Error& e) {
        std::cerr << "Failed to connect to session bus: " << e.what() << '\n';
        return 1;
    }
    Music music{*bus};
    try {
        if (argc > 1) music.cli(argv[1]);
        else return music.daemon();
    } catch (const sdbus::Error& e) {
        if (!stopping) {
            std::cerr << "Music bus error: " << e.what() << '\n';
            return 1;
        }
    }
    return 0;
}
