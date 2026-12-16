#include "spectralium_tengine.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <vector>

// -- Color math and palette foundations --
namespace spectralium {
struct Lab { double l, a, b; };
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

Seed analyze(std::span<const uint8_t> rgb,size_t width){
    auto seed=analyze_base(rgb,width);
    return seed.chroma>0.0?seed:micro_subject(rgb,width);
}

// A higher-resolution fallback for a nearly monochrome image. Compare
// spatially coherent groups by hue; never mix competing colors to gray.
Seed fine_subject(std::span<const uint8_t> rgb,size_t width){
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

bool needs_fine_subject(std::span<const uint8_t> rgb){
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
std::string hex(Rgb rgb){
    std::ostringstream s;
    s<<'#'<<std::hex<<std::setfill('0');
    for(double channel:{rgb.r,rgb.g,rgb.b}) s<<std::setw(2)<<int(std::lround(channel*255));
    return s.str();
}
}

// -- Tone analysis and single/dual palette rendering --
namespace spectralium::tones {
constexpr double tau=2*std::numbers::pi;
struct Point {size_t tile;double h,c,l;};
inline double distance(double a,double b){return std::abs(std::remainder(a-b,tau));}
// Balanced scenes need a separate gate: the old split deliberately stops at 41%.
// Fit two hue families, then require each to occupy a coherent region of the
// *whole* frame. Low-chroma cool shadows count, but near-gray pixels do not.
inline Pair balanced_pair(std::span<const uint8_t> rgb){
  constexpr size_t side=96,n=side*side;
  if(rgb.size()!=3*n)return {};
  std::array<Point,n> ps{};
  std::array<unsigned,72> mass{};
  for(size_t p=0;p<n;++p){
    const auto i=p*3;auto x=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
    const auto c=std::hypot(x.a,x.b);
    if(c<.015 || x.l<.12 || x.l>.992)continue;
    auto h=std::atan2(x.b,x.a);if(h<0)h+=tau;
    ps[p]={p%side/12+8*(p/side/12),h,c,x.l};
    const int k=std::min(71,int(h/tau*72));
    for(int j=-5;j<=5;++j)mass[(k+j+72)%72]++;
  }
  const int a=int(std::max_element(mass.begin(),mass.end())-mass.begin());
  if(mass[a]<.27*n)return {};
  int b=-1;
  for(int k=0;k<72;++k){
    const int d=std::abs(a-k);if(std::min(d,72-d)<11)continue;
    if(b<0||mass[k]>mass[b])b=k;
  }
  if(b<0||mass[b]<.27*n)return {};
  std::array<Group,2> g{};
  std::array<std::array<unsigned,64>,2> tiles{};
  std::array<double,2> cos{},sin{};
  std::array<unsigned char,n> mask{};
  for(size_t p=0;p<n;++p){
    const auto v=ps[p];if(v.c==0)continue;
    const auto da=distance(v.h,(a+.5)*tau/72),db=distance(v.h,(b+.5)*tau/72);
    if(std::min(da,db)>31*tau/360)continue;
    const unsigned j=db<da;auto &q=g[j];mask[p]=j+1;
    q.n++;q.l+=v.l;q.c+=v.c;cos[j]+=std::cos(v.h);sin[j]+=std::sin(v.h);
    tiles[j][v.tile]++;
  }
  const auto covered=g[0].n+g[1].n;
  if(covered<.77*n||std::min(g[0].n,g[1].n)<.34*n)return {};
  for(unsigned j=0;j<2;++j){
    auto &q=g[j];q.c/=q.n;q.l/=q.n;q.h=std::atan2(sin[j],cos[j]);q.coherence=std::hypot(cos[j],sin[j])/q.n;
    q.tiles=std::count_if(tiles[j].begin(),tiles[j].end(),[](auto hits){return hits>=36;});
    if(q.tiles<13||q.coherence<.94)return {};
  }
  const auto& shade=g[g[1].l<g[0].l];
  const auto& lit=g[g[1].l>=g[0].l];
  const bool vivid=std::min(g[0].c,g[1].c)>=.021 && std::max(g[0].c,g[1].c)>=.05;
  const bool weak_shade=shade.c>=.0165 && shade.l<.40 && lit.c>=.041 && lit.l>=.63 && lit.l-shade.l>=.26;
  if((!vivid&&!weak_shade)||distance(g[0].h,g[1].h)<51*tau/360)return {};
  std::array<size_t,n> fifo{};
  std::array<size_t,2> largest{};
  for(size_t p=0;p<n;++p){
    const auto id=mask[p];if(!id)continue;
    size_t tail=1;fifo[0]=p;mask[p]=0;
    for(size_t head=0;head<tail;++head){
      const size_t at=fifo[head],x=at%side,y=at/side;
      auto visit=[&](size_t k){if(mask[k]==id){mask[k]=0;fifo[tail++]=k;}};
      if(x)visit(at-1);
      if(x+1<side)visit(at+1);
      if(y)visit(at-side);
      if(y+1<side)visit(at+side);
    }
    largest[id-1]=std::max(largest[id-1],tail);
  }
  for(unsigned j=0;j<2;++j)if(largest[j]<.24*n||largest[j]<.63*g[j].n)return {};
  if(g[1].n>g[0].n)std::swap(g[0],g[1]);
  return {g[0],g[1],double(covered)/n,true,true};
}

Pair examine(std::span<const uint8_t> rgb){
  std::array<unsigned,72> hist{};
  std::vector<Point> points;
  size_t neutral=0;
  for(size_t p=0;p<rgb.size()/3;++p){
    const auto i=p*3;
    auto x=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
    auto c=std::hypot(x.a,x.b);
    neutral+=c<.026;
    if(c<.028 || x.l<.13 || x.l>.985) continue;
    auto h=std::atan2(x.b,x.a);if(h<0) h+=tau;
    hist[std::min(71,int(h/tau*72))]++;
    points.push_back({p%96/12+8*(p/96/12),h,c,x.l});
  }
  std::array<unsigned,72> mass{};
  for(int k=0;k<72;k++) for(int j=-4;j<=4;j++) mass[k]+=hist[(k+j+72)%72];
  auto h1=int(std::max_element(mass.begin(),mass.end())-mass.begin());
  int h2=-1;
  for(int k=0;k<72;k++){
    const int d=std::abs(k-h1);
    if(std::min(d,72-d)<10) continue;
    if(h2<0 || mass[k]>mass[h2])h2=k;
  }
  auto fit=[&](int k){
    Group b;std::array<unsigned,64> tiles{};
    double x=0,y=0;
    for(auto p:points){
      if(distance(p.h,(k+.5)*tau/72)>23*tau/360) continue;
      x+=std::cos(p.h);y+=std::sin(p.h);b.c+=p.c;b.l+=p.l;b.n++;tiles[p.tile]++;
    }
    if(b.n){b.h=std::atan2(y,x);b.c/=b.n;b.l/=b.n;b.coherence=std::hypot(x,y)/b.n;}
    b.tiles=std::count_if(tiles.begin(),tiles.end(),[](auto n){return n>=4;});
    return b;
  };
  auto a=fit(h1),b=fit(h2);
  if(b.n>a.n)std::swap(a,b);
  const auto n=rgb.size()/3;
  const auto share=double(b.n)/std::max(size_t(1),a.n+b.n);
  const auto purity=double(a.n+b.n)/std::max(size_t(1),points.size());
  const bool stronger_b=b.c>=std::max(.052,1.20*a.c);
  const bool concentrated=b.tiles*100<=a.tiles*65 && b.n>=.075*n && stronger_b;
  const bool enough_area=b.n>=.04*n || (b.n>=.033*n && b.c>=.075 && b.tiles>=5);
  const bool material=(share>=.18 || (share>=.12 && concentrated)) && share<=.41;
  const bool split=neutral<.9*n && purity>=.86 && enough_area && material &&
    a.tiles>=12 && b.tiles>=5 && b.coherence>=.94 && a.coherence>=.94 &&
    b.c>=.030 && distance(a.h,b.h)>=45*tau/360;
  if(!split){if(auto duo=balanced_pair(rgb);duo.split)return duo;}
  return {a,b,purity,split};
}
DarkField dark_field(std::span<const uint8_t> rgb,Pair pair){
    constexpr size_t side=96,n=side*side;
    std::array<Lab,n> labs{};
    std::array<unsigned,11> histogram{};
    for(size_t p=0;p<n;++p){
        auto x=lab({rgb[p*3]/255.,rgb[p*3+1]/255.,rgb[p*3+2]/255.});
        labs[p]=x;
        if(x.l<.12||x.l>.43||std::hypot(x.a,x.b)>.09)continue;
        histogram[std::min(10,int((x.l-.12)/.03))]++;
    }
    DarkField best;
    for(int k=0;k<11;k++){
        if(histogram[k]<.02*n) continue;
        const double L=.135+.03*k;
        double a=0,b=0,l=0;
        size_t nn=0;
        for(auto x:labs)if(std::abs(x.l-L)<.045 && std::hypot(x.a,x.b)<=.09){
            a+=x.a;b+=x.b;l+=x.l;nn++;
        }
        if(nn<.28*n) continue;
        a/=nn;b/=nn;l/=nn;
        std::array<unsigned,64> tiles{};
        std::array<unsigned char,n> mask{};
        double aa=0,bb=0,ll=0;
        size_t support=0,largest=0;
        for(size_t p=0;p<n;p++){
            auto x=labs[p];
            if(std::abs(x.l-l)<.063 && std::hypot(x.a-a,x.b-b)<.026){
                mask[p]=1;
                aa+=x.a;bb+=x.b;ll+=x.l;support++;
                ++tiles[p%side/12+8*(p/side/12)];
            }
        }
        if(support<.29*n || support<=best.n)continue;
        const auto tileCount=std::count_if(tiles.begin(),tiles.end(),[](auto n){return n>=24;});
        if(tileCount<24)continue;
        std::vector<size_t> q;
        for(size_t p=0;p<n;++p){
            if(!mask[p]) continue;
            mask[p]=0;q.clear();q.push_back(p);
            for(size_t j=0;j<q.size();++j){
                const auto at=q[j],y=at/side,x=at%side;
                for(size_t u=y?y-1:0;u<=std::min(side-1,y+1);++u)
                    for(size_t v=x?x-1:0;v<=std::min(side-1,x+1);++v){
                        const auto t=u*side+v;
                        if(mask[t]){mask[t]=0;q.push_back(t);}
                    }
            }
            largest=std::max(largest,q.size());
        }
        if(largest<.16*n)continue;
        aa/=support;bb/=support;ll/=support;
        const auto c=std::hypot(aa,bb),h=std::atan2(bb,aa);
        if(c<.008 || ll>.42)continue;
        if(distance(h,pair.main.h)<40*tau/360 || distance(h,pair.small.h)<40*tau/360)continue;
        // A genuine dark field is noticeably darker than the brighter
        // group and spatially coherent; allow it to share the cool hue.
        if(std::max(pair.main.l,pair.small.l)-ll<.16)continue;
        best={ll,h,c,support,size_t(tileCount),true};
    }
    return best;
}
inline Roles dual_palette(Group a, Group b,bool light,bool vibrant,DarkField dark={}){
    const double bgC=std::clamp(a.c,.030,.12), fgC=std::clamp(b.c,.055,.18);
    auto result=palette({b.h,fgC,0,false},light,vibrant);
    result[0]=tone(light?.962:.315,std::min(.025,bgC*.21),a.h);
    result[1]=tone(light?.900:.252,std::min(.040,bgC*.35),a.h);
    if(!light && dark.valid){
        const double L=std::clamp(dark.l+.055,.262,.315);
        result[0]=tone(L,std::min(.032,dark.c*.9),dark.h);
        result[1]=tone(L-.070,std::min(.035,dark.c*.95),dark.h);
    }
    constexpr Rgb black{0,0,0},white{1,1,1};
    const auto worst=light?black:white;
    const auto alpha=light?.94:.85;
    std::array surfaces{result[0],result[1],composite(result[0],worst,alpha),composite(result[1],worst,alpha)};
    result[2]=ink(light?.345:.855,(!light&&dark.valid)?std::min(.025,dark.c*.45):std::min(.044,bgC*.4),(!light&&dark.valid)?dark.h:a.h,surfaces,light,4.55);
    result[4]=ink(lab(result[4]).l,fgC,b.h,surfaces,light,4.55);
    result[5]=ink(light?.51:.70,std::min(.1,bgC*.72),a.h,surfaces,light,4.55);
    if(!light && !vibrant)result[6]=result[4];
    result[3]=ink(light?.97:.225,fgC*.12,b.h,std::span{&result[4],1},!light,4.55);
    result[7]=ink(light?.305:.225,fgC*.15,b.h,std::span{&result[6],1},true,4.55);
    return result;
}
Seed alternate_spot(std::span<const uint8_t> rgb,Seed first){
    if(!first.sparse_accent || rgb.size()!=384*384*3) return {};
    std::vector<uint8_t> masked(rgb.begin(),rgb.end());
    for(size_t p=0;p+2<rgb.size();p+=3){
        const auto x=lab({rgb[p]/255.,rgb[p+1]/255.,rgb[p+2]/255.});
        if(distance(std::atan2(x.b,x.a),first.hue)<45*tau/360){
            const auto v=(unsigned(rgb[p])+rgb[p+1]+rgb[p+2])/3;
            masked[p]=masked[p+1]=masked[p+2]=v;
        }
    }
    const auto second=fine_subject(masked,384);
    if(second.sparse_accent && second.chroma>=.055 &&
       distance(first.hue,second.hue)>=42*tau/360) return second;
    return {};
}
inline bool prefer_dark_secondary(const Pair& p,const DarkField& dark){
    return p.split && !dark.valid && p.small.n>=.20*9216 && p.small.tiles>=.40*p.main.tiles &&
           p.small.l+.14<p.main.l && p.small.c<.060;
}
inline Roles render(Seed primary,Seed secondary,const Pair& p,const DarkField& dark,bool light,bool vibrant,int option){
    const auto finish=[light,vibrant](Roles roles){
        if(!light && !vibrant){
            // Shallow tint reduction on surfaces only: keep perceived tone,
            // hue, selection and the Vibrant profile's Classic reference.
            for(size_t i=0;i<2;++i){
                const auto x=lab(roles[i]);
                const auto c=std::hypot(x.a,x.b);
                if(c>=.002) roles[i]=tone(x.l,c*.58,std::atan2(x.b,x.a));
            }
        }
        return roles;
    };
    if(!p.split)
        return finish(palette(option==2&&secondary.sparse_accent?secondary:primary,light,vibrant));
    const bool pinned=!light&&dark.valid;
    bool invert=option==1 || (option==0 && !light && (pinned||prefer_dark_secondary(p,dark)));
    if(option==0 && p.balanced && !pinned){
        // Keep the larger field in Dark unless a distinct, genuinely dark
        // region sits opposite a much brighter one. In Light prefer the
        // brighter region only when the two differ visibly in lightness.
        const auto delta=p.small.l-p.main.l;
        if(light && std::abs(delta)>=.075)invert=delta>0;
        if(!light && std::abs(delta)>=.24 && std::min(p.main.l,p.small.l)<.48)invert=delta<0;
    }
    const auto& bg=invert?p.small:p.main;
    const auto& accent=invert?p.main:p.small;
    // The muted shadow already belongs to one of the two regions. Preserve
    // its hue in Dark without pinning a manual role swap.
    if(!light && !pinned && p.balanced && bg.l<.40 && accent.l-bg.l>=.26)
        return finish(dual_palette(bg,accent,light,vibrant,{bg.l,bg.h,bg.c,bg.n,bg.tiles,true}));
    return finish(dual_palette(bg,accent,light,vibrant,dark));
}
}

// -- Visibility and spatial geometry --
namespace spectralium::zones {
constexpr size_t side=96;
// Normalized coordinates, after the calling compositor has cropped the image.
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
inline Lab centroid(const tones::Group& g){return {g.l,g.c*std::cos(g.h),g.c*std::sin(g.h)};}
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
}

// -- Composition and contrast safeguards --
namespace spectralium::dual {
using tones::Group;
using tones::Pair;
inline double ramp(double x,double from,double to){
    const auto t=std::clamp((x-from)/(to-from),0.,1.);return t*t*(3.-2.*t);
}
Fit fit_balanced(std::span<const uint8_t> rgb){
    constexpr size_t side=96,n=side*side;
    if(rgb.size()!=3*n)return {};
    std::array<tones::Point,n> ps{};
    std::array<unsigned,72> mass{};
    for(size_t p=0;p<n;++p){
        const auto i=p*3;auto x=lab({rgb[i]/255.,rgb[i+1]/255.,rgb[i+2]/255.});
        const auto c=std::hypot(x.a,x.b);
        if(c<.015 || x.l<.12 || x.l>.992)continue;
        double h=std::atan2(x.b,x.a);if(h<0)h+=tones::tau;
        ps[p]={p%side/12+8*(p/side/12),h,c,x.l};
        const int k=std::min(71,int(h/tones::tau*72));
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
        const auto da=tones::distance(v.h,(a+.5)*tones::tau/72),db=tones::distance(v.h,(b+.5)*tones::tau/72);
        if(std::min(da,db)>31*tones::tau/360)continue;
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
        ramp(tones::distance(g[0].h,g[1].h)*360./tones::tau,43.,54.),std::max(vivid,weak_shade)});
    if(strength<=0.&&covered<.74*n)return {};
    std::array<size_t,n> fifo{};
    std::array<size_t,2> largest{};
    for(size_t p=0;p<n;++p){
        const auto id=mask[p];if(!id)continue;
        size_t tail=1;fifo[0]=p;mask[p]=0;
        for(size_t head=0;head<tail;++head){
            const size_t at=fifo[head],x=at%side,y=at/side;
            auto visit=[&](size_t k){if(mask[k]==id){mask[k]=0;fifo[tail++]=k;}};
            if(x)visit(at-1);
            if(x+1<side)visit(at+1);
            if(y)visit(at-side);
            if(y+1<side)visit(at+side);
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
    if(t<=0)return a;
    if(t>=1)return b;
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
inline Roles render(Seed first,Seed second,const Pair& p,const tones::DarkField& dark,
                     bool light,bool vibrant,int option,const Fit& f){
    auto out=tones::render(first,second,p,dark,light,vibrant,option);
    if(option!=0||first.sparse_accent)return out;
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
            auto r=tones::dual_palette(bg,fg,light,vibrant,d);
            tune_classic(r,light,vibrant);return r;
        };
        auto duo=make(a,b);
        const auto other=make(b,a);
        for(size_t i=0;i<8;i++)duo[i]=mix_lab(duo[i],other[i],use_b);
        // Confidence ramps the entire transition in perceptual space.
        const auto single=tones::render(first,second,{}, {},light,vibrant,option);
        for(size_t i=0;i<8;i++)out[i]=mix_lab(single[i],duo[i],f.strength);
        guard(out,light);
    }
    return out;
}
}

// -- Muted two-color scenes --
namespace spectralium::dual {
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
        auto h=std::atan2(x.b,x.a)*360./tones::tau;if(h<0)h+=360.;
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
        const auto h=q.h*tones::tau/360.;x[j]+=std::cos(h);y[j]+=std::sin(h);
        ++tiles[j][p%side/12+8*(p/side/12)];
    }
    if(g[0].n<.36*n||g[1].n<.115*n||g[1].n>.26*n||g[0].n+g[1].n<.51*n)return {};
    for(unsigned j=0;j<2;++j){
        auto& a=g[j];a.c/=a.n;a.l/=a.n;a.h=std::atan2(y[j],x[j]);a.coherence=std::hypot(x[j],y[j])/a.n;
        a.tiles=std::count_if(tiles[j].begin(),tiles[j].end(),[](auto hits){return hits>=24;});
        if(a.coherence<.96||a.tiles<(j?6:20))return {};
    }
    if(g[0].c>.026||g[1].c<.055||g[1].c<2.25*g[0].c||tones::distance(g[0].h,g[1].h)<105.*tones::tau/360.)return {};
    std::array<size_t,n> fifo{};
    std::array<size_t,2> largest{};
    for(size_t p=0;p<n;++p){
        const auto id=mask[p];if(!id)continue;
        size_t tail=1;fifo[0]=p;mask[p]=0;
        for(size_t head=0;head<tail;++head){
            const auto at=fifo[head],x=at%side,y=at/side;
            auto visit=[&](size_t k){if(mask[k]==id){mask[k]=0;fifo[tail++]=k;}};
            if(x)visit(at-1);
            if(x+1<side)visit(at+1);
            if(y)visit(at-side);
            if(y+1<side)visit(at+side);
        }
        largest[id-1]=std::max(largest[id-1],tail);
    }
    if(largest[0]<.16*n||largest[0]<.34*g[0].n||largest[1]<.108*n||largest[1]<.77*g[1].n)return {};
    return {{g[0],g[1],ratio(g[0].n+g[1].n,n),true,true},1.,{}};
}
inline Roles render_muted_duo(const Fit& f,bool light,bool vibrant,int option=0){
    // Cool field stays background under Auto in both modes. Keep both choices
    // available via the same index convention as tones::render (1 swaps).
    auto result=option==1?tones::dual_palette(f.pair.small,f.pair.main,light,vibrant):
                          tones::dual_palette(f.pair.main,f.pair.small,light,vibrant);
    tune_classic(result,light,vibrant);
    guard(result,light);
    return result;
}
}

