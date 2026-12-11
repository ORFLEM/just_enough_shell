#pragma once
#include "spectralium_palette.hpp"
namespace spectralium::v07 {
constexpr double tau=2*std::numbers::pi;
struct Point {size_t tile;double h,c,l;};
struct Group {double h=0,c=0,l=0,coherence=0;size_t n=0,tiles=0;};
struct Pair {Group main,small;double purity=0; bool split=false,balanced=false;};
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

inline Pair examine(std::span<const uint8_t> rgb){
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
struct DarkField {double l=0,h=0,c=0;size_t n=0,tiles=0; bool valid=false;};
inline DarkField dark_field(std::span<const uint8_t> rgb,Pair pair){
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
inline Seed alternate_spot(std::span<const uint8_t> rgb,Seed first){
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
