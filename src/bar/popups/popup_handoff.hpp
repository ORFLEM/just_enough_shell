#pragma once
#include <algorithm>
#include <chrono>

namespace JES {
// Positive is Player, negative is the system panel. Crossing zero guarantees
// the outgoing popup leaves before the incoming popup touches the same dock.
class PopupHandoff {
public:
    using Clock = std::chrono::steady_clock;
    struct Frame { float player, panel; bool moving; };

    Frame sample(int direction, float seconds, Clock::time_point now) {
        const float target = static_cast<float>(std::clamp(direction, -1, 1));
        if (seconds <= 0.f) value_ = target;
        else if (last_ != Clock::time_point{}) {
            const float step = std::max(0.f, std::chrono::duration<float>(now-last_).count()) / seconds;
            value_ += std::clamp(target_ - value_, -step, step);
        }
        last_ = now;
        target_ = target;
        const auto ease = [](float progress) {
            const float rest = 1.f - std::max(0.f, progress);
            return 1.f - rest * rest * rest;
        };
        return {ease(value_), ease(-value_), value_ != target_};
    }

private:
    Clock::time_point last_{};
    float value_ = 0.f, target_ = 0.f;
};
} // namespace JES
