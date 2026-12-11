#pragma once
#include "spectralium_muted_duo.hpp"
#include <string_view>

namespace spectralium::rc2 {
inline constexpr std::size_t sample_width=96, sample_bytes=sample_width*sample_width*3;
struct Fog {
    double dark_hue=0,light_hue=0, dark_strength=0,light_strength=0;
    bool valid=false;
};
enum class Kind { mono, mono_accent, foggy_mono, color, duo, muted_duo };
inline std::string_view flag(Kind k) {
    switch(k) {
        case Kind::mono:return "mono";
        case Kind::mono_accent:return "mono_accent";
        case Kind::foggy_mono:return "foggy_mono";
        case Kind::duo:case Kind::muted_duo:return "duo";
        default:return "color";
    }
}
inline Fog foggy(std::span<const uint8_t> rgb){
    constexpr std::size_t n=sample_width*sample_width;
    if(rgb.size()!=sample_bytes)return {};
    struct Band { double a=0,b=0,c=0; unsigned n=0; };
    std::array<Band,3> bands{};
    Band all;
    std::array<double,n> chroma{};
    unsigned low=0, tinted=0, high=0;
    for(std::size_t i=0;i<n;++i){
        const auto a=i*3;
        const auto p=lab({rgb[a]/255.,rgb[a+1]/255.,rgb[a+2]/255.});
        const auto c=std::hypot(p.a,p.b);
        chroma[i]=c;
        low+=c<.048;high+=c>=.063;
        if(p.l<.13||p.l>.985||c<.008||c>.048)continue;
        ++tinted;
        auto& b=bands[p.l<.44?0:p.l<.68?1:2];
        for(auto* q:{&b,&all}){q->a+=p.a;q->b+=p.b;q->c+=c;++q->n;}
    }
    const auto mid=chroma.begin()+n/2;
    std::nth_element(chroma.begin(),mid,chroma.end());
    if(*mid<.009 || *mid>.036 || low<.95*n || high>.018*n || tinted<.36*n)return {};
    const auto coh=[](const Band& b){return b.c>0?std::hypot(b.a,b.b)/b.c:0.;};
    const auto quality=[&](const Band& b){return b.n>=.09*n && coh(b)>=.60;};
    if(!quality(all) && std::ranges::none_of(bands,quality))return {};
    const auto hue=[](const Band& b){return std::atan2(b.b,b.a);};
    const auto strength=[&](const Band& b){
        return std::clamp((b.c/std::max(1u,b.n)-.007)/.020,.24,1.)*std::clamp(coh(b),.60,1.);
    };
    const auto choice=[&](bool light)->const Band& {
        for(const int k:light?std::array{2,1,0}:std::array{0,1,2})if(quality(bands[k]))return bands[k];
        return all;
    };
    const auto& d=choice(false);const auto& l=choice(true);
    return {hue(d),hue(l),strength(d),strength(l),true};
}
struct Sample {
    Seed primary{}, secondary{};
    v07::Pair pair{};
    v07::DarkField shade{};
    candidate::Fit fit{};
    Fog fog{};
    Kind kind=Kind::mono;
};
inline Sample inspect(std::span<const uint8_t> rgb,std::span<const uint8_t> fine={}){
    Sample a;
    if(rgb.size()!=sample_bytes)return a;
    a.primary=analyze(rgb);
    if(fine.size()==384*384*3 && (a.primary.sparse_accent ||
            (a.primary.chroma==0 && needs_fine_subject(rgb)))) {
        if(!a.primary.sparse_accent){
            const auto v=fine_subject(fine,384);
            if(v.sparse_accent)a.primary=v;
        }
        if(a.primary.sparse_accent)a.secondary=v07::alternate_spot(fine,a.primary);
    }
    if(a.primary.sparse_accent){a.kind=Kind::mono_accent;return a;}
    a.pair=v07::examine(rgb);
    if(a.pair.split)a.shade=v07::dark_field(rgb,a.pair);
    if(!a.pair.split||a.pair.balanced)a.fit=candidate::fit_balanced(rgb);
    if(a.pair.split||a.fit.strength>0){a.kind=Kind::duo;return a;}
    a.fog=foggy(rgb);
    if(a.fog.valid){a.kind=Kind::foggy_mono;return a;}
    a.fit=candidate::fit_muted_duo(rgb);
    if(a.fit.strength>0){a.kind=Kind::muted_duo;return a;}
    a.kind=a.primary.chroma>0?Kind::color:Kind::mono;
    return a;
}
inline Roles render_fog(Fog fog,bool light,bool vivid){
    const auto base=v07::render({}, {}, {}, {}, light,vivid,0);
    const auto h=light?fog.light_hue:fog.dark_hue;
    const auto weight=light?fog.light_strength:fog.dark_strength;
    for(double gain:{1.,.75,.50,.25}){
        auto x=base;
        x[0]=tone(lab(base[0]).l,(light?.011:.014)*weight*gain,h);
        x[1]=tone(lab(base[1]).l,(light?.017:.020)*weight*gain,h);
        const auto surfaces=candidate::surface_checks(x,light);
        bool safe=true;
        for(std::size_t m:{2,4,5})for(Rgb bg:surfaces) if(contrast(x[m],bg)<4.5)safe=false;
        if(safe){
            // Keep the RC2 surface tint exactly. Borrow the distinct sampled
            // foreground idea from terminal palettes: the illuminated mist
            // supplies the accent hue in either mode, even over cooler shadows.
            const auto ink_hue=fog.light_hue;
            const auto coherence=std::max(fog.light_strength,fog.dark_strength);
            const auto accent_c=(vivid?.066:.052)*(.73+.27*coherence);
            const auto ink_l=lab(base[4]).l + (light? .006 : -.0075);
            const auto swatch=[&](double l,double c){return tone(l,c,ink_hue);};
            for(double shift:{0.,.014,.028,.042,.056}){
                const auto accent=swatch(ink_l+(light?-shift:shift),accent_c);
                if(contrast(accent,x[3])>=4.5 &&
                   std::ranges::all_of(surfaces,[&](Rgb bg){return contrast(accent,bg)>=4.5;})){
                    x[4]=accent;
                    break;
                }
            }
            // Let the same hue show in the active chip, but keep selection
            // distinct from the accent ink and readable over both surfaces.
            const auto selected_l=lab(base[6]).l-(light?.026:.018);
            for(double scale:{1.,.75,.50,.25}){
                const auto selected=swatch(selected_l,accent_c*(vivid?.63:.54)*scale);
                if(contrast(selected,x[7])>=4.5 &&
                   contrast(selected,x[0])>=1.35 && contrast(selected,x[1])>=1.20){
                    x[6]=selected;
                    break;
                }
            }
            return x;
        }
    }
    return base;
}
inline const v07::Pair& active_pair(const Sample& s) {
    return s.fit.strength>0 && (!s.pair.split||s.pair.balanced) ? s.fit.pair : s.pair;
}
struct SpatialVote {std::optional<bool> small;std::string_view tier="none";};
inline SpatialVote zone_pick(std::span<const uint8_t> rgb,const v07::Pair& p,std::span<const v09::Zone> zones){
    using namespace v09;
    if(!p.split||zones.empty()||rgb.size()!=sample_bytes)return {};
    Vote permanent,supporting;
    const auto a=centroid(p.main),b=centroid(p.small);
    for(std::size_t y=0;y<side;++y)for(std::size_t x=0;x<side;++x) {
        double fixed=0,support=0;
        for(const auto& z:zones){
            if(z.tier==Tier::excluded || z.importance<=0 || !std::isfinite(z.importance)) continue;
            const auto q=clip(z.rect);
            if(!q)continue;
            const auto covered=pixel_overlap(*q,x,y)*std::min(2.,z.importance);
            auto& target=z.tier==Tier::permanent?fixed:support;
            target=std::max(target,covered);
        }
        if(fixed+support==0)continue;
        const auto i=(y*side+x)*3;
        const auto c=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
        const auto da=square_dist(c,a),db=square_dist(c,b),near=std::min(da,db),far=std::max(da,db);
        const double direction=near<=.0225 && far>1.45*near+.0005 ? (da<db?1.:-1.):0.;
        if(fixed>0)vote(permanent,fixed,direction);
        else vote(supporting,support,direction);
    }
    if(auto k=winner(permanent,.20))return {k,"bar"};
    if(!reliable(permanent)||std::abs(margin(permanent))<=.08)
        if(auto k=winner(supporting,.30))return {k,"support"};
    return {};
}
inline Roles render(std::span<const uint8_t> rgb,const Sample& s,bool light,bool vivid,int option,
                    std::span<const v09::Zone> zones={},SpatialVote* out=nullptr){
    if(s.kind==Kind::foggy_mono && option==0)return render_fog(s.fog,light,vivid);
    if(option==0 && (s.kind==Kind::duo || s.kind==Kind::muted_duo)){
        const auto& p=active_pair(s);
        const auto spatial=zone_pick(rgb,p,zones);
        if(out)*out=spatial;
        if(spatial.small){
            const auto bg=*spatial.small?p.small:p.main, fg=*spatial.small?p.main:p.small;
            v07::DarkField d;
            if(!light && bg.l<.40 && fg.l-bg.l>=.26)d={bg.l,bg.h,bg.c,bg.n,bg.tiles,true};
            auto colors=v07::dual_palette(bg,fg,light,vivid,d);
            candidate::tune_classic(colors,light,vivid);
            if(s.kind==Kind::duo&&s.fit.strength>0){
                const auto one=v07::render(s.primary,s.secondary,{}, {},light,vivid,0);
                for(std::size_t i=0;i<8;i++)colors[i]=candidate::mix_lab(one[i],colors[i],s.fit.strength);
            }
            candidate::guard(colors,light);
            return colors;
        }
    }
    if(s.kind==Kind::muted_duo)return candidate::render_muted_duo(s.fit,light,vivid,option);
    return candidate::render(rgb,s.primary,s.secondary,s.pair,s.shade,light,vivid,option,{},&s.fit).roles;
}
}
