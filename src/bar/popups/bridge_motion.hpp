#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace JES {

struct BridgeFrame {
    std::array<float, 2> x{};
    std::array<float, 2> visible{};
    float join = 0;
};

struct BridgeLayout {
    float width;
    std::array<float, 2> panel;
    float gap;

    float dock(int index) const { return (width - panel[0] - panel[1]) / 2 + (index ? panel[0] : 0); }
    float entry(int index) const { return dock(index) + (index ? gap : -gap); }
    float center(int index) const { return (width - panel[index]) / 2; }

    BridgeFrame rest(std::array<bool, 2> open) const {
        const bool joined = open[0] && open[1];
        return {{joined ? dock(0) : center(0), joined ? dock(1) : center(1)},
            {float(open[0]), float(open[1])}, float(joined)};
    }

    BridgeFrame sample(const BridgeFrame& from, const BridgeFrame& to, float t) const {
        const auto ease = [](float progress) {
            const float p = 1 - std::clamp(progress, 0.0f, 1.0f);
            return 1 - p * p * p;
        };
        if (t >= 1) return to;
        BridgeFrame next;
        const float eased = ease(t);
        for (int i = 0; i < 2; ++i) {
            next.x[i] = std::lerp(from.x[i], to.x[i], eased);
            next.visible[i] = std::lerp(from.visible[i], to.visible[i], eased);
        }
        next.join = std::lerp(from.join, to.join, eased);

        if (to.join > from.join) {
            const int first = from.visible[0] >= from.visible[1] ? 0 : 1;
            const int second = 1 - first;
            const float approach = std::clamp((t - .54f) / .46f, 0.0f, 1.0f);
            const float blend = ease(approach);
            constexpr float pi = 3.14159265358979323846f;
            const float rebound = std::sin(2 * pi * approach) * std::sin(pi * approach) * .11f * gap;
            next.x[first] = std::lerp(from.x[first], dock(first), ease(t / .35f));
            const float start = from.visible[second] == 0 ? entry(second) : from.x[second];
            next.x[second] = std::lerp(start, dock(second), blend) + (second ? rebound : -rebound);
            for (int i = 0; i < 2; ++i) next.visible[i] = std::lerp(from.visible[i], 1.f, ease(t / .73f));
            next.join = std::lerp(from.join, 1.f, blend);
        } else if (to.join < from.join && (to.visible[0] || to.visible[1])) {
            const int staying = to.visible[0] > 0 ? 0 : 1;
            const int leaving = 1 - staying;
            const float detach = ease(t / .34f);
            next.join = std::lerp(from.join, 0.f, detach);
            next.x[leaving] = std::lerp(from.x[leaving], entry(leaving), detach);
            next.x[staying] = std::lerp(from.x[staying], center(staying), ease((t - .49f) / .51f));
            next.visible[leaving] = std::lerp(from.visible[leaving], 0.f, ease((t - .2f) / .8f));
        }
        return next;
    }

    bool operator==(const BridgeLayout&) const = default;
};

}
