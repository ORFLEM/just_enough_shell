#pragma once
#include <algorithm>
#include <cmath>

namespace JES::rounded_geometry {
constexpr float fit_radius(float requested,float width,float height) {
    return std::clamp(requested,0.f,.5f*std::max(0.f,std::min(width,height)));
}

// Distance from the end of a rounded rail at a given transverse inset.
// Layout can keep child masks intact rather than intersecting two rounded
// corners into the one rectangular clip supported by VW.
inline float end_inset(float radius,float margin) {
    margin=std::max(0.f,margin);
    if(margin>=radius) return margin;
    return std::max(margin,radius-std::sqrt(margin*(2.f*radius-margin)));
}

struct AxisSpan { float start, extent; };

// The first/last background follows the concentric inner arc at one margin.
// The original content span and all inter-module gaps stay untouched.
inline AxisSpan end_plate(float start,float extent,float rail_start,float rail_length,float margin,float safe) {
    constexpr float tolerance=.01f;
    const auto finish=start+extent;
    const float a=std::abs(start-rail_start-safe)<tolerance?rail_start+margin:start;
    const float b=std::abs(finish-(rail_start+rail_length-safe))<tolerance?
        rail_start+rail_length-margin:finish;
    return {a,b-a};
}

// Symmetric guard for a centered icon/text box, independent of decorative clips.
inline float content_guard(float radius,float tile_height,float ink_height) {
    radius=std::max(0.f,radius);
    const float cross=std::max(0.f,(tile_height-ink_height)*.5f);
    if(cross>=radius) return 0.f;
    return std::ceil(std::max(0.f,radius-std::sqrt(cross*(2.f*radius-cross))));
}

// Quickshell's screen-corner allowance, measured on the full long axis
// and split between both ends. Mini rails already clear screen corners.
inline float screen_cut(float radius,float thickness,float gap,bool square_screen,bool mini) {
    if(square_screen || mini || radius<=thickness*.5f) return 0.f;
    gap=std::max(0.f,gap);
    return std::max(0.f,radius+gap-std::sqrt(gap*(2.f*radius+gap)));
}

constexpr float inner_radius(float outer,float inset,float width,float height) {
    return fit_radius(outer-inset,width,height);
}
}
