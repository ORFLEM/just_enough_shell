#pragma once
#include "dycon/geometry.hpp"
#include <atomic>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <string>
#include <nlohmann/json.hpp>
#include <mutex>
#include <thread>
#include <vector>

namespace JES {

struct VarsData {
    nlohmann::json wthr, plr, bat, lbat, audio, network, bluetooth;

    std::string safe_str(const nlohmann::json& j, const std::string& key,
                         const std::string& def = "") const {
        if (!j.is_object() || !j.contains(key)) return def;
        if (j[key].is_string()) return j[key].get<std::string>();
        if (j[key].is_number()) {
            if (j[key].is_number_integer()) return std::to_string(j[key].get<int>());
            if (j[key].is_number_float())   return std::to_string(j[key].get<double>());
        }
        return def;
    }

    std::string volume_level() const {
        const auto sinks = audio.find("sinks");
        if (sinks == audio.end() || !sinks->is_array()) return {};
        for (const auto& sink : *sinks) {
            if (!sink.is_object() || sink.find("default") == sink.end() || sink["default"] != true)
                continue;
            const auto muted = sink.find("muted");
            if (muted != sink.end() && *muted == true) return "muted";
            const auto level = sink.find("volume");
            if (level != sink.end() && level->is_number_integer()) return level->dump();
            break;
        }
        return {};
    }
    std::string get_vol_str() const {
        const auto level = volume_level();
        if (level.empty()) return "—";
        return level == "muted" ? level : level + "%";
    }
    int get_dycon_volume() const {
        return static_cast<int>(dycon::volume_glyph(volume_level()));
    }

    // ── Player ──
    std::string get_plr_title()  const { return safe_str(plr, "title"); }
    std::string get_plr_artist() const { return safe_str(plr, "artist"); }
    std::string get_plr_status() const { return safe_str(plr, "status"); }
    bool is_plr_playing() const {
        if (plr.is_object()) {
            const auto playing = plr.find("playing");
            if (playing != plr.end() && playing->is_boolean()) return playing->get<bool>();
        }
        // Older helpers put the pause glyph in "status" while playing.
        const auto status = get_plr_status();
        return status == "Playing" || status == "󰏤";
    }
    std::string get_plr_art()    const { return safe_str(plr, "art"); }

    // artist обрезан как в QML (15 символов + …)
    std::string get_plr_artist_short() const {
        std::string a = get_plr_artist();
        if (a.size() > 15) return a.substr(0, 12) + "…";
        return a;
    }

    bool get_plr_needs_marquee(bool isWide) const {
        const auto title = get_plr_title();
    
        const auto length = std::count_if(
            title.begin(), title.end(),
            [](unsigned char c) {
                return (c & 0xC0) != 0x80;
            }
        );
    
        return length > (isWide ? 35 : 25);
    }

    // ── Weather ──
    std::string get_wthr_str() const {
        const auto temp = safe_str(wthr, "temp");
        if (temp.empty()) return {};
        double value{};
        const auto end = temp.data() + temp.size();
        const auto parsed = std::from_chars(temp.data(), end, value);
        return parsed.ec == std::errc{} && parsed.ptr == end && std::isfinite(value)
            ? temp + "°C" : std::string{};
    }
    int get_dycon_weather() const {
        return static_cast<int>(dycon::weather_glyph(safe_str(wthr,"icon_code"),safe_str(wthr,"icon")));
    }

    // ── Battery ──
    std::string get_bat_text(bool isWide) const {
        std::string bat_name   = safe_str(bat, "name", "null");
        std::string bat_charge = safe_str(bat, "charge", "0");
        bool lbat_is_laptop    = lbat.is_object() && lbat.value("its_laptop", false);
        std::string lbat_cap   = safe_str(lbat, "capacity", "0");

        if (bat_name.empty() || bat_name == "null") {
            if (lbat_is_laptop) return lbat_cap + "%";
            return {};
        }
        std::string s = isWide
            ? bat_name + "  " + bat_charge + "%"
            : bat_charge + "%";
        if (lbat_is_laptop) s += "  PC: " + lbat_cap + "%";
        return s;
    }
};

struct VarsRuntime {
    int update_fd = -1;
    std::atomic<std::uint64_t> revision{0};
    std::mutex mtx;
    std::vector<std::jthread> threads;
    std::string scripts_path;

    void start(VarsData& data);
    void stop();                     // <— добавлено
    ~VarsRuntime() { stop(); }

    nlohmann::json exec_json(const std::string& cmd);
    std::string exec_string(const std::string& cmd);
};

} // namespace JES
