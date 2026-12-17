#include "vars.hpp"
#include "bar/popups/weather.hpp"
#include "utils/utils.hpp"
#include <condition_variable>
#include <cstdlib>
#include <iostream>

namespace JES {

std::string VarsRuntime::exec_string(const std::string& cmd) {
    std::string out = exec_command(cmd);
    out.erase(out.find_last_not_of(" \n\r\t") + 1);
    return out;
}

nlohmann::json VarsRuntime::exec_json(const std::string& cmd) {
    std::string out = exec_string(cmd);
    if (out.empty()) return nlohmann::json::object();
    try { return nlohmann::json::parse(out); } catch (...) { return nlohmann::json::object(); }
}

void VarsRuntime::start(VarsData& data) {
    // With an override, let the helper validate that the cache belongs to the selected city.
    const auto* city=std::getenv("JES_WEATHER_CITY");
    const auto* zone=std::getenv("JES_CONFIG_TIMEZONE");
    if ((!city || !*city) && (!zone || !*zone)) data.wthr = read_weather_cache();
    if (scripts_path.empty()) return;
    auto script = [&](const std::string& name) { return scripts_path + "/" + name; };

    auto json_stream = [this](const std::string& cmd, nlohmann::json& target) {
        threads.push_back(spawn_stream(cmd, [this, &target](const std::string& line) {
            try {
                auto j = nlohmann::json::parse(line);
                std::lock_guard lock(mtx);
                if (target != j) {
                    target = std::move(j);
                    ++revision;
                    wake_ui(update_fd);
                }
            } catch (...) {}
        }));
    };

    json_stream(script("music"),                 data.plr);
    json_stream(script("phone.sh"),              data.bat);
    json_stream(script("audio") + " listen",     data.audio);
    json_stream(script("network") + " listen",   data.network);
    json_stream(script("bluetooth") + " listen", data.bluetooth);

    // weather — polling, уже кооперативно проверяет stop_token
    threads.push_back(std::jthread([this, &data, script](std::stop_token st) {
        std::condition_variable_any wake;
        std::mutex wait_mutex;
        std::unique_lock lock(wait_mutex);
        while (!st.stop_requested()) {
            auto j = exec_json(script("weather_wid.sh"));
            if (j.is_object() && !j.empty()) {
                std::lock_guard lock(mtx);
                if (data.wthr != j) {
                    data.wthr = std::move(j);
                    ++revision;
                    wake_ui(update_fd);
                }
            }
            wake.wait_for(lock, st, std::chrono::minutes(15), [] { return false; });
        }
    }));
}

void VarsRuntime::stop() {
    // request_stop для всех
    for (auto& t : threads) t.request_stop();
    // НЕ join: spawn_stream висит на блокирующем read().
    // Дети уже убиты через pkill -P <pid> в main::cleanup_and_exit,
    // так что потоки завершатся сами. detach, чтобы не держать shutdown.
    for (auto& t : threads) if (t.joinable()) t.detach();
    threads.clear();
}

} // namespace JES
