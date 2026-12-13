#pragma once
#include <vw/vw.hpp>
#include <string>

namespace JES::spectralium {

struct MarqueeTextProps {
    std::string mid;
    std::string text;
    float width       = 120.0f;
    float height      = 0.0f;   // 0 → автоматически по высоте шрифта
    float radius      = 0.0f;
    float depth       = -1.0f;
    std::string color = "font";
    std::string role  = "body";
    std::string align = "center";
    float ms_per_px = 20.0f; // Как implicitWidth * 20 в QML
    float pause_ms        = 100.0f;
    vw::Placement place{};
    bool vertical = false;
    float font_size = 0.0f;
    float line_step = 0.0f;
};

vw::Widget MarqueeText(vw::Ui& ui, const MarqueeTextProps& props);

} // namespace JES::spectralium
