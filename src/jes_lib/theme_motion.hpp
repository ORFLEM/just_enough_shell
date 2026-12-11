#pragma once
#include "jes_theme.hpp"
#include <array>
#include <chrono>

namespace JES {

inline bool same_palette(const Theme& a, const Theme& b) {
    return a.light_mode == b.light_mode && a.light_strength == b.light_strength &&
        a.vivid_launcher_hover == b.vivid_launcher_hover &&
        std::ranges::all_of(palette_roles, [&](auto role) { return a.*role == b.*role; });
}

inline vw::Color transition_ink(vw::Color ink, std::span<const vw::Color> surfaces) {
    constexpr auto dark = vw::rgb(0), light = vw::rgb(0xffffff);
    const auto contrast = [&](const vw::Color& c) {
        float worst = 21.f;
        for (auto bg : surfaces) worst = std::min(worst, color_contrast(c, bg));
        return worst;
    };
    constexpr float floor = 4.5f;
    if (contrast(ink) >= floor) return ink;
    // Keep the text readable at the polarity change; a straight RGB mix can
    // make lettering and background almost identical at the midpoint.
    const float black_ratio = contrast(dark), white_ratio = contrast(light);
    const auto target = black_ratio >= white_ratio ? dark : light;
    if (std::max(black_ratio, white_ratio) < floor) return target;
    float low = 0.f, high = 1.f;
    for (int i = 0; i < 10; ++i) {
        const float mid = (low + high) / 2.f;
        if (contrast(mix(ink, target, mid)) >= floor) high = mid;
        else low = mid;
    }
    return mix(ink, target, high);
}

inline void blend_palette(Theme& display, const Theme& from, const Theme& to, float progress) {
    if (progress <= 0.f) { copy_palette(display, from); return; }
    if (progress >= 1.f) { copy_palette(display, to); return; }
    const float t = progress * progress * (3.f - 2.f * progress);
    for (auto role : palette_roles) display.*role = mix(from.*role, to.*role, t);
    display.light_strength = std::lerp(from.light_strength, to.light_strength, t);
    display.light_mode = display.light_strength >= .5f;
    display.vivid_launcher_hover = std::lerp(from.vivid_launcher_hover, to.vivid_launcher_hover, t);

    // Guards are for the main surface roles and their explicit on-color pairs.
    // They never rewrite a settled dark or light palette.
    const std::array surfaces{display.bg1, display.bg2};
    display.font = transition_ink(display.font, surfaces);
    display.base05 = transition_ink(display.base05, surfaces);
    display.fontDark = transition_ink(display.fontDark, std::array<vw::Color, 1>{display.accent});
    display.selectionInk = transition_ink(display.selectionInk, std::array<vw::Color, 1>{display.selection});
    display.dangerText = transition_ink(display.dangerText, std::array<vw::Color, 1>{display.dangerBg});
}

struct ThemeMotion {
    using Clock = std::chrono::steady_clock;
    Theme from, to;
    Clock::time_point started{};
    std::chrono::duration<float> length{};
    bool running = false;

    bool target(Theme& display, const Theme& next, Clock::time_point now, float seconds) {
        if (seconds <= 0.f) {
            running = false;
            copy_palette(display, next);
            return false;
        }
        if (running && same_palette(to, next)) return false;
        if (running) advance(display, now);
        if (same_palette(display, next)) { running = false; return false; }
        copy_palette(from, display);
        copy_palette(to, next);
        started = now;
        length = std::chrono::duration<float>(seconds);
        running = true;
        return true;
    }

    bool advance(Theme& display, Clock::time_point now) {
        if (!running) return false;
        const float p = std::chrono::duration<float>(now - started).count() / length.count();
        blend_palette(display, from, to, p);
        if (p >= 1.f) running = false;
        return true;
    }
};
}
