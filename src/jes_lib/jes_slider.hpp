#pragma once
#include <vw/vw.hpp>
#include <string>
#include <functional>

namespace JES::spectralium {

struct SliderProps {
    std::string id;
    float value       = 0.0f;
    float width       = 200.0f;
    float height      = 16.0f;
    bool  vertical    = false;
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

inline constexpr float scroll_edge_inset=3.f;

struct ScrollBarGeometry {
    float thumb_offset=0.f,thumb_length=0.f,travel=0.f;
    float value_at(float axis_position,float displayed_value,float maximum) const;
};
ScrollBarGeometry scroll_bar_geometry(float length,float viewport,float value,float maximum);

struct ScrollBarProps {
    float width=10.f,height=120.f;
    bool vertical=true;
    float viewport=100.f,value=0.f,maximum=0.f;
    bool pressed=false;
    vw::Placement place{};
    vw::DragHandler on_drag_start,on_drag,on_drag_end;
    vw::ScrollHandler on_scroll;
};
vw::Widget ScrollBar(vw::Ui& ui,const ScrollBarProps& props);

} // namespace JES::spectralium
