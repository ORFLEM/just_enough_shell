#pragma once
#include "spectralium_v09_regions.hpp"

namespace spectralium::candidate {
using v07::Group;
using v07::Pair;
inline double ramp(double x,double from,double to){
    const auto t=std::clamp((x-from)/(to-from),0.,1.);return t*t*(3.-2.*t);
}
struct Fit {Pair pair;double strength=0.;std::array<double,2> placement{};};
inline double ratio(size_t a,size_t b){return double(a)/std::max(size_t(1),b);}

inline Fit fit_balanced(std::span<const uint8_t> rgb){
    constexpr size_t side=96,n=side*side;
    if(rgb.size()!=3*n)return {};
    std::array<v07::Point,n> ps{};
    std::array<unsigned,72> mass{};
    for(size_t p=0;p<n;++p){
        const auto i=p*3;auto x=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
        const auto c=std::hypot(x.a,x.b);
        if(c<.015 || x.l<.12 || x.l>.992)continue;
        double h=std::atan2(x.b,x.a);if(h<0)h+=v07::tau;
        ps[p]={p%side/12+8*(p/side/12),h,c,x.l};
        const int k=std::min(71,int(h/v07::tau*72));
        for(int j=-5;j<=5;++j)mass[(k+j+72)%72]++;
    }
    const int a=int(std::max_element(mass.begin(),mass.end())-mass.begin());
    if(mass[a]<.22*n)return {};
    int b=-1;
    for(int k=0;k<72;++k){
        const int d=std::abs(a-k);if(std::min(d,72-d)<11)continue;
        if(b<0||mass[k]>mass[b])b=k;
    }
    if(b<0||mass[b]<.22*n)return {};
    std::array<Group,2> g{};
    std::array<std::array<unsigned,64>,2> tiles{};
    std::array<double,2> cos{},sin{},placement{};
    std::array<unsigned char,n> mask{};
    for(size_t p=0;p<n;++p){
        const auto v=ps[p];if(v.c==0)continue;
        const auto da=v07::distance(v.h,(a+.5)*v07::tau/72),db=v07::distance(v.h,(b+.5)*v07::tau/72);
        if(std::min(da,db)>31*v07::tau/360)continue;
        const unsigned j=db<da;auto &q=g[j];mask[p]=j+1;
        q.n++;q.l+=v.l;q.c+=v.c;cos[j]+=std::cos(v.h);sin[j]+=std::sin(v.h);
        tiles[j][v.tile]++;
        placement[j]+=(.38*double(p%side)+.62*double(p/side))/(side-1);
    }
    const auto covered=g[0].n+g[1].n;
    if(covered<.69*n||std::min(g[0].n,g[1].n)<.29*n)return {};
    for(unsigned j=0;j<2;++j){
        auto &q=g[j];q.c/=q.n;q.l/=q.n;q.h=std::atan2(sin[j],cos[j]);q.coherence=std::hypot(cos[j],sin[j])/q.n;
        q.tiles=std::count_if(tiles[j].begin(),tiles[j].end(),[](auto hits){return hits>=36;});
        placement[j]/=q.n;
    }
    const auto& shade=g[g[1].l<g[0].l]; const auto& lit=g[g[1].l>=g[0].l];
    const double vivid=std::min(ramp(std::min(g[0].c,g[1].c),.017,.022),
                               ramp(std::max(g[0].c,g[1].c),.040,.052));
    const double weak_shade=std::min({ramp(shade.c,.013,.017),1.-ramp(shade.l,.38,.43),
        ramp(lit.c,.032,.043),ramp(lit.l,.59,.65),ramp(lit.l-shade.l,.22,.28)});
    double strength=std::min({ramp(ratio(covered,n),.70,.84),ramp(ratio(std::min(g[0].n,g[1].n),n),.29,.37),
        ramp(double(std::min(g[0].tiles,g[1].tiles)),9.,13.),
        ramp(std::min(g[0].coherence,g[1].coherence),.90,.94),
        ramp(v07::distance(g[0].h,g[1].h)*360./v07::tau,43.,54.),std::max(vivid,weak_shade)});
    if(strength<=0.&&covered<.74*n)return {};
    std::array<size_t,n> fifo{};
    std::array<size_t,2> largest{};
    for(size_t p=0;p<n;++p){
        const auto id=mask[p];if(!id)continue;
        size_t tail=1;fifo[0]=p;mask[p]=0;
        for(size_t head=0;head<tail;++head){
            const size_t at=fifo[head],x=at%side,y=at/side;
            auto visit=[&](size_t k){if(mask[k]==id){mask[k]=0;fifo[tail++]=k;}};
            if(x)visit(at-1);if(x+1<side)visit(at+1);if(y)visit(at-side);if(y+1<side)visit(at+side);
        }
        largest[id-1]=std::max(largest[id-1],tail);
    }
    for(unsigned j=0;j<2;++j)strength=std::min({strength,ramp(ratio(largest[j],n),.19,.25),
        ramp(ratio(largest[j],g[j].n),.56,.65)});
    if(g[1].n>g[0].n){std::swap(g[0],g[1]);std::swap(placement[0],placement[1]);}
    return {{g[0],g[1],ratio(covered,n),true,true},strength,placement};
}

inline void tune_classic(Roles& x,bool light,bool vibrant){
    if(light||vibrant)return;
    for(size_t i=0;i<2;++i){
        auto l=lab(x[i]);const auto c=std::hypot(l.a,l.b);
        if(c>=.002)x[i]=tone(l.l,.58*c,std::atan2(l.b,l.a));
    }
}
inline Rgb mix_lab(Rgb a,Rgb b,double t){
    if(t<=0)return a;if(t>=1)return b;
    const auto x=lab(a),y=lab(b);
    const auto A=std::lerp(x.a,y.a,t),B=std::lerp(x.b,y.b,t);
    return tone(std::lerp(x.l,y.l,t),std::hypot(A,B),std::atan2(B,A));
}
inline Rgb safe_ink(Rgb initial,std::span<const Rgb> surfaces,bool dark_ink){
    if(std::all_of(surfaces.begin(),surfaces.end(),[&](Rgb bg){return contrast(initial,bg)>=4.55;}))return initial;
    const auto x=lab(initial);
    return ink(x.l,std::hypot(x.a,x.b),std::atan2(x.b,x.a),surfaces,dark_ink,4.55);
}
inline std::array<Rgb,4> surface_checks(const Roles& x,bool light){
    const auto worst=light?Rgb{0,0,0}:Rgb{1,1,1};const auto alpha=light?.94:.85;
    return {x[0],x[1],composite(x[0],worst,alpha),composite(x[1],worst,alpha)};
}
inline void guard(Roles& x,bool light){
    auto surfaces=surface_checks(x,light);
    for(size_t i:{2,4,5})x[i]=safe_ink(x[i],surfaces,light);
    x[3]=safe_ink(x[3],std::span(&x[4],1),!light);
    const bool dark_ink=contrast(Rgb{0,0,0},x[6])>=contrast(Rgb{1,1,1},x[6]);
    x[7]=safe_ink(x[7],std::span(&x[6],1),dark_ink);
}
struct Output {Roles roles;std::optional<std::array<Rgb,2>> local;double duo=0;bool spatial_applied=false;};
struct Request {v09::Request spatial{};bool global_vote=false;};
inline Output render(std::span<const uint8_t> rgb,Seed first,Seed second,const Pair& p,const v07::DarkField& dark,
                     bool light,bool vibrant,int option,Request req={},const Fit* cached_fit=nullptr){
    Output out{v07::render(first,second,p,dark,light,vibrant,option),{},p.split?1.:0.,false};
    if(option!=0||first.sparse_accent)return out;
    const auto f=cached_fit?*cached_fit:fit_balanced(rgb);
    const bool use_balanced=f.strength>0. && (!p.split||p.balanced);
    if(use_balanced){
        const auto& a=f.pair.main;const auto& b=f.pair.small;
        const auto area=ratio(a.n-b.n,a.n+b.n);
        const auto dl=b.l-a.l;
        // A clearly lighter/darker whole field retains the old role rule.
        // When both fields cover nearly the same area use composition, not the
        // small difference in their pixel counts, to assign stable roles.
        const bool strong_l = light?std::abs(dl)>=.075 :
            std::abs(dl)>=.24 && std::min(a.l,b.l)<.48;
        const auto spatial=f.placement[0]-f.placement[1];
        // For flipped detection order this merit flips sign. Near a spatial
        // tie, use absolute L and the hue projection as a stable fallback.
        const auto merit=(light?dl:-dl)*1.0+spatial*.60+
                         .08*(std::cos(b.h-.67)-std::cos(a.h-.67));
        const auto spatial_b = ramp(merit,-.075,.075);
        const auto use_b = strong_l ? (light?dl>0:dl<0) :
                         spatial_b*(1.-ramp(area,.055,.14));
        auto make=[&](Group bg,Group fg){
            auto d=dark;
            if(!light && !d.valid && bg.l<.40 && fg.l-bg.l>=.26)
                d={bg.l,bg.h,bg.c,bg.n,bg.tiles,true};
            auto r=v07::dual_palette(bg,fg,light,vibrant,d);
            tune_classic(r,light,vibrant);return r;
        };
        auto duo=make(a,b);
        const auto other=make(b,a);
        for(size_t i=0;i<8;i++)duo[i]=mix_lab(duo[i],other[i],use_b);
        // Confidence ramps the entire transition in perceptual space.
        const auto single=v07::render(first,second,{}, {},light,vibrant,option);
        for(size_t i=0;i<8;i++)out.roles[i]=mix_lab(single[i],duo[i],f.strength);
        guard(out.roles,light);out.duo=f.strength;
    }
    if((!req.spatial.zones.empty()||req.spatial.local)&&p.split){
        // Re-use the exact zone voting implementation, but make global
        // recoloring an explicit caller choice (unlike the initial prototype).
        const auto votes=v09::render(rgb,first,second,p,dark,light,vibrant,option,req.spatial);
        auto safe=[&](std::array<Rgb,2> c){
            Roles x=out.roles;x[0]=c[0];x[1]=c[1];
            auto surfaces=surface_checks(x,light);
            for(size_t i:{2,4,5})for(Rgb bg:surfaces) if(contrast(x[i],bg)<4.5)return false;
            return true;
        };
        if(votes.local_surfaces&&safe(*votes.local_surfaces))out.local=votes.local_surfaces;
        if(req.global_vote&&votes.influence){
            auto colors=std::array{votes.roles[0],votes.roles[1]};
            if(safe(colors)){out.roles[0]=colors[0];out.roles[1]=colors[1];out.spatial_applied=true;}
        }
    }
    return out;
}
}
