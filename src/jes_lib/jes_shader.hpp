#pragma once
#include <vw/vw.hpp>
#include <chrono>
#include "jes_shader_vars.hpp"
namespace JES::spectralium {
// Slot zero is the same monotonic clock for launcher and background shaders.
inline std::array<float, 4> shader_clock() {
    using Clock = std::chrono::steady_clock;
    static const auto start = Clock::now();
    return {std::chrono::duration<float>(Clock::now() - start).count(), 0, 0, 0};
}

struct ShaderProps {
 std::string path;
 float width=100, height=100, radius=-1, depth=-1;
 vw::Placement place{};
};
std::vector<float> shader_theme_data(const ShaderSchema& schema);
vw::Widget Shader(vw::Ui&, const ShaderProps&);
vw::Widget draw_shader(vw::Ui&, const ShaderProps&, const ShaderVars&);
}
