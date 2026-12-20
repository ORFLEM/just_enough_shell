#pragma once
#include "bar/active_window.hpp"
#include "bar/settings_button.hpp"
#include "jes_lib/rounded_geometry.hpp"
#include "dycon/widget.hpp"

#include "bar/adaptive_bar_layout.hpp"
#include "bar/plugin_feed.hpp"
#include "bar/plugin_popup.hpp"
#include "bar/plugin_popup_input.hpp"
#include "bar/bar.hpp"
#include "bar/workspace_strip.hpp"
#include "bar/popups/center_plugins.hpp"
#include "jes_lib/jes_components.hpp"
#include "jes_lib/mvp_facet.hpp"
#include "jes_lib/mvp_session.hpp"
#include "vars.hpp"
#include <vw/host.hpp>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <format>
#include <set>
#include <map>
#include <optional>
#include <system_error>
#include <unistd.h>

namespace JES {
namespace adaptive_bar {
using PluginButtonProps=JES::spectralium::ButtonProps;
inline vw::Widget PluginButton(vw::Ui&,const PluginButtonProps&,const facet::Children&);
class Carousel {
    using Clock=std::chrono::steady_clock;
    using Json=nlohmann::json;
    using Path=std::filesystem::path;
    struct Live {
        std::optional<std::string> text,icon;
        bool visible=true;
        std::optional<plugin_popup::Card> popup;
        bool operator==(const Live&) const=default;
    };
    struct SandboxPopup {
        plugin_popup::FacetSpec spec;
        std::shared_ptr<mvp::Session> session;
        std::shared_ptr<mvp_facet::Replay> replay;
    };
    struct Widget {
        std::string key, icon, fallback, uuid, id, target;
        bool live=false,popup_input=false;
        Live current;
        std::optional<plugin_popup::Card> popup;
        std::shared_ptr<SandboxPopup> sandbox_popup;
        std::vector<std::string> samples;
        int interval=0;
        float cap=120;
    };
    std::vector<Widget> items_;
    std::string popup_uid_, popup_output_;
    plugin_popup::Rect popup_anchor_;
    std::uint64_t popup_revision_=0;
    bool popup_closing_=false;
    std::vector<std::pair<std::string,std::size_t>> anchors_;
public:
    void close_popup(bool animate=false) {
        popup_closing_=animate && !popup_uid_.empty();
        if(popup_uid_.empty())return;
        cancel_popup();
        popup_uid_.clear(); popup_output_.clear(); ++popup_revision_;
    }
    bool popup_closing() const { return popup_closing_; }
    void toggle_popup(const std::string& uid, std::string output) {
        if(popup_uid_==uid && popup_output_==output) { close_popup(true); return; }
        cancel_popup();
        popup_closing_=false;
        popup_uid_=uid; popup_output_=std::move(output); popup_anchor_={}; ++popup_revision_;
    }
    struct Popup {
        plugin_popup::Rect anchor;
        plugin_popup::Card card;
        std::string uid;
        std::uint64_t revision;
        bool interactive;
        std::shared_ptr<SandboxPopup> sandbox;
    };
    std::optional<Popup> popup(std::string_view output) const {
        if(popup_uid_.empty()||popup_output_!=output||popup_anchor_.w<=1||popup_anchor_.h<=1)return {};
        const auto w=std::ranges::find(items_,popup_uid_,&Widget::key);
        if(w==items_.end()||!w->current.visible||(!w->popup&&!w->sandbox_popup))return {};
        return Popup{popup_anchor_,w->current.popup?*w->current.popup:w->popup.value_or(plugin_popup::Card{}),
            w->key,popup_revision_,w->popup_input,w->sandbox_popup};
    }
    std::string_view popup_output() const { return popup_output_; }
    void popup_action(std::string_view uid, std::uint64_t revision, std::string_view item,
                      plugin_popup::Action action,int delta=0) const {
        if(uid!=popup_uid_||revision!=popup_revision_)return;
        const auto w=std::ranges::find(items_,uid,&Widget::key);
        if(w==items_.end()||!w->current.visible||!w->popup||!w->popup_input)return;
        // Don't trust the closure or name fallback for an input capability.
        const auto* conf=plugin_config.find_exact(w->uuid);
        if(!input_consent(conf,w->uuid))return;
        const auto& card=w->current.popup?*w->current.popup:*w->popup;
        const auto row=std::ranges::find(card.items,item,&plugin_popup::Item::id);
        if(row==card.items.end()||!row->allows(action))return;
        plugin_popup_input::send(w->uuid,w->id,row->id,plugin_popup::action_name(action),delta);
    }
    void facet_popup_action(std::string_view uid,std::uint64_t revision,unsigned generation,Json event) {
        if(uid!=popup_uid_||revision!=popup_revision_)return;
        const auto w=std::ranges::find(items_,uid,&Widget::key);
        if(w==items_.end()||!w->current.visible||!w->sandbox_popup||!w->popup_input||
           !input_consent(plugin_config.find_exact(w->uuid),w->uuid))return;
        w->sandbox_popup->session->queue(std::move(event),generation);
    }
    bool tick_popup() {
        if(popup_uid_.empty())return false;
        const auto w=std::ranges::find(items_,popup_uid_,&Widget::key);
        return w!=items_.end()&&w->current.visible&&w->sandbox_popup&&w->sandbox_popup->session->tick();
    }
    void begin_anchors() { anchors_.clear(); }
    void add_anchor(std::string uid,std::size_t index) { anchors_.emplace_back(std::move(uid),index); }
    void update_anchors(vw::Ui& ui,std::string_view output,float dx,float dy,bool visible,
                        std::size_t rail_index,plugin_popup::Edge edge) {
        if(popup_uid_.empty()||popup_output_!=output)return;
        if(!visible){close_popup();return;}
        const auto a=std::ranges::find_if(anchors_,[&](const auto& pair){return pair.first==popup_uid_;});
        if(a==anchors_.end()||a->second>=ui.scene().rectangles.size()) {close_popup();return;}
        const auto& r=ui.scene().rectangles[a->second];
        if(r.width<=1.f||r.height<=1.f||rail_index>=ui.scene().rectangles.size()) {
            close_popup();return;
        }
        const auto& rail=ui.scene().rectangles[rail_index];
        popup_anchor_=plugin_popup::to_inner_rail_edge({r.x+dx,r.y+dy,r.width,r.height},
            {rail.x+dx,rail.y+dy,rail.width,rail.height},edge);
    }
private:
    void cancel_popup() {
        if(popup_uid_.empty())return;
        const auto w=std::ranges::find(items_,popup_uid_,&Widget::key);
        if(w!=items_.end()&&w->sandbox_popup)w->sandbox_popup->session->canceled->store(true);
    }
    std::size_t cursor_=0;
    double scroll_=0;
    Clock::time_point epoch_=Clock::now();
    static bool input_consent(const PluginConfig::Entry* entry,std::string_view uuid) {
        if(!entry||!entry->active||entry->uuid!=uuid||!PluginConfig::valid_uuid(uuid))return false;
        const auto allowed=entry->values.find("popup_input");
        return allowed!=entry->values.end()&&allowed->is_boolean()&&allowed->get<bool>();
    }
    static bool clean(std::string_view s,std::size_t max) {
        return !s.empty() && s.size()<=max && std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32||c==127;});
    }
    static std::string str(const Json& j,const char* k) {
        const auto i=j.find(k); return i!=j.end()&&i->is_string()?i->get<std::string>():std::string{};
    }
    std::size_t visible_count() const {
        return std::ranges::count_if(items_,[](const Widget& w){return w.current.visible;});
    }
    void advance_cursor(int direction) {
        for(std::size_t i=0;i<items_.size();++i) {
            cursor_=direction<0 ? (cursor_==0?items_.size()-1:cursor_-1) : (cursor_+1)%items_.size();
            if(items_[cursor_].current.visible)return;
        }
    }
    static std::string same_addon_target(const Json& host,const Json& click,const std::string& folder) {
        if(!click.is_object() || str(click,"action")!="toggle_jwindow")return {};
        const auto id=str(click,"target");
        if(!CenterPlugins::token(id,40))return {};
        const auto panel=host.find("jwindow");
        if(panel==host.end()||!panel->is_object()||panel->contains("native_library"))return {};
        if(panel->contains("native_src")) {
            const auto tabs=panel->find("tabs");
            if(tabs!=panel->end()&&tabs->is_array())
                for(const auto& tab:*tabs)
                    if(tab.is_object() && str(tab,"id")==id)return folder+"/"+id;
            return {};
        }
        // An existing Facet addon has one Jwindow view, named "main".
        return id=="main"&&!str(*panel,"source").empty()&&!str(*panel,"view").empty()?folder:std::string{};
    }
public:
    void reload(const Path& root=plugin_config.root()) {
        const std::string prior=items_.empty()?"":items_[cursor_].key;
        std::vector<Widget> next;
        const auto paths=plugin_sources::paths(root,plugin_config.folders);
        std::set<std::string> claimed;
        std::set<std::string> modern_owners,duplicate_owners;
        for(const auto& path:paths) {
            try {
                const auto host_raw=CenterPlugins::read(path/"addon.plugin.json",16*1024);
                const auto host=Json::parse(host_raw);
                const auto manifest=Json::parse(CenterPlugins::read(path/"manifest.json",16*1024));
                const bool sandbox_api=plugin_api::sandbox_manifest(host)&&
                    plugin_api::same_sandbox_api(manifest,host);
                const auto* conf=plugin_config.authorized(path.filename().string(),host);
                if(!conf || conf->values.value("bar",true)==false ||
                    (!sandbox_api && (!plugin_api::matches(manifest) || !plugin_api::facet_manifest(host))) ||
                    host.value("enabled",false)==false) continue;
                if(!CenterPlugins::permission(manifest.value("api_request",Json::array()),"bar")) continue;
                const auto name=str(host,"name"), uuid=str(host,"uuid");
                if(name!=str(manifest,"name") || uuid!=str(manifest,"uuid")) continue;
                const bool popup_api=sandbox_api||(plugin_api::bar_events(host)&&plugin_api::bar_events(manifest));
                const auto* exact=plugin_config.find_exact(uuid);
                const bool popup_input=popup_api&&input_consent(exact,uuid)&&exact->record_id==conf->record_id&&
                    CenterPlugins::permission(manifest.value("api_request",Json::array()),"popup_input");
                const bool modern=PluginConfig::valid_uuid(uuid)&&
                    (sandbox_api || ((plugin_api::bar_events(host)==plugin_api::bar_events(manifest))&&
                     plugin_api::live_bar(host)&&plugin_api::live_bar(manifest)));
                if(sandbox_api && (!modern||exact!=conf||conf->uuid!=uuid)) continue;
                if(modern&&!modern_owners.insert(uuid).second)duplicate_owners.insert(uuid);
                if(next.size()>=24)continue;
                const auto bar=host.find("bar");
                if(bar==host.end() || !bar->is_object()) continue;
                const auto widgets=bar->find("widgets");
                if(widgets==bar->end() || !widgets->is_array())continue;
                int count=0;
                for(const auto& specification:*widgets) {
                    if(count>=8 || next.size()>=24)break;
                    if(!specification.is_object())continue;
                    try {
                        auto id=str(specification,"id"), text=str(specification,"text"), icon=str(specification,"icon");
                        if(!CenterPlugins::token(id,40)||!clean(text,160)||(!icon.empty()&&!clean(icon,24)))continue;
                        const auto owner=uuid.empty()?name:uuid;
                        Widget widget{.key=owner+"/"+id,.icon=std::move(icon),.fallback=std::move(text)};
                        widget.cap=float(CenterPlugins::small_int(specification,"max_width",120,36,320));
                        const auto widths=conf->values.find("bar_max_width");
                        if(widths!=conf->values.end()&&widths->is_object())
                            widget.cap=float(CenterPlugins::small_int(*widths,id.c_str(),int(widget.cap),36,320));
                        const auto samples=specification.find("samples");
                        if(samples!=specification.end() && samples->is_array()) {
                            widget.interval=CenterPlugins::small_int(specification,"interval_seconds",4,2,300);
                            for(const auto& sample:*samples) {
                                if(widget.samples.size()>=12)break;
                                if(sample.is_string() && clean(sample.get_ref<const std::string&>(),160))
                                    widget.samples.push_back(sample.get<std::string>());
                            }
                        }
                        if(modern) {
                            widget.uuid=uuid;
                            widget.id=id;
                            const auto live=specification.find("live");
                            widget.live=live!=specification.end()&&live->is_boolean()&&live->get<bool>();
                            if(const auto click=specification.find("on_click");click!=specification.end()&&click->is_object()) {
                                widget.target=same_addon_target(host,*click,path.filename().string());
                                if(popup_api&&click->size()==1&&str(*click,"action")=="toggle_popup") {
                                    if(const auto card=specification.find("popup");card!=specification.end()) {
                                        if(sandbox_api && card->is_object() &&
                                           (card->contains("source")||card->contains("view"))) {
                                            if(auto view=plugin_popup::facet_spec(*card)) {
                                                if(view->title.empty())view->title=widget.fallback;
                                                auto session=CenterPlugins::sandbox_session(path,host,host_raw,*exact,
                                                    *card,"bar.popup."+uuid+"/"+id);
                                                auto replay=std::make_shared<mvp_facet::Replay>(session->key);
                                                widget.sandbox_popup=std::make_shared<SandboxPopup>(
                                                    SandboxPopup{std::move(*view),std::move(session),std::move(replay)});
                                            }
                                        } else widget.popup=plugin_popup::parse(*card);
                                    }
                                }
                                widget.popup_input=(bool(widget.popup)||bool(widget.sandbox_popup))&&popup_input;
                            }
                        }
                        if(claimed.insert(widget.key).second){next.push_back(std::move(widget));++count;}
                    } catch(const std::exception&) {}
                }
            } catch(const std::exception&) {}
        }
        // File feeds are UUID-scoped: never share them across duplicate owners.
        std::erase_if(next,[&](const Widget& widget){return duplicate_owners.contains(widget.uuid);});
        close_popup();
        items_=std::move(next);cursor_=0;scroll_=0;
        const auto old=std::ranges::find(items_,prior,&Widget::key);
        if(old!=items_.end())cursor_=std::size_t(old-items_.begin());
        refresh_live();
    }
    // Called only during manifest reload or on the bounded feed watcher.
    // No disk access or process spawning occurs in samples() or in drawing.
    bool refresh_live() {
        std::map<std::string,Json> feeds;
        bool changed=false;
        for(auto& widget:items_) {
            if(!widget.live)continue;
            auto [entry,first]=feeds.try_emplace(widget.uuid);
            if(first)entry->second=plugin_bar::read(widget.uuid);
            const auto widgets=entry->second.find("widgets");
            Live next{.visible=false};
            if(widgets!=entry->second.end()&&widgets->is_object()) {
                const auto record=widgets->find(widget.id);
                if(record!=widgets->end()&&record->is_object()) {
                    if(const auto visible=record->find("visible");visible!=record->end()&&visible->is_boolean())
                        next.visible=visible->get<bool>();
                    if(widget.popup)
                        if(const auto card=record->find("popup");card!=record->end())
                            next.popup=plugin_popup::parse(*card);
                    const auto text=str(*record,"text");
                    if(clean(text,160)&&(text!=widget.fallback||!widget.samples.empty()))next.text=text;
                    if(const auto icon=record->find("icon");icon!=record->end()&&icon->is_string()) {
                        const auto& value=icon->get_ref<const std::string&>();
                        if(value!=widget.icon&&(value.empty()||clean(value,24)))next.icon=value;
                    }
                }
            }
            if(next!=widget.current) {
                changed=changed||next.visible||widget.current.visible;
                if(widget.key==popup_uid_ && next.popup!=widget.current.popup)++popup_revision_;
                widget.current=std::move(next);
            }
        }
        if(!items_.empty()&&!items_[cursor_].current.visible)advance_cursor(1);
        if(!popup_uid_.empty()) {
            const auto open=std::ranges::find(items_,popup_uid_,&Widget::key);
            if(open==items_.end()||!open->current.visible)close_popup();
        }
        return changed;
    }
    struct Sample {std::string icon, label, uuid, target, uid;float cap=0.f; bool live=false, popup=false;};
    std::vector<Sample> samples() const {
        std::vector<Sample> out;
        const auto now=std::chrono::duration_cast<std::chrono::seconds>(Clock::now()-epoch_).count();
        for(std::size_t n=0;n<items_.size()&&out.size()<3;++n){
            const auto& w=items_[(cursor_+n)%items_.size()];
            if(!w.current.visible)continue;
            const auto& s=w.samples.empty()?w.fallback:w.samples[(now/w.interval)%w.samples.size()];
            out.push_back({w.current.icon.value_or(w.icon),w.current.text.value_or(s),w.uuid,w.target,w.key,w.cap,w.live,bool(w.popup)||bool(w.sandbox_popup)});
        }
        return out;
    }
    Sample front() const {
        auto visible=samples();
        return visible.empty()?Sample{}:std::move(visible.front());
    }
    struct HorizontalItem {Sample widget;float width,text_room;};
    struct Horizontal {
        std::vector<HorizontalItem> items;
        float width=0.f, inset=0.f, cell_inset=0.f, arrow=0.f;
    };
    Horizontal horizontal(float room,float gap) const {
        namespace S=JES::spectralium;
        constexpr float cell_min=34.f, min_arrow=17.f;
        Horizontal result;
        auto visible=samples();
        if(visible.empty())return result;
        // The capsule owns one outer margin. Adjacent cells share one gap;
        // each contributes half and the layout must not add another gap.
        result.inset=S::margins();
        result.cell_inset=gap*.5f;
        const auto arrow=std::max(min_arrow,std::ceil(S::textWidth("›",false)+gap));
        const auto base=result.inset*2.f;
        if(room<base+cell_min)return result;
        result.arrow=can_scroll()&&room>=base+cell_min+arrow*2.f?arrow:0.f;
        result.width=base+result.arrow*2.f;
        for(auto& widget:visible) {
            const auto remaining=room-result.width;
            if(remaining<cell_min)break;
            const auto icon_width=widget.icon.empty()?0.f:S::textWidth(widget.icon,true);
            const auto prefix=icon_width+(widget.icon.empty()?0.f:gap);
            const auto natural=std::clamp(std::ceil(S::textWidth(widget.label,false)+prefix+gap),
                cell_min,std::max(cell_min,widget.cap));
            const auto tween=S::barExtent("hbar.plugin."+std::to_string(result.items.size()),natural);
            const auto width=std::clamp(tween,cell_min,remaining);
            const auto text_room=std::max(0.f,width-prefix-gap);
            result.items.push_back({std::move(widget),width,text_room});
            result.width+=width;
        }
        return result;
    }
    bool can_scroll() const {return visible_count()>1;}
    void move(int direction) {
        if(can_scroll())advance_cursor(direction);
    }
    void scroll_delta(double delta) {
        if(!can_scroll() || !std::isfinite(delta))return;
        if(scroll_*delta<0)scroll_=0;
        scroll_+=delta;
        if(std::abs(scroll_)>=6){move(scroll_>0?1:-1);scroll_=0;}
    }
    void scroll(const vw::ScrollEvent& e) {
        scroll_delta(e.delta);
    }
};

