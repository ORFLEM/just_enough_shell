#include "dycon/widget.hpp"
#include "dycon/animation_options.hpp"
#include "dycon/motion.hpp"
#include "jes_theme.hpp"

#include <array>
#include <deque>
#include <iterator>
#include <memory>
#include <unordered_map>

namespace JES::dycon {

namespace {

ClockDial animate_clock(const std::string& slot,std::string_view time) {
    const auto stop=clock_dial(time);
    if(stop.hour<0.f) return {};
    static thread_local std::unordered_map<std::string,ClockDial> targets;
    auto& target=targets.try_emplace(slot,stop).first->second;
    if(targets.size()>32) { targets.clear(); return stop; }
    target={clock_nearest(target.hour,stop.hour),clock_nearest(target.minute,stop.minute)};
    const auto hand=[&](const char* suffix,float value) {
        const auto phase=static_cast<float>(vw::animate(slot+suffix,value,
            {.duration=transition_duration(.22,JES::theme.animations),.easing=vw::Easing::in_out_cubic}));
        return std::fmod(std::fmod(phase,12.f)+12.f,12.f);
    };
    return {hand(".hour",target.hour),hand(".minute",target.minute)};
}

std::string icon_slot(std::string_view name) {
    return "jes.dycon."+std::string(vw::current_output().name)+"."+std::string(name);
}

float state_progress(const std::string& slot,bool active,double duration) {
    return static_cast<float>(vw::animate(icon_slot(slot),active?1.0:0.0,
        {.duration=transition_duration(duration,theme.animations),
         .easing=vw::Easing::in_out_cubic,.min=0.0,.max=1.0}));
}
}

Visual current_weather_visual(Glyph target) {
    static thread_local WeatherTransition current;
    auto visual=current.sample(target,transition_duration(1.,theme.animations)>0.f,vw::animation_time());
    if(visual.mix<1.f) vw::request_animation_continuation();
    return visual;
}

Visual clock_visual(bool date,std::string_view time) {
    return {.from=Glyph::clock,.to=Glyph::calendar,
        .mix=state_progress("clock.state",date,clock_recipe::duration),
        .dial=animate_clock(icon_slot("clock.dial"),time)};
}

Visual transport_visual(bool playing) {
    return {.from=Glyph::transport_play,.to=Glyph::transport_pause,
        .mix=state_progress("transport",playing,transport_recipe::duration)};
}

Visual toggle_visual(const std::string& slot,Glyph from,Glyph to,bool active) {
    const double duration=from==Glyph::search?.14:from==Glyph::add?.16:.18;
    return {.from=from,.to=to,.mix=static_cast<float>(vw::animate(icon_slot(slot),active?1.:0.,
        {.duration=transition_duration(duration,theme.animations)}))};
}

Visual power_visual(const std::string& slot,float hover,bool charging) {
    return {.from=Glyph::power,.to=Glyph::power,.power_hover=hover,
        .power_charging=static_cast<float>(vw::animate(icon_slot(slot)+".charge",charging?1.:0.,
            {.duration=transition_duration(.18,theme.animations),.min=0.0,.max=1.0}))};
}

Visual menu_visual(Glyph target,const std::string& slot,bool selected) {
    const double duration=animation_options.animated?.20f*std::max(0.f,theme.animations):0.;
    return {.from=target,.to=target,.menu_motion=static_cast<float>(vw::animate(
        icon_slot(slot),selected?1.:0.,{.duration=duration}))};
}

void GearSpin::hover(bool inside) {
    if(inside && !inside_) start_next_frame_=true;
    inside_=inside;
}

Visual GearSpin::visual() {
    const auto now=vw::animation_time();
    if(inside_ && start_next_frame_) {
        started_=now;
        start_next_frame_=false;
    }
    if(!animation_options.animated || theme.animations<=0.f) started_.reset();
    const float turn=started_?std::clamp(std::chrono::duration<float>(now-*started_).count(),0.f,1.f):1.f;
    if(turn<1.f) vw::request_animation_continuation();
    return {.from=Glyph::settings_gear,.to=Glyph::settings_gear,.turn=turn};
}

Visual volume_visual(const std::string& slot, Glyph target) {
    auto pose=volume_pose(target);
    constexpr std::array<const char*,4> layers{".mute",".wave1",".wave2",".wave3"};
    for(std::size_t i=0;i<pose.size();++i)
        pose[i]=static_cast<float>(vw::animate(icon_slot(slot)+layers[i],pose[i],
            {.duration=transition_duration(volume_recipe::duration,JES::theme.animations),
             .easing=vw::Easing::in_out_cubic,.min=0.0,.max=1.0}));
    // Fixed identity: cache is keyed by the visible pose, not the current target.
    return {.from=Glyph::volume_mute,.to=Glyph::volume_mute,.volume=pose};
}

vw::Widget draw(vw::Ui& ui, Visual v, float size, const vw::Color& color, vw::Placement place, bool animate_weather) {
    const bool animated=animation_options.animated && theme.animations>0.f;
    if(weather_loop(v,animated && animate_weather && size>0.f,
                    std::chrono::duration<double>(vw::animation_time().time_since_epoch()).count()))
        vw::request_animation_continuation();
    // At rest every icon reuses a saved image; only popup motion produces
    // new small rasters. Cap the cache so theme/scale changes cannot grow it.
    const bool menu=power_menu_glyph(v.from)||power_menu_glyph(v.to);
    if(!animated) {
        v.turn=0.f;
        if(menu) v.menu_motion=0.f;
    }
    const auto pixels=static_cast<unsigned>(menu
        ? std::clamp(std::ceil(size/4.f)*4.f,20.f,224.f)
        : std::clamp(std::ceil(size*2.f),16.f,144.f));
    if(v.mix>=1.f) v.from=v.to;
    const int mix=std::lround(24.f*std::clamp(v.mix,0.f,1.f));
    const int drift=std::lround(12.f*std::clamp(v.drift,-1.f,1.f));
    const bool is_rain=v.from==Glyph::rain || v.to==Glyph::rain;
    const bool is_snow=(v.from==Glyph::snow||v.to==Glyph::snow)&&v.snow_phase>=0.f;
    const int strength=(is_rain||is_snow)?std::lround(12.f*std::clamp(v.rain_strength,0.f,1.f)):0;
    const int phase=is_rain&&strength?std::lround(28.f*std::clamp(v.rain_phase,0.f,1.f))%28:0;
    constexpr int snow_frames=60;
    const int snow=is_snow&&strength?std::lround(snow_frames*std::clamp(v.snow_phase,0.f,1.f))%snow_frames:-1;
    const int drift_key=(is_rain||is_snow)&&strength?0:drift;
    const bool is_power=v.from==Glyph::power || v.to==Glyph::power;
    const int power=is_power?std::lround(48.f*std::clamp(v.power_hover,0.f,1.f)):0;
    const int menu_motion=menu?std::lround(32.f*std::clamp(v.menu_motion,0.f,1.f)):0;
    std::array<int,4> levels{-1,0,0,0};
    if(v.volume[0]>=0.f) for(std::size_t i=0;i<levels.size();++i)
        levels[i]=std::lround(24.f*std::clamp(v.volume[i],0.f,1.f));
    const bool live_clock=(v.from==Glyph::clock||v.to==Glyph::clock)&&v.dial.hour>=0.f&&v.dial.minute>=0.f;
    const int hour=live_clock?std::lround(8.f*v.dial.hour)%96:-8;
    const int minute=live_clock?std::lround(8.f*v.dial.minute)%96:-8;
    constexpr int turn_frames=64;
    const bool gear=v.to==Glyph::settings_gear;
    const int turn=gear?std::lround(turn_frames*std::clamp(v.turn,0.f,1.f))%turn_frames:0;
    const int charging=is_power?std::lround(24.f*std::clamp(v.power_charging,0.f,1.f)):0;
    constexpr int link_frames=24;
    const int link=animated && (v.from==Glyph::external_link || v.to==Glyph::external_link)
        ?std::lround(link_frames*std::clamp(v.link_motion,0.f,1.f)):0;
    const std::array<int,19> key{static_cast<int>(pixels),static_cast<int>(v.from),static_cast<int>(v.to),mix,drift_key,phase,strength,power,menu_motion,levels[0],levels[1],levels[2],levels[3],hour,minute,snow,turn,charging,link};
    struct Entry { decltype(key) id; vw::Bitmap bitmap; };
    static thread_local std::deque<Entry> usual_cache, menu_endpoints, menu_motion_cache, gear_cache;
    const bool endpoint=menu_motion==0||menu_motion==32;
    auto& cache=gear?gear_cache:menu?(endpoint?menu_endpoints:menu_motion_cache):usual_cache;
    // Keep five stable states available during movement, without pushing
    // normal bar/weather glyphs out of their small-raster cache.
    const std::size_t cache_limit=gear?64u:menu?(endpoint?12u:24u):120u;
    auto it=std::find_if(cache.begin(),cache.end(),[&](const Entry& e){return e.id==key;});
    if(it==cache.end()) {
        auto rgba=std::make_shared<std::vector<std::uint32_t>>(paint({v.from,v.to,float(mix)/24,float(drift_key)/12,float(phase)/28,float(strength)/12,float(power)/48,float(menu_motion)/32,
            {float(levels[0])/24,float(levels[1])/24,float(levels[2])/24,float(levels[3])/24},{float(hour)/8,float(minute)/8},snow<0?-1.f:float(snow)/snow_frames,float(turn)/turn_frames,float(charging)/24,float(link)/link_frames},pixels));
        if(cache.size()>=cache_limit) cache.pop_front();
        cache.push_back({key,{.width=pixels,.height=pixels,.rgba=std::move(rgba)}});
        it=std::prev(cache.end());
    }
    return ui.image({.bitmap=it->bitmap,.width=size,.height=size,.tint=color,
                     .prepared_bitmap=true,.place=place});
}
} // namespace JES::dycon
