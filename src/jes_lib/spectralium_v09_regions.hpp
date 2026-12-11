#pragma once
#include "spectralium_v07.hpp"
#include <optional>

namespace spectralium::v09 {
constexpr size_t side=96;
// Normalized coordinates, after the calling compositor has cropped the image.
struct Rect { double x=0,y=0,w=0,h=0; };
enum class Tier { excluded, supporting, permanent };
struct Zone {
    Rect rect;
    Tier tier=Tier::supporting;
    double importance=1.; // 0 excludes; positive values saturate at 2.
};
struct Request {
    std::span<const Zone> zones{};
    std::optional<Rect> local{};
};
struct Result {
    Roles roles;
    std::optional<std::array<Rgb,2>> local_surfaces;
    std::optional<Tier> influence;
};
struct Vote {double covered=0, clear=0, signed_mass=0;};
struct Bounds {double x0,y0,x1,y1;};
inline std::optional<Bounds> clip(Rect r){
    if(!std::isfinite(r.x)||!std::isfinite(r.y)||
       !std::isfinite(r.w)||!std::isfinite(r.h)||r.w<=0||r.h<=0)return {};
    Bounds b{std::clamp(r.x,0.,1.),std::clamp(r.y,0.,1.),
             std::clamp(r.x+r.w,0.,1.),std::clamp(r.y+r.h,0.,1.)};
    if(b.x1<=b.x0||b.y1<=b.y0)return {};
    return b;
}
inline double pixel_overlap(const Bounds& b,size_t x,size_t y){
    auto part=[](double begin,double end,size_t p){
        return std::max(0.,std::min(end*side,double(p+1))-std::max(begin*side,double(p)));
    };
    return part(b.x0,b.x1,x)*part(b.y0,b.y1,y);
}
inline Lab centroid(const v07::Group& g){return {g.l,g.c*std::cos(g.h),g.c*std::sin(g.h)};}
inline double square_dist(Lab a,Lab b){
    const auto l=(a.l-b.l)*.55; // hue/chroma matter more than local shading.
    const auto x=a.a-b.a,y=a.b-b.b;
    return l*l+x*x+y*y;
}
inline void vote(Vote& v,double w,double direction){
    v.covered+=w;
    if(direction!=0.){v.clear+=w;v.signed_mass+=w*direction;}
}
inline bool reliable(const Vote& v){
    return v.covered>=12. && v.clear>=.52*v.covered;
}
inline double margin(const Vote& v){
    return v.clear>0.?v.signed_mass/v.clear:0.;
}
inline std::optional<bool> winner(const Vote& v,double minimum_margin){
    if(!reliable(v)||std::abs(margin(v))<minimum_margin)return {};
    return margin(v)<0.; // false=main, true=small
}
inline std::array<Rgb,2> tint(Roles base,const v07::Group& g,bool light){
    std::array<Rgb,2> result{base[0],base[1]};
    for(size_t i=0;i<2;++i){
        const auto x=lab(base[i]);
        const auto c=std::min(std::hypot(x.a,x.b),
                              std::min(i==0?.025:.040,std::max(g.c,.025)*(.23+.10*i)));
        auto candidate=tone(x.l,c,g.h);
        const Rgb underlay=light?Rgb{0,0,0}:Rgb{1,1,1};
        const auto mixed=composite(candidate,underlay,light?.94:.85);
        for(size_t role:{2,4,5})
            if(std::min(contrast(candidate,base[role]),contrast(mixed,base[role]))<4.5)
                return {base[0],base[1]};
        result[i]=candidate;
    }
    return result;
}
inline Result render(std::span<const uint8_t> rgb,Seed first,Seed second,const v07::Pair& p,
                     const v07::DarkField& dark,bool light,bool vibrant,int option, Request req={}){
    Result result{v07::render(first,second,p,dark,light,vibrant,option),{},{}};
    // Impossible to vote if there aren't two established fields. Manual
    // accent/role selection remains authoritative.
    if(option!=0||!p.split||rgb.size()!=side*side*3||(req.zones.empty()&&!req.local))return result;
    struct Weighted {Bounds bounds;Tier tier;double importance;};
    std::vector<Weighted> zones;
    for(const auto& z:req.zones){
        if(z.tier==Tier::excluded||!std::isfinite(z.importance)||z.importance<=0.)continue;
        if(auto bounds=clip(z.rect))zones.push_back({*bounds,z.tier,std::min(z.importance,2.)});
    }
    const auto local=req.local?clip(*req.local):std::nullopt;
    if(zones.empty()&&!local)return result;
    Vote perp, supp, own;
    const auto a=centroid(p.main),b=centroid(p.small);
    for(size_t y=0;y<side;++y)for(size_t x=0;x<side;++x){
        double pw=0,sw=0,lw=local?pixel_overlap(*local,x,y):0.;
        for(const auto& z:zones){
            const auto w=pixel_overlap(z.bounds,x,y)*z.importance;
            auto& target=z.tier==Tier::permanent?pw:sw;
            target=std::max(target,w); // stacked windows don't multiply their vote
        }
        // Supporting rectangles cannot cover up a permanent vote at the
        // same coordinate. Fractional cells preserve narrow fixed bars.
        if(pw>0.)sw=0.;
        if(pw+sw+lw==0.)continue;
        const auto i=(y*side+x)*3;
        const auto c=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
        const auto da=square_dist(c,a),db=square_dist(c,b);
        const auto near=std::min(da,db),far=std::max(da,db);
        const double direction=near<=.0225 && far>1.45*near+.0005 ? (da<db?1.:-1.):0.;
        vote(perp,pw,direction);vote(supp,sw,direction);vote(own,lw,direction);
    }
    const auto base=result.roles;
    const auto apply=[&](bool small){return tint(base,small?p.small:p.main,light);};
    if(const auto k=winner(own,.28))result.local_surfaces=apply(*k);
    if(auto k=winner(perp,.20)){
        auto surfaces=apply(*k);
        result.roles[0]=surfaces[0];result.roles[1]=surfaces[1];result.influence=Tier::permanent;
    }else if(!reliable(perp)||std::abs(margin(perp))<=.08){
        // Only a genuinely inconclusive permanent view can yield to Jwindow.
        if(auto k=winner(supp,.30)){
            auto surfaces=apply(*k);
            result.roles[0]=surfaces[0];result.roles[1]=surfaces[1];result.influence=Tier::supporting;
        }
    }
    return result;
}
}
