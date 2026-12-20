#pragma once
#include "dycon/animation_options.hpp"
#include "dycon/catalog.hpp"
#include "dycon/widget.hpp"
#include "jes_lib/runtime_spectralium.hpp"

#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>

namespace JES::plugin_dycon {
struct IconPreviewState {
    bool selected=false;
    bool inside=false;
    bool clicked=false;
    bool replay_pending=false;
    std::optional<std::chrono::steady_clock::time_point> replay_started;
    float replay_from=0.f;
    float link_position=0.f;

    void hover(bool over) {
        if(inside!=over) clicked=false;
        inside=over;
    }
    void toggle() {
        selected=!selected;
        clicked=true;
    }
    double target(bool animate) const {
        return animate && inside && !clicked ? .5 : selected ? 1. : 0.;
    }
    void replay() { replay_pending=true; }
    float link_motion(const std::string& key,double scale) {
        const auto hover_position=static_cast<float>(vw::animate(key,scale>0. && inside?1.:0.,
            {.duration=.14*scale,.easing=vw::Easing::out_cubic,.min=0.,.max=1.}));
        if(scale<=0.) {
            replay_pending=false;
            replay_started.reset();
            return link_position=0.f;
        }
        const auto now=vw::animation_time();
        if(std::exchange(replay_pending,false)) {
            replay_from=link_position;
            replay_started=now;
        }
        if(!replay_started) return link_position=hover_position;
        const double elapsed=std::chrono::duration<double>(now-*replay_started).count()/scale;
        if(elapsed>=.29) {
            replay_started.reset();
            return link_position=hover_position;
        }
        const auto smooth=[](double t){return static_cast<float>(t*t*(3.-2.*t));};
        vw::request_animation_continuation();
        if(elapsed<.06) return link_position=std::lerp(replay_from,0.f,smooth(elapsed/.06));
        if(elapsed<.18) return link_position=smooth((elapsed-.06)/.12);
        return link_position=std::lerp(1.f,hover_position,smooth((elapsed-.18)/.11));
    }
};

// A view-only control: it changes neither host state nor plugin settings.
template<class Registry>
void attach_preview(Registry& plugin,const std::string& prefix) {
    using Props=RuntimeSpectralium;
    using States=std::unordered_map<std::string,std::shared_ptr<IconPreviewState>>;
    plugin.component("JES.dycon.Preview",[prefix,states=std::make_shared<States>()]
            (vw::Ui& ui,const facet::Value& v,const facet::Children&) {
        const auto name=Props::str(v["name"],"app");
        const auto from=dycon::catalog_glyph(name);
        const auto* info=dycon::catalog_find(name);
        const auto partner=Props::str(v["partner"],info ? std::string(info->partner) : std::string{});
        const auto* next=dycon::catalog_find(partner);
        const float seconds=info && next ? dycon::catalog_transition_seconds(from,next->glyph) : 0.f;
        const float width=Props::num(v["width"],48.f,8.f,512.f);
        const float height=Props::num(v["height"],44.f,8.f,512.f);
        const float size=std::min({Props::num(v["size"],20.f,8.f,96.f),width,height});
        const auto color=spectralium::text_color(Props::color(v["color"],"accent"));
        const auto place=Props::place(v);
        dycon::Visual visual{.from=from,.to=from};
        vw::Input input;
        vw::Color fill{0,0,0,0};
        const bool link=dycon::catalog_self_preview(from);
        if(seconds>0.f || link) {
            auto tag=Props::str(v["tag"]);
            tag.resize(std::min<std::size_t>(tag.size(),80));
            const auto key="jes.plugin.dycon.preview."+prefix+std::string(vw::current_output().name)
                +"/"+name+"/"+partner+"/"+tag;
            auto found=states->find(key);
            if(found==states->end() && states->size()<512)
                found=states->emplace(key,std::make_shared<IconPreviewState>()).first;
            if(found!=states->end()) {
                const auto& state=found->second;
                if(link) visual.link_motion=state->link_motion(key,dycon::animation_options.animated
                    ?std::max(0.f,theme.animations):0.f);
                else {
                    const double duration=dycon::transition_duration(seconds,theme.animations);
                    visual.to=next->glyph;
                    visual.mix=static_cast<float>(vw::animate(key,state->target(duration>0.),
                        {.duration=duration,.easing=vw::Easing::in_out_cubic,.min=0.,.max=1.}));
                }
                if(state->inside) {
                    fill=theme.accent;
                    fill[3]=theme.light_mode?.21f:.19f;
                }
                input.on_hover=[state](bool over){state->hover(over);};
                input.on_click=[state,link](const vw::ClickEvent& event){
                    if(!event.left()) return;
                    if(link) state->replay();
                    else state->toggle();
                };
                input.hover_key=key;
            }
        }
        const auto target=ui.rectangle({.width=width,.height=height,
            .radius=theme.rad(2.f,2),.color=fill,.input=std::move(input)});
        const auto ink=dycon::draw(ui,visual,size,color,{},false);
        const float centered_y=(height-size)*.5f;
        ui.move(ink,0.f,Props::num(v["icon_y"],centered_y,0.f,height-size)-centered_y);
        return ui.stack({target,ink},{.width=width,.height=height,.place=place});
    });
}
}