inline std::string hostname() {
    static const std::string value=[]{
        char name[256]{};
        if(::gethostname(name,sizeof name-1)!=0 || !name[0]) return std::string("Laptop");
        return std::string(name);
    }();
    return value;
}
inline std::array<VarsData::PowerLabel,4> power_text(const VarsData& v) {
    const auto name=v.phone_name();
    const auto phone=v.battery_percent(false);
    const auto host=v.is_laptop()?v.battery_percent(true):std::string{};
    if(!name.empty()) {
        auto wide=phone;
        auto compact=phone;
        auto medium=VarsData::PowerLabel{};
        if(!host.empty()) {
            const auto host_label=hostname()+"  "+host;
            medium={name,phone+(phone.empty()?"":"  ")+host_label,true};
            wide+=(wide.empty()?"":"   ")+host_label;
            compact+=(compact.empty()?"L: ":" L: ")+host;
        }
        return {{{name,wide,true},medium,{{},compact,true},{}}};
    }
    if(!host.empty()) return {{{{},hostname()+"  "+host},{},{{},host},{}}};
    return {};
}
inline std::array<std::string,5> camera_text(const BarData& b) {
    const auto full=b.get_camera_str();
    if(!b.cameraData || !b.cameraData->is_object())return {full,{},{},{},{}};
    const auto parse=[&](const char* key)->std::optional<long long>{
        try {
            const auto at=b.cameraData->find(key);
            if(at==b.cameraData->end())return {};
            double v=0;
            if(at->is_number())v=at->get<double>();
            else if(at->is_string()){
                auto s=at->get<std::string>();std::size_t pos=0;v=std::stod(s,&pos);
                if(pos!=s.size())return {};
            } else return {};
            if(std::isfinite(v) && std::abs(v)<1e10)return static_cast<long long>(v);
        }catch(const std::exception&){}
        return {};
    };
    const auto x=parse("x"), y=parse("y"), z=parse("zoom");
    if(!x||!y)return {full,{},{},{},{}};
    auto pair=std::format("x: {} y: {}",*x,*y);
    return {full,z?std::format("{} z: {}",pair,*z):pair,pair,std::format("{} · {}",*x,*y),{}};
}

