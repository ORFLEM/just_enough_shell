#pragma once
#include "spectralium_v09_candidate.hpp"
namespace spectralium::candidate {
// Specialized fallback for a broad, weak cool field opposite one substantial
// warmer shape. Mono (including visually coherent but needle-sized accents)
// cannot enter this route. Keep the existing balanced-fit thresholds intact.
inline Fit fit_muted_duo(std::span<const uint8_t> rgb){
    constexpr size_t side=96,n=side*side;
    if(rgb.size()!=3*n)return {};
    struct Pixel{double h=0,c=0,l=0;};
    std::array<Pixel,n> px{};
    std::array<std::array<unsigned,72>,2> hist{};
    for(size_t p=0;p<n;++p){
        const auto i=p*3;const auto x=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
        const auto c=std::hypot(x.a,x.b);
        if(c<.012||x.l<.24||x.l>.97)continue;
        auto h=std::atan2(x.b,x.a)*360./v07::tau;if(h<0)h+=360.;
        const bool cool=h>=214&&h<=294&&c<=.045;
        const bool warm=h>=25&&h<=95&&c>=.028;
        if(!cool&&!warm)continue;
        px[p]={h,c,x.l};
        ++hist[warm][std::min(71,int(h/5.))];
    }
    std::array<double,2> centers{};
    for(unsigned j=0;j<2;++j){
        unsigned peak=0;
        for(int k=0;k<72;++k){
            unsigned mass=0;for(int u=-4;u<=4;++u)mass+=hist[j][(k+u+72)%72];
            if(mass>peak){peak=mass;centers[j]=(k+.5)*5.;}
        }
        if(peak < (j ? .115:.34)*n)return {};
    }
    std::array<Group,2> g{};
    std::array<std::array<unsigned,64>,2> tiles{};
    std::array<double,2> x{},y{};
    std::array<unsigned char,n> mask{};
    for(size_t p=0;p<n;++p){
        const auto q=px[p];if(q.c==0)continue;
        const bool j=q.h<100.;
        if(std::abs(q.h-centers[j])>25.)continue;
        auto& a=g[j];mask[p]=j+1;++a.n;a.l+=q.l;a.c+=q.c;
        const auto h=q.h*v07::tau/360.;x[j]+=std::cos(h);y[j]+=std::sin(h);
        ++tiles[j][p%side/12+8*(p/side/12)];
    }
    if(g[0].n<.36*n||g[1].n<.115*n||g[1].n>.26*n||g[0].n+g[1].n<.51*n)return {};
    for(unsigned j=0;j<2;++j){
        auto& a=g[j];a.c/=a.n;a.l/=a.n;a.h=std::atan2(y[j],x[j]);a.coherence=std::hypot(x[j],y[j])/a.n;
        a.tiles=std::count_if(tiles[j].begin(),tiles[j].end(),[](auto hits){return hits>=24;});
        if(a.coherence<.96||a.tiles<(j?6:20))return {};
    }
    if(g[0].c>.026||g[1].c<.055||g[1].c<2.25*g[0].c||v07::distance(g[0].h,g[1].h)<105.*v07::tau/360.)return {};
    std::array<size_t,n> fifo{};
    std::array<size_t,2> largest{};
    for(size_t p=0;p<n;++p){
        const auto id=mask[p];if(!id)continue;
        size_t tail=1;fifo[0]=p;mask[p]=0;
        for(size_t head=0;head<tail;++head){
            const auto at=fifo[head],x=at%side,y=at/side;
            auto visit=[&](size_t k){if(mask[k]==id){mask[k]=0;fifo[tail++]=k;}};
            if(x)visit(at-1);if(x+1<side)visit(at+1);if(y)visit(at-side);if(y+1<side)visit(at+side);
        }
        largest[id-1]=std::max(largest[id-1],tail);
    }
    if(largest[0]<.16*n||largest[0]<.34*g[0].n||largest[1]<.108*n||largest[1]<.77*g[1].n)return {};
    return {{g[0],g[1],ratio(g[0].n+g[1].n,n),true,true},1.,{}};
}
inline Roles render_muted_duo(const Fit& f,bool light,bool vibrant,int option=0){
    // Cool field stays background under Auto in both modes. Keep both choices
    // available via the same index convention as v07::render (1 swaps).
    auto result=option==1?v07::dual_palette(f.pair.small,f.pair.main,light,vibrant):
                          v07::dual_palette(f.pair.main,f.pair.small,light,vibrant);
    tune_classic(result,light,vibrant);
    guard(result,light);
    return result;
}
}
