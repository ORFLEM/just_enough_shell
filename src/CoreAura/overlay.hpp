#pragma once

#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <vw/vw.hpp>
#include "CoreAura/edge_appearance.hpp"

namespace JES {

struct CoreAuraOptions {
    bool enabled=true, cpu=true, gpu=true, battery_health=true, full_charge=true, power_saver=true;
    bool errors=true, notification=false, red_over_25=false;
    unsigned cpu_threshold=85, gpu_threshold=85;
    int kernel_priority_max=3, dedup_window_sec=30, resource_poll_interval_sec=1;
    std::vector<std::string> services;
    std::string plugin_path;
};

class CoreAuraOverlay {
public:
    CoreAuraOverlay(int update_fd, std::string border_shader);
    ~CoreAuraOverlay();
    void stop();
    void test_flash();
    // Shared with the bar; a negative reading means no present battery.
    struct Battery { int percent; bool charging; };
    Battery battery();
    void notice(const std::string& output,float center_y);
    void configure(CoreAuraOptions options);
    void quiet(bool quiet);
    void draw(vw::Ui&, const vw::Output&, const std::vector<aura::EdgeInks>&, bool load_surface);

private:
    using Clock=std::chrono::steady_clock;
    struct Power {
        int percent=-1;
        bool full=false, bad=false, saver=false, charging=false;
        bool operator==(const Power&) const = default;
    };
    struct Motion {
        std::array<float,4> from{},target{},alpha_from{},alpha_target{};
        Clock::time_point start{};
        std::pair<std::array<float,4>,std::array<float,4>> sample(Clock::time_point now) const;
        void apply(bool cpu,bool gpu,bool wear,Clock::time_point now);
        std::array<std::array<unsigned,2>,4> last_ink{};
    };
    struct Glyph {
        std::string output;
        unsigned zone=0, role=0;
        float length=26, thickness=4;
        bool overlay=false;
        bool operator==(const Glyph&) const = default;
    };
    static std::vector<Glyph> plugin_glyphs(const std::string& path);
    struct Notice { float center_y=0;Clock::time_point start{}; };
    int update_fd_;
    std::string border_shader_;
    std::mutex mutex_;
    std::jthread power_worker_;
    std::map<std::string,Motion> motion_;
    CoreAuraOptions options_;
    std::vector<Glyph> glyphs_;
    std::map<std::string,Notice> notices_;
    Clock::time_point flash_{}, charged_{};
    Power power_;
    int flashes_=0;
    bool cpu_=false, gpu_=false, quiet_=false;

    void power_loop(std::stop_token);
};

}
