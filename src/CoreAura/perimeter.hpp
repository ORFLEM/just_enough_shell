#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace perimeter {
struct XY {float x,y;};
struct RGB {std::uint8_t r,g,b;};
inline RGB rgb(unsigned x){return {std::uint8_t(x>>16),std::uint8_t(x>>8),std::uint8_t(x)};}
inline unsigned hex(RGB c){return (unsigned(c.r)<<16)|(unsigned(c.g)<<8)|c.b;}
inline float lum(RGB c){
 auto map=[](float v){v/=255.f;return v<=.04045f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f);};
 return .2126f*map(c.r)+.7152f*map(c.g)+.0722f*map(c.b);
}
inline float ratio(float a,float b){return (std::max(a,b)+.05f)/(std::min(a,b)+.05f);}
struct Raster {
 int w=0,h=0;
 std::vector<float> luma;
 bool valid()const{return w>0&&h>0&&luma.size()==std::size_t(w)*h;}
 float covers(float dw,float dh,XY q) const{
  const float scale=std::max(dw/w,dh/h);
  const float x=std::clamp((q.x+(scale*w-dw)*.5f)/scale-.5f,0.f,float(w-1));
  const float y=std::clamp((q.y+(scale*h-dh)*.5f)/scale-.5f,0.f,float(h-1));
  const int ix=int(x),iy=int(y);
  auto at=[&](int a,int b){return luma[std::size_t(b)*w+a];};
  return std::lerp(std::lerp(at(ix,iy),at(std::min(ix+1,w-1),iy),x-ix),
        std::lerp(at(ix,std::min(iy+1,h-1)),at(std::min(ix+1,w-1),std::min(iy+1,h-1)),x-ix),y-iy);
 }
};
enum class Kind {Health,Load,Error,Charge,Saver};
inline RGB hsl(float h,float s,float l){
 h=std::fmod(h+360.f,360.f)/60.f;
 float c=(1.f-std::abs(2.f*l-1.f))*s,x=c*(1.f-std::abs(std::fmod(h,2.f)-1.f)),m=l-c*.5f;
 const std::array<std::array<float,3>,6> set{{{c,x,0},{x,c,0},{0,c,x},{0,x,c},{x,0,c},{c,0,x}}};
 auto q=set[std::clamp(int(h),0,5)];
 auto out=[&](float v){return std::uint8_t(std::clamp(std::lround((v+m)*255.f),0l,255l));};
 return {out(q[0]),out(q[1]),out(q[2])};
}
struct Edge {
 XY a,b,inwards;
};
inline std::vector<XY> trace(const std::vector<Edge>& strokes){
 std::vector<XY> out;
 for(const auto& stroke:strokes){
  const int count=std::clamp(int(std::hypot(stroke.b.x-stroke.a.x,stroke.b.y-stroke.a.y)/5.f),2,46);
  for(int j=0;j<count;j++){
   const float k=(j+.5f)/count;
   const XY p{std::lerp(stroke.a.x,stroke.b.x,k),std::lerp(stroke.a.y,stroke.b.y,k)};
   for(float d:{-1.25f,0.f,1.25f,3.75f})out.push_back({p.x+stroke.inwards.x*d,p.y+stroke.inwards.y*d});
  }
 }
 return out;
}
inline Edge vertical(float w,bool right,float inset,float y,float len,float thick=4.f){
 const float x=right?w-inset-thick*.5f:inset+thick*.5f;
 return {{x,y},{x,y+len},{right?-1.f:1.f,0.f}};
}
inline Edge horizontal(float h,bool bottom,float inset,float x,float len,float thick=4.f){
 const float y=bottom?h-inset-thick*.5f:inset+thick*.5f;
 return {{x,y},{x+len,y},{0.f,bottom?-1.f:1.f}};
}
inline void arc(std::vector<Edge>& out,XY center,float r,float a0){
 constexpr float halfpi=1.57079632679f;
 for(int k=0;k<8;k++){
  const float a=a0+halfpi*k/8.f,b=a0+halfpi*(k+1)/8.f,m=(a+b)*.5f;
  const auto point=[&](float t){return XY{center.x+r*std::cos(t),center.y+r*std::sin(t)};};
  out.push_back({point(a),point(b),{-std::cos(m),-std::sin(m)}});
 }
}
inline std::vector<XY> rounded_ring(float w,float h,float inset,float radius){
 constexpr float halfpi=1.57079632679f;
 const float x=inset+2.f,y=inset+2.f,X=w-x,Y=h-y;
 const float r=std::max(0.f,radius-2.f);
 std::vector<Edge> segments{
  {{x+r,y},{X-r,y},{0,1}},{{X,y+r},{X,Y-r},{-1,0}},
  {{x+r,Y},{X-r,Y},{0,-1}},{{x,y+r},{x,Y-r},{1,0}}};
 if(r>.5f){arc(segments,{X-r,Y-r},r,0);arc(segments,{x+r,Y-r},r,halfpi);
   arc(segments,{x+r,y+r},r,2*halfpi);arc(segments,{X-r,y+r},r,3*halfpi);}
 return trace(segments);
}
inline std::vector<XY> bottom_right(float w,float h,float inset,float radius,float span){
 const float x=w-inset-2.f,y=h-inset-2.f,r=std::max(1.f,radius-2.f);
 std::vector<Edge> edges{{{w-inset-span+2.6f,y},{x-r,y},{0,-1}},{{x,y-r},{x,h-inset-span+2.6f},{-1,0}}};
 arc(edges,{x-r,y-r},r,0);
 return trace(edges);
}
struct Decision {unsigned color;float before,after,median;int samples;bool adapted;};
inline Decision choose(const Raster& im,float w,float h,const std::vector<XY>& points,Kind kind,unsigned fallback){
 Decision result{fallback,0,0,0,0,false};
 if(!im.valid()||points.empty()||w<1||h<1)return result;
 std::vector<float> bg;
 bg.reserve(points.size());
 for(const auto& p:points)bg.push_back(im.covers(w,h,p));
 result.samples=static_cast<int>(bg.size());
 std::vector<float> values(bg.size());
 // 10th percentile and median of contrast, against the wallpaper under/on the inward edge of this same geometry.
 auto ratings=[&](RGB swatch){
  const auto a=lum(swatch);
  std::transform(bg.begin(),bg.end(),values.begin(),[&](float b){return ratio(a,b);});
  auto low=values.begin()+(values.size()-1)/10;
  std::nth_element(values.begin(),low,values.end());float p=*low;
  auto med=values.begin()+(values.size()-1)/2;
  std::nth_element(values.begin(),med,values.end());
  return std::array<float,2>{p,*med};
 };
 const auto before=ratings(rgb(fallback));
 result.before=result.after=before[0];result.median=before[1];
 // Once the existing color has enough headroom in our actual samples, retain its recognizable ink.
 if(before[0]>=3.2f)return result;
 constexpr std::array<std::array<float,5>,5> hues{{
  {345,352,359,5,11},{34,40,44,49,54},{313,320,327,334,341},{132,141,150,159,165},{18,23,28,33,38}}};
 struct Candidate { RGB color;std::array<float,2> score; };
 std::vector<Candidate> candidates;
 const auto family=static_cast<unsigned>(kind);
 constexpr std::array<float,5> min_light{.24f,.24f,.24f,.23f,.27f};
 constexpr std::array<float,5> max_light{.77f,.84f,.79f,.81f,.78f};
 float maximum=before[0];
 for(float h:hues[family])for(float sat:{.66f,.84f,1.0f}){
  if(kind==Kind::Saver&&sat<.84f)continue; // keep orange colorful instead of soil-brown
  for(float l=min_light[family];l<=max_light[family];l+=.026f){
   const auto c=hsl(h,sat,l);const auto r=ratings(c);
   candidates.push_back({c,r});maximum=std::max(maximum,r[0]);
  }
 }
 if(maximum<2.0f||maximum<before[0]+.15f||maximum<before[0]*1.07f)return result;
 // Prefer semantic identity once there is enough separation, not the darkest/whitest possible endpoint.
 // Keep a useful fraction of the available contrast on difficult samples.
 const float target=maximum>=3.f ? std::min(3.6f,std::max(3.f,maximum*.85f)) : std::max(2.f,maximum*.94f);
 const auto original=rgb(fallback);
 float penalty=1e6;
 for(const auto& item:candidates){
  const auto& c=item.color;const auto& r=item.score;
  if(r[0]<target||r[0]<before[0]+.15f||r[0]<before[0]*1.07f)continue;
  const float dr=float(c.r)-original.r,dg=float(c.g)-original.g,db=float(c.b)-original.b;
  const float p=(dr*dr*.29f+dg*dg*.53f+db*db*.18f)/(255.f*255.f)-.003f*r[1];
  if(p<penalty){
   penalty=p;result.color=hex(c);result.after=r[0];result.median=r[1];result.adapted=result.color!=fallback;
  }
 }
 return result;
}
}
