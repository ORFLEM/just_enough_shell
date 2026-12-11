#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>

namespace JES {
struct LockAppearance {
    using Clock = std::chrono::steady_clock;
    static constexpr auto production_idle = std::chrono::seconds(30);
    static constexpr auto media_idle = std::chrono::seconds(120);
    static constexpr auto fade_length = std::chrono::milliseconds(200);

    explicit LockAppearance(Clock::time_point now,
                            Clock::duration idle = production_idle)
        : last_input_(now), idle_(idle) {}

    static std::int64_t monotonic_ms(Clock::time_point now = Clock::now()) {
        return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    }

    void playback(bool playing, Clock::time_point now,
                  std::optional<std::int64_t> observed_quiet_ms = {}) {
        if (playing) {
            quiet_since_.reset();
        } else if (observed_quiet_ms && *observed_quiet_ms >= 0 &&
                   *observed_quiet_ms <= monotonic_ms(now)) {
            // The producer and locker share Linux CLOCK_MONOTONIC. Only
            // the previous two minutes can affect this visual decision.
            const auto sent = Clock::time_point(std::chrono::milliseconds(*observed_quiet_ms));
            quiet_since_ = std::max(sent, now - media_idle);
        } else if (!quiet_since_) {
            quiet_since_ = now;
        }
    }

    void activity(Clock::time_point now) { last_input_ = now; }

    bool wants_aod(bool enabled, Clock::time_point now) const {
        return enabled && now - last_input_ >= idle_;
    }

    bool show_track(bool has_track, Clock::time_point now) const {
        return has_track && (!quiet_since_ || now - *quiet_since_ < media_idle);
    }

    bool update(bool target, Clock::time_point now) {
        if (target == aod_) return false;
        start_mix_ = mix(now);
        since_ = now;
        aod_ = target;
        return true;
    }

    bool aod() const { return aod_; }

    float mix(Clock::time_point now) const {
        const float target = aod_ ? 1.f : 0.f;
        if (!since_) return target;
        const float linear = std::clamp(
            std::chrono::duration<float>(now - *since_).count() /
            std::chrono::duration<float>(fade_length).count(), 0.f, 1.f);
        const float smooth = linear * linear * (3.f - 2.f * linear);
        return start_mix_ + (target - start_mix_) * smooth;
    }

    bool animating(Clock::time_point now) const {
        return since_ && now - *since_ < fade_length;
    }

private:
    Clock::time_point last_input_;
    Clock::duration idle_;
    std::optional<Clock::time_point> quiet_since_, since_;
    float start_mix_ = 0.f;
    bool aod_ = false;
};
}
