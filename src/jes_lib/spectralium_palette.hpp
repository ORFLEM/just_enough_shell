#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <numbers>
#include <span>
#include <sstream>
#include <string>
#include <vector>

namespace spectralium {
struct Rgb { double r, g, b; };
struct Lab { double l, a, b; };
struct Seed { double hue=0, chroma=0, coverage=0; bool sparse_accent=false; };
using Roles=std::array<Rgb,8>;
inline constexpr std::array keys{"background1","backgroundAlt1","font","fontDark","accent","accent2","selection","selectionInk"};
inline double linear(double x){return x<=.04045 ? x/12.92 : std::pow((x+.055)/1.055,2.4);}
inline double srgb(double x){x=std::clamp(x,0.,1.);return x<=.0031308 ? 12.92*x : 1.055*std::pow(x,1./2.4)-.055;}
inline Lab lab(Rgb x) {
    auto r=linear(x.r),g=linear(x.g),b=linear(x.b);
    auto l=std::cbrt(.4122214708*r+.5363325363*g+.0514459929*b);
    auto m=std::cbrt(.2119034982*r+.6806995451*g+.1073969566*b);
    auto s=std::cbrt(.0883024619*r+.2817188376*g+.6299787005*b);
    return {.2104542553*l+.7936177850*m-.0040720468*s,
            1.9779984951*l-2.4285922050*m+.4505937099*s,
            .0259040371*l+.7827717662*m-.8086757660*s};
}
inline Rgb rgb_linear(double tone,double c,double hue){
    auto a=c*std::cos(hue), b=c*std::sin(hue);
    auto l=tone+.3963377774*a+.2158037573*b;
    auto m=tone-.1055613458*a-.0638541728*b;
    auto s=tone-.0894841775*a-1.2914855480*b;
    l=l*l*l;m=m*m*m;s=s*s*s;
    return {4.0767416621*l-3.3077115913*m+.2309699292*s,
            -1.2684380046*l+2.6097574011*m-.3413193965*s,
            -.0041960863*l-.7034186147*m+1.7076147010*s};
}
inline Rgb tone(double l,double c,double h){
    auto valid=[](Rgb x){return std::min({x.r,x.g,x.b})>=-1e-8 && std::max({x.r,x.g,x.b})<=1.+1e-8;};
    if (!valid(rgb_linear(l,c,h))){
        double lo=0,hi=c;
        for(int i=0;i<18;i++){
            double mid=(lo+hi)*.5;
            if(valid(rgb_linear(l,mid,h))) lo=mid; else hi=mid;
        }
        c=lo;
    }
    auto x=rgb_linear(l,c,h);
    auto q=[](double s){return std::round(255*srgb(s))/255.;};
    return {q(x.r),q(x.g),q(x.b)};
}

// An accent may be the only colored object on an otherwise neutral image.
inline Seed small_subject(std::span<const uint8_t> rgb,size_t width){
    const size_t count=rgb.size()/3;
    if(width<16 || count%width || count/width<16) return {};
    const size_t height=count/width;
    size_t neutral=0,eligible=0;
    std::vector<uint8_t> mask(count);
    std::vector<Lab> samples(count);
    for(size_t p=0;p<count;++p){
        const auto i=p*3;
        auto& x=samples[p];
        x=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
        const auto c=std::hypot(x.a,x.b);
        neutral+=c<.030;
        if(c>=.055 && x.l>=.13 && x.l<=.985){
            mask[p]=1;
            ++eligible;
        }
    }
    if(neutral<.92*count || eligible==0) return {};
    std::vector<size_t> queue;
    Seed best{};
    const size_t margin_x=std::max(size_t(1),width/20), margin_y=std::max(size_t(1),height/20);
    for(size_t start=0;start<count;++start){
        if(!mask[start]) continue;
        mask[start]=0;
        queue.clear();
        queue.push_back(start);
        size_t left=width, top=height, right=0, bottom=0, neon=0;
        double a=0,b=0,c=0;
        for(size_t k=0;k<queue.size();++k){
            const auto idx=queue[k], col=idx%width, row=idx/width;
            left=std::min(left,col);right=std::max(right,col);
            top=std::min(top,row);bottom=std::max(bottom,row);
            const auto& x=samples[idx];
            const auto sat=std::hypot(x.a,x.b);
            a+=x.a/sat;b+=x.b/sat;c+=sat;neon+=sat>.22;
            for(size_t y=row?row-1:0;y<=std::min(height-1,row+1);++y)
                for(size_t xcol=col?col-1:0;xcol<=std::min(width-1,col+1);++xcol){
                    const auto next=y*width+xcol;
                    if(mask[next]){mask[next]=0;queue.push_back(next);}
                }
        }
        const double n=queue.size(), area=n/count;
        const double box=(right-left+1)*(bottom-top+1);
        if(area<.008 || area>=.04 || n<.45*eligible || n<.32*box ||
           left<margin_x || top<margin_y || right>=width-margin_x || bottom>=height-margin_y ||
           neon>.24*n || c/n>.20 || std::hypot(a,b)<.88*n) continue;
        if(area>best.coverage) best={std::atan2(b,a),c/n,area};
    }
    return best;
}



// Nearly grayscale wallpapers can have a small intentional spot of color.
inline Seed sparse_subject(std::span<const uint8_t> rgb,size_t width){
    const size_t count=rgb.size()/3;
    if(width<16 || count%width || count/width<16) return {};
    const size_t height=count/width;
    constexpr int bins=72, radius=3;
    constexpr auto turn=2*std::numbers::pi;
    std::array<size_t,bins> counts{};
    std::vector<int8_t> hue(count,-1);
    std::vector<Lab> samples(count);
    size_t vivid=0;
    for(size_t p=0;p<count;++p){
        const auto i=p*3;
        const auto x=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
        const auto c=std::hypot(x.a,x.b);
        if(c<.065 || x.l<.13 || x.l>.985) continue;
        const auto h=std::atan2(x.b,x.a);
        const int k=std::min(bins-1,int((h<0?h+turn:h)*bins/turn));
        samples[p]=x;
        hue[p]=k;
        ++counts[k];
        ++vivid;
    }
    if(vivid<.0018*count || vivid>.08*count) return {};
    int center=0;
    size_t peak=0,peak_score=0;
    for(int k=0;k<bins;++k){
        size_t support=0,score=0;
        for(int d=-radius;d<=radius;++d){
            const auto v=counts[(k+d+bins)%bins];
            support+=v;
            score+=v*(radius+1-std::abs(d));
        }
        if(support>peak || (support==peak && score>peak_score)){
            peak=support;peak_score=score;center=k;
        }
    }
    if(peak<.55*vivid) return {};
    std::vector<uint8_t> pending(count);
    for(size_t p=0;p<count;++p){
        if(hue[p]<0) continue;
        const int d=std::abs(int(hue[p])-center);
        pending[p]=std::min(d,bins-d)<=radius;
    }
    size_t support=0,largest=0;
    std::vector<size_t> component;
    double a=0,b=0,c=0;
    for(size_t start=0;start<count;++start){
        if(!pending[start]) continue;
        pending[start]=0;
        component.clear();
        component.push_back(start);
        for(size_t i=0;i<component.size();++i){
            const auto p=component[i], col=p%width, row=p/width;
            for(size_t y=row?row-1:0;y<=std::min(height-1,row+1);++y)
                for(size_t x=col?col-1:0;x<=std::min(width-1,col+1);++x){
                    const auto q=y*width+x;
                    if(pending[q]){pending[q]=0;component.push_back(q);}
                }
        }
        if(component.size()<std::max(3.,.0004*count)) continue;
        largest=std::max(largest,component.size());
        support+=component.size();
        for(size_t p:component){
            const auto x=samples[p];
            const auto chroma=std::hypot(x.a,x.b);
            a+=x.a/chroma;
            b+=x.b/chroma;
            c+=chroma;
        }
    }
    if(support<.0018*count || largest<.0012*count || support<.6*peak) return {};
    return {std::atan2(b,a),c/support,double(support)/count,true};
}

inline Seed analyze_base(std::span<const uint8_t> rgb, size_t width) {
    constexpr int n=72, rad=4; // five degrees per bin; nearby hues vote together
    constexpr double turn=2*std::numbers::pi;
    struct Bin{unsigned count=0; double a=0,b=0,c=0;};
    std::array<Bin,n> muted{}, vivid{};
    size_t neutral=0;
    for(size_t i=0;i+2<rgb.size();i+=3){
        auto x=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
        auto c=std::hypot(x.a,x.b);
        neutral+=c<.026;
        if(c<.030 || x.l<.13 || x.l>.985) continue;
        auto h=std::atan2(x.b,x.a);
        int k=std::min(n-1,int((h<0?h+turn:h)*n/turn));
        auto vote=[&](Bin& dst){
            ++dst.count;
            dst.a+=x.a/c; dst.b+=x.b/c; dst.c+=c;
        };
        if(c>=.055) vote(vivid[k]);
        else vote(muted[k]);
    }
    const auto strongest=[&](const std::array<Bin,n>& bins){
        Bin best{};
        double best_center=-1;
        for(int k=0;k<n;k++){
            Bin cluster{};
            double center=0;
            for(int d=-rad;d<=rad;d++){
                const auto& x=bins[(k+d+n)%n];
                cluster.count+=x.count; cluster.a+=x.a; cluster.b+=x.b; cluster.c+=x.c;
                center+=x.count*(rad+1-std::abs(d));
            }
            if(cluster.count>best.count || (cluster.count==best.count && center>best_center)){
                best=cluster;best_center=center;
            }
        }
        return best;
    };
    if(rgb.empty()) return {};
    if(neutral>=.90*(rgb.size()/3)){
        const auto sparse=sparse_subject(rgb,width);
        if(sparse.sparse_accent) return sparse;
    }
    const auto coverage_of=[&](const Bin& b){return 3.*b.count/rgb.size();};
    const auto stronger=strongest(vivid);
    const auto quieter=strongest(muted);
    const double bright_area=coverage_of(stronger), muted_area=coverage_of(quieter);
    // Prefer a broad colored field to a small vivid motif when the field is unmistakable.
    const bool field_wins=bright_area<.08 && muted_area>=.25 && muted_area>=4*bright_area;
    const auto best=bright_area>=.04 && !field_wins?stronger:quieter;
    auto coverage=coverage_of(best);
    if(coverage<.025) return small_subject(rgb,width);
    return {std::atan2(best.b,best.a),best.c/best.count,coverage};
}

inline double lum(Rgb x){return .2126*linear(x.r)+.7152*linear(x.g)+.0722*linear(x.b);}
inline double contrast(Rgb x,Rgb y){
    auto a=lum(x),b=lum(y);
    return (std::max(a,b)+.05)/(std::min(a,b)+.05);
}
inline Rgb composite(Rgb fg,Rgb bg,double alpha){
    return {std::lerp(bg.r,fg.r,alpha),std::lerp(bg.g,fg.g,alpha),std::lerp(bg.b,fg.b,alpha)};
}
inline Rgb ink(double l,double c,double h,std::span<const Rgb> surfaces,bool dark_ink,double ratio){
    auto passes=[&](Rgb x){return std::all_of(surfaces.begin(),surfaces.end(),[&](Rgb bg){return contrast(x,bg)>=ratio;});};
    auto initial=tone(l,c,h);
    if(passes(initial)) return initial;
    double lo=0,hi=1;
    for(int i=0;i<18;i++){
        auto mid=(lo+hi)*.5;
        auto x=tone(std::lerp(l,dark_ink?0.:1.,mid),c,h);
        if(passes(x)) hi=mid; else lo=mid;
    }
    return tone(std::lerp(l,dark_ink?0.:1.,hi),c,h);
}
// In Dark, add color rather than sending the fill toward white, where
// sRGB clips chroma. Keep a little room for hue-dependent tone changes.
inline Rgb dark_vibrant_selection(Seed seed,Rgb classic,double desired,
                                  std::span<const Rgb> surfaces){
    if(seed.chroma<=0.) return tone(.858,0.,0.);
    const auto ref=lab(classic);
    const double base_c=std::hypot(ref.a,ref.b);
    const double target=std::min(.21,std::max(desired,base_c+.028));
    auto best=classic;
    double best_score=base_c-.004;
    for(int step=0;step<=25;++step){
        for(int dir:{-1,1}){
            if(step==0 && dir==1) continue;
            const double l=.825+dir*step*.003;
            if(l>.849 || l<.749) continue;
            const auto candidate=tone(l,target,seed.hue);
            if(!std::all_of(surfaces.begin(),surfaces.end(),[&](Rgb bg){
                return contrast(candidate,bg)>=3.0;
            })) continue;
            const auto x=lab(candidate);
            const auto chroma=std::hypot(x.a,x.b);
            if(chroma>=target-.002) return candidate;
            const auto score=chroma-.075*std::abs(l-.825);
            if(chroma>=base_c && score>best_score){best=candidate;best_score=score;}
        }
    }
    return best;
}


// A second pass only for scenes the normal engine would leave neutral.
// Tiny subjects must still show coherent hue and spatial support.
inline Seed micro_subject(std::span<const uint8_t> rgb,size_t width){
    const size_t count=rgb.size()/3;
    if(width<16 || count%width || count/width<16) return {};
    const size_t height=count/width;
    constexpr int bins=72, radius=5;
    constexpr double turn=2*std::numbers::pi;
    struct Point { double a=0,b=0,c=0; int hue=-1; };
    std::vector<Point> pix(count);
    std::array<unsigned,bins> hist{};
    size_t neutral=0, eligible=0;
    for(size_t p=0;p<count;++p){
        const auto i=p*3;
        const auto x=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
        const auto c=std::hypot(x.a,x.b);
        neutral+=c<.026;
        if(c<.047 || x.l<.13 || x.l>.992) continue;
        const auto angle=std::atan2(x.b,x.a);
        const int h=std::min(bins-1,int((angle<0?angle+turn:angle)*bins/turn));
        pix[p]={x.a/c,x.b/c,c,h};
        ++eligible;
        ++hist[h];
    }
    if(neutral<.965*count || eligible<5 || eligible>.025*count) return {};
    int center=0;
    unsigned votes=0, score=0;
    for(int h=0;h<bins;++h){
        unsigned n=0, v=0;
        for(int k=-radius;k<=radius;++k){
            const auto t=hist[(h+k+bins)%bins];
            n+=t; v+=t*(radius+1-std::abs(k));
        }
        if(n>votes || (n==votes && v>score)){votes=n;score=v;center=h;}
    }
    if(votes<.58*eligible) return {};
    std::vector<uint8_t> seen(count);
    for(size_t p=0;p<count;++p){
        if(pix[p].hue<0) continue;
        const int gap=std::abs(pix[p].hue-center);
        seen[p]=std::min(gap,bins-gap)<=radius;
    }
    size_t total=0,strong=0,largest=0,groups=0;
    double a=0,b=0,c=0;
    std::vector<size_t> q;
    for(size_t p=0;p<count;++p){
        if(!seen[p]) continue;
        seen[p]=0;
        q.clear(); q.push_back(p);
        for(size_t i=0;i<q.size();++i){
            const auto row=q[i]/width,col=q[i]%width;
            for(size_t y=row?row-1:0;y<=std::min(height-1,row+1);++y)
                for(size_t x=col?col-1:0;x<=std::min(width-1,col+1);++x){
                    const auto n=y*width+x;
                    if(seen[n]){seen[n]=0;q.push_back(n);}
                }
        }
        if(q.size()<3) continue;
        ++groups;
        largest=std::max(largest,q.size());
        for(auto n:q){
            const auto x=pix[n];
            a+=x.a; b+=x.b; c+=x.c;
            strong+=x.c>=.065; ++total;
        }
    }
    if(total<std::max(5.,.00045*count) || total<.52*votes || strong<3 ||
       (largest<5 && groups<2) || c/total<.065 || std::hypot(a,b)<.91*total) return {};
    return {std::atan2(b,a),c/total,double(total)/count,true};
}

inline Seed analyze(std::span<const uint8_t> rgb,size_t width=96){
    auto seed=analyze_base(rgb,width);
    return seed.chroma>0.0?seed:micro_subject(rgb,width);
}

// A higher-resolution fallback for a nearly monochrome image. Compare
// spatially coherent groups by hue; never mix competing colors to gray.
inline Seed fine_subject(std::span<const uint8_t> rgb,size_t width){
    const auto count=rgb.size()/3;
    if(width<32 || count%width || count/width<32) return {};
    const auto height=count/width;
    constexpr double turn=2*std::numbers::pi;
    struct Pixel { double h=0,c=0; };
    std::vector<Pixel> pixels(count);
    size_t neutral=0;
    for(size_t p=0;p<count;++p){
        const auto i=p*3;
        const auto x=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
        const auto c=std::hypot(x.a,x.b);
        neutral+=c<.026;
        if(c>=.022 && x.l>=.15 && x.l<=.987)
            pixels[p]={std::atan2(x.b,x.a),c};
    }
    if(neutral<.965*count) return {};
    struct Spot { double a,b,c,h,x,y; size_t n,strong; };
    const auto collect=[&](double minC){
        std::vector<Spot> spots;
        std::vector<uint8_t> seen(count);
        std::vector<size_t> q;
        for(size_t p=0;p<count;++p){
            if(seen[p] || pixels[p].c<minC) continue;
            seen[p]=1;
            q.clear(); q.push_back(p);
            double a=0,b=0,c=0,xx=0,yy=0;
            size_t left=width,right=0,top=height,bottom=0,strong=0;
            for(size_t j=0;j<q.size();++j){
                const auto k=q[j], row=k/width,col=k%width;
                const auto x=pixels[k];
                a+=std::cos(x.h); b+=std::sin(x.h); c+=x.c; xx+=col; yy+=row;
                strong+=x.c>=.055;
                left=std::min(left,col);right=std::max(right,col);
                top=std::min(top,row);bottom=std::max(bottom,row);
                for(size_t y=row?row-1:0;y<=std::min(height-1,row+1);++y)
                    for(size_t z=col?col-1:0;z<=std::min(width-1,col+1);++z){
                        const auto n=y*width+z;
                        if(!seen[n] && pixels[n].c>=minC &&
                           std::abs(std::remainder(pixels[n].h-pixels[p].h,turn))<=.54){
                            seen[n]=1;q.push_back(n);
                        }
                    }
            }
            const auto n=q.size();
            if(n>=std::max(9.,count*.000065) && right>left && bottom>top &&
               std::hypot(a,b)>=.96*n)
                spots.push_back({a,b,c,std::atan2(b,a),xx/n,yy/n,n,strong});
        }
        return spots;
    };
    const auto vivid=collect(.047);
    Seed best{};
    double score=0;
    for(const auto& seed:vivid){
        if(seed.strong<std::max(10.,count*.0001) || seed.c/seed.n<.060) continue;
        size_t n=0,strong=0;
        double a=0,b=0,c=0;
        for(const auto& x:vivid){
            if(std::abs(std::remainder(x.h-seed.h,turn))>.47) continue;
            n+=x.n;strong+=x.strong;a+=x.a;b+=x.b;c+=x.c;
        }
        if(strong>score && n>=.00018*count) {
            score=strong;
            best={std::atan2(b,a),c/n,double(n)/count,true};
        }
    }
    if(best.sparse_accent) return best;
    // Very muted hue must repeat in two distinct nearby 2D patches.
    const auto muted=collect(.022);
    for(size_t j=0;j<muted.size();++j) for(size_t k=j+1;k<muted.size();++k){
        const auto& a=muted[j];const auto& b=muted[k];
        if(a.c/a.n<.025||b.c/b.n<.025 || a.n+b.n<.00022*count ||
           std::abs(std::remainder(a.h-b.h,turn))>.35 ||
           std::hypot(a.x-b.x,a.y-b.y)>width*.16) continue;
        const auto weight=a.n+b.n;
        if(weight>score){
            score=weight;
            best={std::atan2(a.b+b.b,a.a+b.a),std::max(.052,(a.c+b.c)/weight),double(weight)/count,true};
        }
    }
    return best;
}

inline bool needs_fine_subject(std::span<const uint8_t> rgb){
    size_t neutral=0;
    for(size_t i=0;i+2<rgb.size();i+=3){
        const auto x=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
        neutral+=std::hypot(x.a,x.b)<.026;
    }
    return !rgb.empty() && neutral>=.965*(rgb.size()/3);
}

inline Roles palette(Seed seed,bool light,bool vibrant){
    const auto h=seed.hue, c=seed.chroma;
    const auto a=std::min(vibrant?.195:.140,c*(vibrant?1.42:1.04));
    auto bg1=tone(light?.962:.315,seed.sparse_accent?0.:std::min(.025,a*(light?.15:.19)),h);
    auto bg2=tone(light?.900:.252,seed.sparse_accent?0.:std::min(.040,a*(light?.32:.29)),h);
    constexpr Rgb black{0,0,0},white{1,1,1};
    const auto worst_underlay=light?black:white;
    const auto alpha=light?.94:.85;
    std::array backgrounds{bg1,bg2,composite(bg1,worst_underlay,alpha),composite(bg2,worst_underlay,alpha)};
    const double pop=vibrant?std::clamp(c/.07,0.,1.):0.;
    const double accent_c=std::min(.248,a*(1.+.42*pop));
    // Raise Light only up to the contrast limit; Dark has more room to brighten.
    auto accent=ink((light?.48:.76)+(light?.026*pop:.070*std::min(1.,2.35*pop)+.025*pop),accent_c,h,backgrounds,light,4.55);
    auto accent2=ink(light?.51:.70,(seed.sparse_accent?0.:a*.58),h,backgrounds,light,4.55);
    auto font=ink(light?.345:.855,(seed.sparse_accent?0.:std::min(.044,a*.35)),h,backgrounds,light,4.55);
    auto selection=light?tone(.825,a*.52,h):accent;
    if(vibrant){
        const double selection_c=c>0.?std::min(.158,.061+.54*a):0.;
        if(light) {
            // Light Vibrant can carry more chroma on the selected fill without
            // changing the font, the small accent or either surface.
            const auto prior = tone(.786,selection_c,h);
            const auto chroma = [](Rgb color) {
                const auto x=lab(color);
                return std::hypot(x.a,x.b);
            };
            const double prior_c=chroma(prior);
            const double light_c=c>0.?std::min(.180,std::max(prior_c+.022,.065+.86*a)):0.;
            selection=prior;
            // Red or peach can hit the sRGB boundary at .786. Spend at most
            // .036 OKLab lightness to make room, retaining the wallpaper hue.
            for(int step=0;c>0. && step<=12;++step){
                const auto fill=tone(.786-.003*step,light_c,h);
                const double actual=chroma(fill);
                if(actual>chroma(selection)+.0001) selection=fill;
                if(actual>=light_c-.001) break;
            }
        }
        else {
            const auto classic=palette(seed,false,false);
            selection=dark_vibrant_selection(seed,classic[6],selection_c,backgrounds);
        }
    }
    auto accent_ink=ink(light?.97:.225,(seed.sparse_accent?0.:a*.16),h,std::span{&accent,1},!light,4.55);
    auto selection_ink=(light || vibrant)?ink(light?.305:.225,(seed.sparse_accent?0.:a*.22),h,std::span{&selection,1},true,4.55):accent_ink;
    return {bg1,bg2,font,accent_ink,accent,accent2,selection,selection_ink};
}
inline std::string hex(Rgb rgb){
    std::ostringstream s;
    s<<'#'<<std::hex<<std::setfill('0');
    for(double channel:{rgb.r,rgb.g,rgb.b}) s<<std::setw(2)<<int(std::lround(channel*255));
    return s.str();
}
}
