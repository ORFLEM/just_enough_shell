#pragma once

#include <algorithm>
#include <cmath>

namespace JES::jwindow_geometry {
enum class Edge {top,bottom,left,right};
struct Bounds {float x,y,width,height;};

inline Bounds available(float width,float height,float inset,float bar,Edge edge) {
    const auto left=std::min(width,inset+(edge==Edge::left?bar:0.f));
    const auto top=std::min(height,inset+(edge==Edge::top?bar:0.f));
    return {left,top,std::max(0.f,width-left-inset-(edge==Edge::right?bar:0.f)),
        std::max(0.f,height-top-inset-(edge==Edge::bottom?bar:0.f))};
}

inline float target(float available,float hint,float maximum) {
    return std::min({available,maximum,hint>0.f?hint:available});
}

inline float nav_width(float width,float pad,float gap) {
    return std::min(std::clamp(width*.28f,140.f,200.f),
        std::max(0.f,std::min(width*.5f,width-2.f*pad-gap-1.f)));
}

inline int size_hint(const auto& manifest,const char* key) {
    const auto value=manifest.find(key);
    if(value==manifest.end()||!value->is_number())return 0;
    const auto pixels=value->template get<double>();
    return std::isfinite(pixels)&&pixels>=1.&&std::floor(pixels)==pixels
        ?static_cast<int>(std::min(pixels,65535.)):0;
}
}
