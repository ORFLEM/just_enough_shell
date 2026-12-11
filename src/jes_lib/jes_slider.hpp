#pragma once
#include <vw/vw.hpp>
#include <string>
#include <functional>

namespace JES::spectralium {

struct SliderProps {
    std::string id;
    float value       = 0.0f;
    float width       = 200.0f;
    float radius      = -1.0f;
    float depth       = -1.0f;
    bool  interactive = true;
    bool  read_only   = false;
    std::string icon;
    bool  show_percent= true;
    vw::Placement place{};
    std::function<void(float)> on_value_changed = nullptr;
};

vw::Widget Slider(vw::Ui& ui, const SliderProps& props);

} // namespace JES::spectralium