inline vw::Widget workspace_tile(vw::Ui& ui,const BarData& bar,int workspace,
                                 float x,float y,float size,float extent,std::string id,
                                 std::function<void()> click,bool vertical=false) {
    namespace S=JES::spectralium;
    const auto ink=bar.workspace_text_color(workspace);
    const auto label=bar.get_ws_icon(workspace);
    const float width=vertical?size:extent;
    const float height=vertical?extent:size;
    const facet::Children contents([&](vw::Ui& ui) {
        std::vector<vw::Widget> out;
        if(label.empty())return out;
        const auto font=std::min(S::fontSize(),size*.84f);
        out.push_back(S::Text(ui,{.text=label,
            .place={.x=0.f,.y=(height-font)*.5f,.clip=vw::Clip{0,0,width,height,0}},
            .color=ink,.size=font,.icon_font=true,.width=width,.max_lines=1,.align="center"}));
        return out;
    },ui);
    return S::Button(ui,{.id=std::move(id),.variant="workspace",.color=bar.workspace_color(workspace),
        .place={.x=x,.y=y},.radius=0,.depth=1,.width=width,.height=height,.on_click=std::move(click)},contents);
}

inline void player_backdrop(vw::Ui& ui,const std::string& artwork,float x,float y,float width,float height) {
    namespace S=JES::spectralium;
    S::Image(ui,{.path=artwork,.width=width,.height=height,.depth=1,.fit="cover",
        .media_fallback=true,.place={.x=x,.y=y}});
    const float inset=std::min(2.f,std::min(width,height)*.25f);
    S::Rectangle(ui,{.color="bg2",.type=2,.width=width-2*inset,.height=height-2*inset,
        .depth=1.2f,.place={.x=x+inset,.y=y+inset}});
}

