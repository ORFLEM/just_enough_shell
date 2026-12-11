#pragma once

#include <vw/vw.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <unordered_map>

namespace JES {
// Share geometry/pixel coverage between desktop overlay surfaces and the
// session lock's own scene. No layer-surface or input changes here.
inline unsigned screen_corner_extent(float main_radius, float gap, unsigned width, unsigned height) {
    if (main_radius <= 0 || !width || !height) return 0;
    return std::min(static_cast<unsigned>(main_radius + gap), std::min(width, height) / 2);
}

inline void put_screen_corner_mask(vw::Ui& ui, const std::string& output,
                                   float x0, float y0, unsigned size, double scale,
                                   bool left, bool top) {
    if (!size) return;
    const auto pixels = static_cast<unsigned>(std::ceil(size * std::clamp(scale, 1., 8.)));
    struct Mask {
        unsigned size = 0;
        vw::Pixels rgba;
    };
    static std::unordered_map<std::string, std::array<Mask, 4>> masks;
    auto& mask = masks[output][(top ? 0 : 2) + (left ? 0 : 1)];
    if (mask.size != pixels) {
        auto rgba = std::make_shared<std::vector<std::uint32_t>>(pixels * pixels);
        for (unsigned y = 0; y < pixels; ++y) {
            for (unsigned x = 0; x < pixels; ++x) {
                const float dx = (left ? pixels - x : x + 1) - .5f;
                const float dy = (top ? pixels - y : y + 1) - .5f;
                const float coverage = std::clamp(std::hypot(dx, dy) - pixels + .5f, 0.f, 1.f);
                (*rgba)[y * pixels + x] = static_cast<std::uint32_t>(std::lround(255 * coverage)) << 24;
            }
        }
        mask = {pixels, std::move(rgba)};
    }

    auto& scene = ui.scene();
    const auto carrier = scene.rectangles.size();
    scene.add({.x = x0, .y = y0, .width = float(size), .height = float(size), .visible = false});
    scene.rasters.push_back({.carrier = carrier, .width = pixels, .height = pixels,
        .rgba = mask.rgba, .use_tint = false});
}
}
