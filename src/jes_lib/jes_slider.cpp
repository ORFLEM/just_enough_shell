#include "jes_slider.hpp"
#include "jes_components.hpp"
#include "jes_theme.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace JES::spectralium {

vw::Widget Slider(vw::Ui& ui, const SliderProps& props) {
    const float width=std::max(0.f,props.width),height=std::max(0.f,props.height);
    const float length=props.vertical?height:width,cross=props.vertical?width:height;
    const float inner=std::min(scroll_edge_inset,length*.5f);
    const float cross_inset=std::clamp(JES::theme.margins,0.f,cross*.5f);
    const float value = std::isfinite(props.value) ? std::clamp(props.value, 0.f, 100.f) : 0.f;

    const float d      = (props.depth >= 0.0f) ? props.depth : 1.0f;
    const float r_bg   = resolve_radius(props.radius, d, 1);
    const float r_fill = JES::theme.rad(d + 1.0f, 2);
    const bool  sub    = is_sub_depth(d, 1);
    const vw::Placement final_place = resolve_place(props.place, props.depth, sub);

    auto bg = ui.rectangle({
        .width  = width, .height = height,
        .radius = r_bg,
        .color  = JES::theme.bg2
    });

    const float reserve_icon    = props.vertical || props.icon.empty() ? 0.0f : 20.0f;
    const float reserve_percent = !props.vertical && props.show_percent ? 30.0f : 0.0f;
    const float avail  = std::max(0.0f, length - inner * 2.0f - reserve_icon - reserve_percent);
    const float fill_length = value / 100.f * avail;

    auto fill = ui.rectangle({
        .width=props.vertical?cross-2.f*cross_inset:fill_length,
        .height=props.vertical?fill_length:cross-2.f*cross_inset,
        .radius=r_fill,.color=JES::theme.accent,
        .place=props.vertical?vw::Placement{cross_inset,height-inner-fill_length}
                             :vw::Placement{inner+reserve_icon,cross_inset}
    });

    std::vector<vw::Widget> items = { bg, fill };

    if (reserve_icon>0.f) {
        items.push_back(ui.text({
            .text = props.icon, .font = JES::theme.iconFamily,
            .size = JES::theme.fs("body"), .color = JES::theme.accent, .place = {inner, 0.f}
        }));
    }

    if (reserve_percent>0.f) {
        items.push_back(Text(ui, {
            .text = std::to_string(static_cast<int>(std::round(value))) + "%",
            .place = {std::max(0.f, width - reserve_percent - inner), 0.f},
            .color = "accent", .role = "caption",
            .width = reserve_percent, .max_lines = 1, .align = "end"
        }));
    }

    if (props.interactive && !props.read_only && props.on_value_changed && avail > 0) {
        const auto apply = [changed = props.on_value_changed, value](float delta) {
            changed(std::clamp(value + delta, 0.f, 100.f));
        };
        items.push_back(ui.hit_area({
            .width = width, .height = height,
            .input = {
                .on_drag = [apply,avail,vertical=props.vertical](const vw::DragEvent& event) {
                    apply(float(vertical?-event.dy:event.dx)*100.f/avail);
                },
                .on_scroll = [apply](const vw::ScrollEvent& event) {
                    if (event.delta != 0) apply(event.delta < 0 ? 5.f : -5.f);
                }
            }
        }));
    }

    return ui.stack(items, { .width = width, .height = height, .place = final_place });
}

ScrollBarGeometry scroll_bar_geometry(float length,float viewport,float value,float maximum) {
    if(!std::isfinite(length)||!std::isfinite(viewport)||!std::isfinite(value)||
       !std::isfinite(maximum)||maximum<=0.f||viewport<=0.f||length<=2.f*scroll_edge_inset+1.f)
        return {};
    const auto inner=length-2.f*scroll_edge_inset;
    const auto thumb=std::clamp(inner*(viewport/(viewport+maximum)),std::min(24.f,inner-1.f),inner-1.f);
    const auto travel=inner-thumb;
    return {scroll_edge_inset+travel*(std::clamp(value,0.f,maximum)/maximum),thumb,travel};
}

float ScrollBarGeometry::value_at(float axis_position,float displayed_value,float maximum) const {
    if(travel<=0.f||maximum<=0.f||!std::isfinite(axis_position))return displayed_value;
    if(axis_position>=thumb_offset && axis_position<=thumb_offset+thumb_length)return displayed_value;
    return std::clamp((axis_position-scroll_edge_inset-thumb_length*.5f)/travel,0.f,1.f)*maximum;
}

vw::Widget ScrollBar(vw::Ui& ui,const ScrollBarProps& p) {
    const auto width=std::max(0.f,p.width),height=std::max(0.f,p.height);
    const auto g=scroll_bar_geometry(p.vertical?height:width,p.viewport,p.value,p.maximum);
    std::vector<vw::Widget> parts;
    if(g.travel>0.f && width>0.f && height>0.f) {
        const auto thickness=p.vertical?width:height;
        const auto inset=std::clamp(JES::theme.subInset,0.f,std::max(0.f,(thickness-1.f)*.5f));
        parts.push_back(Rectangle(ui,{.color="backgroundAlt2",.opacity=.45f,
            .width=width,.height=height,.radius=thickness*.5f}));
        const RectangleProps thumb{.color="accent",.opacity=1.f,
            .width=p.vertical?width-2.f*inset:g.thumb_length,
            .height=p.vertical?g.thumb_length:height-2.f*inset,.radius=thickness*.5f-inset,
            .place=p.vertical?vw::Placement{inset,g.thumb_offset}:vw::Placement{g.thumb_offset,inset}};
        parts.push_back(Rectangle(ui,thumb));
        if(!p.pressed) {
            auto shade=thumb;
            shade.color="lockBlack";
            shade.opacity=.23f;
            parts.push_back(Rectangle(ui,shade));
        }
        // The picker registers drag-start for the whole track; a native
        // Scroll can instead bind just the thumb without global coordinates.
        if(p.on_drag_start||p.on_drag||p.on_drag_end||p.on_scroll) {
            if(p.on_drag_start)
                parts.push_back(ui.hit_area({.width=width,.height=height,.input={
                    .on_drag_start=p.on_drag_start,.on_drag=p.on_drag,.on_drag_end=p.on_drag_end,.on_scroll=p.on_scroll}}));
            else {
                if(p.on_scroll)
                    parts.push_back(ui.hit_area({.width=width,.height=height,.input={.on_scroll=p.on_scroll}}));
                if(p.on_drag||p.on_drag_end)
                    parts.push_back(ui.hit_area({.width=p.vertical?width:g.thumb_length,
                        .height=p.vertical?g.thumb_length:height,
                        .place=p.vertical?vw::Placement{0.f,g.thumb_offset}:vw::Placement{g.thumb_offset,0.f},
                        .input={.on_drag=p.on_drag,.on_drag_end=p.on_drag_end,.on_scroll=p.on_scroll}}));
            }
        }
    }
    return ui.stack(parts,{.width=width,.height=height,.place=p.place});
}

} // namespace JES::spectralium
