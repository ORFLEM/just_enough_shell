#pragma once
#include "dycon/widget.hpp"
#include "jes_lib/runtime_spectralium.hpp"
#include <array>
#include <string_view>

namespace JES::plugin_dycon {
using dycon::Glyph;
using Name = std::pair<std::string_view,Glyph>;

// Stable Facet names. The private numeric IDs used by the shell are not API.
inline constexpr std::array names{
    Name{"app",Glyph::app_fallback}, Name{"user",Glyph::user}, Name{"plug",Glyph::plug},
    Name{"search",Glyph::search}, Name{"clipboard",Glyph::clipboard}, Name{"keyboard",Glyph::keyboard},
    Name{"wallpaper",Glyph::wallpaper}, Name{"image",Glyph::image}, Name{"film",Glyph::film},
    Name{"shader",Glyph::shader}, Name{"close",Glyph::close}, Name{"refresh",Glyph::refresh},
    Name{"add",Glyph::add}, Name{"remove",Glyph::remove}, Name{"check",Glyph::check},
    Name{"selected-dot",Glyph::selected_dot}, Name{"map-expand",Glyph::map_expand},
    Name{"map-shrink",Glyph::map_shrink}, Name{"map-center",Glyph::map_center},
    Name{"clock",Glyph::clock}, Name{"calendar",Glyph::calendar},
    Name{"play",Glyph::transport_play}, Name{"pause",Glyph::transport_pause},
    Name{"power",Glyph::power}, Name{"shutdown",Glyph::menu_shutdown}, Name{"restart",Glyph::menu_restart},
    Name{"logout",Glyph::menu_logout}, Name{"sleep",Glyph::menu_sleep}, Name{"lock",Glyph::menu_lock},
    Name{"sun",Glyph::sun}, Name{"moon",Glyph::moon}, Name{"partly-cloudy",Glyph::partly},
    Name{"cloud",Glyph::cloud}, Name{"rain",Glyph::rain}, Name{"storm",Glyph::storm},
    Name{"snow",Glyph::snow}, Name{"fog",Glyph::fog},
    Name{"volume-mute",Glyph::volume_mute}, Name{"volume-quiet",Glyph::volume_quiet},
    Name{"volume-low",Glyph::volume_low}, Name{"volume-medium",Glyph::volume_medium},
    Name{"volume-high",Glyph::volume_high}
};
constexpr Glyph lookup(std::string_view name) {
    for(const auto& [key,glyph]:names) if(key==name) return glyph;
    return Glyph::app_fallback;
}

struct Runtime {
    using Props=RuntimeSpectralium;
    static vw::Widget draw(vw::Ui& ui, const facet::Value& v,dycon::Visual visual) {
        return dycon::draw(ui,visual,Props::num(v["size"],18.f,8.f,96.f),
            spectralium::text_color(Props::color(v["color"],"accent")),Props::place(v));
    }
    static void attach(facet::Plugin& plugin,const std::string& prefix) {
        plugin.component("JES.dycon.Icon",[](vw::Ui& ui,const facet::Value& v,const facet::Children&) {
            const auto to=lookup(Props::str(v["name"],"app"));
            const auto previous=Props::str(v["previous"]);
            const auto from=previous.empty()?to:lookup(previous);
            const auto progress=dycon::transition_duration(1.,theme.animations)<=0.?1.f:Props::num(v["progress"],1.f,0.f,1.f);
            dycon::ClockDial dial;
            if(from==Glyph::clock || to==Glyph::clock)
                dial=dycon::clock_dial(Props::str(v["time"]));
            return draw(ui,v,{.from=from,.to=to,.mix=progress,.dial=dial});
        });
        plugin.component("JES.dycon.Volume",[prefix](vw::Ui& ui,const facet::Value& v,const facet::Children&) {
            const auto level=static_cast<int>(Props::num(v["level"],0.f,0.f,150.f));
            const auto glyph=dycon::volume_glyph(Props::flag(v["muted"])?-1:level);
            const auto tag=Props::str(v["tag"]);
            auto visual=dycon::Visual{.from=glyph,.to=glyph};
            if(dycon::transition_duration(1.,theme.animations)>0. && !tag.empty() && tag.size()<=80) {
                // A plugin cannot retarget another tile or the bar's volume.
                const auto slot="jes.plugin.dycon."+prefix+tag+"@"+std::string(vw::current_output().name);
                visual=dycon::volume_visual(slot,glyph);
            }
            return draw(ui,v,visual);
        });
    }
};
}