template<class Actions>
void player_button(vw::Ui& ui,Actions& actions,std::string id,float x,float y,float width,float height,
                   const facet::Children& contents) {
    namespace S=JES::spectralium;
    S::Button(ui,{.id=std::move(id),.variant=theme.light_mode?"bar-media-hover":"transparent",
        .place={.x=x,.y=y},.depth=1,.width=width,.height=height,
        .on_click=[&actions]{actions.run_script("music play-pause");},
        .on_right_click=[&actions]{actions.toggle_player();},
        .on_scroll=[&actions](const vw::ScrollEvent& e){actions.scroll_player(e.delta);}},contents);
}

template<class State,class Actions>
vw::Widget draw(vw::Ui& ui,const State& s,Actions& actions,Carousel& carousel,
                bar_power::SettingsSpin& settings_spin,float minibar=0.f) {
    namespace S=JES::spectralium;
    const auto barH=S::barHeight(), m=std::clamp(S::mar(1),0.f,barH*.24f);
    const float inset=S::wtw(), y=S::barOnTop()?inset:0.f;
    float surface=float(vw::current_output().width);
    if(surface<=0)surface=float(vw::surface_size().width);
    if(surface<=0)surface=float(ui.scene().width);
    const auto full=bar_width(surface,inset,0.f);
    const auto target=bar_width(surface,inset,minibar);
    const float width=std::clamp(float(vw::animate("jes.bar.width",target,
        {.duration=.16*theme.animations,.easing=vw::Easing::in_out_cubic})),1.f,full);
    const float x=std::max(inset,(surface-width)*.5f);
    auto background=S::Rectangle(ui,{.color="bg1",.type=1,.width=width,.height=barH,
        .depth=0,.place={.x=x,.y=y}});
    const auto inner=std::max(1.f,barH-2*m);
    const auto ink_guard=rounded_geometry::content_guard(S::rad(1.f),inner,std::max(18.f,S::fontSize()*1.12f));
    const auto px=std::max(std::clamp(m+3,4.f,10.f),ink_guard);
    const auto clock_left=std::max(S::clockLeading(),ink_guard);
    const auto clock_right=std::max(S::clockTrailing(),ink_guard);
    const auto launch_inset=std::min(m,(inner-1.f)*.5f);
    const auto aw=inner-2*launch_inset;
    const auto measure=[&](const std::string& s,bool icon=false){return s.empty()?0.f:S::textWidth(s,icon);};
    const auto pill=[&](const std::string& s){return s.empty()?0.f:std::ceil(measure(s)+2*px+2);};
    const auto name=s.bar.username;
    const auto name_width=name.empty()?0.f:std::ceil(measure(name))+1.f;
    const auto name_gap=std::max(0.f,S::spacing());
    const auto artwork=s.vars.get_plr_art();
    auto title=s.vars.get_plr_title();
    const auto artist=s.vars.get_plr_artist_short();
    if(title.empty())title="No media";
    if(title.size()>512){
        std::size_t end=512;
        while(end>0 && (static_cast<unsigned char>(title[end])&0xc0)==0x80) --end;
        title.resize(end);
    }
    auto time=s.show_date?s.current_date:s.current_time;
    const auto weather=s.vars.get_wthr_str();
    const float dycon_size=std::min(inner,18.f);
    const float transport_size=std::min(inner,15.f);
    const auto volume=s.vars.get_vol_str();
    const auto kb=s.bar.kbLayout;
    const auto& title_win=s.active_window_name;
    const auto power=power_text(s.vars);
    const auto coords=camera_text(s.bar);
    auto widgets=carousel.samples();
    auto pieces=[&](const std::string& icon,const std::string& text){
        return measure(icon,true)+measure(text)+(icon.empty()||text.empty()?0:4)+2*px;
    };
    Input in{
        .width=width,.pad=rounded_geometry::end_inset(theme.mainRad,m),.gap=std::max(2.f,S::spacing()),
        .clock=dycon_size+measure(time)+clock_left+S::clockIconGap()+clock_right+1.f,.weather=weather.empty()?0.f:measure(weather)+dycon_size+5.f+2*px,
        .launcher=inner+(name_width>0?name_gap+name_width:0.f),.avatar=inner,.wallpaper=s.wallpaper_button?dycon_size+2*px:0.f,
        .jwindow=s.jwindow_button?dycon_size+2*px:0.f,.title=title_win.empty()?0.f:dycon_size+2*m+4.f+measure(title_win),
        .title_icon=title_win.empty()?0.f:dycon_size+2*m
    };
    in.settings=inner;
    if(s.bar.wm_type=="coordinates")for(std::size_t k=0;k<coords.size();++k)in.coordinates[k]=pill(coords[k]);
    const float ws_pad=std::min(2.f,std::max(0.f,(inner-1.f)*.5f));
    const float ws_square=inner-2*ws_pad;
    const float phone_bolt=dycon_size*.74f;
    const auto text_width=[&](const std::string& text){return text.empty()?0.f:4.f+measure(text);};
    for(std::size_t k=0;k<power.size();++k) {
        const auto& p=power[k];
        in.power[k]=p.empty()&&k!=3?0.f:dycon_size+2*px+
            text_width(p.phone_name)+(p.phone_link?phone_bolt+4.f:0.f)+text_width(p.details);
    }
    in.volume_icon=dycon_size+2*px;
    in.volume=in.volume_icon+(volume.empty()?0.f:4.f+measure(volume));
    in.keyboard=dycon_size+2*px+(kb.empty()?0.f:4.f+measure(kb));
    in.player_icon=transport_size+2*px;in.player_min=in.player_icon+24;
    in.player=std::min((in.player_icon+measure(title)+(title.empty()?0.f:4.f))+(artist.empty()?0.f:measure(artist)+6.f),s.nano_player?std::max(in.player_min,s.nano_player_size):width>=2200?420.f:270.f);
    in.cava=s.show_cava && s.bar.cava_bars.size()>=cava_min_bars
        ? std::min(246.f,cava_pad+12.f*float(s.bar.cava_bars.size())):0;
    in.arrow=carousel.can_scroll()?std::max(13.f,px*2):0;
    in.widget_min=std::max(24.f,2*px+12);
    for(const auto& widget:widgets)in.widgets.push_back(std::max(in.widget_min,std::min(widget.cap,pieces(widget.icon,widget.label))));
    auto l=solve(in);
    const bool workspace_mode=s.bar.wm_type=="workspaces";
    const auto navigation_width=workspace_mode
        ? workspace_strip::preferred_extent(s.bar,s.workspace_options,ws_square)+2.f*ws_pad
        : s.bar.wm_type=="coordinates"?in.coordinates[3]:0.f;
    if(!s.show_date && (l.workspace_room+.01f<navigation_width ||
        !l.power || !l.volume || !l.keyboard || l.clock.w+.01f<in.clock)) {
        time=s.current_time.substr(0,5);
        in.clock=dycon_size+measure(time)+clock_left+S::clockIconGap()+clock_right+1.f;
        l=solve(in);
    }
    const auto extent=[](std::string slot,float target) {
        return S::barExtent("adaptive."+slot,target);
    };
    in.clock=extent("clock",in.clock); in.weather=extent("weather",in.weather);
    in.launcher=extent("launcher",in.launcher); in.avatar=extent("avatar",in.avatar);
    in.wallpaper=extent("wallpaper",in.wallpaper);
    if(in.jwindow>0) in.jwindow=extent("jwindow",in.jwindow);
    // Live camera values change continuously: use their current width without tweening.
    for(std::size_t k=0;k<in.power.size();++k)in.power[k]=extent("power."+std::to_string(k),in.power[k]);
    in.keyboard=extent("keyboard",in.keyboard); in.volume=extent("volume",in.volume);
    in.volume_icon=extent("volume-icon",in.volume_icon);
    in.player=extent("player",in.player); in.player_min=extent("player-min",in.player_min);
    in.player_icon=extent("player-icon",in.player_icon); in.cava=extent("cava",in.cava);
    in.arrow=extent("carousel-nav",in.arrow);
    for(std::size_t k=0;k<in.widgets.size();++k) in.widgets[k]=extent("widget."+std::to_string(k),in.widgets[k]);
    in.title_hover=bar_window::hoverProgress();
    l=solve(in);
    workspace_strip::Layout strip;
    if(workspace_mode) {
        const auto after_fixed=l.jwindow ? l.jwindow : l.wallpaper ? l.wallpaper : l.launch;
        const auto start=after_fixed.right()+l.gap;
        strip=workspace_strip::layout(s.bar,s.workspace_options,s.workspace_hover,ws_square,
            l.workspace_room-2.f*ws_pad,width-start-m-2.f*ws_pad,"jes.adaptive.ws",.2f*theme.animations);
        if(strip.base_extent>0.f) {
            in.workspaces.push_back(strip.base_extent+2.f*ws_pad);
            l=solve(in);
        }
    }
    const float yy=y+m, ty=yy+std::max(0.f,(inner-S::fontSize())*.42f);
    const facet::Children empty([](vw::Ui&){return std::vector<vw::Widget>{};},ui);
    auto label=[&](std::string value,float at,float cap,std::string color="font",bool icon=false){
        if(value.empty()||cap<1)return;
        S::Text(ui,{.text=std::move(value),.place={.x=x+at,.y=ty,.clip=vw::Clip{x+at,yy,cap,inner,0}},
                    .color=std::move(color),.icon_font=icon,.max_width=cap,.max_lines=1});
    };
    auto button=[&](std::string id,Cell c,std::function<void()> click={},std::function<void()> alt={},
                    vw::ScrollHandler scroll={},std::string variant="basic",std::string color={},std::function<void()> middle={}){
        if(!c)return;
        S::Button(ui,{.id="bar.adaptive."+id,.variant=std::move(variant),.color=std::move(color),
                      .place={.x=x+c.x,.y=yy},.depth=1,.width=c.w,.height=inner,
                      .on_click=std::move(click),.on_right_click=std::move(alt),.on_middle_click=std::move(middle),.on_scroll=std::move(scroll)},empty);
    };
    auto box=[&](Cell c,std::string color="bg2",vw::ScrollHandler scroll={}){
        if(c) S::Rectangle(ui,{.color=std::move(color),.type=2,.width=c.w,.height=inner,.depth=1,
                               .place={.x=x+c.x,.y=yy},.on_scroll=std::move(scroll)});
    };
    auto ink=[&](Cell c,const std::string& icon,const std::string& text,const std::string& color="font"){
        if(!c)return;
        float at=c.x+px;
        if(!icon.empty()) {
            const auto w=std::min(measure(icon,true)+1,c.w-2*px);
            label(icon,at,w,"accent",true);
            at+=std::max(0.f,w)+(text.empty()?0:3);
        }
        label(text,at,c.right()-at-px,color);
    };

    auto dycon_ink=[&](Cell c,dycon::Glyph glyph,const std::string& value,float hover=0.f,bool trailing=false,
                       const VarsData::PowerLabel* battery=nullptr,bool weather_icon=false) {
        if(!c) return;
        const float side=std::min(dycon_size,std::max(1.f,c.w-2*px));
        const float at=c.x+px;
        const auto visual=weather_icon ? dycon::current_weather_visual(glyph) : dycon::is_volume(glyph)
            ? dycon::volume_visual("volume",glyph)
            : glyph==dycon::Glyph::power ? dycon::power_visual("power",hover,s.vars.laptop_charging())
            : dycon::Visual{.from=glyph,.to=glyph};
        const bool after_text=trailing&&(battery?!battery->empty():!value.empty());
        const float icon_at=after_text?std::max(at,c.right()-px-side):at;
        dycon::draw(ui,visual,side,theme.accent,
                    {.x=x+icon_at,.y=yy+(inner-side)*.5f});
        if(after_text&&battery) {
            const float end=icon_at-4.f;
            const float bolt_size=std::min(phone_bolt,std::max(0.f,end-at));
            const float name_width=battery->phone_name.empty()?0.f:
                std::min(measure(battery->phone_name),std::max(0.f,end-at-bolt_size-4.f));
            label(battery->phone_name,at,name_width,"font");
            float next=at+(name_width>0.f?name_width+4.f:0.f);
            if(battery->phone_link&&bolt_size>=1.f) {
                dycon::draw(ui,{.from=dycon::Glyph::lightning,.to=dycon::Glyph::lightning},bolt_size,theme.accent,
                    {.x=x+next,.y=yy+(inner-bolt_size)*.5f});
                next+=bolt_size+4.f;
            }
            label(battery->details,next,end-next,"font");
        } else if(after_text) label(value,at,icon_at-at-4.f,"font");
        else label(value,at+side+4.f,c.right()-at-side-4.f-px,"font");
    };
    // Captured action references point to AppActions, not the per-frame snapshot.
    if(l.launch){
        const facet::Children content([&](vw::Ui& ui){
            std::vector<vw::Widget> out;
            if(aw>1.f&&!s.bar.user_avatar.empty()){
                try {
                    out.push_back(S::Image(ui,{.path=s.bar.user_avatar,.width=aw,.height=aw,.depth=2,
                        .place={.x=launch_inset,.y=launch_inset}}));
                } catch(const std::exception&) {}
            }
            if(out.empty()){
                const auto side=std::min(aw,dycon_size);
                out.push_back(dycon::draw(ui,{.from=dycon::Glyph::user,.to=dycon::Glyph::user},side,S::text_color("accent"),
                    {.x=launch_inset+(aw-side)*.5f,.y=(inner-side)*.5f}));
            }
            if(l.show_name&&name_width>0.f){
                const auto at=launch_inset+aw+name_gap;
                out.push_back(S::Text(ui,{.text=name,
                    .place={.x=at,.y=ty-yy,.clip=vw::Clip{at,0,name_width,inner,0}},
                    .color="accent",.max_width=name_width,.max_lines=1}));
            }
            return out;
        },ui);
        S::Button(ui,{.id="bar.adaptive.launch",.place={.x=x+l.launch.x,.y=yy},
            .depth=1,.width=l.launch.w,.height=inner,
            .on_click=[&actions]{actions.toggle_launcher();}},content);
    }
    button("wallpaper",l.wallpaper,[&actions]{actions.wall_toggle();});
    dycon_ink(l.wallpaper,dycon::Glyph::wallpaper,{});
    button("jwindow",l.jwindow,[&actions]{actions.toggle_jwindow("");});
    dycon_ink(l.jwindow,dycon::Glyph::jwindow,{});
    box(l.coordinates);
    ink(l.coordinates,{},coords[l.coordinate_mode]);
    if(l.wheel){
        auto scroll=[&carousel](const vw::ScrollEvent& e){carousel.scroll(e);};
        box(l.wheel,"bg2",scroll);
        if(l.arrow>0){
            Cell prev{l.wheel.x,l.arrow}, next{l.wheel.right()-l.arrow,l.arrow};
            button("wheel.prev",prev,[&carousel]{carousel.move(-1);},{},scroll,"transparent");
            button("wheel.next",next,[&carousel]{carousel.move(1);},{},scroll,"transparent");
            label("‹",prev.x+2,prev.w-3,"accent");
            label("›",next.x+2,next.w-3,"accent");
        }
        for(std::size_t n=0;n<l.widgets.size();++n){
            const auto cell=l.widgets[n];
            // A typed action is available only for the widget's own existing tab.
            const auto& widget=widgets[n];
            if(widget.popup)PluginButton(ui,{.id=widget.uid,.variant="transparent",
                .place={.x=x+cell.x,.y=yy},.depth=1,.width=cell.w,.height=inner,
                .on_scroll=scroll},empty);
            else if(!widget.target.empty())button("widget."+widget.uid,cell,
                [&actions,target=widget.target,uuid=widget.uuid]{actions.open_bar_widget(target,uuid);},{},scroll,"transparent");
            auto icon=widget.icon;
            if(icon.empty()&&l.compact_widget)dycon_ink(cell,dycon::Glyph::plug,{});
            else ink(cell,icon,l.compact_widget?std::string{}:widgets[n].label);
        }
    }
    if(l.title) bar_window::ActiveWindow(ui,{.title=title_win,.icon=s.active_window_icon,.show_label=l.title_label,
        .place={.x=x+l.title.x,.y=yy},.width=l.title.w,.height=inner,.icon_size=dycon_size,.inset=m,
        .label_opacity=l.title.w+.01f>=in.title?1.f:in.title_hover});

    button("weather",l.weather,[&actions]{actions.show_panel("weather");});
    const auto weather_glyph=static_cast<dycon::Glyph>(s.vars.get_dycon_weather());
    dycon_ink(l.weather,weather_glyph,weather,0.f,false,nullptr,true);
    button("clock",l.clock,[&actions]{actions.toggle_clock();},[&actions]{actions.show_panel("calendar");});
    if(l.clock) {
        const float side=std::min(dycon_size,std::max(1.f,l.clock.w-clock_left-clock_right));
        const float at=l.clock.x+clock_left;
        dycon::draw(ui,dycon::clock_visual(s.show_date,s.current_time),side,theme.accent,
            {.x=x+at,.y=yy+(inner-side)*.5f});
        label(time,at+side+S::clockIconGap(),l.clock.right()-at-side-S::clockIconGap()-clock_right,"font");
    }
    if(l.cava && inner>5){
        box(l.cava);
        const auto& bars=s.bar.cava_bars;
        if(!bars.empty()){
            const auto usable=l.cava.w-cava_pad;
            const auto count=std::min(bars.size(),std::size_t(usable/cava_pitch_min));
            const auto gap=std::clamp(usable/float(count)*.2f,.15f,2.f);
            const auto grid=pixel_bands(usable,int(count),gap,float(vw::current_output().scale));
            const auto band_x=std::round((x+l.cava.x+cava_pad*.5f)*grid.scale)/grid.scale;
            const auto bar_height=inner-4;
            const facet::Children bands([&](vw::Ui& ui){
                std::vector<vw::Widget> out;
                out.reserve(count);
                for(std::size_t i=0;i<count;++i) {
                    const auto first=bars.begin()+i*bars.size()/count;
                    const auto last=bars.begin()+(i+1)*bars.size()/count;
                    const auto h=std::clamp(*std::max_element(first,last),1.f,bar_height);
                    out.push_back(ui.rectangle({.width=grid.size(int(i),int(count)),.height=h,.color=theme.font}));
                }
                return out;
            },ui);
            const facet::Children row([&](vw::Ui& ui){
                return std::vector{S::Row(ui,{.spacing=float(grid.gap)/grid.scale,.height=bar_height,.align="end"},bands)};
            },ui);
            S::Clip(ui,{.depth=1.2f,.width=float(grid.pixels)/grid.scale,.height=bar_height,
                .place={.x=band_x,.y=yy+2}},row);
        }
    }
    if(l.player){
        const float player_x=x+l.player.x;
        player_backdrop(ui,artwork,player_x,yy,l.player.w,inner);
        const float icon_w=std::min(transport_size,l.player.w-2*px);
        const float names_x=px+std::max(0.f,icon_w)+3.f;
        const float names_width=std::max(0.f,l.player.w-names_x-px);
        const float artist_width=artist.empty()?0.f:std::min(measure(artist)+1.f,names_width*.44f);
        const float title_x=names_x+artist_width+(artist_width>0.f?std::min(6.f,names_width*.08f):0.f);
        const float cap=l.player.w-title_x-px;
        const facet::Children contents([&](vw::Ui& ui){
            std::vector<vw::Widget> out;
            if(icon_w>0.f)
                out.push_back(dycon::draw(ui,dycon::transport_visual(s.vars.is_plr_playing()),icon_w,S::text_color("accent"),
                    {.x=px,.y=(inner-icon_w)*.5f}));
            if(artist_width>=6.f)
                out.push_back(S::Text(ui,{.text=artist,.place={.x=names_x,.y=ty-yy,
                    .clip=vw::Clip{names_x,0,artist_width,inner,0}},.color="font",
                    .max_width=artist_width,.max_lines=1}));
            if(cap>10.f&&measure(title)>cap)
                out.push_back(S::MarqueeText(ui,{.mid="plrAdaptive",.text=title,.width=cap,.height=inner,.depth=1,
                    .align="start",.place={.x=title_x,.y=0.f}}));
            else if(cap>0.f&&!title.empty())
                out.push_back(S::Text(ui,{.text=title,.place={.x=title_x,.y=ty-yy,.clip=vw::Clip{title_x,0,cap,inner,0}},
                    .color="font",.max_width=cap,.max_lines=1}));
            return out;
        },ui);
        player_button(ui,actions,"bar.adaptive.player",player_x,yy,l.player.w,inner,contents);
    }
    box(l.volume,"bg2",[&actions](const vw::ScrollEvent& e){actions.scroll_volume(e.delta);});
    dycon_ink(l.volume,static_cast<dycon::Glyph>(s.vars.get_dycon_volume()),l.volume_full?volume:std::string{});
    box(l.keyboard);
    dycon_ink(l.keyboard,dycon::Glyph::keyboard,kb);
    if(l.settings)
        bar_power::SettingsButton(ui,{.id="bar.adaptive.settings",.place={.x=x+l.settings.x,.y=yy},
            .width=l.settings.w,.height=inner,.spin=&settings_spin,
            .on_click=[&actions]{actions.show_panel("network");}});
    button("power",l.power,[&actions]{actions.show_panel("power");},[&actions]{actions.show_panel("plugin");},{}, "power-morph");
    dycon_ink(l.power,dycon::Glyph::power,{},S::button_hover_amount("bar.adaptive.power"),true,&power[l.power_mode]);
    if(!l.workspaces.empty()){
        const auto cell=l.workspaces.front();
        const float outer=strip.extent+2.f*ws_pad;
        const float radius=rounded_geometry::fit_radius(S::rad(1.f),outer,inner);
        S::Rectangle(ui,{.color="bg2",.opacity=1.f,.width=outer,.height=inner,.radius=radius,
            .place={.x=x+cell.x,.y=yy},.hover_key="bar.adaptive.workspaces",
            .on_hover=[&actions](bool inside){actions.set_workspace_hover(inside);}});
        const facet::Children tiles([&](vw::Ui& ui){
            std::vector<vw::Widget> out;
            for(const auto& item:strip.tiles) {
                if(item.offset>=strip.extent) break;
                const int id=item.id;
                out.push_back(workspace_tile(ui,s.bar,id,item.offset,0.f,ws_square,
                    std::min(item.extent,strip.extent-item.offset),"bar.adaptive.ws."+std::to_string(id),
                    [&actions,id]{actions.change_workspace(id);}));
            }
            return out;
        },ui);
        S::Clip(ui,{.depth=1.2f,.radius=rounded_geometry::inner_radius(radius,ws_pad,strip.extent,ws_square),
            .width=strip.extent,.height=ws_square,
            .place={.x=x+cell.x+ws_pad,.y=yy+ws_pad}},tiles);
    }
    background.end=ui.scene().rectangles.size();
    return background;
}
// Facet's Row resolves coordinates after its children render. Keep the scene
// rectangle index, then resolve the real post-layout geometry in BarPresentation.
struct PluginButtonFrame {
    inline static thread_local Carousel* active=nullptr;
    Carousel* previous=active;
    explicit PluginButtonFrame(Carousel& carousel) { active=&carousel; }
    ~PluginButtonFrame() { active=previous; }
    PluginButtonFrame(const PluginButtonFrame&)=delete;
};
inline vw::Widget PluginButton(vw::Ui& ui,const PluginButtonProps& props,const facet::Children& children) {
    auto* carousel=PluginButtonFrame::active;
    auto button=props;
    if(carousel)button.on_click=[carousel,uid=props.id,output=std::string(vw::current_output().name)]{
        carousel->toggle_popup(uid,output);
    };
    auto result=JES::spectralium::Button(ui,button,children);
    if(carousel)carousel->add_anchor(props.id,result.begin);
    return result;
}

} // namespace adaptive_bar
} // namespace JES
