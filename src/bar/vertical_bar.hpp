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
                bool on_right,float minibar) {
    namespace S=JES::spectralium;
    const float gap=std::max(0.f,S::wtw()),thickness=S::barHeight();
    float screen=float(vw::current_output().height);
    if(screen<=0)screen=float(vw::surface_size().height);
    if(screen<=0)screen=720.f;
    const float full=adaptive_bar::bar_width(screen,gap,0.f);
    const float target=adaptive_bar::bar_width(screen,gap,minibar);
    const float length=std::clamp(float(vw::animate(on_right?"jes.vbar.right":"jes.vbar.left",
        target,{.duration=.16*theme.animations,.easing=vw::Easing::in_out_cubic})),1.f,full);
    const float x=on_right?0.f:gap, y=(screen-length)*.5f;
    auto bg=views::VBarFrame(ui,thickness,length,x,y);
    const float m=std::clamp(S::mar(1),0.f,thickness*.24f);
    const float spacing=std::max(2.f,S::spacing());
    const float w=thickness-2*m,cx=x+m;
    const float font=std::clamp(S::fontSize(),std::min(10.f,w*.69f),w*.69f);
    const float pad_y=std::max(0.f,S::mar(2.f)+6.f);
    const float pad_x=std::clamp(S::mar(1.f)+3.f,0.f,(w-1.f)*.5f);
    const float ink=w-2.f*pad_x;
    const float step=std::max(font*1.1f,13.f);
    const float item=step+pad_y;
    const float player_item=std::max(19.f,std::min(w,30.f));
    const auto clip_for=[&](float at,float h,bool padded){
        return vw::Clip{padded?cx+pad_x:cx,at,padded?ink:w,h,0};
    };
    const facet::Children empty([](vw::Ui&){return std::vector<vw::Widget>{};},ui);
    auto well=[&](float at,float h,const char* color="bg2",vw::ScrollHandler scroll={}) {
        S::Rectangle(ui,{.color=color,.type=2,.width=w,.height=h,.depth=1,
            .place={.x=cx,.y=at},.on_scroll=std::move(scroll)});
    };
    auto button=[&](std::string id,float at,float h,std::function<void()> click,
                    std::function<void()> alt={},vw::ScrollHandler scroll={},std::string color={},std::function<void()> middle={}) {
        S::Button(ui,{.id="vbar."+id,.color=std::move(color),.place={.x=cx,.y=at},
            .depth=1,.width=w,.height=h,.on_click=std::move(click),
            .on_right_click=std::move(alt),.on_middle_click=std::move(middle),.on_scroll=std::move(scroll)},empty);
    };
    auto text=[&](std::string value,float at,float h,float fs,
                  std::string color="font",bool icon=false,bool padded=true) {
        if(value.empty()||value==" ")return;
        if(padded) fs=std::min(fs,ink/(icon?1.f:.68f));
        S::Text(ui,{.text=std::move(value),.place={.x=padded?cx+pad_x:cx,
                  .y=at+std::max(0.f,(h-fs*1.12f)*.5f),.clip=clip_for(at,h,padded)},
                  .color=std::move(color),.size=fs,.icon_font=icon,.width=padded?ink:w,
                  .max_lines=1,.align="center"});
    };
    const auto weather=s.vars.get_wthr_str();
    const auto weather_chars=glyphs(weather,6);
    const auto weather_icon=s.vars.get_wthr_icon();
    const float icon_step=weather_icon.empty()?0.f:step;
    const float weather_h=weather.empty()?0.f:float(weather_chars.size())*step+pad_y+icon_step;
    const float ws_pad=std::min(2.f,std::max(0.f,(w-1.f)*.5f));
    const float ws_square=w-2*ws_pad;
    constexpr float ws_active_scale=1.5f;
    const float clock_gap=step*.26f;
    const float full_clock_height=7.f*step+pad_y+2.f*clock_gap;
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
    clock_chars.insert(clock_chars.begin(),s.show_date?"":"󱑎");
    const float clock_h=float(clock_chars.size())*step+pad_y+float(clock_separators)*clock_gap;
    const float clock=y+(length-clock_h)*.5f;
    float first=y+m,last=y+length-m;
    float top_end=clock-spacing,bottom_start=clock+clock_h+spacing;
    auto take_top=[&](float h) -> float {
        if(first+h>top_end)return -1;
        const float at=first; first+=h+spacing;return at;
    };
    auto take_bottom=[&](float h) -> float {
        if(last-h<bottom_start)return -1;
        const float at=last-h;last=at-spacing;return at;
    };
    auto column=[&](const std::vector<std::string>& chars,float at,float stride,
                    std::string color="font",bool padded=true){
        for(std::size_t i=0;i<chars.size();++i)
            text(chars[i],at+float(i)*stride,stride,font,color,false,padded);
    };

    if(length>=clock_h+2*m) {
        button("clock",clock,clock_h,[&actions]{actions.toggle_clock();},
              [&actions]{actions.show_panel("calendar");});
        text(clock_chars.front(),clock+pad_y*.5f,step,font,"accent",true);
        for(std::size_t n=1;n<clock_chars.size();++n) {
            const float group_gap=s.show_date?0.f:float((n-1)/2)*clock_gap;
            text(clock_chars[n],clock+pad_y*.5f+float(n)*step+group_gap,step,font);
        }
    }
    const float weather_at=top_end-weather_h;
    if(weather_h>0.f && weather_at-y>70.f){
        button("weather",weather_at,weather_h,[&actions]{actions.show_panel("weather");});
        if(icon_step>0)text(weather_icon,weather_at+pad_y*.5f,step,font,"accent",true);
        column(weather_chars,weather_at+pad_y*.5f+icon_step,step);
        top_end=weather_at-spacing;
    }

    auto nick=glyphs(s.bar.username,12);
    const float nick_step=font*1.04f;
    if(top_end-first<w+float(nick.size())*nick_step+3*m+item+215.f)nick.clear();
    // Match BaseBar's square avatar: one normal margin on each side.
    // The username uses its own text padding, not the avatar padding.
    const float avatar_pad=std::min(m,(w-1.f)*.5f);
    const float avatar_size=std::max(1.f,w-2.f*avatar_pad);
    const float avatar_extent=avatar_size+2.f*avatar_pad;
    const float launch_h=avatar_extent+(nick.empty()?0.f:float(nick.size())*nick_step+pad_y*.5f);
    if(const float at=take_top(launch_h);at>=0) {
        const facet::Children contents([&](vw::Ui& ui){
            std::vector<vw::Widget> out;
            if(avatar_size>1.f&&!s.bar.user_avatar.empty())try {
                out.push_back(S::Image(ui,{.path=s.bar.user_avatar,.width=avatar_size,.height=avatar_size,
                    .depth=2,.place={.x=avatar_pad,.y=avatar_pad}}));
            } catch(const std::exception&) {}
            if(out.empty()){
                const float icon_size=std::min(font,avatar_size);
                out.push_back(S::Text(ui,{.text="󰀄",
                    .place={.x=avatar_pad,.y=avatar_pad+(avatar_size-icon_size)*.5f},
                    .color="accent",.size=icon_size,.icon_font=true,.width=avatar_size,.max_lines=1,.align="center"}));
            }
            for(std::size_t i=0;i<nick.size();++i)
                out.push_back(S::Text(ui,{.text=nick[i],.place={.x=pad_x,.y=avatar_extent+float(i)*nick_step},
                    .color="accent",.size=std::min(font,ink/.68f),.width=ink,.max_lines=1,.align="center"}));
            return out;
        },ui);
        S::Button(ui,{.id="vbar.launch",.place={.x=cx,.y=at},.depth=1,.width=w,.height=launch_h,
            .on_click=[&actions]{actions.toggle_launcher();}},contents);
    }
    if(const float at=take_top(item);at>=0){
        button("wallpaper",at,item,[&actions]{actions.wall_toggle();});
        text("󰸉",at,item,font,"accent",true);
    }
    workspace_strip::Layout ws_strip;
    float workspace_at=-1.f;
    if(s.bar.wm_type=="workspaces"){
        ws_strip=workspace_strip::layout(s.bar,s.workspace_options,s.workspace_hover,ws_square,
            top_end-first-2.f*ws_pad,y+length-m-first-2.f*ws_pad,"jes.vbar.ws",.2f*theme.animations,ws_active_scale);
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
        if(rows>=2) {
            const float at=take_top(height);
            button("coordinates",at,height,[&actions]{actions.toggle_map();});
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
    if(available>0 && !active.empty()){
        if(active.size()>std::size_t(available)){
            active.resize(available);active.back()="…";
        }
        const auto h=float(active.size())*step+pad_y;
        if(const float at=take_top(h);at>=0){
            well(at,h);column(active,at+pad_y*.5f,step);
        }
    }
    const auto samples=carousel.samples();
    if(!samples.empty()){
        const bool nav=carousel.can_scroll();
        const float h=item*(nav?3.f:1.f);
        if(const float at=take_top(h);at>=0){
            auto scroll=[&carousel](const vw::ScrollEvent& e){carousel.scroll(e);};
            well(at,h,"bg2",scroll);
            if(nav){
                button("plugin.prev",at,item,[&carousel]{carousel.move(-1);},{},scroll);
                button("plugin.next",at+2*item,item,[&carousel]{carousel.move(1);},{},scroll);
                text("↑",at,item,font,"accent");text("↓",at+2*item,item,font,"accent");
            }
            text(samples.front().icon.empty()?"•":samples.front().icon,
                 at+(nav?item:0.f),item,font,"font");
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
    std::string battery_icon=need_phone?s.vars.safe_str(s.vars.bat,"icon"):std::string{};
    auto power_chars=glyphs(need_phone?phone+"%":need_host?host_charge+"%":"",4);
    if(need_phone&&need_host&&last-bottom_start>9*step+4*item){
        auto host=glyphs(" L:"+host_charge+"%",7);
        power_chars.insert(power_chars.end(),host.begin(),host.end());
    }
    if(float(power_chars.size())*step+4*item>last-bottom_start)power_chars.clear();
    if(power_chars.empty()&&battery_icon.empty())
        battery_icon=need_host?"󰁹":need_phone?"󰄜":"";
    const float power_h=(float(power_chars.size())+(battery_icon.empty()?0.f:1.f))*step+pad_y;
    if(const float at=take_bottom(power_h);at>=0){
        button("power",at,power_h,[&actions]{actions.show_panel("power");},
              [&actions]{actions.show_panel("plugin");});
        column(power_chars,at+pad_y*.5f,step);
        if(!battery_icon.empty())
            text(battery_icon,at+pad_y*.5f+float(power_chars.size())*step,step,font,"accent",true);
    }
    if(!s.bar.kbLayout.empty()){
        const auto layout=glyphs(s.bar.kbLayout,3);
        const float h=float(layout.size())*step+pad_y;
        if(const float at=take_bottom(h);at>=0){
            well(at,h);
            column(layout,at+pad_y*.5f,step);
        }
    }
    auto vol=glyphs(s.vars.get_vol_str(),4);
    if(float(vol.size())*step+2*item>last-bottom_start)vol.clear();
    const float vol_h=std::max(1.f,float(vol.size()))*step+pad_y;
    if(const float at=take_bottom(vol_h);at>=0){
        well(at,vol_h,"bg2",[&actions](const vw::ScrollEvent& e){actions.scroll_volume(e.delta);});
        if(vol.empty())text(s.vars.get_vol_icon(),at,vol_h,font,"accent",true);
        else column(vol,at+pad_y*.5f,step);
    }
    auto track_label=s.vars.get_plr_title();
    const auto artist=s.vars.get_plr_artist();
    if(!artist.empty()) track_label+=(track_label.empty()?"":" • ")+artist;
    const float player_font=std::min(w*.8f,std::max(font,S::fontSize()));
    const float player_step=std::max(step,player_font*1.14f);
    const auto title_rows=glyphs(track_label,12).size();
    constexpr float player_bottom_pad=4.f;
    const float available_title=std::max(0.f,last-bottom_start-player_item-player_bottom_pad-45.f);
    const float title_h=available_title>=player_step
        ? std::min(float(title_rows),std::floor(available_title/player_step))*player_step : 0.f;
    const float player_h=player_item+title_h+(title_h>0.f?player_bottom_pad:0.f);
    if(const float at=take_bottom(player_h);at>=0){
        adaptive_bar::player_backdrop(ui,s.vars.get_plr_art(),cx,at,w,player_h);
        const facet::Children contents([&](vw::Ui& ui){
            std::vector<vw::Widget> out;
            out.push_back(S::Text(ui,{.text=s.vars.is_plr_playing()?"󰏤":"󰐊",
                .place={.x=0.f,.y=std::max(0.f,(player_item-font*1.12f)*.5f),
                        .clip=vw::Clip{0,0,w,player_item,0}},
                .color="accent",.size=font,.icon_font=true,.width=w,.max_lines=1,.align="center"}));
            if(title_h>0.f)
                out.push_back(S::MarqueeText(ui,{.mid=on_right?"vbar.player.right":"vbar.player.left",.text=track_label,
                    .width=w,.height=title_h,.align="start",.ms_per_px=35.f,.pause_ms=650.f,
                    .place={.x=0.f,.y=player_item},.vertical=true,.font_size=player_font,.line_step=player_step}));
            return out;
        },ui);
        adaptive_bar::player_button(ui,actions,"vbar.player",cx,at,w,player_h,contents);
    }
    const auto& bars=s.bar.cava_bars;
    const float cava=std::min({last-bottom_start,164.f,4.f+8.f*float(bars.size())});
    if(s.show_cava&&w>5&&cava>=adaptive_bar::cava_min_width&&bars.size()>=5) {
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
        S::Rectangle(ui,{.color="bg2",.opacity=1.f,.width=w,.height=ws_strip.extent+2.f*ws_pad,
            .place={.x=cx,.y=workspace_at},.hover_key="vbar.workspaces",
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
        S::Clip(ui,{.depth=1.2f,.width=ws_square,.height=ws_strip.extent,
            .place={.x=cx+ws_pad,.y=workspace_at+ws_pad}},tiles);
    }
    bg.end=ui.scene().rectangles.size();
    return bg;
}

} // namespace JES::vertical_bar
