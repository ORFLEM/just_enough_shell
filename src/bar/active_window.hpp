#pragma once

#include "bar/plugin_popup.hpp"
#include "dycon/widget.hpp"
#include "jes_components.hpp"
#include "utils/utils.hpp"

namespace JES::bar_window {

struct Hover {
    std::string key;
    int update_fd=-1;
    void set(const std::string& who,bool inside) {
        if(inside) key=who;
        else if(key==who) key.clear();
        wake_ui(update_fd);
    }
};

struct Frame {
    inline static thread_local Frame* active=nullptr;
    Frame* previous=active;
    Hover& hover;
    std::string key;
    bool enabled,drawn=false;
    Frame(Hover& owner,std::string output,plugin_popup::Edge edge,bool visible)
        : hover(owner),key("jes.active-window."+output+"."+std::to_string(int(edge))),enabled(visible) {
        active=this;
    }
    ~Frame() {
        if((!drawn||!enabled)&&hover.key==key) hover.set(key,false);
        active=previous;
    }
    Frame(const Frame&)=delete;
};

inline float hoverProgress() {
    const auto* frame=Frame::active;
    if(!frame) return 0.f;
    return std::clamp(float(vw::animate(frame->key,frame->enabled&&frame->hover.key==frame->key?1.:0.,
        {.duration=.16*theme.animations,.initial=0.f,.easing=vw::Easing::in_out_cubic})),0.f,1.f);
}

inline float inline_extent(float base,float desired,float room,float progress) {
    if(room<base||base<=0.f)return 0.f;
    return std::min(room,std::lerp(base,std::max(base,desired),std::clamp(progress,0.f,1.f)));
}

inline std::vector<std::string> upright_rows(std::string_view title,std::size_t limit) {
    std::vector<std::string> rows;
    if(title.empty()||limit==0)return rows;
    const auto offsets=vw::grapheme_offsets(title);
    for(std::size_t i=1;i<offsets.size()&&rows.size()<limit;++i)
        rows.emplace_back(title.substr(offsets[i-1],offsets[i]-offsets[i-1]));
    if(limit>1&&offsets.size()>limit+1)rows.back()="…";
    return rows;
}

struct ActiveWindowProps {
    std::string title, icon;
    bool show_label = false;
    vw::Placement place{};
    float width = 0.f, height = 0.f, icon_size = 0.f, inset = 0.f, label_gap = 4.f, radius = -1.f;
    bool hoverable=true;
    float vertical_base=0.f, vertical_step=0.f, vertical_font=0.f, label_opacity=1.f;
    std::size_t vertical_rows=0;
};

inline vw::Widget ActiveWindow(vw::Ui& ui, const ActiveWindowProps& p) {
    namespace S = spectralium;
    auto* frame = Frame::active;
    const bool interactive=frame && frame->enabled && p.hoverable;
    if(interactive)frame->drawn=true;
    const bool vertical=p.vertical_base>0.f;
    const facet::Children content([&](vw::Ui& u) {
        constexpr auto glyph = dycon::Glyph::app_fallback;
        const float side = std::min({p.icon_size,p.width,p.height});
        const float at = p.show_label&&!vertical ? p.inset : (p.width-side)*.5f;
        std::vector<vw::Widget> out;
        const vw::Placement icon_at{.x=at,.y=((vertical?p.vertical_base:p.height)-side)*.5f};
        if(!p.icon.empty()) try {
            out.push_back(S::Image(u,{.path=p.icon,.width=side,.height=side,
                .radius=0,.fit="contain",.tint_role="accent",.place=icon_at}));
        } catch(const std::exception&) {}
        if(out.empty()) out.push_back(dycon::draw(u,{.from=glyph,.to=glyph},side,theme.accent,icon_at));
        const float start=at+side+p.label_gap;
        if(p.show_label && vertical && p.vertical_step>0.f) {
            const auto rows=upright_rows(p.title,p.vertical_rows);
            const float top=p.vertical_base, room=p.height-top-p.inset;
            for(std::size_t i=0;i<rows.size();++i) {
                const float y=float(i)*p.vertical_step;
                if(y+p.vertical_step>room+.01f)break;
                if(rows[i]==" ")continue;
                auto label=S::Text(u,{.text=rows[i],
                    .place={.x=0.f,.y=top+y+std::max(0.f,(p.vertical_step-p.vertical_font*1.12f)*.5f)},
                    .size=p.vertical_font,.width=p.width,.max_width=p.width,.max_lines=1,.align="center"});
                if(p.label_opacity<1.f)u.fade(label,p.label_opacity);
                out.push_back(label);
            }
        } else if(p.show_label && p.width-start-p.inset>=8.f) {
            auto label=S::Text(u,{.text=p.title,
                .place={.x=start,.y=std::max(0.f,(p.height-S::fontSize()*1.12f)*.5f)},
                .max_width=p.width-start-p.inset,.max_lines=1});
            if(p.label_opacity<1.f)u.fade(label,p.label_opacity);
            out.push_back(label);
        }
        return out;
    }, ui);
    // Row (or the compact/side allocator) already positions the plate.
    // Leaving either coordinate unset would add the depth margin again.
    auto place=p.place;
    place.x=p.place.x.value_or(0.f);
    place.y=p.place.y.value_or(0.f);
    return S::Rectangle(ui,{.width=p.width,.height=p.height,.radius=p.radius,.depth=1,
        .place=place,.hover_key=interactive?frame->key:"",
        .on_hover=interactive?vw::HoverHandler([h=&frame->hover,key=frame->key](bool over){h->set(key,over);})
                             :vw::HoverHandler{}},content);
}

} // namespace JES::bar_window
