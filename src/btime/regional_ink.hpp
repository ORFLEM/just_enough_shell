#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace JES::btime {
inline constexpr int side = 96;
inline constexpr std::array<std::string_view,4> roles{"accent","accent2","font","fontDark"};
using Palette = std::array<std::array<float,3>,roles.size()>;
struct Rect {
    float x{},y{},w{},h{}; // actual label box, normalized to the output
    bool operator==(const Rect&) const = default;
};
struct Ink {
    int index=0, opacity_step=0;
    bool operator==(const Ink&) const = default;
    float alpha(std::size_t line) const {
        return std::min(1.f,(line==0?.45f:.60f)+.10f*opacity_step);
    }
};
inline double luminance(const std::array<float,3>& c) {
    auto lin=[](float x){return x<=.04045 ? x/12.92 : std::pow((x+.055)/1.055,2.4);};
    return .2126*lin(c[0]) + .7152*lin(c[1]) + .0722*lin(c[2]);
}
inline std::optional<Ink> choose(std::span<const uint8_t> rgb,const std::array<Rect,2>& zones,const Palette& p) {
    if(rgb.size()!=side*side*3) return {};
    struct Pixel { std::array<float,3> c; double l; std::size_t line; };
    std::vector<Pixel> pixels;
    for(std::size_t line=0;line<zones.size();++line){
        const auto r=zones[line];
        if(!std::isfinite(r.x)||!std::isfinite(r.y)||!std::isfinite(r.w)||!std::isfinite(r.h)||r.w<=0||r.h<=0) continue;
        const auto x0=std::clamp(r.x,0.f,1.f), x1=std::clamp(r.x+r.w,0.f,1.f);
        const auto y0=std::clamp(r.y,0.f,1.f), y1=std::clamp(r.y+r.h,0.f,1.f);
        if(x0>=x1||y0>=y1) continue;
        for(int y=int(y0*side);y<std::ceil(y1*side);++y) for(int x=int(x0*side);x<std::ceil(x1*side);++x){
            const auto o=(y*side+x)*3;
            std::array<float,3> c{rgb[o]/255.f,rgb[o+1]/255.f,rgb[o+2]/255.f};
            pixels.push_back({c,luminance(c),line});
        }
    }
    if(pixels.empty()) return {};
    std::vector<double> contrast(pixels.size());
    const auto q=contrast.size()/10;
    Ink best;
    double best_score=0.;
    for(int step=0;step<=6;++step) for(int role=0;role<int(roles.size());++role){
        Ink trial{role,step};
        for(std::size_t i=0;i<pixels.size();++i){
            const auto& px=pixels[i];
            std::array<float,3> rendered;
            const auto a=trial.alpha(px.line);
            for(std::size_t j=0;j<3;++j) rendered[j]=std::lerp(px.c[j],p[role][j],a);
            const auto lum=luminance(rendered);
            contrast[i]=(std::max(lum,px.l)+.05)/(std::min(lum,px.l)+.05);
        }
        std::nth_element(contrast.begin(),contrast.begin()+q,contrast.end());
        const auto score=contrast[q];
        if(score>=3.0) return trial; // Large date/weekday glyphs, retain the least extra opacity.
        if(score>best_score+.001){best_score=score;best=trial;}
    }
    return best; // Mixed backgrounds may not admit 3:1 from a single palette role.
}
}
