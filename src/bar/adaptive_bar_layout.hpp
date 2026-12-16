#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <vector>

namespace JES::adaptive_bar {
struct Cell {
    float x=0, w=0;
    explicit operator bool() const { return w>0; }
    float right() const { return x+w; }
};
inline constexpr std::size_t cava_min_bars = 5;
inline constexpr float cava_pitch_min = 4.f, cava_pad = 4.f;
inline constexpr float cava_min_width = cava_pitch_min * cava_min_bars + cava_pad;

inline float bar_width(float surface, float inset, float minibar, float cut=0.f) {
    const auto full=std::max(1.f,surface-2.f*std::max(0.f,inset)-std::max(0.f,cut));
    return minibar>0.f?std::min(full,std::max(240.f,minibar)):full;
}

// A corner popup touches the bar only if its visible horizontal span reaches
// the centered bar. The transparent layer-surface lane is not the popup width.
inline float popup_edge_offset(float screen, float bar, float popup,
                               float gap, float bar_height) {
    const auto clearance=std::max(0.f,(screen-bar)*.5f-gap);
    return gap+(popup>clearance?bar_height:0.f);
}

// Closed air gaps in the raster are contact, not a phase of a timer.
inline bool touches_bar(float clearance,float visible,float gap) {
    return visible>0.01f&&clearance<=0.01f&&(gap>0.01f||clearance<-.01f);
}
inline float restore_corner(double elapsed,double duration) {
    if(duration<=0.)return 0.f;
    const auto t=std::clamp(elapsed/duration,0.,1.);
    return float(1.-t*t*(3.-2.*t));
}

struct PixelBands {
    int pixels=0, gap=0, ink=0;
    float scale=1.f;
    float size(int i,int n) const {
        return float((i+1)*ink/n-i*ink/n)/scale;
    }
};
inline PixelBands pixel_bands(float extent,int n,float ideal_gap,float scale) {
    scale=std::max(.5f,scale);
    const int pixels=std::max(n,int(std::lround(extent*scale)));
    const int gap=n>1?std::clamp(int(std::lround(ideal_gap*scale)),0,(pixels-n)/(n-1)):0;
    return {pixels,gap,pixels-gap*(n-1),scale};
}

struct Input {
    float width=0, pad=4, gap=4, clock=0, weather=0;
    float launcher=0, avatar=0, wallpaper=0, jwindow=0, title=0;
    std::array<float,5> coordinates{}; // full, integer + zoom, integer, compact, hidden
    std::vector<float> workspaces;
    std::array<float,4> power{}; // full, tight, compact, icon
    float volume=0, volume_icon=0, keyboard=0;
    float player=0, player_min=0, player_icon=0, cava=0;
    std::vector<float> widgets;
    float arrow=0, widget_min=0;
};
struct Layout {
    Cell launch, wallpaper, jwindow, coordinates, title, weather, clock, cava, player, volume, keyboard, power, wheel;
    std::vector<Cell> workspaces, widgets;
    int coordinate_mode=4, power_mode=3;
    float gap=0, arrow=0, workspace_room=0;
    bool show_name=false, volume_full=false, compact_widget=false;
};

inline Layout solve(const Input& i) {
    Layout p;
    const float w=std::max(0.f,i.width);
    const float pad=std::min(i.pad,w*.1f);
    if(w <= 2*pad) return p;
    const float mid=w*.5f;
    const float max_center=std::max(0.f,w-2*pad);
    const float clock=std::min(i.clock,max_center*.58f);
    p.clock={mid-clock*.5f,clock};
    // Keep the clock anchored before allocating either outside lane.
    const float gap_i=std::max(0.f,i.gap);
    p.weather.w=std::min(i.weather,std::max(0.f,p.clock.x-pad-gap_i)*.58f);
    p.weather.x=p.clock.x-gap_i-p.weather.w;
    const float left_limit=(p.weather ? p.weather.x : p.clock.x);
    const float right_limit=p.clock.right();
    const float left_budget=std::max(0.f,left_limit-pad);
    const float right_budget=std::max(0.f,w-pad-right_limit);
    p.gap=gap_i;
    if(left_budget < i.avatar+i.wallpaper+3*gap_i+35 ||
       right_budget < i.power[2]+i.volume_icon+i.player_icon+4*gap_i)
        p.gap=std::min(2.f,gap_i);
    const float g=p.gap;
    float l=pad, r=w-pad;
    const float L=std::max(l,left_limit-g), R=std::min(r,right_limit+g);
    const auto left=[&](float v) -> Cell {
        const auto room=std::max(0.f,L-l);
        if(v<=0 || room+0.01f<v) return {};
        Cell c{l,v};l+=v+g;return c;
    };
    const auto right=[&](float v) -> Cell {
        const auto room=std::max(0.f,r-R);
        if(v<=0 || room+0.01f<v) return {};
        Cell c{r-v,v};r-=v+g;return c;
    };
    // First fit mandatory actions; their expanded forms are discretionary.
    float reserve_right=i.player_min+i.volume_icon+i.keyboard+3*g;
    if(r-R < i.power[2]+reserve_right)
        reserve_right=i.player_icon+i.volume_icon+2*g;
    for(int k=0;k<4;++k) {
        if(i.power[k]<=0) continue;
        if((r-R)+.01f>=i.power[k]+reserve_right || k==3) {
            p.power=right(i.power[k]);p.power_mode=k;break;
        }
    }
    const auto has_room=[&](float width){return r-R+.01f>=width;};
    if(has_room(i.keyboard+i.player_min+i.volume_icon+2*g)) p.keyboard=right(i.keyboard);
    if(has_room(i.volume+i.player_min+g)) {
        p.volume=right(i.volume);p.volume_full=bool(p.volume);
    } else if(has_room(i.volume_icon+i.player_icon+g)) p.volume=right(i.volume_icon);
    const float mediaRoom=std::max(0.f,r-R);
    const float mediaCap=std::min(i.player,std::max(i.player_min,mediaRoom*.72f));
    const auto playerWidth=std::min(mediaRoom,mediaCap);
    if(playerWidth>=i.player_icon) p.player=right(playerWidth);
    const float spare=std::min(i.cava,std::max(0.f,r-R));
    if(p.player && spare>=cava_min_width) p.cava=right(spare);

    const float shortcut=i.jwindow>0 ? i.jwindow+g : 0.f;
    const float small_title=i.title>0 ? std::min(i.title,72.f) : 0;
    const float title_floor=i.title>0 ? std::min(i.title,40.f) : 0;
    // At the floor a useful carousel glyph and the launcher are better than
    // an unreadable title; leave the title absent rather than overlapping.
    const float useful_title=left_budget>=i.avatar+i.wallpaper+shortcut+small_title+55.f+4*g
        ? small_title : 0;
    p.show_name=left_budget>=i.launcher+i.wallpaper+shortcut+i.coordinates.front()+useful_title
        +(i.widgets.empty()?0.f:std::max(60.f,i.widget_min+i.arrow*2))+5*g;
    p.launch=left(p.show_name?i.launcher:i.avatar);
    p.wallpaper=left(i.wallpaper);
    const float min_nav = !i.workspaces.empty() ? i.workspaces.front()+g
        : i.coordinates[3]>0 ? i.coordinates[3]+g : 0.f;
    if((p.wallpaper || (i.wallpaper<=0 && p.launch)) && i.jwindow>0 && L-l+.01f>=i.jwindow+g+min_nav) p.jwindow=left(i.jwindow);
    const float title_reserve=useful_title && useful_title+g<=L-l?useful_title+g:0;
    const float wheel_reserve=i.widgets.empty()?0.f:i.arrow*2+i.widget_min+g;
    auto spare_fixed=[&](float v, float extra) {return v<=std::max(0.f,L-l-extra)+.01f;};
    for (int k=0;k<4;++k) {
        if(i.coordinates[k]<=0) continue;
        const float extra=title_reserve+(k<3?wheel_reserve:0);
        if(spare_fixed(i.coordinates[k],extra)) {p.coordinates=left(i.coordinates[k]);p.coordinate_mode=k;break;}
    }
    // Workspace navigation takes priority over optional titles/widgets.
    p.workspace_room=std::max(0.f,L-l);
    for(float ws : i.workspaces) {
        if(!spare_fixed(ws,0.f)) break;
        p.workspaces.push_back(left(ws));
    }
    const float desired_title=std::min(i.title,std::max(useful_title,w*.10f));
    const float remaining=std::max(0.f,L-l);
    const std::size_t visible_cap=w<965.f?1:w<1450.f?2:3;
    float reserve=title_reserve>0 ? std::min(desired_title+g,remaining) : 0;
    if(reserve>0 && !i.widgets.empty()) {
        // Preserve the title floor, not the optional tail of a long title.
        // Spend its extra space on the most widgets that actually fit.
        const float minimum_wheel=i.arrow*2+i.widget_min;
        if(remaining>=title_reserve+minimum_wheel){
            float target=minimum_wheel, cumulative=i.arrow*2;
            for(std::size_t n=0;n<std::min(visible_cap,i.widgets.size());++n){
                cumulative+=i.widgets[n]+(n?std::min(3.f,g):0);
                if(cumulative+title_reserve>remaining)break;
                target=cumulative;
            }
            reserve=std::min(reserve,remaining-target);
        }
    }
    const float wheel_room=std::max(0.f,remaining-reserve);
    if(!i.widgets.empty() && wheel_room>=i.arrow*2+i.widget_min) {
        const auto start=l;
        p.arrow=i.arrow;
        l+=p.arrow;
        const auto end=start+wheel_room-p.arrow;
        const float tile_gap=std::min(3.f,g);
        for(std::size_t n=0;n<i.widgets.size() && n<visible_cap;++n) {
            const float lead=n==0?0:tile_gap;
            const float fit=end-l-lead;
            if(fit+.01f>=i.widgets[n]) {
                l+=lead;
                p.widgets.push_back({l,i.widgets[n]});l+=i.widgets[n];
            } else if(n==0 && fit>=i.widget_min) {
                p.compact_widget=true;p.widgets.push_back({l,i.widget_min});l+=i.widget_min;
                break;
            } else break;
        }
        if(!p.widgets.empty()) {l+=p.arrow;p.wheel={start,l-start};l+=g;}
        else l=start;
    }
    const auto final_title=std::min(i.title,std::max(0.f,L-l));
    if(final_title>=title_floor && final_title>0 && (reserve>0 || !p.wheel))
        p.title=left(final_title);
    return p;
}
} // namespace JES::adaptive_bar
