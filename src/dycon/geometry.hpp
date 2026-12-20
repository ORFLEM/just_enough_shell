#pragma once

// Dycon MVP: original 24-unit centerline sprites. Both the renderer and the
// fixture/export tools consume this geometry. No glyph font or external image.
#include <algorithm>
#include <array>
#include <cmath>
#include <charconv>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <string_view>
#include <utility>
#include <vector>
#include "dycon/transport_recipe.hpp"
#include "dycon/clock_recipe.hpp"
#include "dycon/volume_recipe.hpp"

namespace JES::dycon {

enum class Glyph { unknown, power, sun, moon, partly, cloud, rain, storm, snow, fog, volume_mute, volume_low, volume_medium, volume_high, keyboard, volume_quiet, transport_play=24, transport_pause, clock, calendar, wallpaper, user, plug, search = 40, clipboard, app_fallback, map_expand, map_shrink, map_center, menu_shutdown = 57, menu_restart, menu_logout, menu_sleep, menu_lock, close = 70, refresh, image, film, shader, selected_dot, add, remove, check, jwindow, settings_gear, lightning, arrow_left, arrow_right, arrow_up, arrow_down, chevron_left = 52, chevron_right = 53, skip_back = 50, skip_forward = 51, chevron_up = 86, chevron_down, ellipsis, external_link, menu, home, copy, edit, trash, save, undo, redo, file, folder, download, upload, paperclip, link, info, help, warning, error, loading, filter, bell, bell_off, microphone, microphone_muted, waveform, send, stop, message_circle, code, brain, repeat, shuffle, count };

inline Glyph weather_glyph(std::string_view code, std::string_view legacy = {}) {
    if (code.size() == 3 && (code[2] == 'd' || code[2] == 'n')) {
        const auto group = code.substr(0, 2);
        if (group == "01") return code[2] == 'n' ? Glyph::moon : Glyph::sun;
        if (group == "02") return Glyph::partly;
        if (group == "03" || group == "04") return Glyph::cloud;
        if (group == "09" || group == "10") return Glyph::rain;
        if (group == "11") return Glyph::storm;
        if (group == "13") return Glyph::snow;
        if (group == "50") return Glyph::fog;
    }
    // Old caches remain usable; no Nerd Font is required to draw these.
    if (legacy == "") return Glyph::sun;
    if (legacy == "") return Glyph::moon;
    if (legacy == "") return Glyph::partly;
    if (legacy == "󰖐") return Glyph::cloud;
    if (legacy == "󰖖" || legacy == "" || legacy == "") return Glyph::rain;
    if (legacy == "󰖓") return Glyph::storm;
    if (legacy == "󰼶") return Glyph::snow;
    if (legacy == "") return Glyph::fog;
    return Glyph::unknown;
}

constexpr Glyph volume_glyph(int percent) {
    constexpr auto limits=volume_recipe::thresholds;
    return percent<0?Glyph::volume_mute:percent<=limits[0]?Glyph::volume_quiet
        :percent<=limits[1]?Glyph::volume_low:percent<=limits[2]?Glyph::volume_medium:Glyph::volume_high;
}
inline Glyph volume_glyph(std::string_view value) {
    if (value.empty()) return Glyph::volume_mute;
    int percent{};
    const auto end=value.data()+value.size();
    const auto parsed=std::from_chars(value.data(),end,percent);
    return parsed.ec==std::errc{} && parsed.ptr==end
        ? volume_glyph(percent):Glyph::volume_mute;
}

constexpr bool power_menu_glyph(Glyph g) { return g>=Glyph::menu_shutdown && g<=Glyph::menu_lock; }
constexpr bool loops(Glyph glyph) { return glyph == Glyph::rain || glyph == Glyph::snow; }
constexpr float pi = std::numbers::pi_v<float>;
struct Point { float x{}, y{}; };
inline Point operator+(Point a, Point b) { return {a.x+b.x,a.y+b.y}; }
inline Point operator-(Point a, Point b) { return {a.x-b.x,a.y-b.y}; }
inline Point operator*(Point p, float f) { return {p.x*f,p.y*f}; }
inline float dot(Point a, Point b) { return a.x*b.x+a.y*b.y; }

using Path = std::vector<Point>;
struct Layer { std::vector<Path> paths; Path mask; float opacity = 1.f; float mask_opacity=1.f; float stroke_scale=1.f; float mask_radius=1.2f; };
using Scene = std::vector<Layer>;

inline Point on_circle(Point at, float radius, float angle) {
    return at + Point{std::cos(angle),std::sin(angle)}*radius;
}
inline Path arc(Point center, float radius, float from, float to, int steps = 32) {
    Path path;
    path.reserve(steps+1);
    for (int i=0; i<=steps; ++i)
        path.push_back(on_circle(center,radius,std::lerp(from,to,float(i)/steps)));
    return path;
}
inline void cubic(Path& path, Point a, Point b, Point end) {
    const auto start = path.back();
    for (int i=1; i<=12; ++i) {
        const float t=float(i)/12, u=1-t;
        path.push_back(start*(u*u*u)+a*(3*u*u*t)+b*(3*u*t*t)+end*(t*t*t));
    }
}
inline void transform(Path& path, float scale, Point delta) {
    for (auto& p:path) p=p*scale+delta;
}

// Original JES Dycon Lab v6 weather sprites: 24×24 SVG geometry,
// canonical source 07ff68f0400990104458ff41665f7e5d48aca24d.
inline void svg_circle_arc(Path& path, float radius, bool large, bool clockwise, Point end) {
    const auto start=path.back();
    const auto d=(start-end)*.5f;
    const auto sq=dot(d,d);
    if(sq<=0.f) return;
    const float r=std::max(radius,std::sqrt(sq));
    const auto mid=(start+end)*.5f;
    const float off=(large==clockwise?-1.f:1.f)*std::sqrt(std::max(0.f,r*r/sq-1.f));
    const auto center=mid+Point{d.y,-d.x}*off;
    const auto a=start-center,b=end-center;
    const float start_angle=std::atan2(a.y,a.x);
    float span=std::atan2(a.x*b.y-a.y*b.x,dot(a,b));
    if(clockwise && span<0) span+=2*pi;
    if(!clockwise && span>0) span-=2*pi;
    const int steps=std::max(12,static_cast<int>(std::ceil(std::abs(span)*14)));
    for(int i=1;i<steps;++i) path.push_back(on_circle(center,r,start_angle+span*i/steps));
    path.push_back(end);
}

inline Path cloud_outline() {
    // M6 13a3 3 0 0 1-.7-5.9A5 5 0 0 1 15 7a3 3 0 1 1 2.3 6Z
    Path p{{6,13}};
    svg_circle_arc(p,3.f,false,true,{5.3f,7.1f});
    svg_circle_arc(p,5.f,false,true,{15.f,7.f});
    svg_circle_arc(p,3.f,true,true,{17.3f,13.f});
    p.push_back({6,13});
    return p;
}

inline Layer sun_sprite(Point at = {12,12}, float scale = 1.f) {
    // M16 12a4 4 0 1 1-8 0 4 4 0 1 1 8 0; exact straight SVG rays.
    Layer layer{{
        arc({12,12},4.f,0,2*pi),
        {{12,2},{12,4}}, {{12,20},{12,22}}, {{2,12},{4,12}}, {{20,12},{22,12}},
        {{4.9f,4.9f},{6.4f,6.4f}}, {{17.6f,17.6f},{19.1f,19.1f}},
        {{19.1f,4.9f},{17.6f,6.4f}}, {{6.4f,17.6f},{4.9f,19.1f}}}};
    for(auto& path:layer.paths) transform(path,scale,at-Point{12,12}*scale);
    layer.stroke_scale=scale;
    return layer;
}

inline Scene becoming_cloud(float t, bool overcast) {
    const auto smooth=[](float x) { x=std::clamp(x,0.f,1.f); return x*x*(3.f-2.f*x); };
    const bool entry=t<.59f;
    const float u=entry?t/.59f:(t-.59f)/.41f, e=smooth(u);
    const auto phased=[&](float start,float contact,float finish) {
        return entry?std::lerp(start,contact,e):std::lerp(contact,finish,e);
    };
    const auto appear=entry?smooth((u-.04f)/.28f):1.f;
    const float zoom=phased(1.f,1.04f,1.f);
    const Point pivot{12,12};
    const auto scaled=[&](Point p){return pivot+(p-pivot)*zoom;};
    auto sun=sun_sprite(scaled({phased(12,12,10.8f),phased(12,11,7.4f)}),
                        phased(1.f,.98f,.60f)*zoom);
    auto cloud=cloud_outline();
    const Point cloud_move{phased(9,.5f,0),phased(2,1.45f,overcast?2.2f:1.3f)};
    transform(cloud,zoom,cloud_move*zoom+pivot*(1.f-zoom));
    sun.mask=cloud;
    sun.mask_opacity=appear;
    sun.mask_radius=1.2f*zoom;
    sun.opacity=overcast?1.f-smooth(t):1.f;
    return {std::move(sun),{{std::move(cloud)},{},appear,1.f,zoom}};
}

inline Scene power_morph(float t, float charging=0.f) {
    t=std::clamp(t,0.f,1.f);
    charging=std::clamp(charging,0.f,1.f);
    if(charging>0.f) {
        auto scene=power_morph(t);
        const auto& old=scene.front().paths[t==1.f?0:1];
        // Expand only the center mark; the rim continues its original hover morph.
        constexpr std::array<Point,4> bolt{{{13.7f,3.8f},{9.5f,9.5f},{14.5f,9.5f},{10.5f,16.3f}}};
        Path mark;
        for(std::size_t i=0;i<bolt.size();++i) {
            const float y=std::lerp(old.front().y,old.back().y,float(i)/float(bolt.size()-1));
            mark.push_back({std::lerp(12.f,bolt[i].x,charging),std::lerp(y,bolt[i].y,charging)});
        }
        scene.front().paths[t==1.f?0:1]=std::move(mark);
        return scene;
    }
    if(t==0.f) {
        // Selected G2: exactly the previewed rim and short floating mark.
        auto rim=arc({12,12.5f},8.f,-pi*.255f,pi*1.255f,46);
        Path mark{{12,4.f},{12,5.25f}};
        return {{{std::move(rim),std::move(mark)},{},1.f}};
    }
    if(t==1.f) // Exact classic endpoint from the previous MVP.
        return {{{{{12,3},{12,10}},arc({12,12},8.f,-pi*.27f,pi*1.27f)}, {}, 1.f}};
    auto rim=arc({12,std::lerp(12.5f,12.f,t)},8.f,
                 -pi*std::lerp(.255f,.27f,t),pi*std::lerp(1.255f,1.27f,t),46);
    Path mark{{12,std::lerp(4.f,3.f,t)},{12,std::lerp(5.25f,10.f,t)}};
    return {{{std::move(rim),std::move(mark)},{},1.f}};
}

constexpr bool is_volume(Glyph icon) {
    return icon==Glyph::volume_quiet || (icon>=Glyph::volume_mute && icon<=Glyph::volume_high);
}
using VolumePose = std::array<float,4>; // mute, inner / middle / outer wave
constexpr VolumePose volume_pose(Glyph icon) {
    if(icon==Glyph::volume_quiet) return {0.f,0.f,0.f,0.f};
    const auto n=static_cast<int>(icon)-static_cast<int>(Glyph::volume_mute);
    return {n==0?1.f:0.f,n>=1?1.f:0.f,n>=2?1.f:0.f,n>=3?1.f:0.f};
}
inline Scene speaker_pose(VolumePose pose) {
    using namespace volume_recipe;
    const auto pt=[](auto p){return Point{p[0],p[1]};};
    Path shell;
    for(const auto& p:body) shell.push_back(pt(p));
    Scene scene{{{std::move(shell)}}};
    // Cross and lobes occupy the same space. Close one before opening the other.
    const auto mute=std::clamp(pose[0],0.f,1.f);
    if(mute>.5f) {
        const auto alpha=2.f*mute-1.f;
        scene.push_back({{{pt(cross[0]),pt(cross[1])},{pt(cross[2]),pt(cross[3])}},{},alpha});
    } else for(std::size_t i=0;i<radii.size();++i) {
        const auto amount=std::clamp(pose[i+1],0.f,1.f);
        const auto alpha=amount*(1.f-2.f*mute);
        if(alpha<=0.f) continue;
        const auto angle=half_angle*std::lerp(minimum_arc,1.f,alpha);
        scene.push_back({{arc(pt(center),radii[i],-angle,angle,16)},{},alpha});
    }
    return scene;
}
inline Scene speaker_sprite(Glyph volume) { return speaker_pose(volume_pose(volume)); }

inline Path rounded_frame(float x,float y,float right,float bottom,float r) {
    Path path{{x+r,y},{right-r,y}};
    svg_circle_arc(path,r,false,true,{right,y+r});
    path.push_back({right,bottom-r});
    svg_circle_arc(path,r,false,true,{right-r,bottom});
    path.push_back({x+r,bottom});
    svg_circle_arc(path,r,false,true,{x,bottom-r});
    path.push_back({x,y+r});
    svg_circle_arc(path,r,false,true,{x+r,y});
    return path;
}

#include "dycon/nonbar_shapes.inc"
#include "dycon/catalog_shapes.inc"

inline Scene power_menu_scene(Glyph glyph,float t) {
    t=std::clamp(t,0.f,1.f);
    if(glyph==Glyph::menu_shutdown) {
        // Keep the familiar shutdown shape; the stem presses into the ring.
        return {{{{{12,std::lerp(2.6f,4.0f,t)},{12,std::lerp(8.5f,11.3f,t)}},
          arc({12,12.35f},8.25f,-pi*std::lerp(.27f,.32f,t),pi*std::lerp(1.27f,1.32f,t),48)}}};
    }
    if(glyph==Glyph::menu_restart) {
        // Lucide rotate-cw (ISC), pinned reference and notice in
        // dycon/reference/UPSTREAM. The two paths meet exactly at (21,8).
        Path rim{{21,12}};
        svg_circle_arc(rim,9.f,true,true,{12,3});
        cubic(rim,{14.52f,3},{16.93f,4.f},{18.74f,5.74f});
        rim.push_back({21,8});
        Path head{{21,3},{21,8},{16,8}};
        // Fix the pivot to the 24-unit ink centroid of the pinned rest
        // silhouette. A smaller rotation keeps the 1-unit safe zone
        // without applying a translation per frame.
        if(t>0.f) {
            const float a=.125f*t;
            const float co=std::cos(a), si=std::sin(a);
            const auto pose=[&](Point& p) {
                constexpr Point pivot{12.7646f,11.2263f};
                const Point v=p-pivot;
                p={pivot.x+v.x*co-v.y*si,pivot.y+v.x*si+v.y*co};
            };
            for(auto& q:rim) pose(q);
            for(auto& q:head) pose(q);
        }
        return {{{std::move(rim),std::move(head)}}};
    }
    if(glyph==Glyph::menu_logout) {
        Path frame{{9.25f,4},{6,4}};
        cubic(frame,{4.9f,4},{4,4.9f},{4,6});
        frame.push_back({4,18});
        cubic(frame,{4,19.1f},{4.9f,20},{6,20});
        frame.push_back({9.25f,20});
        const float dx=2.55f*t;
        return {{{std::move(frame),{{8.8f+dx,12},{18.4f+dx,12}},
            {{14.5f+dx,8.2f},{18.4f+dx,12},{14.5f+dx,15.8f}}}}};
    }
    if(glyph==Glyph::menu_sleep) {
        // Two circular arcs make one clean, closed crescent. Keep the
        // weather sprite independent and rotate around the stroke centroid.
        static const auto crescent=[] {
            Path path{{11.0f,3.2f}};
            svg_circle_arc(path,8.85f,true,false,{20.8f,13.0f});
            svg_circle_arc(path,7.85f,false,true,{11.0f,3.2f});
            Point sum{0.f,0.f};
            float length=0.f;
            for(std::size_t i=1;i<path.size();++i) {
                const auto a=path[i-1], b=path[i], d=b-a;
                const float weight=std::hypot(d.x,d.y);
                sum=sum+(a+b)*(.5f*weight);
                length+=weight;
            }
            return std::pair{std::move(path),sum*(1.f/length)};
        }();
        auto moon=crescent.first;
        const auto pivot=crescent.second;
        const float a=-.16f*t, co=std::cos(a), si=std::sin(a);
        for(auto& q:moon) {
            const auto v=q-pivot;
            q={pivot.x+v.x*co-v.y*si,pivot.y+v.x*si+v.y*co};
        }
        return {{{std::move(moon)}}};
    }
    // The open right leg closes toward the fixed latch. Keep lock body fixed.
    auto body=rounded_frame(4,11.6f,20,20.7f,2);
    auto shackle=arc({12,8.35f},4.75f,pi,2*pi,36);
    shackle.insert(shackle.begin(),{7.25f,11.6f});
    shackle.push_back({16.75f,std::lerp(8.65f,11.6f,t)});
    return {{{std::move(body),std::move(shackle)}}};
}

inline Scene transport_pose(float t) {
    using namespace transport_recipe;
    const auto morph=[t](const auto& a,const auto& b) {
        Path path;
        for(std::size_t i=0;i<a.size();++i)
            path.push_back({std::lerp(a[i][0],b[i][0],t),std::lerp(a[i][1],b[i][1],t)});
        return path;
    };
    return {{{morph(left_a,left_b),morph(right_a,right_b)}}};
}

struct ClockDial { float hour=-1.f, minute=-1.f; };
constexpr ClockDial clock_dial(std::string_view time) {
    const auto digit=[](char c){ return c>='0'&&c<='9'; };
    if(time.size()<5 || time[2]!=':' || !digit(time[0]) || !digit(time[1])
            || !digit(time[3]) || !digit(time[4])) return {};
    const int h=(time[0]-'0')*10+time[1]-'0', m=(time[3]-'0')*10+time[4]-'0';
    if(h>=24 || m>=60) return {};
    return {float(h%12),float(m/5)};
}
inline float clock_nearest(float prior,float target) {
    return prior+std::remainder(target-prior,12.f);
}
inline Point clock_tip(float tick,float length) {
    const float a=tick*(2.f*pi/12.f);
    return {12.f+std::sin(a)*length,12.f-std::cos(a)*length};
}
inline Scene clock_pose(float t,ClockDial dial={}) {
    using namespace clock_recipe;
    const auto as_path=[](const auto& points){
        Path path;
        for(const auto& q:points)path.push_back({q[0],q[1]});
        return path;
    };
    Path frame;
    for(std::size_t i=0;i<frame_a.size();++i)
        frame.push_back({std::lerp(frame_a[i][0],frame_b[i][0],t),std::lerp(frame_a[i][1],frame_b[i][1],t)});
    const auto smooth=[](float x){ return x*x*(3.f-2.f*x); };
    const float clock_ink=1.f-smooth(std::clamp(t/.43f,0.f,1.f));
    const float cal_ink=smooth(std::clamp((t-.43f)/.57f,0.f,1.f));
    Scene out{{{std::move(frame)},{},1.f}};
    if(clock_ink>0.f) {
        if(dial.hour>=0.f && dial.minute>=0.f)
            // Keep about two design units between the minute cap and the rim.
            // Preserve a visible length difference at bar size.
            out.push_back({{{clock_tip(dial.hour,3.10f),{12.f,12.f},clock_tip(dial.minute,4.45f)}},{},clock_ink});
        else out.push_back({{as_path(hands_a)},{},clock_ink});
    }
    if(cal_ink>0.f)out.push_back({{as_path(tab_left_b),as_path(tab_right_b),as_path(header_b),
        as_path(day_0_b),as_path(day_1_b),as_path(day_2_b)},{},cal_ink});
    return out;
}

inline Scene make_glyph(Glyph g, float drift=0.f, float rain_phase=0.f, float rain_strength=0.f, float power_hover=0.f, float menu_motion=0.f, float snow_phase=-1.f) {
    drift=std::clamp(drift,-1.f,1.f);
    if(power_menu_glyph(g))return power_menu_scene(g,menu_motion);
    switch (g) {
    case Glyph::add:
        return {{{{{6,12},{18,12}},{{12,6},{12,18}}},{},1.f}};
    case Glyph::remove:
        return {{{{{6,12},{18,12}}},{},1.f}};
    case Glyph::check:
        return {{{{{5,12},{10,17},{19,7}}},{},1.f}};
    case Glyph::close:
        return {{{{{6,6},{18,18}},{{18,6},{6,18}}},{},1.f}};
    case Glyph::refresh:
        return {{{arc({12,12},7.f,-pi*.14f,pi*1.72f),
                   {{19,3},{19,9},{13,9}}},{},1.f}};
    case Glyph::image: {
        Path frame{{5,4},{19,4}};
        cubic(frame,{20.1f,4},{21,4.9f},{21,6}); frame.push_back({21,18});
        cubic(frame,{21,19.1f},{20.1f,20},{19,20}); frame.push_back({5,20});
        cubic(frame,{3.9f,20},{3,19.1f},{3,18}); frame.push_back({3,6});
        cubic(frame,{3,4.9f},{3.9f,4},{5,4});
        return {{{std::move(frame),{{7,16},{11,12},{15,16},{17,14}},{{8,8.5f},{8,8.5f}}},{},1.f}};
    }
    case Glyph::film:
        return {{{{{3,7},{14,7},{14,17},{3,17},{3,7}},{{14,10},{21,6},{21,18},{14,14}}},{},1.f}};
    case Glyph::shader:
        return {{{{{12,3},{14.5f,9.5f},{21,12},{14.5f,14.5f},{12,21},{9.5f,14.5f},{3,12},{9.5f,9.5f},{12,3}}},{},1.f}};
    case Glyph::selected_dot:
        return {{{{{12,12},{12,12}}},{},1.f,1.f,3.8f}};
    case Glyph::search:
        return {{{arc({10,10},6.f,0,2*pi),{{14.3f,14.3f},{21,21}}},{},1.f}};
    case Glyph::clipboard: {
        Path body{{7,5},{6,5}};
        cubic(body,{4.9f,5},{4,5.9f},{4,7});
        body.push_back({4,19}); cubic(body,{4,20.1f},{4.9f,21},{6,21});
        body.push_back({18,21}); cubic(body,{19.1f,21},{20,20.1f},{20,19});
        body.push_back({20,7}); cubic(body,{20,5.9f},{19.1f,5},{18,5}); body.push_back({17,5});
        Path clip{{9,3},{15,3}};
        cubic(clip,{16.1f,3},{17,3.9f},{17,5});
        cubic(clip,{17,6.1f},{16.1f,7},{15,7});
        clip.push_back({9,7}); cubic(clip,{7.9f,7},{7,6.1f},{7,5});
        cubic(clip,{7,3.9f},{7.9f,3},{9,3});
        return {{{std::move(body),std::move(clip),{{8,12},{16,12}},{{8,16},{14,16}}},{},1.f}};
    }
    case Glyph::app_fallback: {
        Path app{{5,3},{19,3}};
        cubic(app,{20.1f,3},{21,3.9f},{21,5});
        app.push_back({21,19}); cubic(app,{21,20.1f},{20.1f,21},{19,21});
        app.push_back({5,21}); cubic(app,{3.9f,21},{3,20.1f},{3,19});
        app.push_back({3,5}); cubic(app,{3,3.9f},{3.9f,3},{5,3});
        return {{{std::move(app),{{3,8},{21,8}},{{8,13},{16,13}}},{},1.f}};
    }
    case Glyph::map_expand:
        return {{{{{6,18},{18,6}},{{10,6},{18,6},{18,14}}},{},1.f}};
    case Glyph::map_shrink:
        return {{{{{18,6},{6,18}},{{6,10},{6,18},{14,18}}},{},1.f}};
    case Glyph::map_center:
        return {{{arc({12,12},8.f,0,2*pi),{{12,12},{12,12}}},{},1.f}};
    case Glyph::power:
        return power_morph(power_hover);
    case Glyph::lightning:
        return {{{{{14.5f,3.f},{6.5f,12.5f},{17.f,12.5f},{9.5f,21.f}}}}};
    case Glyph::volume_mute:
    case Glyph::volume_quiet:
    case Glyph::volume_low:
    case Glyph::volume_medium:
    case Glyph::volume_high: return speaker_sprite(g);
    case Glyph::keyboard: {
        Path frame{{5,5},{19,5}};
        svg_circle_arc(frame,2.f,false,true,{21,7});
        frame.push_back({21,17});
        svg_circle_arc(frame,2.f,false,true,{19,19});
        frame.push_back({5,19});
        svg_circle_arc(frame,2.f,false,true,{3,17});
        frame.push_back({3,7});
        svg_circle_arc(frame,2.f,false,true,{5,5});
        return {{{std::move(frame),{{7,9},{7,9}},{{12,9},{12,9}},{{17,9},{17,9}},{{8,14},{16,14}}},{},1.f}};
    }
    case Glyph::transport_play: return transport_pose(0.f);
    case Glyph::transport_pause: return transport_pose(1.f);
    case Glyph::clock: return clock_pose(0.f);
    case Glyph::calendar: return clock_pose(1.f);
    case Glyph::jwindow: return {{{rounded_frame(3,4,21,20,2),
        {{10,4},{10,20}},{{6.5f,9},{6.5f,9}},{{6.5f,14},{6.5f,14}},{{13.5f,10},{17.5f,10}},
        {{13.5f,14},{17.5f,14}}}}};
    case Glyph::wallpaper: return {{{rounded_frame(3,4,21,20,2),
        {{5.8f,16},{9.5f,12.3f},{12,14.8f},{15.7f,11.1f},{18.5f,13.8f}},
        {{8,8.5f},{8,8.5f}}}}};
    case Glyph::user: {
        Path shoulders{{4.5f,19.3f}};
        cubic(shoulders,{4.9f,12.7f},{19.1f,12.7f},{19.5f,19.3f});
        return {{{arc({12,8},3.6f,0,2*pi),std::move(shoulders)}}};
    }
    case Glyph::plug: {
        Path body{{7,8},{17,8},{17,12}};
        cubic(body,{17,14.5f},{15,16},{12,16});
        cubic(body,{9,16},{7,14.5f},{7,12});
        body.push_back({7,8});
        return {{{std::move(body),{{9,4},{9,8}},{{15,4},{15,8}},{{12,16},{12,20}}}}};
    }
    case Glyph::sun: return {sun_sprite()};
    case Glyph::moon: {
        Path p{{20.5f,15.2f}};
        cubic(p,{18.4f,20.3f},{12.3f,22},{8.5f,19});
        cubic(p,{3,15},{4,6.9f},{10.5f,3.8f});
        cubic(p,{9.2f,9.8f},{12.5f,17},{20.5f,15.2f});
        return {{{std::move(p)}, {}, 1.f}};
    }
    case Glyph::partly: return becoming_cloud(1.f,false);
    case Glyph::cloud: {
        auto cloud=cloud_outline();
        transform(cloud,1.f,{0,2.2f});
        return {{{std::move(cloud)}, {}, 1.f}};
    }
    case Glyph::rain:
    case Glyph::storm:
    case Glyph::snow: {
        auto cloud=cloud_outline();
        if(g==Glyph::storm) transform(cloud,.9f,{1.2f,0.f});
        Layer marks;
        if (g==Glyph::storm) {
            marks.paths={{{12,16},{9.5f,19},{13,19},{11.5f,22}}};
        } else {
            if(g==Glyph::rain) {
                for(float x:{9.f,13.1f,17.2f})
                    marks.paths.push_back({{x,17.f+drift*.48f},{x-1.3f,21.f+drift*.48f}});
            } else {
                for(const Point q: {Point{8,18},Point{13,21},Point{18,18}})
                    marks.paths.push_back({q+Point{drift*.48f,0},q+Point{.12f+drift*.48f,0}});
            }
        }
        if (g==Glyph::snow && snow_phase>=0.f && rain_strength>0.f) {
            // Shared four-flake pose: smooth entry and exit,
            // a slight sideways gust, and no movement in the cloud itself.
            struct Flake { float x, offset, sway, radius; };
            constexpr Flake flakes[]{{6.7f,.06f,1.24f,1.f},{10.7f,.61f,-1.03f,.86f},
                                     {14.6f,.33f,1.08f,1.03f},{18.6f,.81f,1.06f,.92f}};
            const auto ease=[](float x) { x=std::clamp(x,0.f,1.f); return x*x*(3.f-2.f*x); };
            marks.opacity=1.f-rain_strength;
            Scene scene{{{std::move(cloud)}, {}, 1.f},std::move(marks)};
            for (const auto& flake:flakes) {
                const float p=std::fmod(snow_phase+flake.offset,1.f);
                const float s=std::sin(p*2.f*pi);
                const Point center{flake.x+flake.sway*s+(p-.5f)*1.10f,14.85f+8.05f*(p+.043f*s)};
                scene.push_back({{{center,center}}, {}, ease(p/.21f)*ease((1.f-p)/.25f)*rain_strength,
                                 1.f,flake.radius});
            }
            return scene;
        }
        if (g!=Glyph::rain || rain_strength<=0.f)
            return {{{std::move(cloud)}, {}, 1.f},std::move(marks)};
        Scene scene{{{std::move(cloud)}, {}, 1.f},std::move(marks)};
        scene.back().opacity=1.f-rain_strength;
        // A drop travels down and left, disappearing before its phase wraps.
        // Staggering keeps the icon recognizably rain throughout the cycle.
        int i=0;
        for(float x:{9.f,13.1f,17.2f}) {
            const float p=std::fmod(rain_phase+.33f*i++,1.f);
            const float a=std::clamp(p*6.f,0.f,1.f)*std::clamp((1.f-p)*5.f,0.f,1.f);
            const float u=x+1.10f-2.55f*p, y=15.0f+5.0f*p, len=2.6f;
            scene.push_back({{{{u,y},{u-1.22f,y+len}}}, {}, a*rain_strength});
        }
        return scene;
    }
    case Glyph::fog: {
        auto cloud=cloud_outline();
        transform(cloud,.8f,{2.4f,-.5f});
        return {{{std::move(cloud),{{5,18},{19,18}},{{8,22},{16,22}}}, {}, 1.f}};
    }
    default: {
        if(auto icon=catalog_shape(g);!icon.empty())return icon;
        if(auto icon=make_nonbar_glyph(static_cast<int>(g));!icon.empty())return icon;
        Path p{{9.2f,9}};
        cubic(p,{9.4f,6.7f},{11,6},{12.5f,6});
        cubic(p,{15.3f,6},{16,8.5f},{14.2f,10});
        cubic(p,{12.6f,11.5f},{12,12},{12,14});
        return {{{arc({12,12},9,0,2*pi),std::move(p),{{12,18},{12,18}}}, {}, 1.f}};
    }
    }
}

struct Visual {
    Glyph from=Glyph::unknown,to=Glyph::unknown;
    float mix=1.f,drift=0.f,rain_phase=0.f,rain_strength=0.f,power_hover=0.f,menu_motion=0.f;
    VolumePose volume{-1.f,0.f,0.f,0.f};
    ClockDial dial{};
    float snow_phase=-1.f; // Set by the shared weather clock; negative is the static pose.
    float turn=0.f; // A gear revolution, centered on its bitmap.
    float power_charging=0.f;
    float link_motion=0.f;
};

// Shared weather layers are paired by meaning, not by draw order or
// screen position. The cloud never dims when only precipitation changes.
inline bool has_weather_cloud(Glyph g) {
    return g==Glyph::partly || g==Glyph::cloud || g==Glyph::rain ||
           g==Glyph::snow || g==Glyph::storm || g==Glyph::fog;
}

inline Scene cloud_transition(Glyph from, Scene a, Glyph to, Scene b, float t) {
    const std::size_t lhs=from==Glyph::partly?1:0, rhs=to==Glyph::partly?1:0;
    auto cloud=a[lhs].paths.front();
    const auto& target=b[rhs].paths.front();
    if(cloud.size()!=target.size()) return {};
    for(std::size_t i=0;i<cloud.size();++i) if(cloud[i].x!=target[i].x || cloud[i].y!=target[i].y)
        cloud[i]=cloud[i]+(target[i]-cloud[i])*t;
    a[lhs].paths.erase(a[lhs].paths.begin());
    b[rhs].paths.erase(b[rhs].paths.begin());
    Scene out;
    // The only masked sibling is the partly-cloudy sun. Move the mask
    // with the visible contour. Keep it behind the cloud throughout.
    for(auto* scene:{&a,&b}) for(auto& layer:*scene) if(!layer.mask.empty() && !layer.paths.empty()) {
        layer.mask=cloud;
        layer.opacity*=scene==&a?1.f-t:t;
        out.push_back(std::move(layer));
        layer.paths.clear();
    }
    out.push_back({{std::move(cloud)},{},1.f});
    for(auto* scene:{&a,&b}) for(auto& layer:*scene) if(!layer.paths.empty()) {
        layer.opacity*=scene==&a?1.f-t:t;
        out.push_back(std::move(layer));
    }
    return out;
}

inline Scene map_toggle(float t) {
    auto arrow=make_glyph(Glyph::map_expand);
    const auto angle=pi*t;
    const auto a=std::cos(angle), b=std::sin(angle);
    for(auto& path:arrow.front().paths) for(auto& p:path) {
        const auto d=p-Point{12,12};
        p={12+a*d.x-b*d.y,12+b*d.x+a*d.y};
    }
    return arrow;
}

inline Scene visibility_toggle(float t) {
    const auto interp=[&](Point a,Point b){return a+(b-a)*t;};
    const auto knee=interp({12,12},{10,17});
    const auto left=interp({6,12},{5,12}), right=interp({18,12},{19,7});
    return {{{{left,knee,right}},{},1.f},{{{interp({12,6},{10,17}),interp({12,18},{10,17})}},{},1.f-t}};
}

inline Scene settings_gear_pose(float turn) {
    Layer gear{{{{10,3},{14,3},{14.6f,5.6f},{16.6f,6.5f},{19,5.4f},{21,9},
                  {19,10.8f},{19,13.2f},{21,15},{19,18.6f},{16.6f,17.5f},
                  {14.6f,18.4f},{14,21},{10,21},{9.4f,18.4f},{7.4f,17.5f},
                  {5,18.6f},{3,15},{5,13.2f},{5,10.8f},{3,9},{5,5.4f},
                  {7.4f,6.5f},{9.4f,5.6f},{10,3}},
                arc({12,12},3.f,0.f,2.f*pi)}};
    const auto angle=2.f*pi*(turn-std::floor(turn));
    const auto c=std::cos(angle), s=std::sin(angle);
    for(auto& path:gear.paths) for(auto& p:path) {
        const auto d=p-Point{12,12};
        p={12+c*d.x-s*d.y,12+s*d.x+c*d.y};
    }
    return {std::move(gear)};
}

inline Scene compose(Visual v) {
    if(v.volume[0]>=0.f && is_volume(v.to)) return speaker_pose(v.volume);
    if(v.dial.hour>=0.f && v.dial.minute>=0.f) {
        if(v.from==Glyph::clock && v.to==Glyph::calendar) return clock_pose(std::clamp(v.mix,0.f,1.f),v.dial);
        if(v.from==Glyph::calendar && v.to==Glyph::clock) return clock_pose(1.f-std::clamp(v.mix,0.f,1.f),v.dial);
        if(v.to==Glyph::clock && v.from==Glyph::clock) return clock_pose(0.f,v.dial);
    }
    const auto scene = [&](Glyph icon) {
        if(icon==Glyph::settings_gear) return settings_gear_pose(v.turn);
        if(icon==Glyph::external_link) return external_link_pose(v.link_motion);
        if(icon==Glyph::power) return power_morph(v.power_hover,v.power_charging);
        return make_glyph(icon,v.drift,v.rain_phase,v.rain_strength,v.power_hover,v.menu_motion,v.snow_phase); };
    if(v.mix>=1.f || v.from==v.to) return scene(v.to);
    if(v.mix<=0.f) return scene(v.from);
    if(is_volume(v.from) && is_volume(v.to)) {
        auto from=volume_pose(v.from);
        const auto to=volume_pose(v.to);
        for(std::size_t n=0;n<from.size();++n)from[n]=std::lerp(from[n],to[n],v.mix);
        return speaker_pose(from);
    }
    const auto clouds=[](Glyph g) { return g==Glyph::partly || g==Glyph::cloud; };
    if(v.from==Glyph::sun && clouds(v.to)) return becoming_cloud(v.mix,v.to==Glyph::cloud);
    if(v.to==Glyph::sun && clouds(v.from)) return becoming_cloud(1.f-v.mix,v.from==Glyph::cloud);
    if(has_weather_cloud(v.from) && has_weather_cloud(v.to))
        if(auto paired=cloud_transition(v.from,scene(v.from),v.to,scene(v.to),v.mix);!paired.empty())return paired;
    if(v.from==Glyph::map_expand && v.to==Glyph::map_shrink) return map_toggle(v.mix);
    if(v.to==Glyph::map_expand && v.from==Glyph::map_shrink) return map_toggle(1.f-v.mix);
    if(v.from==Glyph::add && v.to==Glyph::check) return visibility_toggle(v.mix);
    if(v.to==Glyph::add && v.from==Glyph::check) return visibility_toggle(1.f-v.mix);
    if(v.from==Glyph::transport_play && v.to==Glyph::transport_pause) return transport_pose(v.mix);
    if(v.to==Glyph::transport_play && v.from==Glyph::transport_pause) return transport_pose(1.f-v.mix);
    if(v.from==Glyph::clock && v.to==Glyph::calendar) return clock_pose(v.mix);
    if(v.to==Glyph::clock && v.from==Glyph::calendar) return clock_pose(1.f-v.mix);
    if(auto paired=catalog_morph(v.from,v.to,v.mix);!paired.empty())return paired;
    auto out=scene(v.from), next=scene(v.to);
    for(auto& layer:out) layer.opacity*=1.f-v.mix;
    for(auto& layer:next) { layer.opacity*=v.mix; out.push_back(std::move(layer)); }
    return out;
}

inline float distance(Point p, Point a, Point b) {
    const auto v=b-a, w=p-a;
    const auto len=dot(v,v);
    const auto d=w-v*(len>0?std::clamp(dot(w,v)/len,0.f,1.f):0.f);
    return std::sqrt(dot(d,d));
}

inline float mask_coverage(Point p, const Path& contour,float aa,float radius) {
    bool inside=false;
    float nearest=100.f;
    for (std::size_t i=1;i<contour.size();++i) {
        const auto a=contour[i-1], b=contour[i];
        nearest=std::min(nearest,distance(p,a,b));
        if((a.y>p.y)!=(b.y>p.y) && p.x<(b.x-a.x)*(p.y-a.y)/(b.y-a.y)+a.x)
            inside=!inside;
    }
    return inside?1.f:std::clamp((radius+aa-nearest)/(2*aa),0.f,1.f);
}

inline std::vector<std::uint32_t> paint(Visual visual, unsigned pixels) {
    pixels=std::clamp(pixels,1u,(power_menu_glyph(visual.from)||power_menu_glyph(visual.to))?224u:144u);
    std::vector<std::uint32_t> rgba(pixels*pixels,0x00ffffffu);
    const float scale=float(pixels)/24.f;
    const float aa=.6f/scale;
    for(const auto& layer:compose(visual)) {
        if (layer.opacity<=0.f) continue;
        const float stroke=layer.stroke_scale;
        for(const auto& p:layer.paths) for(std::size_t i=1;i<p.size();++i) {
            const Point a=p[i-1],b=p[i];
            const auto low = [&](float x,float y){return std::max(0,int(std::floor((std::min(x,y)-stroke-aa)*scale)));};
            const auto high = [&](float x,float y){return std::min(int(pixels),int(std::ceil((std::max(x,y)+stroke+aa)*scale)));};
            for(int y=low(a.y,b.y);y<high(a.y,b.y);++y) for(int x=low(a.x,b.x);x<high(a.x,b.x);++x) {
                const Point point{(float(x)+.5f)/scale,(float(y)+.5f)/scale};
                float coverage=std::clamp((stroke+aa-distance(point,a,b))/(2*aa),0.f,1.f);
                if (coverage<=0.f) continue;
                if(!layer.mask.empty()) coverage*=1.f-layer.mask_opacity*mask_coverage(point,layer.mask,aa,layer.mask_radius);
                auto& pixel=rgba[std::size_t(y)*pixels+x];
                const auto alpha=std::uint32_t(std::lround(255*coverage*layer.opacity));
                pixel=std::max(pixel,0x00ffffffu | (alpha<<24));
            }
        }
    }
    return rgba;
}
} // namespace JES::dycon
