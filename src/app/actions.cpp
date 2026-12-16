#include "app/actions.hpp"
#include "app/settings.hpp"
#include "utils/utils.hpp"
#include <sys/timerfd.h>

namespace JES::app {

void AppActions::toggle_map() {
        minimap.toggle();
        if (minimap.open && jwindow.open) jwindow_close();
        if (wm_runtime) wm_runtime->map_visible.store(minimap.open);
    }

void AppActions::close_map() {
        minimap.close();
        if (wm_runtime) wm_runtime->map_visible.store(false);
    }

const char* AppActions::jwindow_logo() const {
        return jwindow_caret ? "> Just Enough Shell _" : "> Just Enough Shell  ";
    }

void AppActions::arm_jwindow_blink(bool enabled) {
        jwindow_caret = false;
        if (jwindow_blink_fd < 0) return;
        const itimerspec schedule = enabled ? itimerspec{{1, 0}, {1, 0}} : itimerspec{};
        timerfd_settime(jwindow_blink_fd, 0, &schedule, nullptr);
    }

void AppActions::jwindow_tab(int tab) {
        if (!jwindow.open || tab < 0 || tab >= jwindow.tab_count()) return;
        if (tab == 0) {
            if (picking_lock_background) wall_close();
            lock_preview.close();
            // The refresh is lightweight and runs on a tab selection, not per frame.
            jwindow.refresh(settings.current_cfg.wm);
            jwindow.request_extras(scripts_path);
        } else if (tab == 1) {
            if (jwindow.tab != 1 || !lock_preview.open) lock_preview.toggle_preview("edit");
        } else {
            if (picking_lock_background) wall_close();
            lock_preview.close();
        }
        jwindow.tab = tab;
        jwindow.back_focused=false;
        jwindow.inside_group = !jwindow.group(tab).empty();
        jwindow.addons.visible(tab);
    }

void AppActions::jwindow_nav(int tab) {
        if (tab<0) { jwindow.inside_group=false; jwindow.back_focused=false; return; }
        jwindow_tab(jwindow.tab_from_nav(tab));
    }

void AppActions::jwindow_close() {
        if (picking_lock_background) wall_close();
        if (jwindow.tab == 1) lock_preview.close();
        jwindow.open = false;
        jwindow.back_focused=false;
        jwindow.addons.visible(-1);
        arm_jwindow_blink(false);
    }

void AppActions::toggle_jwindow(const std::string& tab) {
        if (!tab.empty() && tab != "about" && tab != "lock" && tab != "close" &&
            !tab.starts_with("addon:")) return;
        if ((!jwindow.open && tab!="close") || tab.starts_with("addon:")) jwindow.refresh_addons();
        const int addon=tab.starts_with("addon:") ? jwindow.addons.find(std::string_view(tab).substr(6)) : -1;
        if (tab.starts_with("addon:") && addon<0) return;
        if (minimap.open && tab != "close") close_map();
        if (tab == "close" || (tab.empty() && jwindow.open)) { jwindow_close(); return; }
        if (!jwindow.open) {
            lock_preview.close();
            if (picking_lock_background) wall_close();
            jwindow.open = true;
            arm_jwindow_blink(true);
        }
        const bool keep_root = tab.empty() && !jwindow.inside_group;
        jwindow_tab(addon>=0 ? addon : tab == "lock" ? 1 : tab == "about" ? 0 : jwindow.tab);
        if (keep_root) jwindow.inside_group=false;
    }

void AppActions::open_bar_widget(const std::string& key, const std::string& uuid) {
        if (!PluginConfig::valid_uuid(uuid) || key.empty()) return;
        jwindow.refresh_addons();
        const int addon=jwindow.addons.find(key);
        const auto* tab=jwindow.addons.at(addon);
        // find also accepts a folder prefix for the CLI. Widget clicks must
        // resolve an exact tab and the same UUID after the registry refresh.
        if (!tab || tab->blocked_legacy || tab->key!=key) return;
        const auto manifest=nlohmann::json::parse(tab->manifest,nullptr,false);
        if (!manifest.is_object() || !plugin_api::live_bar(manifest) ||
            PluginConfig::field(manifest,"uuid")!=uuid) return;
        if (jwindow.open && jwindow.tab==addon) { jwindow_close(); return; }
        if (minimap.open) close_map();
        if (!jwindow.open) {
            lock_preview.close();
            if (picking_lock_background) wall_close();
            jwindow.open=true;
            arm_jwindow_blink(true);
        }
        jwindow_tab(addon);
    }

void AppActions::wall_toggle() {
        if (picking_lock_background) { wall_close(); return; }
        wallpaper.toggle();
    }

void AppActions::wall_close() {
        if (picking_lock_background) {
            picking_lock_background = false;
            wallpaper.close_lock_picker();
        } else wallpaper.close();
    }

bool AppActions::can_choose_lock_background() const {
        return jwindow.open && jwindow.tab == 1 && lock_preview.open && lock_preview.editing && !lock_preview.aod;
    }

void AppActions::lock_choose_background() {
        if (!can_choose_lock_background() || picking_lock_background) return;
        picking_lock_background = true;
        lock_preview.error.clear();
        wallpaper.open_lock_picker(lock_preview.background, lock_preview.background_kind);
    }

void AppActions::wall_tab(const std::string& value) { wallpaper.select_tab(value); }

void AppActions::wall_accent() {
    if(picking_lock_background) return;
    const auto value=wallpaper.scheme=="scheme-vibrant"?"classic":"vibrant";
    if(wallpaper.configured_style) {
        if(settings.write_theme_setting("style",value)) settings.reload_config();
        else wallpaper.error="Could not save [tengine].style";
    } else wallpaper.choose_scheme(value);
}

void AppActions::wall_theme(int direction) {
    if(picking_lock_background) return;
    if(wallpaper.configured_mode) {
        const auto& value=*wallpaper.configured_mode;
        const auto index=value=="auto"?0:value=="light"?1:2;
        const auto next=std::array{"auto","light","dark"}[(index+(direction<0?2:1))%3];
        if(settings.write_theme_setting("mode",next)) settings.reload_config();
        else wallpaper.error="Could not save [tengine].mode";
    } else if(wallpaper.cycle_theme(direction)) settings.reload_theme();
}

void AppActions::wall_hue(int direction) { if(!picking_lock_background && wallpaper.cycle_accent_choice(direction)) settings.reload_theme(); }

void AppActions::wall_cache() { if (!picking_lock_background) wallpaper.cache_previews(); }

void AppActions::wall_catalog_mode() { if(wallpaper.open) wallpaper.toggle_catalog(); }

void AppActions::wall_collection(bool anime) { if(wallpaper.open) wallpaper.select_collection(anime); }

void AppActions::wall_scan_themes() { if (!picking_lock_background) wallpaper.scan_themes(); }

void AppActions::wall_select_theme(const std::string& value) { if(wallpaper.open) wallpaper.select_theme(value); }

std::string AppActions::wall_error() const { return picking_lock_background ? lock_preview.error : wallpaper.error; }

void AppActions::wall_card(std::size_t row,std::size_t column,const JES::WallEntry& entry) {
        if (!wallpaper.open) return;
        if (wallpaper.theme_menu()) { wallpaper.cancel_theme_menu(); return; }
        if (wallpaper.card_click(row,column)) wall_pick(entry);
    }

void AppActions::wall_pick(JES::WallEntry entry) {
        if (!wallpaper.open) return;
        if (wallpaper.theme_menu()) { wallpaper.cancel_theme_menu(); return; }
        if (picking_lock_background) {
            if (!can_choose_lock_background()) { wall_close(); return; }
            if ((entry.kind == "image" || entry.kind == "video") &&
                lock_preview.set_background(entry.path, entry.kind)) wall_close();
            return;
        }
        wallpaper.apply(std::move(entry));
    }

void AppActions::weather_scroll(double delta) {
        if (std::isfinite(delta))
            weather_offset = std::clamp(weather_offset + static_cast<float>(delta), 0.0f, weather_max_offset);
    }

void AppActions::show_panel(const std::string& id) {
        if (id == "calendar") {
            if (panels.active != "plugin") close_panel();
            holiday_cell.reset();
            calendar.toggle();
            if (calendar.open) weather_last = false;
            return;
        }
        if (id == "weather") {
            if (panels.active != "plugin") close_panel();
            weather_open = !weather_open;
            if (weather_open) { weather_offset = 0; weather_last = true; }
            return;
        }
        if (id == "power") {
            close_panel();
            power.toggle();
            return;
        }
        if (panels.active == id) close_panel();
        else select_panel(id);
    }

void AppActions::select_panel(const std::string& id) {
        if (panels.active == id) return;
        state->player.open = false;
        power.close();
        if (id != "plugin") {
            weather_open = false;
            calendar.open = false;
        }
        panels.select(id);
        plugin_center.set_visible(id == "plugin");
        vw::set_scroll_offset("jes.panel." + id, 0);
    }

void AppActions::calendar_move(int step) { holiday_cell.reset(); calendar.move(step); }

void AppActions::calendar_year(int step) { holiday_cell.reset(); calendar.move_year(step); }

void AppActions::calendar_today() { holiday_cell.reset(); calendar.today(); }

void AppActions::calendar_hover(std::size_t day, bool inside) {
        if (inside && day < calendar_model.cells.size() && !calendar_model.cells[day].holiday.empty()) {
            holiday_cell = day;
            holiday_since = std::chrono::steady_clock::now();
        } else if (holiday_cell == day) {
            holiday_cell.reset();
        }
    }

void AppActions::power_hover(int index, bool inside) {
        if (inside) power.selected = index;
        else if (power.selected == index) power.selected = -1;
    }

void AppActions::close_panel() { plugin_center.set_visible(false); panels.close(); }

void AppActions::panel_action(std::size_t row, std::size_t cell) { panels.run(row, cell, panel_model); }

void AppActions::toggle_clock() { state->show_date = !state->show_date; }

void AppActions::toggle_launcher() { launcher->toggle(); }

void AppActions::set_workspace_hover(bool inside) { state->workspace_hover = inside; }

void AppActions::click() { state->clicks++; }

void AppActions::exec(const std::string& cmd) { JES::exec_detached(cmd); }

void AppActions::run_script(const std::string& script_with_args) {
        JES::exec_detached(scripts_path + "/" + script_with_args);
    }

void AppActions::scroll_player(double delta) {
        if (delta != 0) run_script(delta < 0 ? "music next" : "music previous");
    }

void AppActions::scroll_volume(double delta) {
        if (!std::isfinite(delta) || delta == 0) return;
        // Apply the relative step before the next wheel event, just like JES in QML.
        JES::exec_command(delta < 0 ? "pamixer -i 5" : "pamixer -d 5");
    }

void AppActions::toggle_player() { close_panel(); state->player.toggle(); }

void AppActions::toggle_player_image() { state->player.toggle_image(); }

void AppActions::change_workspace(int id) {
    if (wm_runtime) wm_runtime->change_workspace(id);
}

void AppActions::power_activate(int index) {
    power.activate(index, settings.current_cfg.logout_command);
}

} // namespace JES::app
