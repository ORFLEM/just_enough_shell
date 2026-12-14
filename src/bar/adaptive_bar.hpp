#pragma once

#include "bar/adaptive_bar_layout.hpp"
#include "bar/hbar.facet.hpp"
#include "bar/bar.hpp"
#include "bar/workspace_strip.hpp"
#include "bar/popups/center_plugins.hpp"
#include "jes_lib/jes_components.hpp"
#include "vars.hpp"
#include <vw/host.hpp>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <format>
#include <set>
#include <system_error>
#include <unistd.h>

namespace JES {
namespace adaptive_bar {
class Carousel {
    using Clock=std::chrono::steady_clock;
    using Json=nlohmann::json;
    using Path=std::filesystem::path;
    struct Widget {
        std::string key, icon, fallback;
        std::vector<std::string> samples;
        int interval=0;
        float cap=120;
    };
    std::vector<Widget> items_;
    std::size_t cursor_=0;
    double scroll_=0;
    Clock::time_point epoch_=Clock::now();
    static bool clean(std::string_view s,std::size_t max) {
        return !s.empty() && s.size()<=max && std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32||c==127;});
    }
    static std::string str(const Json& j,const char* k) {
        const auto i=j.find(k); return i!=j.end()&&i->is_string()?i->get<std::string>():std::string{};
    }
public:
    void reload(const Path& root=plugin_config.root()) {
        const std::string prior=items_.empty()?"":items_[cursor_].key;
        std::vector<Widget> next;
        std::vector<Path> paths;
        std::error_code ec;
        if(plugin_config.folders && !root.empty() && std::ranges::any_of(plugin_config.entries,[](const auto& pair){return pair.second.active;})) {
            for(auto i=std::filesystem::directory_iterator(root,ec),end=std::filesystem::directory_iterator{};!ec&&i!=end;i.increment(ec)){
                if(paths.size()>=256) break;
                const auto p=i->path();
                if(CenterPlugins::token(p.filename().string()) && CenterPlugins::directory(p)
                   && CenterPlugins::regular(p/"manifest.json") && CenterPlugins::regular(p/"addon.plugin.json")) paths.push_back(p);
            }
        }
        std::ranges::sort(paths);
        std::set<std::string> claimed;
        for(const auto& path:paths) {
            if(next.size()>=24) break;
            try {
                auto host=Json::parse(CenterPlugins::read(path/"addon.plugin.json",16*1024));
                auto manifest=Json::parse(CenterPlugins::read(path/"manifest.json",16*1024));
                const auto* conf=plugin_config.authorized(path.filename().string(),host);
                if(!conf || conf->values.value("bar",true)==false ||
                    !plugin_api::matches(manifest) || !plugin_api::facet_manifest(host) ||
                    host.value("enabled",false)==false) continue;
                if(!CenterPlugins::permission(manifest.value("api_request",Json::array()),"bar")) continue;
                const auto name=str(host,"name"), uuid=str(host,"uuid");
                if(name!=str(manifest,"name") || uuid!=str(manifest,"uuid")) continue;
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
                        if(claimed.insert(widget.key).second){next.push_back(std::move(widget));++count;}
                    } catch(const std::exception&) {}
                }
            } catch(const std::exception&) {}
        }
        items_=std::move(next);cursor_=0;scroll_=0;
        const auto old=std::ranges::find(items_,prior,&Widget::key);
        if(old!=items_.end())cursor_=std::size_t(old-items_.begin());
    }
    struct Sample {std::string icon, label;float cap;};
    std::vector<Sample> samples() const {
        std::vector<Sample> out;
        const auto now=std::chrono::duration_cast<std::chrono::seconds>(Clock::now()-epoch_).count();
        for(std::size_t n=0;n<std::min<std::size_t>(3,items_.size());++n){
            const auto& w=items_[(cursor_+n)%items_.size()];
            const auto& s=w.samples.empty()?w.fallback:w.samples[(now/w.interval)%w.samples.size()];
            out.push_back({w.icon,s,w.cap});
        }
        return out;
    }
    bool can_scroll() const {return items_.size()>1;}
    void move(int direction) {
        if(!can_scroll())return;
        if(direction<0)cursor_=cursor_==0?items_.size()-1:cursor_-1;
        else cursor_=(cursor_+1)%items_.size();
    }
    void scroll(const vw::ScrollEvent& e) {
        if(!can_scroll() || !std::isfinite(e.delta))return;
        if(scroll_*e.delta<0)scroll_=0;
        scroll_+=e.delta;
        if(std::abs(scroll_)>=6){move(scroll_>0?1:-1);scroll_=0;}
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
inline std::array<std::string,4> power_text(const VarsData& v) {
    auto name=v.safe_str(v.bat,"name"), charge=v.safe_str(v.bat,"charge"), lbat=v.safe_str(v.lbat,"capacity");
    const auto is_laptop=v.lbat.is_object()&&v.lbat.contains("its_laptop")&&v.lbat["its_laptop"]==true;
    const bool laptop=is_laptop&&!lbat.empty();
    const bool phone=!name.empty()&&name!="null"&&!charge.empty();
    if(laptop&&phone) {
        const auto left=name+"  "+charge+"%", right=hostname()+"  "+lbat+"%";
        const auto compact=charge+"% L: "+lbat+"%";
        return {left+"   "+right,left+"  "+right,compact,compact};
    }
    if(phone) return {name+"  "+charge+"%",{},charge+"%",charge+"%"};
    if(laptop) return {hostname()+"  "+lbat+"%",{},lbat+"%",lbat+"%"};
    return {"","","",""};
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
vw::Widget draw(vw::Ui& ui,const State& s,Actions& actions,Carousel& carousel,float minibar=0.f) {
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
    const auto px=std::clamp(m+3,4.f,10.f);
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
    const auto status=s.vars.is_plr_playing()?"󰏤":"󰐊";
    auto time=s.show_date?s.current_date:s.current_time;
    const std::string time_icon=s.show_date?"":"󱑎";
    const auto weather=s.vars.get_wthr_str(), weather_icon=s.vars.get_wthr_icon();
    const auto volume=s.vars.get_vol_str(), volume_icon=s.vars.get_vol_icon();
    const auto kb=s.bar.kbLayout;
    const std::string kb_icon="󰌏";
    const auto title_win=s.bar.get_active_window_str();
    const auto power=power_text(s.vars);
    const auto coords=camera_text(s.bar);
    auto widgets=carousel.samples();
    auto pieces=[&](const std::string& icon,const std::string& text){
        return measure(icon,true)+measure(text)+(icon.empty()||text.empty()?0:4)+2*px;
    };
    Input in{
        .width=width,.pad=m,.gap=std::max(2.f,S::spacing()),
        .clock=pieces(time_icon,time),.weather=weather.empty()?0.f:pieces(weather_icon,weather),
        .launcher=inner+(name_width>0?name_gap+name_width:0.f),.avatar=inner,.wallpaper=pieces("󰸉",{}),
        .title=pill(title_win)
    };
    if(s.bar.wm_type=="coordinates")for(std::size_t k=0;k<coords.size();++k)in.coordinates[k]=pill(coords[k]);
    const float ws_pad=std::min(2.f,std::max(0.f,(inner-1.f)*.5f));
    const float ws_square=inner-2*ws_pad;
    for(std::size_t k=0;k<power.size();++k)in.power[k]=pill(power[k]);
    in.volume=pieces(volume_icon,volume);in.volume_icon=pieces(volume_icon,{});
    in.keyboard=pieces(kb_icon,kb);
    in.player_icon=pieces(status,{});in.player_min=in.player_icon+24;
    in.player=std::min(pieces(status,title)+(artist.empty()?0.f:measure(artist)+6.f),s.nano_player?std::max(in.player_min,s.nano_player_size):width>=2200?420.f:270.f);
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
        in.clock=pieces(time_icon,time);
        l=solve(in);
    }
    workspace_strip::Layout strip;
    if(workspace_mode) {
        const auto start=l.wallpaper?l.wallpaper.right()+l.gap:l.launch.right()+l.gap;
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
                out.push_back(S::Text(ui,{.text="󰀄",
                    .place={.x=launch_inset,.y=std::max(0.f,(inner-S::fontSize())*.42f),
                        .clip=vw::Clip{launch_inset,launch_inset,aw,aw,0}},
                    .color="accent",.icon_font=true,.width=aw,.max_lines=1,.align="center"}));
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
    ink(l.wallpaper,"󰸉",{});
    box(l.coordinates);
    ink(l.coordinates,{},coords[l.coordinate_mode]);
    if(l.wheel){
        auto scroll=[&carousel](const vw::ScrollEvent& e){carousel.scroll(e);};
        box(l.wheel,"bg2",scroll);
        if(l.arrow>0){
            Cell prev{l.wheel.x,l.arrow}, next{l.wheel.right()-l.arrow,l.arrow};
            button("wheel.prev",prev,[&carousel]{carousel.move(-1);},{},scroll);
            button("wheel.next",next,[&carousel]{carousel.move(1);},{},scroll);
            label("‹",prev.x+2,prev.w-3,"accent");
            label("›",next.x+2,next.w-3,"accent");
        }
        for(std::size_t n=0;n<l.widgets.size();++n){
            const auto cell=l.widgets[n];
            // Let the shared wheel receive scroll anywhere within its group.
            box(cell,"bg1");
            auto icon=widgets[n].icon;
            if(icon.empty()&&l.compact_widget)icon="󰐃";
            ink(cell,icon,l.compact_widget?std::string{}:widgets[n].label);
        }
    }
    box(l.title);
    ink(l.title,{},title_win);
    button("weather",l.weather,[&actions]{actions.show_panel("weather");});
    ink(l.weather,weather_icon,weather);
    button("clock",l.clock,[&actions]{actions.toggle_clock();},[&actions]{actions.show_panel("calendar");});
    ink(l.clock,time_icon,time);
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
        const float icon_w=std::min(measure(status,true)+1.f,l.player.w-2*px);
        const float names_x=px+std::max(0.f,icon_w)+3.f;
        const float names_width=std::max(0.f,l.player.w-names_x-px);
        const float artist_width=artist.empty()?0.f:std::min(measure(artist)+1.f,names_width*.44f);
        const float title_x=names_x+artist_width+(artist_width>0.f?std::min(6.f,names_width*.08f):0.f);
        const float cap=l.player.w-title_x-px;
        const facet::Children contents([&](vw::Ui& ui){
            std::vector<vw::Widget> out;
            if(icon_w>0.f)
                out.push_back(S::Text(ui,{.text=status,.place={.x=px,.y=ty-yy,.clip=vw::Clip{px,0,icon_w,inner,0}},
                    .color="accent",.icon_font=true,.max_width=icon_w,.max_lines=1}));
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
    ink(l.volume,volume_icon,l.volume_full?volume:std::string{});
    box(l.keyboard);
    ink(l.keyboard,kb_icon,kb);
    button("power",l.power,[&actions]{actions.show_panel("power");},[&actions]{actions.show_panel("plugin");});
    ink(l.power,{},power[l.power_mode]);
    if(!l.workspaces.empty()){
        const auto cell=l.workspaces.front();
        S::Rectangle(ui,{.color="bg2",.opacity=1.f,.width=strip.extent+2.f*ws_pad,.height=inner,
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
        S::Clip(ui,{.depth=1.2f,.width=strip.extent,.height=ws_square,
            .place={.x=x+cell.x+ws_pad,.y=yy+ws_pad}},tiles);
    }
    background.end=ui.scene().rectangles.size();
    return background;
}
} // namespace adaptive_bar
} // namespace JES
