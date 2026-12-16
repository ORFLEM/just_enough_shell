#include "bar/popup_presentation.hpp"
#include "bar/popups/coexist_geometry.hpp"
#include "app/actions.hpp"
#include "bar/popups/player.facet.hpp"
#include "bar/popups/panels.facet.hpp"
#include "bar/popups/calendar.facet.hpp"
#include "bar/popups/weather.facet.hpp"
#include "jwindow/window.facet.hpp"
#include "launch/launcher.facet.hpp"
#include "lock/preview.facet.hpp"
#include "minimap/minimap.facet.hpp"
#include "power/power.facet.hpp"
#include "utils/utils.hpp"
#include "wallpaper/picker.facet.hpp"
#include <iostream>

namespace JES::app {

JES::PopupHandoff::Frame PopupPresentation::sample_right_popup(
    const AppState& state, const AppActions& actions, const BarPresentation& rails) {
    const int target = !rails.popup_visible() ? 0 : !actions.panels.active.empty() ? -1 : state.player.open ? 1 : 0;
    const auto frame = right_popup_handoff.sample(target, .25f * JES::theme.animations, SteadyClock::now());
    if (frame.moving) vw::request_animation_continuation();
    return frame;
}

void PopupPresentation::mount(vw::App& app, AppActions& actions, AppState& state,
                              const AppConfig& current_cfg, BarPresentation& rails,
                              JES::LauncherState& launcher, JES::LauncherActions& launcher_actions,
                              JES::VarsRuntime& vars_rt, JES::BarRuntime& bar_rt,
                              const std::function<UiSnapshot()>& make_snapshot) {
    // Player
    app.surface([&](vw::Ui& ui) {
        UiSnapshot snapshot = make_snapshot();

        constexpr std::int32_t art_max_width = 1195;
        constexpr std::int32_t info_width = 172;
        const auto output = vw::current_output();
        const auto gap = JES::theme.wtw;
        const float chrome = info_width + JES::theme.margins*2 + JES::theme.spacing;
        const bool side=rails.side_bar();
        const float surface_limit = output.width ? float(output.width)-2*gap-
            (side?JES::theme.panelHeight()+gap:0.f) : art_max_width+chrome;
        const float art_limit = std::clamp(surface_limit-chrome,1.f,float(art_max_width));
        const int side_offset = int(std::lround(gap));
        const auto max_player_width = int(std::ceil(chrome+art_limit));
        const float cap = output.height
            ? std::max(92.f,float(output.height)-JES::theme.panelHeight()-3*gap) : 524.f;
        const float cover_h = std::max(1.f,std::min(cap,snapshot.player.show_image?518.f:218.f)
            - JES::spectralium::mar(2.f));
        const float player_height = std::min(cap,524.f)+gap;

        const float reveal = sample_right_popup(state, actions, rails).player;
        // Don't probe or draw real artwork on the hidden, preconfigured surface.
        // On reveal, keep the ratio stable across frames and invalidate even
        // when MPRIS replaces the cached cover at the same path.
        const auto art = reveal > 0.f ? snapshot.vars.get_plr_art() : std::string{};
        if (reveal > 0.f) {
            std::error_code error;
            const auto mtime = art.empty() ? std::filesystem::file_time_type{} :
                std::filesystem::last_write_time(art,error);
            if (art != player_art_path || mtime != player_art_mtime) {
                player_art_path = art;
                player_art_mtime = mtime;
                player_art_ratio = error ? 1.f : JES::spectralium::imageRatio(art);
            }
        }
        const float target_art = std::clamp(cover_h * std::clamp(player_art_ratio,.05f,21.f/9.f),1.f,art_limit);
        const bool interactive = rails.popup_visible() && snapshot.player.open && reveal > 0.f;
        if (!interactive) player_buttons.clear();
        // Keep the layer configured even at zero reveal, without an input region.
        // Otherwise the first Wayland configure consumes the start of the slide.
        JES::spectralium::ButtonFrame frame(player_buttons);
        const float lane_width = float(max_player_width)+(side?gap:0.f);
        const bool player_top=!side&&JES::theme.barOnTop;
        const bool player_right=!side||rails.right_bar();
        const auto body = views::Player(ui, snapshot, actions, lane_width,
                                        target_art, art_limit, player_height,player_top,player_right,side,reveal,art);
        const auto& bounds = ui.scene().rectangles[body.begin];
        if(side){
            const float distance=player_right?lane_width-bounds.x-body.width:bounds.x;
            rails.player_corner.observe(distance,std::min(lane_width,bounds.x+body.width)-std::max(0.f,bounds.x),gap);
        } else {
            const float distance=player_top?bounds.y:player_height-bounds.y-body.height;
            rails.player_corner.observe(distance,std::min(player_height,bounds.y+body.height)-std::max(0.f,bounds.y),gap);
        }
        const int edge_offset = side?rails.popup_side_margin("player",output,
            std::max(body.height,std::min(cap,snapshot.player.show_image?518.f:218.f)),JES::vertical_bar::Dock::bottom)
            :rails.popup_dock_margin("player",output,std::max(body.width,chrome+target_art),gap,gap);
        std::vector<std::array<std::int32_t, 4>> input_regions;
        if (interactive) {
            const int top = std::max(0, static_cast<int>(std::floor(bounds.y)));
            const int bottom = static_cast<int>(std::ceil(std::min(player_height, bounds.y + body.height)));
            const int left = std::max(0,static_cast<int>(std::floor(bounds.x)));
            const int right = std::min(int(lane_width),static_cast<int>(std::ceil(bounds.x+body.width)));
            if (bottom > top && right > left)
                input_regions.push_back({left, top, right-left, bottom-top});
        }

        ui.surface({
            .width = lane_width,
            .height = player_height,
            .anchor = side?rails.side_anchor()|vw::anchor::bottom:rails.bar_edge()|vw::anchor::right,
            .layer = vw::Layer::top,
            .margin = side?rails.side_margin(0,0,edge_offset):vw::Margin{JES::theme.barOnTop ? edge_offset : 0, side_offset,
                JES::theme.barOnTop ? 0 : edge_offset, 0},
            .exclusive_zone = -1,
            .surface_namespace = "jes-player",
            .input_regions = std::move(input_regions)
        });
    });

    app.surface([&](vw::Ui& ui) {
        JES::spectralium::ButtonFrame frame(launcher_buttons);
        if (!launcher.open) return;
        launcher.shader_path = current_cfg.changeShader;
        std::error_code image_error;
        launcher.picture_path = std::filesystem::is_regular_file(current_cfg.launcher_picture,image_error)
            ? current_cfg.launcher_picture : std::string{};
        if (launcher.shader_path.starts_with("~/")) {
            if (const char* home = std::getenv("HOME")) launcher.shader_path.replace(0, 1, home);
        }
        launcher.previews.begin();
        views::Launcher(ui, launcher, launcher_actions);
        launcher.previews.end();
        ui.keyboard([&](const vw::KeyEvent& key) {
            if (key.name == "Escape") launcher.close();
            else if (key.shift && key.name == "Left") launcher.switch_tab(-1);
            else if (key.shift && key.name == "Right") launcher.switch_tab(1);
            else if (key.name == "Down" || (key.ctrl && key.name == "n")) launcher.move(1);
            else if (key.name == "Up" || (key.ctrl && key.name == "p")) launcher.move(-1);
            else if (key.name == "Return" || key.name == "KP_Enter") launcher.submit();
            else return false;
            return true;
        }, vw::Keyboard::exclusive);
        ui.surface({.width = 1000, .height = 513, .anchor = vw::anchor::center,
                    .layer = vw::Layer::overlay, .surface_namespace = "jes-launcher"});
    });

    app.surface([&](vw::Ui& ui) {
        auto& m=actions.minimap;
        const double seconds=.25*JES::theme.animations;
        const bool visible=rails.popup_visible() && m.open;
        const float slide=vw::animate("jes.minimap.slide",visible?1.f:0.f,
            {.duration=seconds,.initial=0.f,.easing=vw::Easing::out_cubic});
        if (!visible && slide<=0.f) { rails.map_corner.observe(0.f,0.f,0.f); return; }
        m.ingest(bar_rt.rt_map_windows.load(),bar_rt.rt_cameraData.load(),bar_rt.wm,
                 bar_rt.focus_action,bar_rt.camera_action);
        JES::spectralium::ButtonFrame frame(minimap_buttons);
        auto output=vw::current_output();
        for (const auto& candidate:vw::outputs()) if (candidate.x==0 && candidate.y==0) {output=candidate;break;}
        const float sw=output.width?static_cast<float>(output.width):1024.f;
        const float sh=output.height?static_cast<float>(output.height):600.f;
        const float inset=std::max(0.f,JES::theme.wtw), bar=JES::theme.panelHeight();
        const bool side=rails.side_bar();
        // Keep the viewport, not just the resting panel, out of the rail.
        const float bar_extent=bar+inset;
        const float bottom=std::max(1.f,sh-(!side&&!JES::theme.barOnTop?bar_extent:0.f));
        const float map_height=std::max(1.f,sh-(side?2*inset:bar_extent+2*inset));
        const float width_limit=std::max(1.f,sw-2*inset-(side?bar_extent:0.f));
        const float compact_h=std::min(300.f,map_height);
        const float compact_w=std::clamp(compact_h*sw/std::max(1.f,sh),1.f,width_limit);
        const float tw=m.full?width_limit:compact_w, th=m.full?map_height:compact_h;
        float w=std::min(width_limit,float(vw::animate("jes.minimap.width",tw,
            {.duration=.16*JES::theme.animations,.initial=tw,.easing=vw::Easing::out_cubic})));
        float h=std::min(map_height,float(vw::animate("jes.minimap.height",th,
            {.duration=.16*JES::theme.animations,.initial=th,.easing=vw::Easing::out_cubic})));
        const auto viewport=rails.lower_left_bounds(output,sw,bottom,std::max(h,th),"map",side);
        const float x=viewport.x+inset;
        const float rest_y=std::max(0.f,bottom-h-inset);
        const float y=std::lerp(bottom,rest_y,std::clamp(slide,0.f,1.f));
        if(!side&&!JES::theme.barOnTop)rails.map_corner.observe(bottom-y-h,std::min(h,bottom-y),inset);
        else rails.map_corner.observe(0.f,0.f,0.f);
        const bool interactive=visible;
        auto map=views::MiniMap(ui,m,w,h,interactive);
        ui.move(map,x,y); ui.clip(map,viewport);
        if (interactive) ui.keyboard([&](const vw::KeyEvent& key) {
            if (key.name!="Escape") return false;
            if (m.editing) m.editing=false;
            else if (m.deleting) {m.deleting=false;m.pending_delete.reset();}
            else if (m.full) m.expand();
            else actions.close_map();
            return true;
        },m.full?vw::Keyboard::on_demand:vw::Keyboard::none);
        std::vector<std::array<std::int32_t,4>> regions;
        if (interactive) {
            const float ox=std::max(x,viewport.x);
            rails.popup_input(regions,ox,y,std::min(x+w,viewport.x+viewport.width)-ox,h,sw,bottom);
        }
        ui.surface({.width=0,.height=0,.anchor=vw::anchor::fill,.layer=vw::Layer::top,.exclusive_zone=-1,
                    .surface_namespace="minimap",.output=output.name,.input_regions=std::move(regions)});
    });

    app.surface([&](vw::Ui& ui) {
        auto& preview = actions.lock_preview;
        const bool jwindow_target = rails.popup_visible() && actions.jwindow.open && !actions.picking_lock_background;
        const float slide = vw::animate("jwindow.popup", jwindow_target ? 1.f : 0.f,
            {.duration = .25 * JES::theme.animations, .initial = 0.f, .easing = vw::Easing::out_cubic});
        const bool standalone = !actions.jwindow.open && preview.open && !actions.picking_lock_background;
        const bool in_jwindow = jwindow_target || (!standalone && slide > 0.f);
        const bool lock_tab = !in_jwindow || actions.jwindow.tab == 1;
        const auto* addon= in_jwindow ? actions.jwindow.addons.at(actions.jwindow.tab) : nullptr;
        const bool addon_tab = addon!=nullptr;
        const bool interactive = jwindow_target || standalone;
        if ((!in_jwindow && !standalone) || actions.picking_lock_background) {
            rails.jwindow_corner.observe(0.f,0.f,0.f); return;
        }
        JES::spectralium::ButtonFrame frame(lock_preview_buttons);
        const auto screen = vw::current_output();
        const float sw = screen.width ? float(screen.width) : 1024.f;
        const float sh = screen.height ? float(screen.height) : 700.f;
        float about_width = 700.f;
        if (in_jwindow && !lock_tab && !addon_tab) {
            actions.jwindow.apply_extras();
            for (int row = 0; row < 8; ++row)
                about_width = std::max(about_width, 314.f + actions.jwindow.data(row).size() * 8.5f);
            about_width = std::max(about_width, 375.f + std::max(actions.jwindow.system_pkgs().size(),
                                                               actions.jwindow.user_pkgs().size()) * 8.5f);
        }
        const float pad = JES::theme.margins, gap = JES::theme.spacing, font = JES::theme.fontSize;
        const float inset=std::max(0.f,JES::theme.wtw);
        const bool side=in_jwindow&&rails.side_bar();
        const float bar_extent=JES::theme.panelHeight()+inset;
        const float max_w=std::max(1.f,std::min(sw-24.f,sw-2.f*inset-(side?bar_extent:0.f)));
        const float target_w=in_jwindow ? std::max(1.f,std::min(max_w,lock_tab?1160.f:addon_tab?float(addon->width):std::min(about_width,1240.f)))
                                       : std::clamp(sw-24.f,510.f,950.f);
        const float blocked_bottom=in_jwindow&&!side&&!JES::theme.barOnTop?bar_extent:0.f;
        const float bottom=std::max(0.f,sh-blocked_bottom);
        const float about_height=std::ceil(font*1.5f+2.f*gap+3.f+12.f*(font+gap)+2.f*pad+4.f);
        const float max_h=std::max(1.f,side?sh-2*inset:std::min(sh-24.f-JES::theme.panelHeight(),bottom-2*inset));
        const float target_h=in_jwindow?std::max(1.f,std::min(max_h,lock_tab?570.f:addon_tab?float(addon->height):about_height))
                                      :std::clamp(sh-24.f,425.f,555.f);
        const float w=in_jwindow?std::min(max_w,float(vw::animate("jwindow.width",target_w,
            {.duration=.14*JES::theme.animations,.initial=target_w,.easing=vw::Easing::out_cubic}))):target_w;
        const float h=in_jwindow?std::min(max_h,float(vw::animate("jwindow.height",target_h,
            {.duration=.14*JES::theme.animations,.initial=target_h,.easing=vw::Easing::out_cubic}))):target_h;
        const auto viewport=rails.lower_left_bounds(screen,sw,in_jwindow?bottom:sh,std::max(h,target_h),"jwindow",side);
        const float x=in_jwindow?viewport.x+inset:std::max(0.f,(sw-w)*.5f);
        const float rest_y=std::max(0.f,bottom-h-inset);
        const float y=in_jwindow?std::lerp(bottom,rest_y,std::clamp(slide,0.f,1.f))
                               :std::max(0.f,(sh-h)*.5f);
        if(in_jwindow&&!side&&!JES::theme.barOnTop)
            rails.jwindow_corner.observe(bottom-y-h,std::min(h,bottom-y),inset);
        else rails.jwindow_corner.observe(0.f,0.f,0.f);
        const float radius=JES::theme.rad(0);
        const auto place_popup=[&](vw::Widget panel,float dx,float dy){
            ui.move(panel,dx,dy);
            if(in_jwindow)ui.clip(panel,viewport);
        };
        const float nav = std::clamp(w * .28f, 140.f, 200.f);
        const float content_x = in_jwindow ? nav + pad + gap : 0.f;
        const float content_y = in_jwindow ? pad : 0.f;
        const float content_w = in_jwindow ? std::max(1.f, w - content_x - pad) : w;
        const float content_h = in_jwindow ? std::max(1.f, h - content_y - pad) : h;
        if (in_jwindow)
            place_popup(views::JwindowFrame(ui, actions.jwindow, actions, w, h, nav, pad, gap, font, radius), x, y);
        if (addon_tab) {
            const auto body=actions.jwindow.addons.draw(ui,actions.jwindow.tab,x+content_x,y+content_y,
                    content_w,content_h,pad,gap,font);
            ui.clip(body,viewport);
        } else if (!lock_tab) {
            place_popup(views::JwindowAbout(ui, actions.jwindow, actions, content_w, content_h, pad, gap, font),
                    x + content_x, y + content_y);
        } else {
            const auto snapshot = make_snapshot();
            preview.update_clock();
            preview.date = state.current_date.empty() ? "Дата" : state.current_date;
            preview.weather = snapshot.vars.get_wthr_str();
            if (preview.weather.empty()) preview.weather = "Погода недоступна";
            preview.track = snapshot.vars.get_plr_title();
            if (preview.track.empty()) preview.track = "Ничего не играет";
            preview.artist = snapshot.vars.get_plr_artist();
            const float flash = preview.pulse();
            const float failure = preview.failure();
            if (flash > 0 || failure > 0) vw::request_animation_continuation();
            place_popup(views::LockPreview(ui, preview, actions, content_w, content_h, flash, failure, in_jwindow),
                    x + content_x, y + content_y);
        }
        if (interactive) ui.keyboard([&, in_jwindow, lock_tab](const vw::KeyEvent& key) {
            if (key.name == "Escape") {
                if (in_jwindow) actions.jwindow_close(); else preview.close();
                return true;
            }
            const bool vertical_tab = key.shift && !key.ctrl && !key.alt && !key.super &&
                                      (key.name=="Up" || key.name=="Down");
            if (in_jwindow && (key.name=="Tab" || key.name=="ISO_Left_Tab" || vertical_tab)) {
                if (!key.repeat) {
                    const auto next=actions.jwindow.cycle(key.name=="ISO_Left_Tab" || key.name=="Up");
                    if (next<0) actions.jwindow.back_focused=true;
                    else actions.jwindow_nav(next);
                }
                return true;
            }
            if (in_jwindow && actions.jwindow.back_focused &&
                (key.name=="Return" || key.name=="KP_Enter")) {
                if (!key.repeat) actions.jwindow_nav(-1);
                return true;
            }
            if (lock_tab && !preview.aod && (key.name == "space" || key.name == "Space")) {
                if (!key.repeat) preview.flash();
                return true;
            }
            if (lock_tab && !preview.aod && (key.name == "Return" || key.name == "KP_Enter")) {
                if (!key.repeat) preview.reject();
                return true;
            }
            return false;
        }, addon && addon->worker && addon->worker->view.composer
            ? vw::Keyboard::exclusive : vw::Keyboard::on_demand);
        std::vector<std::array<std::int32_t, 4>> regions;
        if(interactive){
            const float ox=std::max(x,viewport.x);
            rails.popup_input(regions,ox,y,std::min(x+w,viewport.x+viewport.width)-ox,h,sw,viewport.height);
        }
        ui.surface({.width = 0, .height = 0, .anchor = vw::anchor::fill, .layer = in_jwindow ? vw::Layer::top : vw::Layer::overlay,
                    .exclusive_zone = -1, .surface_namespace = in_jwindow ? "jes-jwindow" : "jes-lock-preview",
                    .input_regions = std::move(regions)});
    });

    app.surface([&](vw::Ui& ui) {
        auto& center = actions.plugin_center;
        const bool open = !actions.panels.active.empty();
        const float slide = sample_right_popup(state, actions, rails).panel;
        const bool interactive = rails.popup_visible() && open && slide > 0.f;
        const bool plugin_lane = actions.panels.active == "plugin" ||
            (!open && actions.panel_model.id == "plugin" && slide > 0.f);
        const bool clock_lane = actions.weather_open || actions.calendar.open ||
            bridge_frame.visible[0] > 0.f || bridge_frame.visible[1] > 0.f;
        const bool another_popup = actions.power.open || (!plugin_lane && clock_lane);
        const auto output = vw::current_output();
        const int sw = output.width ? static_cast<int>(output.width) : 1024;
        const int sh = output.height ? static_cast<int>(output.height) : 700;
        const int gap = std::max(0, static_cast<int>(std::lround(JES::theme.wtw)));
        const int bar = std::max(0, static_cast<int>(std::lround(JES::theme.panelHeight())));
        const bool top = JES::theme.barOnTop, side = rails.side_bar();
        // One dock, one set of bounds and one animation for all four tabs.
        const auto docks = JES::plugin_clock_dock(sw,sh,bar,gap,side,plugin_lane && clock_lane);
        const auto box = JES::PluginCenter::geometry(docks.panel_width+gap,
            docks.panel_height+bar+2*gap,bar,gap,side?false:top,side?1.f:slide,interactive);
        const float width=box.width, height=box.height;
        const float nav=std::min(width*.40f,(width<360.f?88.f:106.f));
        const float pad=std::min(8.f,width*.04f);
        const float body_width=std::max(1.f,width-nav-2*pad-6.f);
        const float radius=side?rails.side_radius(width,slide):JES::theme.rad(0);
        const float lane_width=width+(side?float(gap):0.f);
        const int ordinary_offset = side?rails.popup_side_margin("bar-panel",output,height,JES::vertical_bar::Dock::bottom)
            :rails.popup_dock_margin("bar-panel",output,width,float(gap),float(gap));
        const int offset = docks.panel_inset?std::max(ordinary_offset,bar+gap)+docks.panel_inset:ordinary_offset;
        const auto configure = [&](std::vector<std::array<std::int32_t,4>> regions) {
            ui.surface({.width=lane_width,.height=float(box.lane),
                .anchor=side?rails.side_anchor()|vw::anchor::bottom:rails.bar_edge()|vw::anchor::right,.layer=vw::Layer::overlay,
                .margin=side?rails.side_margin(0,0,offset):top?vw::Margin{offset,gap,0,0}:vw::Margin{0,gap,offset,0},
                .exclusive_zone=-1,.surface_namespace="jes-bar-panel",.input_regions=std::move(regions),
                .on_closed=[&actions]{actions.close_panel();}});
        };
        // Keep the layer configured with the final geometry while parked.
        // No real content, input region, keyboard focus or plugin work while hidden.
        if (slide <= 0.f || (!open && another_popup)) {
            rails.panel_corner.observe(0.f,0.f,0.f);
            ui.rectangle({.width=1,.height=1,.color=vw::rgba(0)});
            configure({});
            return;
        }

        JES::spectralium::ButtonFrame frame(popup_buttons);
        if (open) {
            if (actions.panels.active == "plugin") {
                actions.panel_model = {.id="plugin",.title="Plugins"};
                center.reload();
                center.sample();
            } else {
                JES::VarsData data;
                {
                    std::lock_guard lock(vars_rt.mtx);
                    data = state.vars;
                }
                actions.panel_model = actions.panels.model(data);
            }
        }
        const bool plugin = actions.panel_model.id == "plugin";
        auto panel = views::BarPanel(ui,actions.panel_model,actions,width,height,radius,nav,pad,body_width);
        if (plugin) {
            const float h=std::max(1.f,height-40.f-pad);
            auto body=center.draw(ui,actions,body_width,h);
            ui.move(body,pad,40.f);
            ui.clip(body,{.x=pad,.y=40.f,.width=body_width,.height=h});
            panel.end=ui.scene().rectangles.size();
        }
        const float x=side?rails.side_slide(width,slide):0.f;
        if(side)rails.panel_corner.observe(rails.side_clearance(width,slide),
            std::min(lane_width,x+width)-std::max(0.f,x),float(gap));
        else rails.panel_corner.observe(top?box.y:float(box.lane-box.height)-box.y,
            std::min(float(box.lane),box.y+height)-std::max(0.f,box.y),float(gap));
        ui.move(panel,x,box.y);
        std::vector<std::array<std::int32_t,4>> regions;
        if (box.interactive) rails.popup_input(regions,x,box.y,width,height,lane_width,float(box.lane));
        if (interactive) ui.keyboard([&, plugin](const vw::KeyEvent& key) {
            if (key.name == "Escape") actions.close_panel();
            else if (plugin && (key.name == "Left" || key.name == "Page_Up")) center.turn(-1);
            else if (plugin && (key.name == "Right" || key.name == "Page_Down")) center.turn(1);
            else return false;
            return true;
        }, !plugin && actions.panel_model.password ? vw::Keyboard::exclusive : vw::Keyboard::on_demand);
        configure(std::move(regions));
    });

    bridge_shader = std::filesystem::path(JES::get_exe_dir()) / "popup-bridge.vws";
    if (!std::filesystem::is_regular_file(bridge_shader))
        bridge_shader = std::filesystem::path(actions.scripts_path).parent_path() / "shaders/popup-bridge.vws";
    has_bridge_shader = std::filesystem::is_regular_file(bridge_shader);
    bridge_started = SteadyClock::now();
    if (!has_bridge_shader) std::cerr << "[popup] popup-bridge.vws not found\n";


    app.surface([&](vw::Ui& ui) {
        JES::spectralium::ButtonFrame frame(calendar_buttons);
        const auto output = vw::current_output();
        const auto now = std::chrono::steady_clock::now();
        const int gap = static_cast<int>(std::lround(JES::theme.wtw));
        const bool side=rails.side_bar();
        const int sw=output.width?int(output.width):1024, sh=output.height?int(output.height):700;
        const int bar=std::max(0,int(std::lround(JES::theme.panelHeight())));
        const auto panel_slide=sample_right_popup(state,actions,rails).panel;
        const bool plugin_lane=actions.panels.active=="plugin" ||
            (actions.panels.active.empty() && actions.panel_model.id=="plugin" && panel_slide>0.f);
        const bool clock_lane=actions.weather_open || actions.calendar.open ||
            bridge_frame.visible[0]>0.f || bridge_frame.visible[1]>0.f;
        const auto docks=JES::plugin_clock_dock(sw,sh,bar,gap,side,plugin_lane && clock_lane);
        const int lane=docks.clock_width;
        const int weather_width=side?lane:std::max(1,(lane-2*gap)*380/740);
        const int calendar_width = side?weather_width:std::max(1,lane-2*gap-weather_width);
        const int surface_width=side?weather_width+gap:lane;
        const int side_panel_h=std::clamp((int(output.height?output.height:700)-2*gap)/2,130,289);
        const int height=side?2*side_panel_h+2*gap:289+2*gap;
        const JES::BridgeLayout layout = side
            ? JES::BridgeLayout{float(height),{float(side_panel_h),float(side_panel_h)},float(gap)}
            : JES::BridgeLayout{float(lane),{float(weather_width),float(calendar_width)},float(gap)};
        const std::array open{rails.popup_visible() && actions.weather_open, rails.popup_visible() && actions.calendar.open};
        const auto sample = [&] {
            const float elapsed = std::chrono::duration<float>(now - bridge_started).count();
            return layout.sample(bridge_from, bridge_to, bridge_duration > 0 ? elapsed / bridge_duration : 1);
        };
        if (layout != current_bridge_layout) {
            bridge_frame = bridge_from = bridge_to = layout.rest(bridge_open);
            current_bridge_layout = layout;
            bridge_duration = 0;
        } else {
            bridge_frame = sample();
        }
        if (open != bridge_open) {
            bridge_from = bridge_frame;
            bridge_to = layout.rest(open);
            bridge_started = now;
            bridge_duration = ((open[0] && open[1]) || bridge_frame.join > 0 ? .55f : .25f) * JES::theme.animations;
            bridge_open = open;
            bridge_frame = sample();
        }
        if (std::chrono::duration<float>(now - bridge_started).count() < bridge_duration)
            vw::request_animation_continuation();
        if (bridge_frame.visible[0] <= 0) {
            weather_glyph_motion.reset();
            forecast_glyph_motion.reset();
        }
        if (!open[0] && !open[1] && bridge_frame.visible[0] <= 0 && bridge_frame.visible[1] <= 0)
            return;

        struct ThemeRestore {
            JES::Theme original = JES::theme;
            ~ThemeRestore() { JES::theme = std::move(original); }
        } theme_restore;
        auto& theme = JES::theme;
        const vw::AnimationOptions animation{.duration = .25f * theme.animations};
        const auto animate = [&](std::string key, float target) {
            return static_cast<float>(vw::animate("jes.top-popups." + key, target, animation));
        };
        const int bar_offset = static_cast<int>(std::lround(theme.panelHeight()));
        const float calendar_base = std::clamp(290.f - float(bar_offset), 160.f, 289.f);
        // Weather is the taller panel. Calendar expands to its height as the seam closes.
        const float weather_height = side?float(side_panel_h):289.f;
        const float calendar_height = side?weather_height:std::lerp(calendar_base, weather_height, bridge_frame.join);
        theme.fontSize = std::clamp(animate("font", theme.fontSize), 8.f, 21.f);
        theme.mainRad = animate("radius", theme.mainRad);
        const auto color = [&](const char* role, vw::Color& target) {
            for (std::size_t channel = 0; channel < target.size(); ++channel)
                target[channel] = animate(std::string(role) + std::to_string(channel), target[channel]);
        };
        color("background", theme.bg1);
        color("well", theme.bg2);
        color("accent", theme.accent);
        color("font-color", theme.font);
        color("secondary-font", theme.base05);

        const std::array heights{weather_height, calendar_height};
        const std::array widths{weather_width,calendar_width};
        std::array<float,2> x{}, y{};
        std::vector<std::array<std::int32_t, 4>> regions;
        std::vector<float> shader_data;
        for (int i = 0; i < 2; ++i) {
            x[i]=side?rails.side_slide(float(widths[i]),bridge_frame.visible[i]):bridge_frame.x[i];
            y[i]=side?bridge_frame.x[i]:theme.barOnTop
                ? std::lerp(-heights[i], float(gap), bridge_frame.visible[i])
                : std::lerp(float(height), float(height) - heights[i] - gap, bridge_frame.visible[i]);
            if(open[i])rails.popup_input(regions,x[i],y[i],widths[i],heights[i],surface_width,height);
            shader_data.insert(shader_data.end(), {x[i],y[i],float(widths[i]),
                bridge_frame.visible[i]>0?heights[i]:0.f});
        }
        const bool fallback = !has_bridge_shader;
        if (has_bridge_shader) {
            if(side) shader_data.insert(shader_data.end(), {JES::theme.wtw,float(rails.right_bar())});
            ui.rectangle({
                .width = float(surface_width), .height = float(height),
                .color = theme.bg1, .border_color = theme.bg2,
                .shader = bridge_shader.string(),
                .shader_params = {bridge_frame.join, theme.mainRad, JES::surface_opacity(theme, .85f),float(side)},
                .shader_data = std::move(shader_data)
            });
        }
        if (bridge_frame.visible[0] > 0) {
            bool refresh_weather=false;
            {
                std::lock_guard lock(vars_rt.mtx);
                if (!weather_model_ready || weather_model_source!=state.vars.wthr) {
                    weather_model_source=state.vars.wthr;
                    refresh_weather=weather_model_ready=true;
                }
            }
            if (refresh_weather) actions.weather=JES::WeatherModel::from_json(weather_model_source);
            const auto icon = weather_glyph_motion.sample(
                static_cast<JES::dycon::Glyph>(actions.weather.kind),true,open[0],
                theme.animations>0.f,now);
            actions.weather.previous=static_cast<int>(icon.visual.from);
            actions.weather.progress=icon.visual.mix;
            actions.weather.drift=icon.visual.drift;
            actions.weather.rainPhase=icon.visual.rain_phase;
            actions.weather.rainStrength=icon.visual.rain_strength;
            if(icon.tick) vw::request_animation_continuation();
            const float n = static_cast<float>(actions.weather.forecast.size());
            actions.weather_max_offset = std::max(0.f, n * 70 + std::max(0.f, n - 1) * (33 - theme.margins)
                                                  - (weather_width - 2 * theme.margins - 6));
            actions.weather_offset = std::clamp(actions.weather_offset, 0.f, actions.weather_max_offset);
            const float scroll = animate("scroll", actions.weather_offset);
            // Forecast cards share one weather phase, independent of the
            // current conditions. Only visible precipitation keeps it alive.
            const float forecast_height = 96.f - theme.margins;
            const float day_icon = forecast_height < 75.f ? 25.f : 30.f;
            const float clip_x = x[0] + theme.margins + 3.f;
            const float clip_y = y[0] + weather_height - forecast_height - theme.margins + 3.f;
            const float clip_left = std::max(clip_x, 0.f);
            const float clip_right = std::min(clip_x + weather_width - 2.f * theme.margins - 6.f,
                                              float(surface_width));
            const float icon_y = clip_y + theme.fontSize + 5.f;
            const bool forecast_visible = open[0] && clip_right > clip_left &&
                icon_y + day_icon > std::max(clip_y, 0.f) &&
                icon_y < std::min(clip_y + forecast_height - 6.f, float(height));
            const auto loops_here = [&](std::size_t i) {
                const auto kind = static_cast<JES::dycon::Glyph>(actions.weather.forecast[i].kind);
                const float icon_x = clip_x - scroll + float(i) * (103.f - theme.margins)
                    + (70.f - day_icon) * .5f;
                return forecast_visible && JES::dycon::loops(kind) &&
                    icon_x + day_icon > clip_left && icon_x < clip_right;
            };
            bool animate_forecast = false;
            for (std::size_t i=0; i<actions.weather.forecast.size(); ++i)
                animate_forecast |= loops_here(i);
            const auto forecast = forecast_glyph_motion.sample(JES::dycon::Glyph::snow,
                animate_forecast, animate_forecast, theme.animations>0.f, now);
            for (std::size_t i=0; i<actions.weather.forecast.size(); ++i) {
                auto& day = actions.weather.forecast[i];
                const bool moving = loops_here(i);
                day.drift = moving ? forecast.visual.drift : 0.f;
                day.rainPhase = moving ? forecast.visual.rain_phase : 0.f;
                day.rainStrength = moving ? forecast.visual.rain_strength : 0.f;
                day.snowPhase = moving ? forecast.snow_phase : -1.f;
            }
            if (forecast.tick) vw::request_animation_continuation();
            const float headline_size=weather_headline.size_for(actions.weather.temperature,theme.fontFamily,
                theme.fontSize,(weather_width-26.f)*.5f);
            ui.move(views::WeatherPopup(ui, actions.weather, actions, weather_width, height,
                                      y[0], scroll, weather_height, fallback, headline_size), x[0], 0);
        }
        if (bridge_frame.visible[1] > 0) {
            actions.calendar_model = actions.calendar.model();
            if (actions.holiday_cell && *actions.holiday_cell < actions.calendar_model.cells.size() &&
                now - actions.holiday_since >= std::chrono::milliseconds(500))
                actions.calendar_model.tooltip = actions.calendar_model.cells[*actions.holiday_cell].holiday;
            ui.move(views::CalendarPopup(ui, actions.calendar_model, actions, calendar_width,
                                        calendar_height, height, y[1], fallback), x[1], 0);
        }
        if(rails.popup_visible()) ui.keyboard([&](const vw::KeyEvent& key) {
            if (key.name == "Escape") {
                if (actions.weather_open && (!actions.calendar.open || actions.weather_last)) actions.weather_open = false;
                else actions.calendar.close();
            } else if (actions.calendar.open && key.name == "Left") actions.calendar_move(-1);
            else if (actions.calendar.open && key.name == "Right") actions.calendar_move(1);
            else return false;
            return true;
        }, vw::Keyboard::on_demand);
        const int side_gap = side?rails.popup_side_margin("clock",output,float(height),JES::vertical_bar::Dock::center):0;
        const int clock_side = side && docks.clock_side
            ? std::max(side_gap,rails.popup_side_margin("bar-panel",output,float(docks.panel_height),
                JES::vertical_bar::Dock::bottom)+docks.clock_side) : side_gap;
        const auto clock_anchor=side?rails.side_anchor()|vw::anchor::top:
            rails.bar_edge()|(docks.clock_left>=0?vw::anchor::left:0u);
        const int clock_left=std::max(0,docks.clock_left);
        ui.surface({
             .width = surface_width, .height = height, .anchor = clock_anchor, .layer = vw::Layer::top,
            .margin = side?rails.side_margin(std::max(0,(int(output.height)-height)/2),0,clock_side):
                theme.barOnTop ? vw::Margin{bar_offset+gap, 0, 0, clock_left} : vw::Margin{0, 0, bar_offset+gap, clock_left},
            .exclusive_zone = -1, .surface_namespace = "jes-weather-calendar",
            .input_regions = std::move(regions)
        });
    });

    app.surface([&](vw::Ui& ui) {
        JES::spectralium::ButtonFrame frame(power_buttons);
        if (!rails.popup_visible() || !actions.power.open) return;
        const auto output = vw::current_output();
        const float width = output.width ? static_cast<float>(output.width) : 1280.0f;
        const float height = output.height ? static_cast<float>(output.height) : 720.0f;
        const float panel_height = std::min({260.0f, (width + 8.0f * JES::theme.margins - 4.0f * JES::theme.spacing) / 5.0f, height});
        ui.rectangle({
            .width = width, .height = height, .color = vw::rgba(0),
            .input = {.on_click = [&](const vw::ClickEvent&) { actions.power.close(); }}
        });
        views::PowerOverlay(ui, actions.power, actions, width, height, panel_height);
        ui.keyboard([&](const vw::KeyEvent& key) {
            if (key.name == "Escape") actions.power.close();
            else if (key.name == "Left") actions.power.move(-1);
            else if (key.name == "Right") actions.power.move(1);
            else if (key.name == "Return" || key.name == "KP_Enter") {
                if (!key.repeat) actions.power_activate(actions.power.selected);
            } else return false;
            return true;
        }, vw::Keyboard::exclusive);
        ui.surface({
            .width = 0, .height = 0,
            .anchor = vw::anchor::top | vw::anchor::bottom | vw::anchor::left | vw::anchor::right,
            .layer = vw::Layer::overlay, .exclusive_zone = -1, .surface_namespace = "jes-power"
        });
    });

    app.surface([&](vw::Ui& ui) {
        JES::spectralium::ButtonFrame frame(wallpaper_buttons);
        const bool open = rails.popup_visible() && actions.wallpaper.open;
        const float slide = vw::animate("jes.wallpaper.slide", open ? 1.f : 0.f,
            {.duration = .25 * JES::theme.animations, .initial = 0.0, .easing = vw::Easing::out_cubic});
        if (!open && slide <= 0) { rails.wall_corner.observe(0.f,0.f,0.f); return; }

        const auto output = vw::current_output();
        const int gap = std::max(0, static_cast<int>(JES::theme.wtw));
        const int bar_offset = static_cast<int>(JES::theme.panelHeight()) + gap;
        const float screen_width = output.width ? std::max(96.f,float(output.width)
            -(rails.side_bar()?JES::theme.panelHeight()+gap:0.f)) : 900.f;
        const float screen_height = output.height ? float(output.height) : 700.f;
        const bool sidebar = screen_width - 2*gap >= 720.f &&
                             screen_height - bar_offset - 2*gap >= 540.f;
        const float width = std::clamp(screen_width - 2 * gap, 80.f, sidebar ? 1060.f : 900.f);
        const float cap = std::clamp(screen_height - bar_offset - 2 * gap, 120.f, sidebar ? 780.f : 620.f);
        const float picker_pad=JES::theme.mar(1);
        const float sidebar_chrome=2*picker_pad+59.f+4*JES::theme.spacing;
        const float content_w=width-2*picker_pad-(sidebar ? 168.f+JES::theme.spacing : 0.f);
        const float ratio=std::clamp(screen_height/screen_width,.35f,sidebar ? .63f : .8f);
        const float captions=actions.wallpaper.catalog_mode() || actions.wallpaper.theme_search() ? 45.f : 27.f;
        const float desired=(content_w/3-10)*ratio;
        const float preview_height=sidebar ? std::floor(std::min(desired,(cap-sidebar_chrome)/3.f-captions)) : desired;
        const float height=sidebar ? std::min(cap,actions.wallpaper.tab=="shader" ?
            516.f : sidebar_chrome+3*(preview_height+captions)) : cap;
        const bool side=rails.side_bar();
        const float x=side?rails.side_slide(width,slide):0.f;
        const float y = side?float(gap):JES::theme.barOnTop
            ? std::lerp(-height, float(gap), slide)
            : std::lerp(height + gap, 0.f, slide);
        const float lane_width=width+(side?JES::theme.wtw:0.f);
        const float radius = side?rails.side_radius(width,slide):
            JES::spectralium::slideRadius(JES::theme.rad(0), JES::theme.barOnTop ? y : gap-y, gap);
        if(side)rails.wall_corner.observe(rails.side_clearance(width,slide),
            std::min(lane_width,x+width)-std::max(0.f,x),JES::theme.wtw);
        else rails.wall_corner.observe(JES::theme.barOnTop?y:float(gap)-y,
            std::min(height+gap,y+height)-std::max(0.f,y),float(gap));
        const auto picker = views::WallpaperPicker(ui, actions.wallpaper, actions, width, height, preview_height, radius,
                                                 actions.picking_lock_background, sidebar, y);
        ui.move(picker, x, y);
        // The surface already clips to its square bounds. Intersecting the
        // translated gradient clip again moves its rounding to the cut edge.

        std::shared_ptr<vw::TextFieldState> search;
        for (const auto& field : ui.scene().text_fields)
            if (field.id=="jes.wallpaper.search") { search=field.state; break; }
        if (open && actions.wallpaper.take_grid_focus() && search) {
            search->focused=false;
            search->anchor.reset();
        }
        if (open) ui.keyboard([&,search](const vw::KeyEvent& key) {
            auto& wall=actions.wallpaper;
            if (wall.handle_theme_key(key)) return true;
            if (key.name == "Escape") { actions.wall_close(); return true; }
            if (key.ctrl || key.alt || key.super) return false;
            if (key.name=="Tab" || key.name=="ISO_Left_Tab") {
                if (!key.repeat && search) {
                    search->focused=!search->focused;
                    search->anchor.reset();
                    if (!search->focused && !wall.chosen_card()) wall.move_card(0,0);
                }
                return true;
            }
            if (search && search->focused) return false;
            const int dx=(key.name=="Right")-(key.name=="Left");
            const int dy=(key.name=="Down")-(key.name=="Up");
            const auto change_parameter=[&](int direction, bool activate) {
                if (wall.parameter.empty()) wall.cycle_parameter(1);
                const auto& param=wall.parameter;
                if (param=="media") wall.cycle_media(direction);
                else if (param=="style") actions.wall_accent();
                else if (param=="theme") actions.wall_theme(direction);
                else if (param=="hue") actions.wall_hue(direction);
                else if (param=="catalog") actions.wall_catalog_mode();
                else if (param=="collection") actions.wall_collection(activate?!wall.anime_mode():direction>0);
                else if (activate && param=="scan") actions.wall_scan_themes();
            };
            if (dx || dy) {
                if (key.shift) {
                    if (dy) wall.cycle_parameter(dy);
                    else if (!key.repeat) change_parameter(dx,false);
                } else wall.move_card(dx,dy);
                return true;
            }
            if (key.name=="Return" || key.name=="KP_Enter") {
                if (!key.repeat) {
                    if (key.shift) change_parameter(1,true);
                    else if (auto entry=wall.chosen_card()) actions.wall_pick(std::move(*entry));
                }
                return true;
            }
            return false;
        }, vw::Keyboard::exclusive);
        std::vector<std::array<std::int32_t, 4>> regions;
        if(open)rails.popup_input(regions,x,y,width,height,lane_width,height+gap);
        const int offset = side?rails.popup_side_margin("wall-picker",output,height,JES::vertical_bar::Dock::top)
            :rails.popup_dock_margin("wall-picker",output,width,float(gap),float(gap));
        ui.surface({.width = lane_width, .height = height + gap,
            .anchor = side?rails.side_anchor()|vw::anchor::top:rails.bar_edge()|vw::anchor::left,
            .layer = vw::Layer::overlay, .margin = side?rails.side_margin(0,0,offset):vw::Margin{JES::theme.barOnTop ? offset : 0, 0, JES::theme.barOnTop ? 0 : offset, gap},
            .exclusive_zone = -1, .surface_namespace = "wall-picker",
            .input_regions = std::move(regions)});
    });
}

} // namespace JES::app
