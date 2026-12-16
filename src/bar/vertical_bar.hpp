#pragma once
#include "bar/adaptive_bar.hpp"
#include "bar/vbar.facet.hpp"
#include <charconv>

namespace JES::vertical_bar {

enum class Dock { top, center, bottom };

// popup_first is measured along the output's long axis, not from its layer surface.
inline float popup_side_offset(float screen, float rail_length, float popup_first,
                               float popup_length, float gap, float thickness) {
    // The rail itself is inset by gap from the output edge.
    const float beside_rail=gap+thickness+gap;
    if (screen<=0.f) return beside_rail;
    const auto rail_first=(screen-rail_length)*.5f;
    const auto rail_last=rail_first+rail_length;
    return popup_first<rail_last && popup_first+popup_length>rail_first ? beside_rail : gap;
}

inline std::vector<std::string> glyphs(std::string_view text,std::size_t limit) {
    std::vector<std::string> out;
    if(!limit)return out;
    for (std::size_t i=0;i<text.size();){
        const unsigned char c=text[i];
        // Preserve UTF-8 code points when stacking ordinary text.
        const std::size_t n=c<0x80?1:c<0xe0?2:c<0xf0?3:4;
        if(i+n>text.size())break;
        if(out.size()==limit){out.back()="…";break;}
        if(c>=32 && c!=127)out.emplace_back(text.substr(i,n));
        i+=n;
    }
    return out;
}

template<class State,class Actions>
vw::Widget draw(vw::Ui& ui,const State& s,Actions& actions,adaptive_bar::Carousel& carousel,
                bool on_right,float minibar,float cut=0.f) {
    namespace S=JES::spectralium;
    const float gap=std::max(0.f,S::wtw()),thickness=S::barHeight();
    float screen=float(vw::current_output().height);
    if(screen<=0)screen=float(vw::surface_size().height);
    if(screen<=0)screen=720.f;
    const float full=adaptive_bar::bar_width(screen,gap,0.f);
    const float target=adaptive_bar::bar_width(screen,gap,minibar,cut);
    const float length=std::clamp(float(vw::animate(on_right?"jes.vbar.right":"jes.vbar.left",
        target,{.duration=.16*theme.animations,.easing=vw::Easing::in_out_cubic})),1.f,full);
    const float x=on_right?0.f:gap, y=(screen-length)*.5f;
    auto bg=views::VBarFrame(ui,thickness,length,x,y);
    const float m=std::clamp(S::mar(1),0.f,thickness*.24f);
    const float end_pad=rounded_geometry::end_inset(theme.mainRad,m);
    const auto plate_for=[&](float at,float height) {
        return rounded_geometry::end_plate(at,height,y,length,m,end_pad);
    };
    const float spacing=std::max(2.f,S::spacing());
    const float w=thickness-2*m,cx=x+m;
    const float font=std::clamp(S::fontSize(),std::min(10.f,w*.69f),w*.69f);
    const float pad_y=std::max(0.f,S::mar(2.f)+6.f);
    const float pad_x=std::clamp(S::mar(1.f)+3.f,0.f,(w-1.f)*.5f);
    const float ink=w-2.f*pad_x;
    const float step=std::max(font*1.1f,13.f);
    const float item=step+pad_y;
    const float player_item=std::max(19.f,std::min(w,30.f));
    const std::string prefix=on_right?"vbar.right.":"vbar.left.";
    const auto size_of=[&](std::string slot,float target) {
        return S::barExtent(prefix+slot,target);
    };
    float module_top=y, module_end=y+length;
    const auto range=[&](float at,float height){module_top=at;module_end=at+height;};
    const auto clip_for=[&](float at,float h,bool padded){
        const float first=std::max(at,module_top), end=std::min(at+h,module_end);
        return vw::Clip{padded?cx+pad_x:cx,first,padded?ink:w,std::max(0.f,end-first),0};
    };
    const facet::Children empty([](vw::Ui&){return std::vector<vw::Widget>{};},ui);
    auto well=[&](float at,float h,const char* color="bg2",vw::ScrollHandler scroll={}) {
        const auto plate=plate_for(at,h);
        S::Rectangle(ui,{.color=color,.type=2,.width=w,.height=plate.extent,
            .radius=rounded_geometry::fit_radius(S::rad(1.f),w,plate.extent),.depth=1,
            .place={.x=cx,.y=plate.start},.on_scroll=std::move(scroll)});
    };
    auto button=[&](std::string id,float at,float h,std::function<void()> click,
                    std::function<void()> alt={},vw::ScrollHandler scroll={},std::string color={},std::function<void()> middle={},std::string variant="basic") {
        const auto plate=plate_for(at,h);
        S::Button(ui,{.id="vbar."+id,.variant=std::move(variant),.color=std::move(color),
            .place={.x=cx,.y=plate.start},.radius=rounded_geometry::fit_radius(S::rad(1.f),w,plate.extent),
            .depth=1,.width=w,.height=plate.extent,.on_click=std::move(click),
            .on_right_click=std::move(alt),.on_middle_click=std::move(middle),.on_scroll=std::move(scroll)},empty);
    };
    auto text=[&](std::string value,float at,float h,float fs,
                  std::string color="font",bool icon=false,bool padded=true) {
        if(value.empty()||value==" "||at>=module_end||at+h<=module_top)return;
        if(padded) fs=std::min(fs,ink/(icon?1.f:.68f));
        S::Text(ui,{.text=std::move(value),.place={.x=padded?cx+pad_x:cx,
                  .y=at+std::max(0.f,(h-fs*1.12f)*.5f),.clip=clip_for(at,h,padded)},
                  .color=std::move(color),.size=fs,.icon_font=icon,.width=padded?ink:w,
                  .max_lines=1,.align="center"});
    };
    const auto weather=s.vars.get_wthr_str();
    const auto weather_chars=glyphs(weather,6);
    const float dycon_size=std::min(w,std::min(step,18.f));
    const auto dycon_icon=[&](dycon::Glyph glyph,float at,float hover=0.f) {
        const auto visual=dycon::is_volume(glyph)
            ? dycon::volume_visual(on_right?"bar.vertical.right.volume-glyph":"bar.vertical.left.volume-glyph",glyph)
            : dycon::Visual{.from=glyph,.to=glyph,.power_hover=hover};
        if(at>=module_end||at+step<=module_top) return;
        dycon::draw(ui,visual,dycon_size,theme.accent,
                    {.x=cx+(w-dycon_size)*.5f,.y=at+(step-dycon_size)*.5f,.clip=clip_for(at,step,false)});
    };
    const float icon_step=step;
    const float weather_h=size_of("weather",weather.empty()?0.f:float(weather_chars.size())*step+pad_y+icon_step);
    const float ws_pad=std::min(2.f,std::max(0.f,(w-1.f)*.5f));
    const float ws_square=w-2*ws_pad;
    constexpr float ws_active_scale=1.5f;
    const float clock_gap=step*.26f;
    const float clock_inset=std::max(2.f,pad_y*.5f-2.f);
    const float full_clock_height=7.f*step+2.f*clock_inset+2.f*clock_gap;
    const float full_lane=(length-full_clock_height)*.5f-m;
    const float navigation=s.bar.wm_type=="workspaces"
        ? workspace_strip::preferred_extent(s.bar,s.workspace_options,ws_square,ws_active_scale)+2.f*ws_pad
        : s.bar.wm_type=="coordinates"?2.f*item:0.f;
    const float upper_need=w+item+weather_h+navigation+4.f*spacing;
    const float lower_need=3.f*item+player_item+3.f*spacing;
    const bool compact_time=!s.show_date && full_lane<std::max(upper_need,lower_need);
    const auto clock_text=s.show_date?s.current_date:compact_time?s.current_time.substr(0,5):s.current_time;
    auto clock_chars=glyphs(clock_text,s.show_date?10:8);
    const auto clock_separators=s.show_date?0:std::erase(clock_chars,std::string(":"));
    clock_chars.insert(clock_chars.begin(),std::string{});
    const float clock_h=std::min(length,size_of("clock",float(clock_chars.size())*step+2.f*clock_inset+float(clock_separators)*clock_gap));
    const float clock=y+(length-clock_h)*.5f;
    float first=y+end_pad,last=y+length-end_pad;
    float top_end=clock-spacing,bottom_start=clock+clock_h+spacing;
    auto take_top=[&](float h) -> float {
        if(h<=.5f||first+h>top_end)return -1;
        const float at=first; first+=h+spacing;range(at,h);return at;
    };
    auto take_bottom=[&](float h) -> float {
        if(h<=.5f||last-h<bottom_start)return -1;
        const float at=last-h;last=at-spacing;range(at,h);return at;
    };
    auto column=[&](const std::vector<std::string>& chars,float at,float stride,
                    std::string color="font",bool padded=true){
        for(std::size_t i=0;i<chars.size();++i)
            text(chars[i],at+float(i)*stride,stride,font,color,false,padded);
    };

    if(length>=clock_h+2*m) {
        range(clock,clock_h);
        button("clock",clock,clock_h,[&actions]{actions.toggle_clock();},
              [&actions]{actions.show_panel("calendar");});
        dycon::draw(ui,{.from=dycon::Glyph::clock,.to=dycon::Glyph::calendar,
            .mix=S::barClockProgress(on_right?"bar.vertical.right.clock-glyph":"bar.vertical.left.clock-glyph",s.show_date),
            .dial=dycon::animate_clock(prefix+"dial."+std::string(vw::current_output().name),s.current_time)},
            dycon_size,theme.accent,{.x=cx+(w-dycon_size)*.5f,
                 .y=clock+clock_inset+(step-dycon_size)*.5f,.clip=clip_for(clock,clock_h,false)});
        for(std::size_t n=1;n<clock_chars.size();++n) {
            const float group_gap=s.show_date?0.f:float((n-1)/2)*clock_gap;
            text(clock_chars[n],clock+clock_inset+float(n)*step+group_gap,step,font);
        }
    }
    const float weather_at=top_end-weather_h;
    if(weather_h>.5f && weather_at-y>70.f){
        range(weather_at,weather_h);
        button("weather",weather_at,weather_h,[&actions]{actions.show_panel("weather");});
        if(!weather.empty()) {
            dycon_icon(static_cast<dycon::Glyph>(s.vars.get_dycon_weather()),weather_at+pad_y*.5f);
            column(weather_chars,weather_at+pad_y*.5f+icon_step,step);
        }
        top_end=weather_at-spacing;
    }

    auto nick=glyphs(s.bar.username,12);
    const float nick_step=font*1.04f;
    const float shortcut=s.jwindow_button?item+spacing:0.f;
    if(top_end-first<w+float(nick.size())*nick_step+3*m+item+shortcut+215.f)nick.clear();
    // Match BaseBar's square avatar: one normal margin on each side.
    // The username uses its own text padding, not the avatar padding.
    const float avatar_pad=std::min(m,(w-1.f)*.5f);
    const float avatar_size=std::max(1.f,w-2.f*avatar_pad);
    const float avatar_extent=avatar_size+2.f*avatar_pad;
    const float launch_h=size_of("launch",avatar_extent+(nick.empty()?0.f:float(nick.size())*nick_step+pad_y*.5f));
    if(const float at=take_top(launch_h);at>=0) {
        const facet::Children contents([&](vw::Ui& ui){
            std::vector<vw::Widget> out;
            if(avatar_size>1.f&&!s.bar.user_avatar.empty())try {
                out.push_back(S::Image(ui,{.path=s.bar.user_avatar,.width=avatar_size,.height=avatar_size,
                    .depth=2,.place={.x=avatar_pad,.y=avatar_pad}}));
            } catch(const std::exception&) {}
            if(out.empty()){
                const float icon_size=std::min(font,avatar_size);
                out.push_back(dycon::draw(ui,{.from=dycon::Glyph::user,.to=dycon::Glyph::user},icon_size,S::text_color("accent"),
                    {.x=avatar_pad+(avatar_size-icon_size)*.5f,.y=avatar_pad+(avatar_size-icon_size)*.5f}));
            }
            for(std::size_t i=0;i<nick.size();++i) {
                const auto row=avatar_extent+float(i)*nick_step;
                if(row>=launch_h) break;
                out.push_back(S::Text(ui,{.text=nick[i],.place={.x=pad_x,.y=row,.clip=vw::Clip{0,0,w,launch_h,0}},
                    .color="accent",.size=std::min(font,ink/.68f),.width=ink,.max_lines=1,.align="center"}));
            }
            return out;
        },ui);
        const auto plate=plate_for(at,launch_h);
        const facet::Children guarded([&](vw::Ui& ui){
            return std::vector{ui.stack(contents(ui),{.width=w,.height=launch_h,
                .place={.x=0.f,.y=at-plate.start},.clip=true})};
        },ui);
        S::Button(ui,{.id="vbar.launch",.place={.x=cx,.y=plate.start},
            .radius=rounded_geometry::fit_radius(S::rad(1.f),w,plate.extent),.depth=1,
            .width=w,.height=plate.extent,.on_click=[&actions]{actions.toggle_launcher();}},guarded);
    }
    const auto wall_h=size_of("wallpaper",item);
    const float wp_at=s.wallpaper_button?take_top(wall_h):-1.f;
    if(wp_at>=0.f){
        button("wallpaper",wp_at,wall_h,[&actions]{actions.wall_toggle();});
        dycon_icon(dycon::Glyph::wallpaper,wp_at+(wall_h-step)*.5f);
    }
    const float mini_nav=s.bar.wm_type=="workspaces" ? ws_square+2*ws_pad+spacing
        : s.bar.wm_type=="coordinates" ? pad_y+4*step+spacing : 0.f;
    if(s.jwindow_button && (!s.wallpaper_button||wp_at>=0.f) && top_end-first>=wall_h+spacing+mini_nav)
        if(const auto jw_at=take_top(wall_h);jw_at>=0.f) {
            button("jwindow",jw_at,wall_h,[&actions]{actions.toggle_jwindow("");});
            dycon_icon(dycon::Glyph::jwindow,jw_at+(wall_h-step)*.5f);
        }
    workspace_strip::Layout ws_strip;
    float workspace_at=-1.f;
    if(s.bar.wm_type=="workspaces"){
        ws_strip=workspace_strip::layout(s.bar,s.workspace_options,s.workspace_hover,ws_square,
            top_end-first-2.f*ws_pad,y+length-end_pad-first-2.f*ws_pad,"jes.vbar.ws",.2f*theme.animations,ws_active_scale);
        if(ws_strip.base_extent>0.f)
            workspace_at=take_top(ws_strip.base_extent+2*ws_pad);
    } else if(s.bar.wm_type=="coordinates") {
        std::array<std::string,3> values{"0","0","1"};
        if(s.bar.cameraData && s.bar.cameraData->is_object()){
            const auto& camera=*s.bar.cameraData;
            const std::array<const char*,3> keys{"x","y","zoom"};
            for(std::size_t n=0;n<keys.size();++n)if(auto k=camera.find(keys[n]);k!=camera.end())try {
                const double v=k->is_string()?std::stod(k->template get<std::string>()):k->template get<double>();
                if(std::isfinite(v)&&std::abs(v)<1e10)
                    values[n]=n==2?std::format("{:.2f}",v):std::to_string(static_cast<long long>(v));
                if(values[n].size()>5&&std::isfinite(v)) values[n]=std::format("{:.1g}",v);
            } catch(const std::exception&) {}
        }
        std::array<std::vector<std::string>,3> coords;
        int rows=0;
        float height=pad_y;
        for(int i=0;i<3;++i) {
            coords[i]=glyphs(values[i],5);
            const float block=(1.f+float(coords[i].size()))*step+(i?spacing:0.f);
            if(height+block>top_end-first)break;
            height+=block;
            ++rows;
        }
        const auto coord_h=std::min(std::max(0.f,top_end-first),(rows>=2?height:0.f));
        if(const float at=take_top(coord_h);at>=0.f) {
            button("coordinates",at,coord_h,[&actions]{actions.toggle_map();});
            float line=at+pad_y*.5f;
            for(int n=0;n<rows;++n){
                text(std::string(1,"XYZ"[n]),line,step,font*.8f,"accent");
                line+=step;
                column(coords[n],line,step);
                line+=float(coords[n].size())*step+spacing;
            }
        }
    }
    auto active=glyphs(s.bar.get_active_window_str(),9);
    const int available=int(std::max(0.f,top_end-first-3*item)/step);
    if(available<=0)active.clear();
    else if(active.size()>std::size_t(available)){active.resize(available);active.back()="…";}
    const auto title_h_resized=std::min(std::max(0.f,top_end-first),
        size_of("title",active.empty()?0.f:float(active.size())*step+pad_y));
    if(const auto at=take_top(title_h_resized);at>=0.f){
        well(at,title_h_resized);column(active,at+pad_y*.5f,step);
    }
    const auto plugin=carousel.front();
    const bool nav=carousel.can_scroll();
    const auto plugin_chars=plugin.live?glyphs(plugin.label,4):std::vector<std::string>{};
    const auto available_carousel=std::max(0.f,top_end-first);
    const auto minimum_carousel=item*(nav?3.f:1.f);
    const bool show_plugin_label=available_carousel>=minimum_carousel+float(plugin_chars.size())*step;
    const auto label_height=show_plugin_label?float(plugin_chars.size())*step:0.f;
    const auto carousel_h=std::min(available_carousel,
        size_of("carousel",plugin.uid.empty()?0.f:minimum_carousel+label_height));
    if(carousel_h>.5f){
        const float h=carousel_h;
        if(const float at=take_top(h);at>=0.f){
            auto scroll=[&carousel](const vw::ScrollEvent& e){carousel.scroll(e);};
            well(at,h,"bg2",scroll);
            const auto content_y=at+(nav?item:0.f);
            const auto content_h=item+label_height;
            if(nav){
                if(h>=item)button("plugin.prev",at,item,[&carousel]{carousel.move(-1);},{},scroll,{},{}, "transparent");
                if(h>=2*item+content_h-.5f)button("plugin.next",content_y+content_h,item,[&carousel]{carousel.move(1);},{},scroll,{},{}, "transparent");
                text("↑",at,item,font,"accent");text("↓",content_y+content_h,item,font,"accent");
            }
            if(!plugin.uid.empty()) {
                const auto click_h=std::min(content_h,std::max(0.f,h-(content_y-at)));
                if(plugin.popup&&click_h>1.f) {
                    const auto plate=plate_for(content_y,click_h);
                    adaptive_bar::PluginButton(ui,{.id=plugin.uid,.variant="transparent",
                        .place={.x=cx,.y=plate.start},
                        .radius=rounded_geometry::fit_radius(S::rad(1.f),w,plate.extent),
                        .depth=1,.width=w,.height=plate.extent,
                        .on_scroll=scroll},empty);
                } else if(!plugin.target.empty()&&click_h>1.f)button("plugin."+plugin.uid,content_y,click_h,
                    [&actions,target=plugin.target,uuid=plugin.uuid]{actions.open_bar_widget(target,uuid);},{},scroll,{},{}, "transparent");
                text(plugin.icon.empty()?"•":plugin.icon,content_y,item,font,"font",plugin.live&&!plugin.icon.empty());
                if(show_plugin_label)column(plugin_chars,content_y+item,step);
            }
        }
    }

    const auto phone=s.vars.safe_str(s.vars.bat,"charge");
    const auto phone_name=s.vars.safe_str(s.vars.bat,"name");
    const auto host_charge=s.vars.safe_str(s.vars.lbat,"capacity");
    const auto percent_value=[](const std::string& value){
        if(value.empty()||value.size()>3)return false;
        int n=0;
        const auto result=std::from_chars(value.data(),value.data()+value.size(),n);
        return result.ec==std::errc{}&&result.ptr==value.data()+value.size()&&n>=0&&n<=100;
    };
    const bool need_phone=!phone_name.empty()&&phone_name!="null"&&percent_value(phone);
    const bool need_host=s.vars.lbat.is_object()&&s.vars.lbat.value("its_laptop",false)&&percent_value(host_charge);
    auto power_chars=glyphs(need_phone?phone+"%":need_host?host_charge+"%":"",4);
    if(need_phone&&need_host&&last-bottom_start>9*step+4*item){
        auto host=glyphs(" L:"+host_charge+"%",7);
        power_chars.insert(power_chars.end(),host.begin(),host.end());
    }
    if(float(power_chars.size())*step+4*item>last-bottom_start)power_chars.clear();
    const float power_h=std::min(std::max(0.f,last-bottom_start),size_of("power",(float(power_chars.size())+1.f)*step+pad_y));
    if(const float at=take_bottom(power_h);at>=0){
        button("power",at,power_h,[&actions]{actions.show_panel("power");},
              [&actions]{actions.show_panel("plugin");},{},{},{},"power-morph");
        const float content_y=at+pad_y*.5f;
        column(power_chars,content_y,step);
        dycon_icon(dycon::Glyph::power,content_y+float(power_chars.size())*step,
                    S::button_hover_amount("vbar.power"));
    }
    const auto layout=glyphs(s.bar.kbLayout,3);
    const float kb_full=(float(layout.size())+1.f)*step+pad_y;
    const bool kb_has_text=!layout.empty()&&last-bottom_start>=kb_full+2*item;
    const auto kb_h=std::min(std::max(0.f,last-bottom_start),size_of("keyboard",
        layout.empty()?0.f:kb_has_text?kb_full:item));
    if(const auto at=take_bottom(kb_h);at>=0.f){
        well(at,kb_h);
        if(!layout.empty())dycon_icon(dycon::Glyph::keyboard,at+pad_y*.5f);
        if(kb_has_text)column(layout,at+pad_y*.5f+step,step);
    }
    auto vol=glyphs(s.vars.get_vol_str(),5);
    const auto volume_extent=[&] { return dycon_size+float(vol.size())*step+pad_y; };
    if(volume_extent()+2*item>last-bottom_start) vol.clear();
    const float vol_h=std::min(std::max(0.f,last-bottom_start),size_of("volume",volume_extent()));
    if(const float at=take_bottom(vol_h);at>=0){
        well(at,vol_h,"bg2",[&actions](const vw::ScrollEvent& e){actions.scroll_volume(e.delta);});
        const float content=at+pad_y*.5f;
        dycon_icon(static_cast<dycon::Glyph>(s.vars.get_dycon_volume()),content-(step-dycon_size)*.5f);
        column(vol,content+dycon_size,step);
    }
    auto track_label=s.vars.get_plr_title();
    const auto artist=s.vars.get_plr_artist();
    if(!artist.empty()) track_label+=(track_label.empty()?"":" • ")+artist;
    const float player_font=std::min(w*.8f,std::max(font,S::fontSize()));
    const float player_step=std::max(step,player_font*1.14f);
    const auto title_rows=glyphs(track_label,12).size();
    constexpr float player_bottom_pad=4.f;
    const float available_title=std::max(0.f,last-bottom_start-player_item-player_bottom_pad-45.f);
    const float player_text_goal=available_title>=player_step
        ? std::min(float(title_rows),std::floor(available_title/player_step))*player_step : 0.f;
    const float player_goal=player_item+player_text_goal+(player_text_goal>0.f?player_bottom_pad:0.f);
    const float player_h=std::min(std::max(0.f,last-bottom_start),size_of("player",player_goal));
    const auto title_h=std::max(0.f,player_h-player_item-player_bottom_pad);
    if(const float at=take_bottom(player_h);at>=0){
        adaptive_bar::player_backdrop(ui,s.vars.get_plr_art(),cx,at,w,player_h);
        const facet::Children contents([&](vw::Ui& ui){
            std::vector<vw::Widget> out;
            const auto side=std::min({w,player_item,15.f});
            out.push_back(dycon::draw(ui,{.from=dycon::Glyph::transport_play,.to=dycon::Glyph::transport_pause,
                    .mix=S::barTransportProgress(on_right?"bar.vertical.right.transport":"bar.vertical.left.transport",s.vars.is_plr_playing())},side,S::text_color("accent"),
                {.x=(w-side)*.5f,.y=(player_item-side)*.5f}));
            if(title_h>0.f)
                out.push_back(S::MarqueeText(ui,{.mid=on_right?"vbar.player.right":"vbar.player.left",.text=track_label,
                    .width=w,.height=title_h,.align="start",.ms_per_px=35.f,.pause_ms=650.f,
                    .place={.x=0.f,.y=player_item},.vertical=true,.font_size=player_font,.line_step=player_step}));
            return out;
        },ui);
        adaptive_bar::player_button(ui,actions,"vbar.player",cx,at,w,player_h,contents);
    }
    const auto& bars=s.bar.cava_bars;
    const float cava_goal=s.show_cava&&bars.size()>=5?std::min(164.f,4.f+8.f*float(bars.size())):0.f;
    const float cava=std::min(std::max(0.f,last-bottom_start),size_of("cava",cava_goal));
    if(w>5&&cava>=adaptive_bar::cava_min_width&&bars.size()>=5) {
        const float at=take_bottom(cava);
        well(at,cava);
        const auto usable=cava-4.f;
        const auto count=std::min(bars.size(),std::size_t(usable/4.f));
        const auto band_gap=std::clamp(usable/float(count)*.2f,.15f,2.f);
        const auto grid=adaptive_bar::pixel_bands(usable,int(count),band_gap,float(vw::current_output().scale));
        const auto band_y=std::round((at+2)*grid.scale)/grid.scale;
        const facet::Children bands([&](vw::Ui& ui){
            std::vector<vw::Widget> out;
            for(std::size_t i=0;i<count;++i){
                const auto n=bars.begin()+i*bars.size()/count;
                const auto end=bars.begin()+(i+1)*bars.size()/count;
                const auto amplitude=std::clamp(*std::max_element(n,end),1.f,w-4.f);
                out.push_back(ui.rectangle({.width=amplitude,.height=grid.size(int(i),int(count)),.color=theme.font}));
            }
            return out;
        },ui);
        const facet::Children col([&](vw::Ui& ui){
            return std::vector{S::Column(ui,{.spacing=float(grid.gap)/grid.scale,.width=w-4.f,
                .align=on_right?"right":"left"},bands)};
        },ui);
        S::Clip(ui,{.depth=1.2f,.width=w-4.f,.height=float(grid.pixels)/grid.scale,.place={.x=cx+2,.y=band_y}},col);
    }
    if(workspace_at>=0.f && ws_strip.extent>0.f) {
        const float outer=ws_strip.extent+2.f*ws_pad;
        const auto plate=plate_for(workspace_at,outer);
        const float radius=rounded_geometry::fit_radius(S::rad(1.f),w,outer);
        S::Rectangle(ui,{.color="bg2",.opacity=1.f,.width=w,.height=plate.extent,.radius=radius,
            .place={.x=cx,.y=plate.start},.hover_key="vbar.workspaces",
            .on_hover=[&actions](bool over){actions.set_workspace_hover(over);}});
        const facet::Children tiles([&](vw::Ui& ui){
            std::vector<vw::Widget> out;
            for(const auto& item:ws_strip.tiles) {
                if(item.offset>=ws_strip.extent) break;
                const int id=item.id;
                out.push_back(adaptive_bar::workspace_tile(ui,s.bar,id,0.f,item.offset,ws_square,
                    std::min(item.extent,ws_strip.extent-item.offset),"vbar.ws."+std::to_string(id),
                    [&actions,id]{actions.change_workspace(id);},true));
            }
            return out;
        },ui);
        S::Clip(ui,{.depth=1.2f,.radius=rounded_geometry::inner_radius(radius,ws_pad,ws_square,ws_strip.extent),
            .width=ws_square,.height=ws_strip.extent,
            .place={.x=cx+ws_pad,.y=workspace_at+ws_pad}},tiles);
    }
    bg.end=ui.scene().rectangles.size();
    return bg;
}

} // namespace JES::vertical_bar
