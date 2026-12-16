#pragma once
#include "dycon/geometry.hpp"
#include <vw/vw.hpp>

namespace JES::dycon {
ClockDial animate_clock(const std::string& slot,std::string_view time);
Visual volume_visual(const std::string& slot, Glyph target);
vw::Widget draw(vw::Ui&, Visual, float size, const vw::Color&, vw::Placement = {});
}
