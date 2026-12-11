#pragma once
#include <chrono>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <memory>
#include <cstdint>

namespace JES {

struct CavaData {
    std::atomic<std::shared_ptr<const std::vector<float>>> bars{nullptr};

    std::shared_ptr<const std::vector<float>> get_bars(int fallback_h = 20) const {
        auto b = bars.load();
        return b ? b : std::make_shared<const std::vector<float>>(
            fallback_h, 0.0f);
    }
};

inline constexpr auto cava_activity_window = std::chrono::milliseconds(200);

enum class CavaType { widespect, stereospec };

struct CavaRuntime {
    int update_fd = -1;
    std::jthread thread;
    std::atomic<bool> running{false};

    CavaType type = CavaType::stereospec;
    int bars_count = 20;
    int max_bar_height_px = 20;
    std::string fifo_path;
    std::string config_path;
    std::string lock_path;
    std::string pid_path;

    void start(CavaData& data);
    void stop();
};

} // namespace JES
