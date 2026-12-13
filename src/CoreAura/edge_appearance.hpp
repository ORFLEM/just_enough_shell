#pragma once
#include <array>
#include <algorithm>
#include <string>

namespace JES::aura {
inline constexpr float inset=2.f, stroke=4.f, gap=2.f;
inline constexpr unsigned load=0xd9a64d, error=0xcc5687, red=0xe63d54, green=0x1bbd71, orange=0xf07927;
struct OutputLayout {
    std::string name;
    unsigned width=0, height=0;
    float radius=0;
    bool operator==(const OutputLayout&) const = default;
};
struct EdgeInks {
    OutputLayout layout;
    unsigned battery_ring=red, charge_ring=green, error_outer=error, error_inner=error, charged=green, saver=orange;
    // CPU, lone GPU, battery wear, GPU below CPU; bitmask matches the occupied slots.
    std::array<std::array<std::array<unsigned,2>,4>,16> side{};
};
inline float corner_span(float w,float h,float r) {
    return std::min(std::max(54.f,r+14.f),std::min(w,h)*.20f);
}
}
