#pragma once
#include "dycon/geometry.hpp"
#include <vw/vw.hpp>
#include <chrono>
#include <optional>

namespace JES::dycon {
Visual current_weather_visual(Glyph target);
Visual clock_visual(bool date,std::string_view time);
Visual transport_visual(bool playing);
Visual toggle_visual(const std::string& slot,Glyph from,Glyph to,bool active);
Visual power_visual(const std::string& slot,float hover,bool charging);
Visual menu_visual(Glyph target,const std::string& slot,bool selected);
Visual volume_visual(const std::string& slot,Glyph target);
vw::Widget draw(vw::Ui&, Visual, float size, const vw::Color&, vw::Placement = {},
                bool animate_weather = true);

class GearSpin {
public:
    GearSpin* self() { return this; }
    void hover(bool inside);
    Visual visual();
private:
    using Clock=std::chrono::steady_clock;
    bool inside_=false,start_next_frame_=false;
    std::optional<Clock::time_point> started_;
};
}