// -- Classify and render wallpaper samples --
namespace spectralium::tengine {
std::string_view flag(Kind k) {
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
Sample inspect(std::span<const uint8_t> rgb,std::span<const uint8_t> fine){
    Sample a;
    if(rgb.size()!=sample_bytes)return a;
    a.primary=analyze(rgb);
    if(fine.size()==384*384*3 && (a.primary.sparse_accent ||
            (a.primary.chroma==0 && needs_fine_subject(rgb)))) {
        if(!a.primary.sparse_accent){
            const auto v=fine_subject(fine,384);
            if(v.sparse_accent)a.primary=v;
        }
        if(a.primary.sparse_accent)a.secondary=tones::alternate_spot(fine,a.primary);
    }
    if(a.primary.sparse_accent){a.kind=Kind::mono_accent;return a;}
    a.pair=tones::examine(rgb);
    if(a.pair.split)a.shade=tones::dark_field(rgb,a.pair);
    if(!a.pair.split||a.pair.balanced)a.fit=dual::fit_balanced(rgb);
    if(a.pair.split||a.fit.strength>0){a.kind=Kind::duo;return a;}
    a.fog=foggy(rgb);
    if(a.fog.valid){a.kind=Kind::foggy_mono;return a;}
    a.fit=dual::fit_muted_duo(rgb);
    if(a.fit.strength>0){a.kind=Kind::muted_duo;return a;}
    a.kind=a.primary.chroma>0?Kind::color:Kind::mono;
    return a;
}
inline Roles render_fog(Fog fog,bool light,bool vivid){
    const auto base=tones::render({}, {}, {}, {}, light,vivid,0);
    const auto h=light?fog.light_hue:fog.dark_hue;
    const auto weight=light?fog.light_strength:fog.dark_strength;
    for(double gain:{1.,.75,.50,.25}){
        auto x=base;
        x[0]=tone(lab(base[0]).l,(light?.011:.014)*weight*gain,h);
        x[1]=tone(lab(base[1]).l,(light?.017:.020)*weight*gain,h);
        const auto surfaces=dual::surface_checks(x,light);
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
inline const tones::Pair& active_pair(const Sample& s) {
    return s.fit.strength>0 && (!s.pair.split||s.pair.balanced) ? s.fit.pair : s.pair;
}
inline SpatialVote zone_pick(std::span<const uint8_t> rgb,const tones::Pair& p,std::span<const zones::Zone> zones){
    using namespace zones;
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
Roles render(std::span<const uint8_t> rgb,const Sample& s,bool light,bool vivid,int option,
                    std::span<const zones::Zone> zones,SpatialVote* out){
    if(s.kind==Kind::foggy_mono && option==0)return render_fog(s.fog,light,vivid);
    if(option==0 && (s.kind==Kind::duo || s.kind==Kind::muted_duo)){
        const auto& p=active_pair(s);
        const auto spatial=zone_pick(rgb,p,zones);
        if(out)*out=spatial;
        if(spatial.small){
            const auto bg=*spatial.small?p.small:p.main, fg=*spatial.small?p.main:p.small;
            tones::DarkField d;
            if(!light && bg.l<.40 && fg.l-bg.l>=.26)d={bg.l,bg.h,bg.c,bg.n,bg.tiles,true};
            auto colors=tones::dual_palette(bg,fg,light,vivid,d);
            dual::tune_classic(colors,light,vivid);
            if(s.kind==Kind::duo&&s.fit.strength>0){
                const auto one=tones::render(s.primary,s.secondary,{}, {},light,vivid,0);
                for(std::size_t i=0;i<8;i++)colors[i]=dual::mix_lab(one[i],colors[i],s.fit.strength);
            }
            dual::guard(colors,light);
            return colors;
        }
    }
    if(s.kind==Kind::muted_duo)return dual::render_muted_duo(s.fit,light,vivid,option);
    return dual::render(s.primary,s.secondary,s.pair,s.shade,light,vivid,option,s.fit);
}
}

namespace spectralium::tengine {
Roles render_choice(Seed primary,Seed secondary,const tones::Pair& pair,const tones::DarkField& shade,
                    const dual::Fit* fit,bool light,bool vivid,int option) {
    if(fit) return dual::render(primary,secondary,pair,shade,light,vivid,option,*fit);
    return tones::render(primary,secondary,pair,shade,light,vivid,option);
}
}
