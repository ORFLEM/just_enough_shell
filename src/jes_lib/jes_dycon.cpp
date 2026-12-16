#include "dycon/widget.hpp"
#include "jes_components.hpp"

#include <array>
#include <deque>
#include <iterator>
#include <memory>
#include <unordered_map>

namespace JES::dycon {

ClockDial animate_clock(const std::string& slot,std::string_view time) {
    const auto stop=clock_dial(time);
    if(stop.hour<0.f) return {};
    static thread_local std::unordered_map<std::string,ClockDial> targets;
    auto& target=targets.try_emplace(slot,stop).first->second;
    if(targets.size()>32) { targets.clear(); return stop; }
    target={clock_nearest(target.hour,stop.hour),clock_nearest(target.minute,stop.minute)};
    const auto hand=[&](const char* suffix,float value) {
        const auto phase=static_cast<float>(vw::animate(slot+suffix,value,
            {.duration=.22*JES::theme.animations,.easing=vw::Easing::in_out_cubic}));
        return std::fmod(std::fmod(phase,12.f)+12.f,12.f);
    };
    return {hand(".hour",target.hour),hand(".minute",target.minute)};
}

Visual volume_visual(const std::string& slot, Glyph target) {
    auto pose=volume_pose(target);
    constexpr std::array<const char*,4> layers{".mute",".wave1",".wave2",".wave3"};
    for(std::size_t i=0;i<pose.size();++i)
        pose[i]=static_cast<float>(vw::animate(slot+layers[i],pose[i],
            {.duration=volume_recipe::duration*JES::theme.animations,
             .easing=vw::Easing::in_out_cubic,.min=0.0,.max=1.0}));
    // Fixed identity: cache is keyed by the visible pose, not the current target.
    return {.from=Glyph::volume_mute,.to=Glyph::volume_mute,.volume=pose};
}

vw::Widget draw(vw::Ui& ui, Visual v, float size, const vw::Color& color, vw::Placement place) {
    // At rest every icon reuses a saved image; only popup motion produces
    // new small rasters. Cap the cache so theme/scale changes cannot grow it.
    const bool menu=power_menu_glyph(v.from)||power_menu_glyph(v.to);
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
    const std::array<int,16> key{static_cast<int>(pixels),static_cast<int>(v.from),static_cast<int>(v.to),mix,drift_key,phase,strength,power,menu_motion,levels[0],levels[1],levels[2],levels[3],hour,minute,snow};
    struct Entry { decltype(key) id; vw::Bitmap bitmap; };
    static thread_local std::deque<Entry> usual_cache, menu_endpoints, menu_motion_cache;
    const bool endpoint=menu_motion==0||menu_motion==32;
    auto& cache=menu?(endpoint?menu_endpoints:menu_motion_cache):usual_cache;
    // Keep five stable states available during movement, without pushing
    // normal bar/weather glyphs out of their small-raster cache.
    const std::size_t cache_limit=menu?(endpoint?12u:24u):120u;
    auto it=std::find_if(cache.begin(),cache.end(),[&](const Entry& e){return e.id==key;});
    if(it==cache.end()) {
        auto rgba=std::make_shared<std::vector<std::uint32_t>>(paint({v.from,v.to,float(mix)/24,float(drift_key)/12,float(phase)/28,float(strength)/12,float(power)/48,float(menu_motion)/32,
            {float(levels[0])/24,float(levels[1])/24,float(levels[2])/24,float(levels[3])/24},{float(hour)/8,float(minute)/8},snow<0?-1.f:float(snow)/snow_frames},pixels));
        if(cache.size()>=cache_limit) cache.pop_front();
        cache.push_back({key,{.width=pixels,.height=pixels,.rgba=std::move(rgba)}});
        it=std::prev(cache.end());
    }
    return ui.image({.bitmap=it->bitmap,.width=size,.height=size,.tint=color,
                     .prepared_bitmap=true,.place=place});
}
} // namespace JES::dycon

namespace JES::spectralium {

vw::Widget DyconIcon(vw::Ui& ui, const DyconIconProps& props) {
    const auto icon=[](float v) {
        return v>=0.f && v<static_cast<int>(dycon::Glyph::count)
            ? static_cast<dycon::Glyph>(static_cast<int>(v)) : dycon::Glyph::unknown;
    };
    const auto target=icon(props.kind);
    if(dycon::is_volume(target) && !props.volumeSlot.empty() && props.previous<0.f)
        return dycon::draw(ui,dycon::volume_visual(props.volumeSlot,target),
                           std::clamp(props.size,1.f,112.f),text_color(props.color),props.place);
    const bool menu=dycon::power_menu_glyph(target);
    const auto ink=text_color(props.color);
    const auto dial=props.clockTime.empty()?dycon::ClockDial{}:
        dycon::animate_clock("bar.horizontal.dial."+std::string(vw::current_output().name),props.clockTime);
    return dycon::draw(ui,{props.previous<0.f?target:icon(props.previous),target,props.progress,props.drift,
                         props.rainPhase,props.rainStrength,button_hover_amount(props.hoverButton),props.menuMotion,{-1.f,0.f,0.f,0.f},dial,props.snowPhase},
                       std::clamp(props.size,1.f,menu?250.f:112.f),ink,props.place);
}
} // namespace JES::spectralium
