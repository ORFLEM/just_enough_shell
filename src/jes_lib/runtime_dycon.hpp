#pragma once
#include "dycon/widget.hpp"
#include "jes_lib/dycon_preview.hpp"
#include "dycon/catalog.hpp"
#include "jes_lib/runtime_spectralium.hpp"
#include <array>
#include <string_view>

namespace JES::plugin_dycon {
using dycon::Glyph;
using Name = dycon::CatalogIcon;
inline constexpr auto& names=dycon::catalog;
constexpr Glyph lookup(std::string_view name) { return dycon::catalog_glyph(name); }

struct Runtime {
    using Props=RuntimeSpectralium;
    static vw::Widget draw(vw::Ui& ui, const facet::Value& v,dycon::Visual visual) {
        return dycon::draw(ui,visual,Props::num(v["size"],18.f,8.f,96.f),
            spectralium::text_color(Props::color(v["color"],"accent")),Props::place(v),false);
    }
    template<class Registry>
    static void attach(Registry& plugin,const std::string& prefix) {
        attach_preview(plugin,prefix);
        plugin.component("JES.dycon.Icon",[](vw::Ui& ui,const facet::Value& v,const facet::Children&) {
            const auto to=lookup(Props::str(v["name"],"app"));
            const auto previous=Props::str(v["previous"]);
            const auto from=previous.empty()?to:lookup(previous);
            const auto progress=dycon::transition_duration(1.,theme.animations)<=0.?1.f:Props::num(v["progress"],1.f,0.f,1.f);
            dycon::ClockDial dial;
            if(from==Glyph::clock || to==Glyph::clock)
                dial=dycon::clock_dial(Props::str(v["time"]));
            return draw(ui,v,{.from=from,.to=to,.mix=progress,.dial=dial,
                .link_motion=to==Glyph::external_link?Props::num(v["motion"],0.f,0.f,1.f):0.f});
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
