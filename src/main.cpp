// main.cpp
#include <vw/vw.hpp>
#include "bar/hbar.facet.hpp"
#include "bar/vertical_bar.hpp"
#include "bar/popups/player.facet.hpp"
#include "bar/popups/panels.hpp"
#include "bar/popups/plugin_center.hpp"
#include "bar/popups/calendar.hpp"
#include "bar/popups/calendar.facet.hpp"
#include "bar/popups/weather.hpp"
#include "bar/popups/weather.facet.hpp"
#include "bar/popups/bridge_motion.hpp"
#include "wallpaper/wallpaper.hpp"
#include "jes_lib/ui_state.hpp"
#include "wallpaper/picker.facet.hpp"
#include "lock/preview.hpp"
#include "lock/glance_feed.hpp"
#include "lock/appearance.hpp"
#include "lock/preview.facet.hpp"
#include "jwindow/system.hpp"
#include "jwindow/window.facet.hpp"
#include "btime/btime.facet.hpp"
#include "btime/regional_ink.hpp"
#include "minimap/minimap.facet.hpp"
#include "power/power.hpp"
#include "power/power.facet.hpp"
#include "bar/popups/panels.facet.hpp"
#include "bar/popups/player.hpp"
#include "utils/utils.hpp"
#include "jes_lib/jes_bundled_fonts.hpp"
#include "utils/jes_ipc.hpp"
#include "screenpicker/screenpicker.hpp"
#include "notifications/cards.hpp"
#include "osd/osd.hpp"
#include "roundCorners/screen_corner.hpp"
#include "CoreAura/overlay.hpp"
#include <vw/notifications.hpp>
#include <vw/applications.hpp>
#include "launch/launcher.hpp"
#include "jes_shader_manager.hpp"
#include "jes_lib/theme_motion.hpp"
#include "jes_lib/external_themes.hpp"
#include "launch/launcher.facet.hpp"
#include "vars.hpp"
#include "bar/bar.hpp"
#include "bar/adaptive_bar.hpp"
#include "utils/cava.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <filesystem>
#include <cstdlib>
#include <cstdio>
#include <cerrno>
#include <iostream>
#include <string>
#include <csignal>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <sys/inotify.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>
#include <toml++/toml.hpp>
#include <array>
#include <tuple>
#include <vector>
#include <cstdint>

using json = nlohmann::json;

void load_palette(JES::Theme& target, const std::filesystem::path& path, bool base16) {
    std::ifstream input(path);
    if (!input) return;

    try {
        const auto data = json::parse(input);
        auto theme = target;
        using Color = vw::Color JES::Theme::*;
        const std::array<std::tuple<Color, const char*, const char*>, 6> roles{{
            std::tuple<Color, const char*, const char*>{&JES::Theme::bg1, "background1", "base05"},
            {&JES::Theme::bg2, "backgroundAlt1", "base01"},
            {&JES::Theme::accent, "accent", "base08"},
            {&JES::Theme::accent2, "accent2", "base05"},
            {&JES::Theme::font, "font", "base06"},
            {&JES::Theme::fontDark, "fontDark", "base01"}
        }};
        for (const auto& [member, matugen_key, base_key] : roles) {
            const auto hex = data.at(base16 ? base_key : matugen_key).get<std::string>();
            const auto digits = std::string_view(hex).substr(hex.starts_with('#') ? 1 : 0);
            if (digits.size() != 6 || digits.find_first_not_of("0123456789abcdefABCDEF") != digits.npos)
                throw std::runtime_error("invalid palette color");
            theme.*member = JES::Theme::from_hex(hex);
        }
        target = std::move(theme);
    } catch (const std::exception& error) {
        std::cerr << "[theme] " << path << ": " << error.what() << '\n';
    }
}

void load_calendar_colors(JES::Theme& target_theme, const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) return;
    const auto palette = json::parse(input, nullptr, false);
    const auto colors = std::array{
        std::pair{"base05", &target_theme.base05}, std::pair{"base09", &target_theme.base09}, std::pair{"base10", &target_theme.base10},
        std::pair{"base12", &target_theme.base12}, std::pair{"base15", &target_theme.base15}
    };
    for (const auto& [role, target] : colors) {
        const auto value = palette.find(role);
        if (value == palette.end() || !value->is_string()) continue;
        const auto& hex = value->get_ref<const std::string&>();
        const auto digits = std::string_view(hex).substr(hex.starts_with('#') ? 1 : 0);
        if (digits.size() == 6 && digits.find_first_not_of("0123456789abcdefABCDEF") == digits.npos)
            *target = JES::Theme::from_hex(hex);
    }
}

std::string format_date(const std::tm& time, std::string_view pattern) {
    constexpr std::array<std::pair<std::string_view, std::string_view>, 10> tokens{{
        std::pair<std::string_view, std::string_view>{"yyyy", "%Y"},
        {"yy", "%y"}, {"dddd", "%A"}, {"ddd", "%a"}, {"dd", "%d"}, {"d", "%-d"},
        {"MMMM", "%B"}, {"MMM", "%b"}, {"MM", "%m"}, {"M", "%-m"}
    }};
    if (pattern.empty()) pattern = "dd.MM.yyyy";
    std::string format;
    bool literal = false;
    while (!pattern.empty()) {
        if (pattern.starts_with("''")) {
            format += '\'';
            pattern.remove_prefix(2);
            continue;
        }
        if (pattern.front() == '\'') {
            literal = !literal;
            pattern.remove_prefix(1);
            continue;
        }
        const auto token = std::find_if(tokens.begin(), tokens.end(), [&](const auto& entry) {
            return !literal && pattern.starts_with(entry.first);
        });
        if (token != tokens.end()) {
            format += token->second;
            pattern.remove_prefix(token->first.size());
        } else {
            if (pattern.front() == '%') format += '%';
            format += pattern.front();
            pattern.remove_prefix(1);
        }
    }
    char buffer[256]{};
    std::strftime(buffer, sizeof(buffer), format.c_str(), &time);
    return buffer;
}

struct AppState {
    int clicks = 0;
    bool workspace_hover = false;
    bool show_date = false;
    std::string current_time = "";
    std::string current_date = "";
    JES::VarsData vars;
    JES::BarData bar;
    JES::CavaData cava_data;
    JES::PlayerState player;
};

struct AppConfig {
    bool vsync = true;
    bool custom_wallpaper_engine = false;
    bool do_not_disturb = false;
    JES::CoreAuraOptions core_aura;
    bool disable_corners = false;
    bool user_matugen = false;
    JES::external_themes::Config user_gen;
    bool user_gen_valid = true;
    std::vector<std::string> logout_command;
    int  tickrate = 60;
    std::string changeShader;
    std::string wm = "auto";
    std::string wm_type = "auto";
    bool disableCava = false;
    JES::CavaType cava_type = JES::CavaType::stereospec;
    std::string bar_position = "top";
    bool side_bar() const { return bar_position=="left" || bar_position=="right"; }
    bool right_bar() const { return bar_position=="right"; }
    JES::workspace_strip::Options workspaces;
    bool minibar = false;
    float minibarSize = 1920.f;
    bool nanoPlayer = false;
    float nanoPlrSize = 200;
    bool enable_base16 = false;
    bool remember_ui = true;
    JES::PluginConfig plugins;
    std::string theme_mode = "dark";
};

std::optional<AppConfig> load_app_config() {
    AppConfig cfg;
    JES::Theme defaults;
    const char* home = std::getenv("HOME");
    if (!home) return cfg;

    std::filesystem::path config_path = std::filesystem::path(home) / ".config/JES/config.toml";
    if (!std::filesystem::exists(config_path)) {
        std::cerr << "[config] " << config_path << " not found, using defaults." << std::endl;
        try { cfg.user_gen=JES::external_themes::parse(toml::table{},home); }
        catch(const std::exception& e) {
            cfg.user_gen_valid=false;
            std::cerr << "[user_gen] templates.toml: " << e.what() << '\n';
        }
        return cfg;
    }
    try {
        auto tbl = toml::parse_file(config_path.string());
        const auto aura=tbl["CoreAura"];
        cfg.core_aura.enabled=aura["enabled"].value_or(true);
        cfg.core_aura.cpu=aura["cpu"].value_or(true);
        cfg.core_aura.gpu=aura["gpu"].value_or(true);
        cfg.core_aura.battery_health=aura["battery_health"].value_or(true);
        cfg.core_aura.full_charge=aura["full_charge"].value_or(true);
        cfg.core_aura.power_saver=aura["power_saver"].value_or(true);
        cfg.core_aura.errors=aura["errors"].value_or(true);
        cfg.core_aura.kernel_priority_max=std::clamp(aura["kernel_priority_max"].value_or(3),0,7);
        cfg.core_aura.dedup_window_sec=std::clamp(aura["dedup_window_sec"].value_or(30),0,600);
        if (const auto* units=aura["services"].as_array())
            for (const auto& entry : *units) {
                if (cfg.core_aura.services.size()>=64) break;
                if (auto unit=entry.value<std::string>();unit && !unit->empty() && unit->size()<=256)
                    cfg.core_aura.services.push_back(std::move(*unit));
            }
        cfg.core_aura.notification=aura["enableNotifGlif"].value_or(false);
        cfg.core_aura.red_over_25=aura["red_over_25"].value_or(false);
        cfg.core_aura.cpu_threshold=static_cast<unsigned>(std::clamp(aura["cpu_threshold"].value_or(aura["cpu_threshold_percent"].value_or(85)),1,100));
        cfg.core_aura.gpu_threshold=static_cast<unsigned>(std::clamp(aura["gpu_threshold"].value_or(aura["gpu_threshold_percent"].value_or(85)),1,100));
        cfg.core_aura.plugin_path=aura["plugin_file"].value_or(std::string{});
        cfg.plugins = JES::PluginConfig::parse(tbl);
        try { cfg.user_gen = JES::external_themes::parse(tbl,home); }
        catch(const std::exception& e) {
            cfg.user_gen_valid=false;
            std::cerr << "[user_gen] templates.toml: " << e.what() << '\n';
        }
        if (auto settings = tbl["settings"].as_table()) {
            if (const auto* command = (*settings)["logout_command"].as_array()) {
                for (const auto& arg : *command) {
                    if (const auto value = arg.value<std::string>()) cfg.logout_command.push_back(*value);
                    else { cfg.logout_command.clear(); break; }
                }
                if (!cfg.logout_command.empty() && cfg.logout_command.front().empty())
                    cfg.logout_command.clear();
            }
            cfg.custom_wallpaper_engine = (*settings)["custom_wallpaper_engine"].value_or(false);
            cfg.disable_corners = (*settings)["disableCorners"].value_or(false);
            cfg.do_not_disturb = (*settings)["doNotDisturb"].value_or(false);
            cfg.user_matugen = (*settings)["user_matugen"].value_or(false);
            cfg.wm = (*settings)["wm"].value_or(std::string("auto"));
            cfg.wm_type = (*settings)["wm_type"].value_or(std::string("auto"));
            if (cfg.wm_type == "coodrinates") cfg.wm_type = "coordinates";
            if (cfg.wm_type != "coordinates" && cfg.wm_type != "workspaces") cfg.wm_type = "auto";
            const auto cava_type = (*settings)["cava_type"].value_or(std::string("stereospec"));
            if (cava_type == "widespect") cfg.cava_type = JES::CavaType::widespect;
            else if (cava_type != "stereospec")
                std::cerr << "[config] unknown cava_type; using stereospec\n";
            cfg.disableCava = (*settings)["disableCava"].value_or(false);
            cfg.workspaces.automatic = (*settings)["autoWS"].value_or(false);
            cfg.workspaces.maximum = std::clamp((*settings)["maxWS"].value_or(10), 1, JES::max_workspace_slots);
            cfg.workspaces.shown = std::clamp((*settings)["showWS"].value_or(5), 1, cfg.workspaces.maximum);
            cfg.minibar = (*settings)["minibar"].value_or(false);
            cfg.nanoPlayer = (*settings)["nanoPlayer"].value_or(false);
            cfg.enable_base16 = (*settings)["enable_base16"].value_or(false);
            cfg.remember_ui = (*settings)["remember_ui"].value_or(true);
            cfg.theme_mode = (*settings)["theme_mode"].value_or(std::string("dark"));
            if (cfg.theme_mode != "light" && cfg.theme_mode != "auto") cfg.theme_mode = "dark";
            if (auto v = (*settings)["changeShader"].value<std::string>()) cfg.changeShader = *v;
            if (auto v = (*settings)["vsync"].value<bool>()) cfg.vsync = *v;
            if (auto t = (*settings)["tickrate"].value<int>()) cfg.tickrate = *t;

            const auto number = [settings](const char* key, float fallback, float low, float high) {
                const auto node = (*settings)[key];
                if (auto v = node.value<double>(); v && std::isfinite(*v))
                    return static_cast<float>(std::clamp(*v, static_cast<double>(low), static_cast<double>(high)));
                return fallback;
            };
            cfg.nanoPlrSize = number("nanoPlrSize", cfg.nanoPlrSize, 20, 2000);
            cfg.minibarSize = number("minibar-size", cfg.minibarSize, 240, 16384);
            defaults.mainRad = number("mainRad", defaults.mainRad, 0, 100);
            defaults.fontSize = number("fontSize", defaults.fontSize, 1, 100);
            defaults.barHeight = number("barHeight", defaults.barHeight, 12, 300);
            defaults.wtw = number("wtw", defaults.wtw, 0, 100);
            defaults.spacing = number("spacing", defaults.spacing, 0, 100);
            defaults.margins = number("margins", defaults.margins, 0, (defaults.barHeight - 6) / 2);
            defaults.animations = number("animation", defaults.animations, 0, 10);
            const auto legacy_top = (*settings)["barOnTop"].value_or(true);
            cfg.bar_position = (*settings)["bar-position"].value_or(std::string(legacy_top?"top":"bottom"));
            if(cfg.bar_position!="top" && cfg.bar_position!="bottom" && !cfg.side_bar())
                cfg.bar_position=legacy_top?"top":"bottom";
            defaults.barOnTop = cfg.bar_position!="bottom";
            defaults.fontFamily = (*settings)["fontFamily"].value_or(defaults.fontFamily);
            defaults.iconFamily = (*settings)["iconFamily"].value_or(defaults.fontFamily);
            defaults.dateFormat = (*settings)["date_format"].value_or(defaults.dateFormat);
        }
        auto& theme = JES::theme;
        theme.mainRad = defaults.mainRad;
        theme.fontSize = defaults.fontSize;
        theme.barHeight = defaults.barHeight;
        theme.wtw = defaults.wtw;
        theme.spacing = defaults.spacing;
        theme.margins = defaults.margins;
        theme.animations = defaults.animations;
        theme.barOnTop = defaults.barOnTop;
        theme.fontFamily = defaults.fontFamily;
        theme.iconFamily = defaults.iconFamily;
        theme.dateFormat = defaults.dateFormat;
        std::cout << "[config] Успешно прочитан config.toml (vsync="
                  << cfg.vsync << ", tickrate=" << cfg.tickrate << ")" << std::endl;
    } catch (const toml::parse_error& err) {
        std::cerr << "[config] Ошибка парсинга TOML: " << err << std::endl;
        return std::nullopt;
    }
    return cfg;
}

void reload_theme();
extern AppConfig current_cfg;

struct AppActions {
    AppState* state;
    std::string scripts_path;
    JES::LauncherState* launcher;
    JES::BarRuntime* wm_runtime = nullptr;
    JES::PanelState panels;
    JES::PluginCenter plugin_center;
    JES::PanelModel panel_model;
    JES::Calendar calendar;
    JES::CalendarModel calendar_model;
    JES::Wallpaper wallpaper;
    JES::LockPreview lock_preview;
    JES::Jwindow jwindow;
    JES::MiniMap minimap;
    void toggle_map() {
        minimap.toggle();
        if (minimap.open && jwindow.open) jwindow_close();
        if (wm_runtime) wm_runtime->map_visible.store(minimap.open);
    }
    void close_map() {
        minimap.close();
        if (wm_runtime) wm_runtime->map_visible.store(false);
    }
    bool picking_lock_background = false;
    bool jwindow_caret = false;
    int jwindow_blink_fd = -1;

    const char* jwindow_logo() const {
        return jwindow_caret ? "> Just Enough Shell _" : "> Just Enough Shell  ";
    }

    void arm_jwindow_blink(bool enabled) {
        jwindow_caret = false;
        if (jwindow_blink_fd < 0) return;
        const itimerspec schedule = enabled ? itimerspec{{1, 0}, {1, 0}} : itimerspec{};
        timerfd_settime(jwindow_blink_fd, 0, &schedule, nullptr);
    }

    void jwindow_tab(int tab) {
        if (!jwindow.open || tab < 0 || tab >= jwindow.tab_count()) return;
        if (tab == 0) {
            if (picking_lock_background) wall_close();
            lock_preview.close();
            // The refresh is lightweight and runs on a tab selection, not per frame.
            jwindow.refresh(current_cfg.wm);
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
    void jwindow_nav(int tab) {
        if (tab<0) { jwindow.inside_group=false; jwindow.back_focused=false; return; }
        jwindow_tab(jwindow.tab_from_nav(tab));
    }
    void jwindow_close() {
        if (picking_lock_background) wall_close();
        if (jwindow.tab == 1) lock_preview.close();
        jwindow.open = false;
        jwindow.back_focused=false;
        jwindow.addons.visible(-1);
        arm_jwindow_blink(false);
    }
    void toggle_jwindow(const std::string& tab) {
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
    std::function<void(const std::string&)> wall_search = [this](const std::string& value) {
        wallpaper.search(value);
    };

    void wall_toggle() {
        if (picking_lock_background) { wall_close(); return; }
        wallpaper.toggle();
    }
    void wall_close() {
        if (picking_lock_background) {
            picking_lock_background = false;
            wallpaper.close_lock_picker();
        } else wallpaper.close();
    }
    bool can_choose_lock_background() const {
        return jwindow.open && jwindow.tab == 1 && lock_preview.open && lock_preview.editing && !lock_preview.aod;
    }
    void lock_choose_background() {
        if (!can_choose_lock_background() || picking_lock_background) return;
        picking_lock_background = true;
        lock_preview.error.clear();
        wallpaper.open_lock_picker(lock_preview.background, lock_preview.background_kind);
    }
    void wall_tab(const std::string& value) { wallpaper.select_tab(value); }
    void wall_accent() { if (!picking_lock_background) wallpaper.choose_scheme(wallpaper.scheme == "scheme-vibrant" ? "classic" : "vibrant"); }
    void wall_theme(int direction=1) { if (!picking_lock_background && wallpaper.cycle_theme(direction)) reload_theme(); }
    void wall_hue(int direction=1) { if(!picking_lock_background && wallpaper.cycle_accent_choice(direction)) reload_theme(); }
    void wall_engine() { if (!picking_lock_background) wallpaper.cycle_engine(); }
    void wall_cache() { if (!picking_lock_background) wallpaper.cache_previews(); }
    void wall_catalog_mode() { if(wallpaper.open) wallpaper.toggle_catalog(); }
    void wall_collection(bool anime) { if(wallpaper.open) wallpaper.select_collection(anime); }
    void wall_scan_themes() { if (!picking_lock_background) wallpaper.scan_themes(); }
    void wall_select_theme(const std::string& value) { if(wallpaper.open) wallpaper.select_theme(value); }
    std::string wall_error() const { return picking_lock_background ? lock_preview.error : wallpaper.error; }
    void wall_card(std::size_t row,std::size_t column,const JES::WallEntry& entry) {
        if (!wallpaper.open) return;
        if (wallpaper.theme_menu()) { wallpaper.cancel_theme_menu(); return; }
        if (wallpaper.card_click(row,column)) wall_pick(entry);
    }
    void wall_pick(JES::WallEntry entry) {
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

    JES::PowerMenu power;
    JES::WeatherModel weather;
    bool weather_open = false;
    bool weather_last = false;
    float weather_offset = 0;
    float weather_max_offset = 0;

    void weather_scroll(double delta) {
        if (std::isfinite(delta))
            weather_offset = std::clamp(weather_offset + static_cast<float>(delta), 0.0f, weather_max_offset);
    }
    std::optional<std::size_t> holiday_cell;
    std::chrono::steady_clock::time_point holiday_since{};
    std::function<void(const std::string&)> update_wifi_password = [this](const std::string& value) {
        panels.set_password(value);
    };

    void show_panel(const std::string& id) {
        if (id == "calendar") {
            holiday_cell.reset();
            calendar.toggle();
            if (calendar.open) weather_last = false;
            return;
        }
        if (id == "weather") {
            weather_open = !weather_open;
            if (weather_open) { weather_offset = 0; weather_last = true; }
            return;
        }
        if (id == "power") {
            power.toggle();
            return;
        }
        if (id == "plugin") {
            if (!plugin_center.open) panels.close();
            plugin_center.toggle();
            return;
        }
        plugin_center.open = false;
        panels.toggle(id);
        vw::set_scroll_offset("jes.panel." + id, 0);
    }
    void calendar_move(int step) { holiday_cell.reset(); calendar.move(step); }
    void calendar_year(int step) { holiday_cell.reset(); calendar.move_year(step); }
    void calendar_today() { holiday_cell.reset(); calendar.today(); }
    void calendar_hover(std::size_t day, bool inside) {
        if (inside && day < calendar_model.cells.size() && !calendar_model.cells[day].holiday.empty()) {
            holiday_cell = day;
            holiday_since = std::chrono::steady_clock::now();
        } else if (holiday_cell == day) {
            holiday_cell.reset();
        }
    }
    void power_hover(int index, bool inside) {
        if (inside) power.selected = index;
        else if (power.selected == index) power.selected = -1;
    }
    void power_activate(int index);

    void close_panel() { panels.close(); }
    void panel_action(std::size_t row, std::size_t cell) { panels.run(row, cell, panel_model); }

    void toggle_clock() { state->show_date = !state->show_date; }
    void toggle_launcher() { launcher->toggle(); }
    void set_workspace_hover(bool inside) { state->workspace_hover = inside; }
    void change_workspace(int id);
    void click() { state->clicks++; }
    void exec(const std::string& cmd) { JES::exec_detached(cmd); }
    void run_script(const std::string& script_with_args) {
        JES::exec_detached(scripts_path + "/" + script_with_args);
    }
    void scroll_player(double delta) {
        if (delta != 0) run_script(delta < 0 ? "music next" : "music previous");
    }
    void scroll_volume(double delta) {
        if (!std::isfinite(delta) || delta == 0) return;
        // Apply the relative step before the next wheel event, just like JES in QML.
        JES::exec_command(delta < 0 ? "pamixer -i 5" : "pamixer -d 5");
    }
    void toggle_player() { state->player.toggle(); }
    void toggle_player_image() { state->player.toggle_image(); }
};

int timer_fd = -1;
int inotify_fd = -1;
int watch_desc = -1;
int theme_watch_desc = -1;
int weather_watch_desc = -1;
int templates_watch_desc = -1;
bool weather_cache_changed = false;
std::string theme_path;
std::string config_path;
AppConfig current_cfg;
JES::Wallpaper* theme_wallpaper = nullptr;

void AppActions::change_workspace(int id) {
    if (wm_runtime) wm_runtime->change_workspace(id);
}

void AppActions::power_activate(int index) {
    power.activate(index, current_cfg.logout_command);
}

double bar_frame_interval(const AppConfig& cfg, const vw::Output& output) {
    const double hz = cfg.vsync && output.refresh > 0
        ? output.refresh / 1000.0 : cfg.vsync ? 60. : cfg.tickrate;
    return 1. / std::clamp(hz, 1., 60.);
}

static JES::ThemeMotion theme_motion;
static int theme_frame_fd = -1;

static bool set_theme_frame_timer(bool enabled) {
    if (theme_frame_fd < 0) return false;
    constexpr timespec step{0, 16'666'667};
    const itimerspec schedule = enabled ? itimerspec{step, step} : itimerspec{};
    return timerfd_settime(theme_frame_fd, 0, &schedule, nullptr) == 0;
}

static std::string hex_rgb(const vw::Color& color) {
    constexpr char digits[] = "0123456789abcdef";
    std::string hex = "#000000";
    for (int i = 0; i < 3; ++i) {
        const auto channel = static_cast<unsigned>(std::lround(255.f * std::clamp(color[i], 0.f, 1.f)));
        hex[1 + 2 * i] = digits[channel >> 4];
        hex[2 + 2 * i] = digits[channel & 15];
    }
    return hex;
}

static json export_color_roles(const JES::Theme& theme) {
    return {
        {"background1", hex_rgb(theme.bg1)}, {"backgroundAlt1", hex_rgb(theme.bg2)},
        {"font", hex_rgb(theme.font)}, {"fontDark", hex_rgb(theme.fontDark)},
        {"accent", hex_rgb(theme.accent)}, {"accent2", hex_rgb(theme.accent2)},
        {"selection", hex_rgb(theme.selection)},
        {"selectionInk", hex_rgb(theme.selectionInk)},
    };
}

static void export_palettes(const JES::Theme& light, const JES::Theme& dark) {
    if (theme_path.empty()) return;
    static json last_export;
    json palettes{{"light", export_color_roles(light)}, {"dark", export_color_roles(dark)}};
    const auto file = std::filesystem::path(theme_path).parent_path() / "JES_palettes.json";
    std::error_code ec;
    if (palettes == last_export && std::filesystem::is_regular_file(file, ec)) return;
    std::filesystem::create_directories(file.parent_path(), ec);
    if (ec) return;

    const auto data = palettes.dump(2) + "\n";
    auto temporary = file.string() + ".XXXXXX";
    const int fd = ::mkstemp(temporary.data());
    if (fd < 0) return;
    size_t written = 0;
    while (written < data.size()) {
        const auto n = ::write(fd, data.data() + written, data.size() - written);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        written += static_cast<size_t>(n);
    }
    const bool closed = ::close(fd) == 0;
    if (closed && written == data.size() && ::rename(temporary.c_str(), file.c_str()) == 0)
        last_export = std::move(palettes);
    else
        ::unlink(temporary.c_str());
}

static JES::Theme make_light_palette(JES::Theme next, const JES::WallAppearance* sample) {
    JES::apply_light_palette(next);
    if (sample && sample->bright && sample->dim && sample->primary && sample->primary_container) {
        JES::apply_c5(next, *sample->bright, *sample->dim, *sample->primary, *sample->primary_container);
        next.font = sample->on_surface.value_or(next.font);
        next.base05 = sample->on_surface_variant.value_or(next.base05);
        next.fontDark = JES::accent_ink(sample->on_primary.value_or(next.fontDark), next.accent);
        next.selectionInk = JES::accent_ink(sample->on_primary_container.value_or(next.font), next.selection);
        if (sample->secondary) next.accent2 = JES::light_surface_ink(*sample->secondary, next);
    }
    next.font = JES::softer_light_ink(next.font, next, false);
    next.base05 = JES::softer_light_ink(next.base05, next, true);
    return next;
}

static void apply_native_roles(JES::Theme& theme,const spectralium::Roles& roles) {
    const auto color=[](spectralium::Rgb c)->vw::Color{
        return {static_cast<float>(c.r),static_cast<float>(c.g),static_cast<float>(c.b),1.f};
    };
    theme.bg1=color(roles[0]); theme.bg2=color(roles[1]);
    theme.font=color(roles[2]); theme.fontDark=color(roles[3]);
    theme.accent=color(roles[4]); theme.accent2=color(roles[5]);
    theme.selection=color(roles[6]); theme.selectionInk=color(roles[7]);
    theme.base05=JES::light_surface_ink(JES::mix(theme.font,theme.accent2,.55f),theme);
    if(!theme.light_mode)
        theme.base05=JES::transition_ink(JES::mix(theme.font,theme.accent2,.55f),std::array{theme.bg1,theme.bg2});
}
void reload_theme() {
    // Load into the raw palette rather than sampling an in-progress frame.
    static JES::Theme source;
    const auto path = current_cfg.enable_base16
        ? std::filesystem::path(config_path).parent_path() / "base16.json"
        : std::filesystem::path(theme_path);
    load_palette(source, path, current_cfg.enable_base16);
    if (!config_path.empty())
        load_calendar_colors(source, std::filesystem::path(config_path).parent_path() / "base16.json");
    const auto sample = theme_wallpaper ? theme_wallpaper->appearance() : nullptr;
    auto dark=source;
    dark.selection=dark.accent;
    dark.selectionInk=dark.fontDark;
    auto light=make_light_palette(source,sample.get());
    if(sample && sample->native_seed && !current_cfg.enable_base16){
        const int option=theme_wallpaper->accent_choice_for(*sample);
        const auto choice=[&](bool is_light){
            if(option==0 && sample->rc2_auto && theme_wallpaper->mode==(sample->native_video?"video":"image") &&
               sample->native_source==theme_wallpaper->selected)
                return (*sample->rc2_auto)[is_light?1:0];
            if(sample->native_duo_fit)
                return spectralium::candidate::render({},*sample->native_seed,sample->native_second,
                    sample->native_pair,sample->native_dark_field,is_light,sample->native_vibrant,option,
                    {}, &*sample->native_duo_fit).roles;
            return spectralium::v07::render(*sample->native_seed,sample->native_second,sample->native_pair,
                                            sample->native_dark_field,is_light,sample->native_vibrant,option);
        };
        apply_native_roles(dark,choice(false));
        apply_native_roles(light,choice(true));
        light.vivid_launcher_hover = sample->native_vibrant ? 1.f : 0.f;
    }
    export_palettes(light,dark);
    const bool use_light = theme_wallpaper ? theme_wallpaper->effective_light() : current_cfg.theme_mode == "light";
    // Startup reload_config runs before Wallpaper reads its Light/Dark/Auto
    // preference. Do not send an interim dark desktop mode to GTK or Qt.
    std::error_code wallpaper_error;
    const bool waiting_for_auto = theme_wallpaper && theme_wallpaper->theme_preference()=="auto" &&
        (theme_wallpaper->mode=="image" || theme_wallpaper->mode=="video") && !theme_wallpaper->appearance() &&
        std::filesystem::is_regular_file(theme_wallpaper->selected,wallpaper_error);
    if (!theme_path.empty() && theme_wallpaper && !waiting_for_auto) {
        const auto state = std::filesystem::path(theme_path).parent_path() / "JES_external";
        try {
            if (!JES::external_themes::write(state, current_cfg.user_gen,
                                             export_color_roles(light), export_color_roles(dark), use_light,
                                             [](const auto& argv){ vw::spawn(argv); },
                                             theme_wallpaper ? theme_wallpaper->template_wallpaper() : std::string{}))
                std::cerr << "[user_gen] Could not publish one or more external themes\n";
        } catch (const std::exception& e) {
            std::cerr << "[user_gen] " << e.what() << '\n';
        }
    }
    const auto& next = use_light ? light : dark;
    const auto now = JES::ThemeMotion::Clock::now();
    const float seconds = theme_frame_fd >= 0 ? .25f * JES::theme.animations : 0.f;
    const bool start = theme_motion.target(JES::theme, next, now, seconds);
    if (start && !set_theme_frame_timer(true)) theme_motion.target(JES::theme, next, now, 0.f);
    if (!theme_motion.running) set_theme_frame_timer(false);
}

void reload_config() {
    if (auto config = load_app_config()) {
        if(!config->user_gen_valid) config->user_gen=current_cfg.user_gen;
        current_cfg = *config;
        JES::plugin_config = current_cfg.plugins;
        if (theme_wallpaper) theme_wallpaper->default_theme_mode = current_cfg.theme_mode;
        reload_theme();
    } else {
        current_cfg.plugins = {};
        JES::plugin_config = {};
    }
}

bool handle_inotify_events() {
    alignas(inotify_event) char buffer[8192];
    bool config_changed=false, theme_changed=false, wallpaper_changed=false;
    const auto theme_filename=std::filesystem::path(theme_path).filename().string();

    for (;;) {
        const ssize_t len = read(inotify_fd, buffer, sizeof(buffer));
        if (len < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (len == 0) break;

        ssize_t offset = 0;
        while (offset < len) {
            const auto* event = reinterpret_cast<const inotify_event*>(buffer + offset);
            offset += sizeof(inotify_event) + event->len;
            if (event->mask & IN_Q_OVERFLOW) {
                config_changed=theme_changed=wallpaper_changed=weather_cache_changed=true;
                continue;
            }
            if (!event->len) continue;

            const std::string_view filename(event->name);
            const bool written=event->mask & (IN_CLOSE_WRITE | IN_MOVED_TO);
            if ((written || (event->mask & IN_DELETE)) &&
                (event->wd == watch_desc || event->wd == templates_watch_desc)) {
                if (filename == "templates.toml" || (event->wd == watch_desc && filename == "config.toml")) config_changed=true;
                if (event->wd == watch_desc && filename == "base16.json") theme_changed=true;
                if (event->wd == watch_desc && filename == "wallpaper.toml") wallpaper_changed=true;
            }
            if (written && !current_cfg.enable_base16 && event->wd == theme_watch_desc && filename == theme_filename)
                theme_changed=true;
            if (written && event->wd == weather_watch_desc && filename == "JES_weather_cache.json")
                weather_cache_changed=true;
        }
    }

    // Only named inputs reach the global refresh. State, image caches and
    // unrelated app writes in the same directories are not UI changes.
    if (config_changed) reload_config();
    else if (theme_changed) reload_theme();
    return config_changed || theme_changed || wallpaper_changed || weather_cache_changed;
}

int main(int argc, char** argv) {
    // Desktop applications get a private subprocess with quiet stdio; the
    // daemon and its helpers keep the normal JES diagnostic stream.
    if (argc == 3 && std::string_view(argv[1]) == "--launch-desktop") {
        const int report = fcntl(STDERR_FILENO, F_DUPFD_CLOEXEC, 3);
        if (!JES::quiet_child_stdio()) {
            if (report >= 0) dprintf(report, "[launcher] cannot redirect application output\n");
            return 1;
        }
        try {
            vw::applications::launch(argv[2]);
            return 0;
        } catch (const std::exception& e) {
            if (report >= 0) dprintf(report, "[launcher] %s\n", e.what());
            return 1;
        }
    }
    JES::register_bundled_fonts();
    // ── 1. SIGINT/SIGTERM блокируем ДО всех потоков, ловим через signalfd ──
    sigset_t sigmask;
    sigemptyset(&sigmask);
    sigaddset(&sigmask, SIGINT);
    sigaddset(&sigmask, SIGTERM);
    sigprocmask(SIG_BLOCK, &sigmask, nullptr);
    const int sig_fd = signalfd(-1, &sigmask, SFD_NONBLOCK | SFD_CLOEXEC);
    if (sig_fd < 0) std::cerr << "[main] signalfd failed (Ctrl+C will rely on vw)\n";

    // ── 2. Тема ──
    const char* home = std::getenv("HOME");
    if (home) {
        theme_path = std::string(home) + "/.local/state/JES_colors.json";
        config_path = std::string(home) + "/.config/JES/config.toml";
    }

    // ── 3. Конфиг ──
    reload_config();

    // ── 4. State и Actions ──
    AppState state;
    if (const char* u = std::getenv("USER")) state.bar.username = u;
    JES::LauncherState launcher;
    AppActions actions{.state = &state, .launcher = &launcher};
    actions.scripts_path = JES::get_scripts_path();
    launcher.icons_path = (std::filesystem::path(actions.scripts_path).parent_path() / "launcher-icons").string();
    launcher.mono_icons = true; // Use the approved accent-outline launcher by default.
    if (const char* mono = std::getenv("JES_LAUNCHER_LUCIDE")) launcher.mono_icons = std::string_view(mono) == "1";
    actions.minimap.icons_path=launcher.icons_path;
    actions.minimap.outline_icons=launcher.mono_icons;
    actions.plugin_center.init();
    auto wall_assets = std::filesystem::path(JES::get_exe_dir()) / "wallpaper-shaders";
    if (!std::filesystem::is_directory(wall_assets))
        wall_assets = std::filesystem::path(actions.scripts_path).parent_path() / "wallpaper-shaders";
    actions.wallpaper.enabled = !current_cfg.custom_wallpaper_engine;
    actions.wallpaper.double_matugen = current_cfg.user_matugen;
    actions.wallpaper.set_shader_path(wall_assets);
    actions.wallpaper.default_theme_mode = current_cfg.theme_mode;
    actions.wallpaper.refresh();
    theme_wallpaper = &actions.wallpaper;
    reload_theme();
    actions.wallpaper.refresh_appearance();
    actions.panels.scripts_path = actions.scripts_path;

    // -- 5. ipc --
    JES::IPC ipc;

    ipc.bind("ping", [] {});

    auto screenpicker_shader = std::filesystem::path(JES::get_exe_dir()) / "screenpicker.vws";
    if (!std::filesystem::is_regular_file(screenpicker_shader))
        screenpicker_shader = std::filesystem::path(actions.scripts_path).parent_path() / "shaders/screenpicker.vws";
    JES::ScreenPicker screenpicker(std::filesystem::is_regular_file(screenpicker_shader)
        ? screenpicker_shader : std::filesystem::path{});
    ipc.bind("screenpicker", [&] { screenpicker.activate(); });

    ipc.bind("toggleWallPicker", [&] { actions.wall_toggle(); });
    ipc.bind("lockPreview", [&](const std::string& mode) {
        if (actions.jwindow.open && actions.jwindow.tab == 1 && (mode == "pulse" || mode == "error"))
            actions.lock_preview.toggle_preview(mode);
        else {
            if (actions.jwindow.open) actions.jwindow_close();
            actions.lock_preview.toggle_preview(mode);
        }
    });
    ipc.bind("toggleJwindow", [&](const std::string& tab) { actions.toggle_jwindow(tab); });
    ipc.bind("toggleMap", [&] { actions.toggle_map(); });
    ipc.bind("cycleTheme", [&] { actions.wall_theme(); });
    ipc.bind("cycleAccent", [&] { actions.wall_accent(); });
    ipc.bind("cycleWallpaperHue", [&] { actions.wall_hue(); });
    ipc.bind("cycleThemeEngine", [&] { actions.wall_engine(); });
    ipc.bind("wallType", [&](const std::string& type) {
        if (type == "1") actions.wallpaper.mode = "image";
        else if (type == "2") actions.wallpaper.mode = "shader";
        else if (type == "3") actions.wallpaper.mode = "video";
    });
    ipc.bind("wallShader", [&](const std::string& name) { actions.wallpaper.shader = name; });
    ipc.bind("togglePlayer", [&] {
        actions.toggle_player();
    });

    auto scripts_dir = std::filesystem::path(actions.scripts_path).lexically_normal();
    if (scripts_dir.filename().empty()) scripts_dir = scripts_dir.parent_path();
    JES::spectralium::ShaderManager::instance().set_builtin((scripts_dir.parent_path() / "shaders/bg.jes.comp").string());
    JES::LauncherActions launcher_actions{&launcher};
    ipc.bind("toggleLauncher", [&] { actions.toggle_launcher(); });
    ipc.bind("toggleLaunch", [&] { actions.toggle_launcher(); });
    for (const auto& [command, panel] : std::array{
            std::pair{"toggleCal", "calendar"}, std::pair{"toggleWeather", "weather"},
            std::pair{"toggleAudio", "audio"}, std::pair{"toggleNetwork", "network"},
            std::pair{"toggleBluetooth", "bluetooth"}, std::pair{"togglePower", "power"},
            std::pair{"togglePlugin", "plugin"}}) {
        ipc.bind(command, [&, panel] { actions.show_panel(panel); });
    }
    ipc.start();

    // ── 6. Runtimes ──
    JES::VarsRuntime vars_rt;
    JES::BarRuntime  bar_rt;
    JES::CavaRuntime cava_rt;
    actions.wm_runtime = &bar_rt;
    vars_rt.scripts_path = JES::get_scripts_path();
    bar_rt.scripts_path  = vars_rt.scripts_path;
    std::cout << "[init] Скрипты найдены в: " << vars_rt.scripts_path << std::endl;

    // cava: max_bar_height_px должен считаться после того, как тема загружена
    cava_rt.type = current_cfg.cava_type;
    cava_rt.max_bar_height_px = static_cast<int>(
        JES::theme.panelHeight() - JES::theme.margins * 2 - 4
    );
    std::cout << "[cava] max_bar_height_px = " << cava_rt.max_bar_height_px << "\n";

    const int ui_update_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    vars_rt.update_fd = bar_rt.update_fd = cava_rt.update_fd = ui_update_fd;
    const int aura_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    auto aura_shader = std::filesystem::path(JES::get_exe_dir()) / "coreaura-border.vws";
    if (!std::filesystem::is_regular_file(aura_shader))
        aura_shader = std::filesystem::path(actions.scripts_path).parent_path() / "shaders/coreaura-border.vws";
    JES::CoreAuraOverlay core_aura(aura_fd,
        std::filesystem::is_regular_file(aura_shader) ? aura_shader.string() : std::string{});
    const auto configure_aura=[&] {
        auto options=current_cfg.core_aura;
        if (home && options.plugin_path.starts_with("~/")) options.plugin_path.replace(0,1,home);
        core_aura.configure(std::move(options));
        core_aura.quiet(current_cfg.do_not_disturb);
    };
    configure_aura();
    ipc.bind("testCoreAura", [&] { core_aura.test_flash(); });
    JES::Osd osd(ui_update_fd, actions.scripts_path,
        home ? std::filesystem::path(home) / ".cache/JES/JES_osd_plugins.json" : std::filesystem::path{});
    vars_rt.start(state.vars);
    std::optional<JES::lock_feed::Snapshot> last_lock_snapshot;
    // Called with vars_rt.mtx held, only publishes display fields on change.
    const auto publish_lock_snapshot = [&] {
        const auto& vars = state.vars;
        auto temperature = vars.safe_str(vars.wthr, "temp");
        JES::lock_feed::Snapshot next{temperature.empty() ? "" : temperature + "°C",
                                     vars.get_plr_title(), vars.get_plr_artist(),
                                     vars.is_plr_playing()};
        if (!next.playing) {
            next.quiet_since_ms = last_lock_snapshot && last_lock_snapshot->quiet_since_ms
                ? *last_lock_snapshot->quiet_since_ms : JES::LockAppearance::monotonic_ms();
        }
        if (next != last_lock_snapshot) {
            JES::lock_feed::publish(next);
            last_lock_snapshot = std::move(next);
        }
    };
    {
        std::lock_guard lock(vars_rt.mtx);
        publish_lock_snapshot();
    }
    bar_rt.wm = current_cfg.wm;
    bar_rt.wm_type = current_cfg.wm_type;
    bar_rt.start(state.bar);
    if (!current_cfg.disableCava) cava_rt.start(state.cava_data);

    // ── 7. Таймер ──
    actions.jwindow_blink_fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    theme_frame_fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    timer_fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (timer_fd >= 0) {
        const itimerspec watchdog{{0, 450'000'000}, {0, 450'000'000}};
        timerfd_settime(timer_fd, 0, &watchdog, nullptr);
    }

    JES::UiState ui_state;
    const auto save_ui = [&] {
        if (!current_cfg.remember_ui) return;
        std::string tab;
        if (actions.jwindow.open && actions.jwindow.tab!=1) {
            if (const auto* addon=actions.jwindow.addons.at(actions.jwindow.tab)) tab="addon:"+addon->key;
            else tab="about";
        }
        ui_state.save({
            {"jwindow",tab}, {"jwindow_group_open",actions.jwindow.inside_group}, {"player",state.player.open}, {"player_image",state.player.show_image},
            {"calendar",actions.calendar.open}, {"weather",actions.weather_open},
            {"weather_last",actions.weather_last}, {"minimap",actions.minimap.open},
            {"minimap_full",actions.minimap.full}, {"minimap_outline_icons",actions.minimap.outline_icons},
            {"plugin_center",actions.plugin_center.open},
            {"wall_picker",actions.wallpaper.open && !actions.picking_lock_background},
            {"wall_tab",actions.wallpaper.tab}, {"wall_anime",actions.wallpaper.remembers_anime()}, {"launcher",launcher.open},
            {"clock_date",state.show_date}});
    };
    if (current_cfg.remember_ui) {
        using Memory=JES::UiState;
        const auto prior=ui_state.load();
        state.show_date=Memory::yes(prior,"clock_date");
        state.player.open=Memory::yes(prior,"player");
        state.player.show_image=Memory::yes(prior,"player_image");
        actions.calendar.open=Memory::yes(prior,"calendar");
        actions.weather_open=Memory::yes(prior,"weather");
        actions.weather_last=Memory::yes(prior,"weather_last");
        if (Memory::yes(prior,"plugin_center")) actions.show_panel("plugin");
        actions.wallpaper.restore_collection(Memory::yes(prior,"wall_anime"));
        if (Memory::yes(prior,"wall_picker")) {
            actions.wall_toggle();
            const auto tab=Memory::text(prior,"wall_tab");
            if (tab=="image" || tab=="video" || tab=="shader") actions.wall_tab(tab);
        }
        if (Memory::yes(prior,"launcher")) actions.toggle_launcher(); // no query or clipboard mode restored
        if (const auto i=prior.find("minimap_outline_icons"); i!=prior.end() && i->is_boolean())
            actions.minimap.outline_icons=i->get<bool>();
        if (Memory::yes(prior,"minimap")) {
            actions.toggle_map();
            if (Memory::yes(prior,"minimap_full")) actions.minimap.expand();
        } else {
            const auto tab=Memory::text(prior,"jwindow");
            if (tab=="about" || tab.starts_with("addon:")) {
                actions.toggle_jwindow(tab);
                if (prior.contains("jwindow_group_open") && !Memory::yes(prior,"jwindow_group_open"))
                    actions.jwindow.inside_group=false;
            }
        }
    }

    // ── 8. inotify для hot-reload ──
    if (home) {
        inotify_fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
        if (inotify_fd >= 0) {
            const auto config_dir = std::filesystem::path(config_path).parent_path();
            const auto cache = JES::weather_cache_path().parent_path();
            if (!cache.empty()) {
                std::error_code error;
                std::filesystem::create_directories(cache, error);
                if (!error) weather_watch_desc = inotify_add_watch(inotify_fd, cache.c_str(), IN_CLOSE_WRITE | IN_MOVED_TO);
            }
            watch_desc = inotify_add_watch(inotify_fd, config_dir.c_str(),
                                           IN_CLOSE_WRITE | IN_MOVED_TO | IN_DELETE);
            const auto templates_dir=JES::external_themes::config_dir(home);
            if(templates_dir!=config_dir)
                templates_watch_desc=inotify_add_watch(inotify_fd,templates_dir.c_str(),IN_CLOSE_WRITE|IN_MOVED_TO|IN_DELETE);
            if (watch_desc < 0) {
                std::cerr << "[main] Не удалось установить inotify watch на "
                          << config_path << std::endl;
            }

            // Следим за каталогом, а не самим JSON: Matugen и другие генераторы
            // могут записывать файл через временный файл + rename().
            const std::filesystem::path theme_file(theme_path);
            const std::string theme_dir = theme_file.parent_path().string();
            if (!theme_path.empty() && std::filesystem::exists(theme_dir)) {
                theme_watch_desc = inotify_add_watch(
                    inotify_fd, theme_dir.c_str(), IN_CLOSE_WRITE | IN_MOVED_TO);
                if (theme_watch_desc < 0) {
                    std::cerr << "[theme] Не удалось установить inotify watch на "
                              << theme_dir << std::endl;
                } else {
                    std::cout << "[theme] Hot-reload включён: " << theme_path << std::endl;
                }
            }
        }
    }

    // ── 9. Cleanup: убиваем детей, гасим runtime'ы, выходим принудительно ──
    //
    // _exit, а не return: не хотим запускать деструкторы jthread-ов, которые
    // могут висеть на join() из-за блокирующего read() в spawn_stream.
    //
    // pkill -P <pid> — убивает прямых детей. Если spawn_stream форкает
    // sh -c "cmd", sh транслирует SIGTERM команде — обычно хватает. Идеал —
    // setsid() + PR_SET_PDEATHSIG в ребёнке, но это правка utils/utils.cpp.
    //
    auto cleanup_and_exit = [&](int code) {
        save_ui();
        std::cerr << "[main] cleanup, exit=" << code << "\n";
        
        // 1. Сначала просим все runtime'ы остановиться
        // Это выставит stop_token для всех jthread'ов
        actions.jwindow.stop_extras();
        core_aura.stop();
        osd.stop();
        actions.wallpaper.stop();
        cava_rt.stop();
        bar_rt.stop();
        vars_rt.stop();
        ipc.stop();
        
        // 2. Даём потокам время завершиться и убить своих детей
        // spawn_stream делает kill(-pid, SIGTERM) при выходе из цикла
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        
        _exit(code);
    };

    // ── 10. App ──
    
    struct UiSnapshot {
        JES::VarsData vars;
        JES::BarData bar;
        int clicks = 0;
        bool workspace_hover = false;
        JES::workspace_strip::Options workspace_options;

        JES::workspace_strip::Layout horizontal_workspaces(float square,float room,float overlay_room) const {
            if (bar.wm_type != "workspaces") return {};
            return JES::workspace_strip::layout(bar,workspace_options,workspace_hover,square,
                room,overlay_room,"jes.hbar.ws",.2f*JES::theme.animations);
        }
        float preferred_workspace_extent(float square) const {
            return bar.wm_type=="workspaces"
                ? JES::workspace_strip::preferred_extent(bar,workspace_options,square) : 0.f;
        }
        std::string short_clock() const { return current_time.substr(0,5); }
        struct CavaBand {
            float width = 0.f, band_width = 0.f;
            std::vector<float> bands;
        };

        CavaBand horizontal_cava(float room, float height) const {
            constexpr float gap=2.f, pad=4.f, max_pitch=12.f, min_pitch=4.f;
            constexpr std::size_t min_bands=5;
            if (!show_cava || height < 1.f || room < pad+min_bands*min_pitch-gap ||
                bar.cava_bars.size() < min_bands) return {};
            const float available=std::min(room-pad, max_pitch*float(bar.cava_bars.size())-gap);
            const auto count=std::min(bar.cava_bars.size(),std::size_t((available+gap)/min_pitch));
            if (count < min_bands) return {};
            CavaBand out{.width=available,.band_width=(available+gap)/float(count)-gap};
            out.bands.reserve(count);
            for (std::size_t i=0;i<count;++i) {
                const auto first=bar.cava_bars.begin()+i*bar.cava_bars.size()/count;
                const auto last=bar.cava_bars.begin()+(i+1)*bar.cava_bars.size()/count;
                out.bands.push_back(std::clamp(*std::max_element(first,last),1.f,height));
            }
            return out;
        }
        bool show_date = false;
        bool nano_player = false;
        float nano_player_size = 200;
        bool show_cava = true;
        JES::PlayerState player;
        std::string current_time;
        std::string current_date;
    };
    
    auto make_snapshot = [&]() -> UiSnapshot {
        UiSnapshot snapshot;
    
        {
            std::lock_guard l(vars_rt.mtx);
            snapshot.vars = state.vars;
        }
        const int battery_percent = core_aura.battery_percent();
        snapshot.vars.lbat = {{"its_laptop", battery_percent >= 0},
                              {"capacity", std::max(0, battery_percent)}};

        {
            std::lock_guard l(bar_rt.mtx);
    
            snapshot.bar.workspacesData = state.bar.workspacesData;
            snapshot.bar.activeWindow   = state.bar.activeWindow;
            snapshot.bar.kbLayout       = state.bar.kbLayout;
    
            if (!current_cfg.disableCava) snapshot.bar.cava_bars = *state.cava_data.get_bars();
    
            snapshot.bar.user_avatar    = state.bar.user_avatar;
            snapshot.bar.username       = state.bar.username;
            snapshot.bar.wm_type        = state.bar.wm_type;
    
            auto now = std::time(nullptr);
            auto tm = *std::localtime(&now);
    
            char time_buf[16];
            std::strftime(time_buf, sizeof(time_buf), "%H:%M:%S", &tm);
    
            state.current_time = time_buf;
            state.current_date = format_date(tm, JES::theme.dateFormat);
        }
    
        snapshot.bar.cameraData = bar_rt.rt_cameraData.load();
        snapshot.bar.cameraStr  = bar_rt.rt_cameraStr.load();
    
        snapshot.clicks       = state.clicks;
        snapshot.workspace_hover = state.workspace_hover;
        snapshot.workspace_options = current_cfg.workspaces;
        snapshot.show_date = state.show_date;
        snapshot.nano_player = current_cfg.nanoPlayer;
        snapshot.nano_player_size = current_cfg.nanoPlrSize;
        snapshot.show_cava = !current_cfg.disableCava;
        snapshot.player       = state.player;
        snapshot.current_time = state.current_time;
        snapshot.current_date = state.current_date;
    
        return snapshot;
    };
    
    vw::App app;
    JES::NotificationCards notification_cards;
    const auto notification_service = vw::notifications::start();
    if (notification_service.running) {
        notification_cards.set_quiet(current_cfg.do_not_disturb);
        app.on_event(vw::notifications::event_fd(), vw::notifications::drain_events);
        app.surface([&](vw::Ui& ui) {
            notification_cards.draw(ui,[&](const std::string& output,float y){core_aura.notice(output,y);});
        });
    } else {
        std::cerr << "[notifications] " << notification_service.error << '\n';
    }
    
    app.per_output([&](vw::Ui& ui, const vw::Output& output) {
        actions.wallpaper.draw(ui, output);
    });

    namespace bt=JES::btime;
    const auto ui_state_path=JES::UiState::location();
    JES::UiState btime_memory(ui_state_path.empty()?std::filesystem::path{}:
                             ui_state_path.parent_path()/"btime-state.json");
    bt::Ink btime_ink;
    const auto btime_restored=JES::UiState::text(btime_memory.load(),"btimeInk");
    if (const auto i=std::ranges::find(bt::roles,btime_restored);i!=bt::roles.end())
        btime_ink.index=int(i-bt::roles.begin());
    bool btime_repaint=false, btime_save=false;
    std::shared_ptr<const JES::WallAppearance> btime_last_sample;
    std::array<bt::Rect,2> btime_last_zones{};
    bt::Palette btime_last_palette{};
    // Mouse-transparent writing, behind normal windows; color belongs only to Btime.
    app.surface([&](vw::Ui& ui) {
        const auto outputs = vw::outputs();
        if (outputs.empty()) return;
        auto output = std::find_if(outputs.begin(), outputs.end(),
                                   [](const auto& o) { return o.x == 0 && o.y == 0; });
        if (output == outputs.end()) output = outputs.begin();

        const auto now = std::time(nullptr);
        std::tm local{};
        if (!localtime_r(&now, &local)) return;
        char date[16]{}, weekday[64]{};
        if (!std::strftime(date, sizeof date, "%d-%m-%y", &local) ||
            !std::strftime(weekday, sizeof weekday, "%A", &local)) return;

        const auto& wall=actions.wallpaper;
        const bool adaptive=wall.enabled && wall.theme_engine=="spectralium" &&
            (wall.mode=="image" || wall.mode=="video");
        const auto sample=adaptive ? wall.appearance() : nullptr;
        const bool usable=sample && !sample->btime_view.empty() &&
            sample->native_source==wall.selected && sample->native_video==(wall.mode=="video") &&
            sample->btime_output_w==int(output->width) && sample->btime_output_h==int(output->height);
        const auto current=usable ? btime_ink : bt::Ink{};
        auto accent=JES::theme.color(std::string(bt::roles[current.index]));
        accent[3]=current.alpha(0);
        const std::string date_text(date), weekday_text(weekday);
        const auto day = views::BtimeDate(ui, date_text, accent);
        accent[3]=current.alpha(1);
        const auto week = views::BtimeWeekday(ui, weekday_text, accent);
        const float width = std::max(day.width, week.width);
        const float height=std::max(120.f,day.height+3.f+week.height);
        if (usable && !theme_motion.running && output->width && output->height) {
            const float ow=output->width, oh=output->height;
            const auto zone=[&](float w,float h,float top) {
                return bt::Rect{(ow-15.f-w)/ow,(oh-height+top)/oh,w/ow,h/oh};
            };
            const std::array zones{zone(day.width,day.height,0),zone(week.width,week.height,day.height+3.f)};
            bt::Palette colors{};
            for(std::size_t i=0;i<colors.size();++i) {
                const auto c=JES::theme.color(std::string(bt::roles[i]));
                colors[i]={c[0],c[1],c[2]};
            }
            if(sample!=btime_last_sample || colors!=btime_last_palette || zones!=btime_last_zones) {
                btime_last_sample=sample; btime_last_palette=colors; btime_last_zones=zones;
                if(const auto ink=bt::choose(sample->btime_view,zones,colors)) {
                    if(*ink!=btime_ink) btime_repaint=true;
                    if(ink->index!=btime_ink.index || btime_restored.empty()) btime_save=true;
                    btime_ink=*ink;
                }
            }
        }
        ui.move(day, width - day.width, 0.f);
        ui.move(week, width - week.width, day.height + 3.f);
        ui.surface({.width = width, .height = height,
                    .anchor = vw::anchor::bottom_right, .layer = vw::Layer::bottom,
                    .margin = {0, 15, 0, 0},
                    .surface_namespace = "time", .output = output->name,
                    .input_regions = std::vector<std::array<std::int32_t, 4>>{}});
    });

    auto bar_edge = [] {
        return JES::theme.barOnTop ? vw::anchor::top : vw::anchor::bottom;
    };
    const auto side_anchor = [] {
        return current_cfg.right_bar()?vw::anchor::right:vw::anchor::left;
    };
    const auto side_margin = [](int top,int bottom,int aside) {
        return vw::Margin{top,current_cfg.right_bar()?aside:0,bottom,current_cfg.right_bar()?0:aside};
    };
    const auto side_clearance = [](float width,float progress){
        return std::lerp(-width,std::max(0.f,JES::theme.wtw),std::clamp(progress,0.f,1.f));
    };
    const auto side_slide = [&](float width,float progress){
        const float clearance=side_clearance(width,progress);
        return current_cfg.right_bar()?std::max(0.f,JES::theme.wtw)-clearance:clearance;
    };
    const auto side_radius = [&](float width,float progress){
        const float gap=std::max(0.f,JES::theme.wtw);
        // Keep the normal radius at rest, including when wtw is zero.
        return gap>0.f?JES::spectralium::slideRadius(JES::theme.rad(0),side_clearance(width,progress),gap)
                      :(progress>=1.f?JES::theme.rad(0):0.f);
    };
    const auto popup_input = [](std::vector<std::array<std::int32_t,4>>& regions,
                                float x,float y,float w,float h,float sw,float sh) {
        const int x0=int(std::max(0.f,std::floor(x))),y0=int(std::max(0.f,std::floor(y)));
        const int x1=int(std::min(sw,std::ceil(x+w))),y1=int(std::min(sh,std::ceil(y+h)));
        if(x1>x0&&y1>y0)regions.push_back({x0,y0,x1-x0,y1-y0});
    };



    // A changed spectrum wakes the bar, which then consumes frames at CAVA's
    // own rate. Other surfaces only see the first frame after a quiet period.
    using SteadyClock = std::chrono::steady_clock;
    auto cava_active_until = SteadyClock::time_point{};
    auto last_spectrum = state.cava_data.bars.load();
    auto last_vars_revision = vars_rt.revision.load();
    auto last_bar_revision = bar_rt.revision.load();
    const auto producer_changed = [&] {
        const auto vars_revision = vars_rt.revision.load();
        const auto bar_revision = bar_rt.revision.load();
        const bool vars_changed = std::exchange(last_vars_revision, vars_revision) != vars_revision;
        const bool bar_changed = std::exchange(last_bar_revision, bar_revision) != bar_revision;
        bool spectrum_started = false;
        auto spectrum = current_cfg.disableCava ? nullptr : state.cava_data.bars.load();
        if (spectrum != last_spectrum) {
            last_spectrum = std::move(spectrum);
            const auto now = SteadyClock::now();
            spectrum_started = now >= cava_active_until;
            cava_active_until = now + JES::cava_activity_window;
        }
        bool osd_changed;
        if (vars_changed) {
            std::lock_guard lock(vars_rt.mtx);
            osd_changed = osd.consume(&state.vars);
            publish_lock_snapshot();
        } else {
            osd_changed = osd.consume();
        }
        return vars_changed || bar_changed || spectrum_started || osd_changed;
    };

    // Основная панель
    std::string painted_bar_output;
    float painted_bar_width = 0.f;
    float painted_rail_length = 0.f;
    const auto popup_side_margin = [&](std::string key,const vw::Output& output,
                                       float extent,JES::vertical_bar::Dock dock) {
        const float gap = std::max(0.f,JES::theme.wtw), screen=float(output.height);
        float rail=JES::adaptive_bar::bar_width(screen,gap,
            current_cfg.minibar?current_cfg.minibarSize:0.f);
        if(painted_bar_output==output.name)rail=std::max(rail,painted_rail_length);
        const float first=dock==JES::vertical_bar::Dock::top?gap:
            dock==JES::vertical_bar::Dock::bottom?screen-gap-extent:(screen-extent)*.5f;
        const float target=JES::vertical_bar::popup_side_offset(
            screen,rail,first,extent,gap,JES::theme.panelHeight());
        return int(std::lround(vw::animate("jes.side-popup."+key+"."+output.name,
            std::max(0.f,target-gap),{.duration=.14*JES::theme.animations,.easing=vw::Easing::out_cubic})));
    };

    const auto popup_dock_margin = [&](std::string key, const vw::Output& output,
                                       float popup_width, float internal_gap,float clearance=0.f) {
        const auto& theme = JES::theme;
        const float gap = std::max(0.f, theme.wtw);
        const float screen = float(output.width);
        float bar_width = JES::adaptive_bar::bar_width(screen,gap,
            current_cfg.minibar ? current_cfg.minibarSize : 0.f);
        if (painted_bar_output == output.name)
            bar_width = std::max(bar_width,painted_bar_width);
        const float target = JES::adaptive_bar::popup_edge_offset(
            screen,bar_width,popup_width,gap,theme.panelHeight());
        return int(std::lround(vw::animate("jes.popup-dock."+key+"."+output.name,
            std::max(0.f,target-internal_gap)+(target>gap?clearance:0.f),
            {.duration=.14*theme.animations,.easing=vw::Easing::out_cubic})));
    };
    const auto lower_left_bounds = [&](const vw::Output& output,float sw,float bottom,
                                       float extent,std::string key,bool avoid_side) {
        const auto side=avoid_side&&current_cfg.side_bar();
        const int edge=side?popup_side_margin(std::move(key),output,extent,JES::vertical_bar::Dock::bottom):0;
        const float left=side&&!current_cfg.right_bar()?float(edge):0.f;
        const float right=side&&current_cfg.right_bar()?float(edge):0.f;
        return vw::Clip{.x=left,.y=0.f,.width=std::max(0.f,sw-left-right),.height=bottom};
    };
    JES::adaptive_bar::Carousel bar_carousel;
    bar_carousel.reload();
    JES::spectralium::ButtonFrame::States bar_buttons, player_buttons, launcher_buttons;
    const int corner_update_fd=eventfd(0,EFD_NONBLOCK|EFD_CLOEXEC);
    app.on_event(corner_update_fd,[corner_update_fd]{
        std::uint64_t count=0;
        return read(corner_update_fd,&count,sizeof(count))==sizeof(count);
    });
    struct CornerPulse {
        int update_fd=-1;
        bool attached=false;
        SteadyClock::time_point detached{};
        void observe(float clearance,float visible,float gap) {
            const bool touches=JES::adaptive_bar::touches_bar(clearance,visible,gap);
            if(attached==touches)return;
            attached=touches;
            if(!attached)detached=SteadyClock::now();
            if(JES::theme.animations>0.f) {
                // A popup can repaint without repainting the bar beneath it.
                JES::wake_ui(update_fd);
                vw::request_animation_continuation();
            }
        }
        float sample(SteadyClock::time_point now) const {
            if(JES::theme.animations<=0.f)return 0.f;
            const double elapsed=std::chrono::duration<double>(now-detached).count();
            const auto flat=attached?1.f:JES::adaptive_bar::restore_corner(elapsed,.08*JES::theme.animations);
            if(flat>0.f&&!attached)vw::request_animation_continuation();
            return flat;
        }
    };
    CornerPulse wall_corner{corner_update_fd},player_corner{corner_update_fd},plugin_corner{corner_update_fd},
        panel_corner{corner_update_fd},map_corner{corner_update_fd},jwindow_corner{corner_update_fd};
    app.surface([&](vw::Ui& ui) {
        JES::spectralium::ButtonFrame frame(bar_buttons);
        auto spectrum = current_cfg.disableCava ? nullptr : state.cava_data.bars.load();
        if (spectrum != last_spectrum) {
            last_spectrum = std::move(spectrum);
            cava_active_until = SteadyClock::now() + JES::cava_activity_window;
        }
        UiSnapshot snapshot = make_snapshot();
        const auto now=SteadyClock::now();
        const float wall_pulse=wall_corner.sample(now);
        const float player_pulse=player_corner.sample(now);
        const float plugin_pulse=plugin_corner.sample(now);
        if(current_cfg.side_bar()){
            const float panel_pulse=panel_corner.sample(now);
            auto bar=JES::vertical_bar::draw(ui,snapshot,actions,bar_carousel,current_cfg.right_bar(),
                current_cfg.minibar?current_cfg.minibarSize:0.f);
            painted_bar_output=vw::current_output().name;
            painted_rail_length=bar.height;
            painted_bar_width=0.f;
            auto& background=ui.scene().rectangles[bar.begin];
            // Rotate the hbar's signed-distance corners to the inward edge.
            // A short rail has no corner seam with a screen-corner popup.
            const float screen=float(vw::current_output().height);
            if(!current_cfg.minibar||screen<=0.f||bar.height>=screen-2*JES::theme.wtw-1.f){
                const bool right=current_cfg.right_bar();
                background.corner_radii[right?0:1]=background.radius*(1.f-wall_pulse);
                background.corner_radii[right?3:2]=background.radius*
                    (1.f-std::max({player_pulse,plugin_pulse,panel_pulse}));
            }
            ui.surface({.width=JES::theme.panelHeight()+JES::theme.wtw,.height=0,
                .anchor=side_anchor()|vw::anchor::top|vw::anchor::bottom,.layer=vw::Layer::top,
                .exclusive_zone=-1,.surface_namespace="jes-vbar",
                .refresh_interval=!current_cfg.disableCava && SteadyClock::now()<cava_active_until
                    ? bar_frame_interval(current_cfg,vw::current_output()):1.});
            return;
        }
        painted_rail_length=0.f;

        // A regular hbar is the original bar.facet. The compact layout
        // remains opt-in via minibar, where the original rows would not fit.
        const auto bar = current_cfg.minibar
            ? JES::adaptive_bar::draw(ui,snapshot,actions,bar_carousel,current_cfg.minibarSize)
            : views::BaseBar(ui,snapshot,actions);
        auto& background = ui.scene().rectangles[bar.begin];
        painted_bar_output = vw::current_output().name;
        painted_bar_width = background.width;
        const float radius = background.radius;
        const int left_index = JES::theme.barOnTop ? 3 : 0;
        const int right_index = JES::theme.barOnTop ? 2 : 1;
        const bool bottom=!JES::theme.barOnTop;
        const float map_pulse=bottom?map_corner.sample(now):0.f;
        const float jwindow_pulse=bottom?jwindow_corner.sample(now):0.f;
        const auto output=vw::current_output();
        const float bar_first=(float(output.width)-background.width)*.5f;
        const float map_height=std::min(300.f,std::max(1.f,float(output.height)-JES::theme.panelHeight()-3*JES::theme.wtw));
        const float map_width=actions.minimap.full?float(output.width):map_height*float(output.width)/
            std::max(1.f,float(output.height));
        const bool map_at_corner=!current_cfg.minibar||map_width+JES::theme.wtw>bar_first;
        const bool jw_at_corner=!current_cfg.minibar; // short centered rail has no lower-left seam
        background.corner_radii[left_index] = radius * (1.f - std::max({wall_pulse,
            map_at_corner?map_pulse:0.f,jw_at_corner?jwindow_pulse:0.f}));
        background.corner_radii[right_index] = radius * (1.f - std::max(player_pulse,plugin_pulse));

        ui.surface({
            .width = 0,
            .height = static_cast<std::int32_t>(JES::theme.panelHeight() + JES::theme.wtw),
            .anchor = bar_edge() | vw::anchor::left | vw::anchor::right,
            .layer = vw::Layer::top,
            .exclusive_zone = -1,
            .surface_namespace = "jes-bar",
            .refresh_interval = !current_cfg.disableCava && SteadyClock::now() < cava_active_until ? bar_frame_interval(current_cfg, vw::current_output()) : 1.
        });
    });
    
    // Отдельная Surface для резервирования места под панель
    app.surface([&](vw::Ui& ui) {
        ui.rectangle({
            .width = 1,
            .height = 1,
            .color = vw::rgba(0)
        });
    
        ui.surface({
            .width = current_cfg.side_bar()?1.f:0.f,
            .height = current_cfg.side_bar()?0.f:1.f,
            .anchor = current_cfg.side_bar()?side_anchor()|vw::anchor::top|vw::anchor::bottom:bar_edge(),
            .layer = vw::Layer::top,
            .exclusive_zone = static_cast<std::int32_t>(
                JES::theme.panelHeight() + JES::theme.wtw
            ),
            .surface_namespace = "jes-bar-reserve",
            .input_regions = std::vector<std::array<std::int32_t, 4>>{}
        });
    });
    
    // Player
    app.surface([&](vw::Ui& ui) {
        UiSnapshot snapshot = make_snapshot();

        constexpr std::int32_t art_max_width = 1195;
        constexpr std::int32_t info_width = 172;
        const auto output = vw::current_output();
        const auto gap = JES::theme.wtw;
        const float chrome = info_width + JES::theme.margins*2 + JES::theme.spacing;
        const bool side=current_cfg.side_bar();
        const float surface_limit = output.width ? float(output.width)-2*gap-
            (side?JES::theme.panelHeight()+gap:0.f) : art_max_width+chrome;
        const float art_limit = std::clamp(surface_limit-chrome,1.f,float(art_max_width));
        const int side_offset = int(std::lround(gap));
        const auto max_player_width = int(std::ceil(chrome+art_limit));
        const float cap = output.height
            ? std::max(92.f,float(output.height)-JES::theme.panelHeight()-3*gap) : 524.f;
        const float cover_h = std::max(1.f,std::min(cap,snapshot.player.show_image?518.f:218.f)
            - JES::spectralium::mar(2.f));
        const float art_ratio = JES::spectralium::imageRatio(snapshot.vars.get_plr_art());
        const float target_art = std::clamp(cover_h * std::clamp(art_ratio,.05f,21.f/9.f),1.f,art_limit);
        const float player_height = std::min(cap,524.f)+gap;

        if (!snapshot.player.open) player_buttons.clear();
        JES::spectralium::ButtonFrame frame(player_buttons);
        const float lane_width = float(max_player_width)+(side?gap:0.f);
        const bool player_top=!side&&JES::theme.barOnTop;
        const bool player_right=!side||current_cfg.right_bar();
        const auto body = views::Player(ui, snapshot, actions, lane_width,
                                        target_art, art_limit, player_height,player_top,player_right,side);
        const auto& bounds = ui.scene().rectangles[body.begin];
        if(side){
            const float distance=player_right?lane_width-bounds.x-body.width:bounds.x;
            player_corner.observe(distance,std::min(lane_width,bounds.x+body.width)-std::max(0.f,bounds.x),gap);
        } else {
            const float distance=player_top?bounds.y:player_height-bounds.y-body.height;
            player_corner.observe(distance,std::min(player_height,bounds.y+body.height)-std::max(0.f,bounds.y),gap);
        }
        const int edge_offset = side?popup_side_margin("player",output,
            std::max(body.height,std::min(cap,snapshot.player.show_image?518.f:218.f)),JES::vertical_bar::Dock::bottom)
            :popup_dock_margin("player",output,std::max(body.width,chrome+target_art),gap,gap);
        std::vector<std::array<std::int32_t, 4>> input_regions;
        if (snapshot.player.open) {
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
            .anchor = side?side_anchor()|vw::anchor::bottom:bar_edge()|vw::anchor::right,
            .layer = vw::Layer::top,
            .margin = side?side_margin(0,0,edge_offset):vw::Margin{JES::theme.barOnTop ? edge_offset : 0, side_offset,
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

    JES::spectralium::ButtonFrame::States minimap_buttons;
    app.surface([&](vw::Ui& ui) {
        auto& m=actions.minimap;
        const double seconds=.25*JES::theme.animations;
        const float slide=vw::animate("jes.minimap.slide",m.open?1.f:0.f,
            {.duration=seconds,.initial=0.f,.easing=vw::Easing::out_cubic});
        if (!m.open && slide<=0.f) { map_corner.observe(0.f,0.f,0.f); return; }
        m.ingest(bar_rt.rt_map_windows.load(),bar_rt.rt_cameraData.load(),bar_rt.wm);
        JES::spectralium::ButtonFrame frame(minimap_buttons);
        auto output=vw::current_output();
        for (const auto& candidate:vw::outputs()) if (candidate.x==0 && candidate.y==0) {output=candidate;break;}
        const float sw=output.width?static_cast<float>(output.width):1024.f;
        const float sh=output.height?static_cast<float>(output.height):600.f;
        const float inset=std::max(0.f,JES::theme.wtw), bar=JES::theme.panelHeight();
        const bool side=current_cfg.side_bar();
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
        const auto viewport=lower_left_bounds(output,sw,bottom,std::max(h,th),"map",side);
        const float x=viewport.x+inset;
        const float rest_y=std::max(0.f,bottom-h-inset);
        const float y=std::lerp(bottom,rest_y,std::clamp(slide,0.f,1.f));
        if(!side&&!JES::theme.barOnTop)map_corner.observe(bottom-y-h,std::min(h,bottom-y),inset);
        else map_corner.observe(0.f,0.f,0.f);
        bool interactive=m.open;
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
            popup_input(regions,ox,y,std::min(x+w,viewport.x+viewport.width)-ox,h,sw,bottom);
        }
        ui.surface({.width=0,.height=0,.anchor=vw::anchor::fill,.layer=vw::Layer::top,.exclusive_zone=-1,
                    .surface_namespace="minimap",.output=output.name,.input_regions=std::move(regions)});
    });

    JES::spectralium::ButtonFrame::States lock_preview_buttons;
    app.surface([&](vw::Ui& ui) {
        auto& preview = actions.lock_preview;
        const bool jwindow_target = actions.jwindow.open && !actions.picking_lock_background;
        const float slide = vw::animate("jwindow.popup", jwindow_target ? 1.f : 0.f,
            {.duration = .25 * JES::theme.animations, .initial = 0.f, .easing = vw::Easing::out_cubic});
        const bool standalone = !actions.jwindow.open && preview.open && !actions.picking_lock_background;
        const bool in_jwindow = jwindow_target || (!standalone && slide > 0.f);
        const bool lock_tab = !in_jwindow || actions.jwindow.tab == 1;
        const auto* addon= in_jwindow ? actions.jwindow.addons.at(actions.jwindow.tab) : nullptr;
        const bool addon_tab = addon!=nullptr;
        const bool interactive = jwindow_target || standalone;
        if ((!in_jwindow && !standalone) || actions.picking_lock_background) {
            jwindow_corner.observe(0.f,0.f,0.f); return;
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
        const bool side=in_jwindow&&current_cfg.side_bar();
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
        const auto viewport=lower_left_bounds(screen,sw,in_jwindow?bottom:sh,std::max(h,target_h),"jwindow",side);
        const float x=in_jwindow?viewport.x+inset:std::max(0.f,(sw-w)*.5f);
        const float rest_y=std::max(0.f,bottom-h-inset);
        const float y=in_jwindow?std::lerp(bottom,rest_y,std::clamp(slide,0.f,1.f))
                               :std::max(0.f,(sh-h)*.5f);
        if(in_jwindow&&!side&&!JES::theme.barOnTop)
            jwindow_corner.observe(bottom-y-h,std::min(h,bottom-y),inset);
        else jwindow_corner.observe(0.f,0.f,0.f);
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
            preview.weather = snapshot.vars.wthr.is_object() && !snapshot.vars.wthr.empty()
                ? snapshot.vars.get_wthr_str() : "Погода недоступна";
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
        }, vw::Keyboard::on_demand);
        std::vector<std::array<std::int32_t, 4>> regions;
        if(interactive){
            const float ox=std::max(x,viewport.x);
            popup_input(regions,ox,y,std::min(x+w,viewport.x+viewport.width)-ox,h,sw,viewport.height);
        }
        ui.surface({.width = 0, .height = 0, .anchor = vw::anchor::fill, .layer = in_jwindow ? vw::Layer::top : vw::Layer::overlay,
                    .exclusive_zone = -1, .surface_namespace = in_jwindow ? "jes-jwindow" : "jes-lock-preview",
                    .input_regions = std::move(regions)});
    });

    JES::spectralium::ButtonFrame::States popup_buttons;
    app.surface([&](vw::Ui& ui) {
        JES::spectralium::ButtonFrame frame(popup_buttons);
        const bool panel_open=!actions.panels.active.empty();
        const float progress=vw::animate("jes.panel.reveal",panel_open?1.f:0.f,
            {.duration=.22*JES::theme.animations,.initial=0.f,.easing=vw::Easing::out_cubic});
        if(!panel_open&&progress<=0.f){panel_corner.observe(0.f,0.f,0.f);return;}
        JES::VarsData data;
        {
            std::lock_guard lock(vars_rt.mtx);
            data = state.vars;
        }
        if(panel_open)actions.panel_model = actions.panels.model(data);
        const auto output = vw::current_output();
        const bool side=current_cfg.side_bar();
        const int width = output.width ? std::clamp<int>(int(output.width)-2*int(JES::theme.wtw)-
            (side?int(JES::theme.panelHeight()+JES::theme.wtw):0),1,480) : 480;
        const int height = output.height ? std::clamp<int>(output.height - 100, 160, 440) : 440;
        const float lane_width=width+(side?std::max(0.f,JES::theme.wtw):0.f);
        const float radius=side?side_radius(width,progress):JES::theme.rad(0);
        const auto panel=views::BarPanel(ui, actions.panel_model, actions, width, height,radius);
        const float x=side?side_slide(float(width),progress):0.f;
        const float y=side?0.f:(JES::theme.barOnTop?-1.f:1.f)*float(height)*(1.f-progress);
        if(side)panel_corner.observe(side_clearance(width,progress),std::min(lane_width,x+width)-std::max(0.f,x),JES::theme.wtw);
        else panel_corner.observe(0.f,0.f,0.f);
        ui.move(panel,x,y);
        std::vector<std::array<std::int32_t,4>> regions;
        if(panel_open)popup_input(regions,x,y,width,height,lane_width,height);
        if(panel_open)ui.keyboard([&](const vw::KeyEvent& key) {
            if (key.name != "Escape") return false;
            actions.close_panel();
            return true;
        }, actions.panel_model.password ? vw::Keyboard::exclusive : vw::Keyboard::on_demand);
        const auto inset = static_cast<std::int32_t>(JES::theme.wtw);
        const auto offset = side?popup_side_margin("bar-panel",output,float(height),JES::vertical_bar::Dock::bottom)
            :popup_dock_margin("bar-panel",output,float(width),0.f);
        ui.surface({
            .width = lane_width,
            .height = height,
            .anchor = side?side_anchor()|vw::anchor::bottom:bar_edge()|vw::anchor::right,
            .layer = vw::Layer::overlay,
            .margin = side?side_margin(0,inset,offset):JES::theme.barOnTop
                ? vw::Margin{offset, inset, 0, 0}
                : vw::Margin{0, inset, offset, 0},
            .exclusive_zone = -1,
            .surface_namespace = "jes-bar-panel",
            .input_regions=std::move(regions)
        });
    });

    JES::spectralium::ButtonFrame::States plugin_center_buttons;
    app.surface([&](vw::Ui& ui) {
        auto& center = actions.plugin_center;
        const bool open = center.open;
        const double t = vw::animate("jes.plugin-center.slide", open ? 1.f : 0.f,
            {.duration = .25 * JES::theme.animations, .initial = 0.f, .easing = vw::Easing::out_cubic});
        if (!open && t <= 0.) { plugin_corner.observe(0.f,0.f,0.f); return; }

        JES::spectralium::ButtonFrame frame(plugin_center_buttons);
        const auto output = vw::current_output();
        const int sw = output.width ? static_cast<int>(output.width) : 1024;
        const int sh = output.height ? static_cast<int>(output.height) : 700;
        const int gap = std::max(0, static_cast<int>(std::lround(JES::theme.wtw)));
        const int bar = std::max(0, static_cast<int>(std::lround(JES::theme.panelHeight())));
        const bool top = JES::theme.barOnTop;
        const bool side=current_cfg.side_bar();
        const auto layout = JES::PluginCenter::geometry(side?std::max(1,sw-bar-2*gap):sw,
            sh,bar,gap,side?false:top,side?1.f:float(t),open);
        if (open) center.reload();
        center.sample();
        const float lane_width=layout.width+(side?JES::theme.wtw:0.f);
        const auto panel = center.draw(ui, actions,float(layout.width),float(layout.height),
                                       side?side_radius(layout.width,float(t)):JES::theme.rad(0));
        const float x=side?side_slide(float(layout.width),float(t)):0.f;
        if(side)plugin_corner.observe(side_clearance(layout.width,float(t)),
            std::min(lane_width,x+layout.width)-std::max(0.f,x),JES::theme.wtw);
        else plugin_corner.observe(top?layout.y:float(layout.lane-layout.height)-layout.y,
            std::min(float(layout.lane),layout.y+layout.height)-std::max(0.f,layout.y),float(gap));
        ui.move(panel,x,layout.y);
        std::vector<std::array<std::int32_t,4>> region;
        if (layout.interactive) popup_input(region,x,layout.y,layout.width,layout.height,lane_width,layout.lane);
        if (open) ui.keyboard([&center](const vw::KeyEvent& ev) {
            if (ev.name=="Escape") center.open=false;
            else if (ev.name=="Left" || ev.name=="Page_Up") center.turn(-1);
            else if (ev.name=="Right" || ev.name=="Page_Down") center.turn(1);
            else return false;
            return true;
        },vw::Keyboard::on_demand);
        const int offset = side?popup_side_margin("plugin-center",output,float(layout.height),JES::vertical_bar::Dock::bottom)
            :popup_dock_margin("plugin-center",output,float(layout.width),float(gap));
        ui.surface({.width=lane_width,.height=float(layout.lane),
            .anchor=side?side_anchor()|vw::anchor::bottom:bar_edge()|vw::anchor::right,.layer=vw::Layer::top,
            .margin=side?side_margin(0,0,offset):top?vw::Margin{offset,gap,0,0}:vw::Margin{0,gap,offset,0},
            .exclusive_zone=-1,.surface_namespace="jes-plugin-center",
            .input_regions=std::move(region),
            .on_closed=[&center]{center.open=false;},
            .refresh_interval=1.0});
    });

    auto bridge_shader = std::filesystem::path(JES::get_exe_dir()) / "popup-bridge.vws";
    if (!std::filesystem::is_regular_file(bridge_shader))
        bridge_shader = std::filesystem::path(actions.scripts_path).parent_path() / "shaders/popup-bridge.vws";
    const bool has_bridge_shader = std::filesystem::is_regular_file(bridge_shader);
    if (!has_bridge_shader) std::cerr << "[popup] popup-bridge.vws not found\n";

    JES::BridgeLayout current_bridge_layout{};
    JES::BridgeFrame bridge_from, bridge_to, bridge_frame;
    std::array<bool, 2> bridge_open{};
    auto bridge_started = std::chrono::steady_clock::now();
    float bridge_duration = 0;
    JES::spectralium::ButtonFrame::States calendar_buttons, power_buttons;

    app.surface([&](vw::Ui& ui) {
        JES::spectralium::ButtonFrame frame(calendar_buttons);
        const auto output = vw::current_output();
        const auto now = std::chrono::steady_clock::now();
        const int gap = static_cast<int>(std::lround(JES::theme.wtw));
        const bool side=current_cfg.side_bar();
        const int full_width = 740 + 2 * gap;
        const int room=int(output.width)-(side?int(JES::theme.panelHeight())+3*gap:0);
        const int lane = output.width ? std::clamp<int>(room, 2 * gap + 40, full_width) : full_width;
        const int weather_width = side?std::min(lane,380):(lane - 2 * gap) * 380 / 740;
        const int calendar_width = side?weather_width:lane - 2 * gap - weather_width;
        const int surface_width=side?weather_width+gap:lane;
        const int side_panel_h=std::clamp((int(output.height?output.height:700)-2*gap)/2,130,289);
        const int height=side?2*side_panel_h+2*gap:289+2*gap;
        const JES::BridgeLayout layout = side
            ? JES::BridgeLayout{float(height),{float(side_panel_h),float(side_panel_h)},float(gap)}
            : JES::BridgeLayout{float(lane),{float(weather_width),float(calendar_width)},float(gap)};
        const std::array open{actions.weather_open, actions.calendar.open};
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
        const int bar_offset = static_cast<int>(std::lround(animate("bar-height", theme.panelHeight())));
        const float calendar_base = std::clamp(290.f - float(bar_offset), 160.f, 289.f);
        // Weather is the taller panel. Calendar expands to its height as the seam closes.
        const float weather_height = side?float(side_panel_h):289.f;
        const float calendar_height = side?weather_height:std::lerp(calendar_base, weather_height, bridge_frame.join);
        theme.margins = std::clamp(animate("margins", theme.margins), 0.f, 20.f);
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
            x[i]=side?side_slide(float(widths[i]),bridge_frame.visible[i]):bridge_frame.x[i];
            y[i]=side?bridge_frame.x[i]:theme.barOnTop
                ? std::lerp(-heights[i], float(gap), bridge_frame.visible[i])
                : std::lerp(float(height), float(height) - heights[i] - gap, bridge_frame.visible[i]);
            if(open[i])popup_input(regions,x[i],y[i],widths[i],heights[i],surface_width,height);
            shader_data.insert(shader_data.end(), {x[i],y[i],float(widths[i]),
                bridge_frame.visible[i]>0?heights[i]:0.f});
        }
        const bool fallback = !has_bridge_shader;
        if (has_bridge_shader) {
            if(side) shader_data.insert(shader_data.end(), {JES::theme.wtw,float(current_cfg.right_bar())});
            ui.rectangle({
                .width = float(surface_width), .height = float(height),
                .color = theme.bg1, .border_color = theme.bg2,
                .shader = bridge_shader.string(),
                .shader_params = {bridge_frame.join, theme.mainRad, JES::surface_opacity(theme, .85f),float(side)},
                .shader_data = std::move(shader_data)
            });
        }
        if (bridge_frame.visible[0] > 0) {
            {
                std::lock_guard lock(vars_rt.mtx);
                actions.weather = JES::WeatherModel::from_json(state.vars.wthr);
            }
            const float n = static_cast<float>(actions.weather.forecast.size());
            actions.weather_max_offset = std::max(0.f, n * 70 + std::max(0.f, n - 1) * (33 - theme.margins)
                                                  - (weather_width - 2 * theme.margins - 6));
            actions.weather_offset = std::clamp(actions.weather_offset, 0.f, actions.weather_max_offset);
            const float scroll = animate("scroll", actions.weather_offset);
            ui.move(views::WeatherPopup(ui, actions.weather, actions, weather_width, height,
                                      y[0], scroll, weather_height, fallback), x[0], 0);
        }
        if (bridge_frame.visible[1] > 0) {
            actions.calendar_model = actions.calendar.model();
            if (actions.holiday_cell && *actions.holiday_cell < actions.calendar_model.cells.size() &&
                now - actions.holiday_since >= std::chrono::milliseconds(500))
                actions.calendar_model.tooltip = actions.calendar_model.cells[*actions.holiday_cell].holiday;
            ui.move(views::CalendarPopup(ui, actions.calendar_model, actions, calendar_width,
                                        calendar_height, height, y[1], fallback), x[1], 0);
        }
        ui.keyboard([&](const vw::KeyEvent& key) {
            if (key.name == "Escape") {
                if (actions.weather_open && (!actions.calendar.open || actions.weather_last)) actions.weather_open = false;
                else actions.calendar.close();
            } else if (actions.calendar.open && key.name == "Left") actions.calendar_move(-1);
            else if (actions.calendar.open && key.name == "Right") actions.calendar_move(1);
            else return false;
            return true;
        }, vw::Keyboard::on_demand);
        const int side_gap = side?popup_side_margin("clock",output,float(height),JES::vertical_bar::Dock::center):0;
        ui.surface({
             .width = surface_width, .height = height, .anchor = side?side_anchor()|vw::anchor::top:bar_edge(), .layer = vw::Layer::top,
            .margin = side?side_margin(std::max(0,(int(output.height)-height)/2),0,side_gap):
                theme.barOnTop ? vw::Margin{bar_offset+gap, 0, 0, 0} : vw::Margin{0, 0, bar_offset+gap, 0},
            .exclusive_zone = -1, .surface_namespace = "jes-weather-calendar",
            .input_regions = std::move(regions)
        });
    });

    app.surface([&](vw::Ui& ui) {
        JES::spectralium::ButtonFrame frame(power_buttons);
        if (!actions.power.open) return;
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

    JES::spectralium::ButtonFrame::States wallpaper_buttons;
    app.surface([&](vw::Ui& ui) {
        JES::spectralium::ButtonFrame frame(wallpaper_buttons);
        const bool open = actions.wallpaper.open;
        const float slide = vw::animate("jes.wallpaper.slide", open ? 1.f : 0.f,
            {.duration = .25 * JES::theme.animations, .initial = 0.0, .easing = vw::Easing::out_cubic});
        if (!open && slide <= 0) { wall_corner.observe(0.f,0.f,0.f); return; }

        const auto output = vw::current_output();
        const int gap = std::max(0, static_cast<int>(JES::theme.wtw));
        const int bar_offset = static_cast<int>(JES::theme.panelHeight()) + gap;
        const float screen_width = output.width ? std::max(96.f,float(output.width)
            -(current_cfg.side_bar()?JES::theme.panelHeight()+gap:0.f)) : 900.f;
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
        const bool side=current_cfg.side_bar();
        const float x=side?side_slide(width,slide):0.f;
        const float y = side?float(gap):JES::theme.barOnTop
            ? std::lerp(-height, float(gap), slide)
            : std::lerp(height + gap, 0.f, slide);
        const float lane_width=width+(side?JES::theme.wtw:0.f);
        const float radius = side?side_radius(width,slide):
            JES::spectralium::slideRadius(JES::theme.rad(0), JES::theme.barOnTop ? y : gap-y, gap);
        if(side)wall_corner.observe(side_clearance(width,slide),
            std::min(lane_width,x+width)-std::max(0.f,x),JES::theme.wtw);
        else wall_corner.observe(JES::theme.barOnTop?y:float(gap)-y,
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
                else if (param=="engine") actions.wall_engine();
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
        if(open)popup_input(regions,x,y,width,height,lane_width,height+gap);
        const int offset = side?popup_side_margin("wall-picker",output,height,JES::vertical_bar::Dock::top)
            :popup_dock_margin("wall-picker",output,width,float(gap),float(gap));
        ui.surface({.width = lane_width, .height = height + gap,
            .anchor = side?side_anchor()|vw::anchor::top:bar_edge()|vw::anchor::left,
            .layer = vw::Layer::overlay, .margin = side?side_margin(0,0,offset):vw::Margin{JES::theme.barOnTop ? offset : 0, 0, JES::theme.barOnTop ? 0 : offset, gap},
            .exclusive_zone = -1, .surface_namespace = "wall-picker",
            .input_regions = std::move(regions)});
    });

    app.per_output([&](vw::Ui& ui, const vw::Output& output) {
        screenpicker.draw(ui, output);
    });

    app.per_output([&](vw::Ui& ui, const vw::Output& output) { osd.draw(ui, output); });
    for (const bool load_surface : {true,false}) app.per_output([&,load_surface](vw::Ui& ui,const vw::Output& output) {
        const auto appearance=actions.wallpaper.appearance();
        const std::vector<JES::aura::EdgeInks> no_inks;
        const auto& inks=appearance ? appearance->coreaura_inks : no_inks;
        core_aura.draw(ui,output,inks,load_surface);
    });
    app.on_event(aura_fd, [&] {
        std::uint64_t count;
        return read(aura_fd, &count, sizeof(count)) == sizeof(count);
    });
    {
        std::lock_guard lock(vars_rt.mtx);
        osd.consume(&state.vars);
    }
    app.on_event(osd.deadline_fd(), [&] { return osd.expire(); });

    for (const auto edge : {vw::anchor::top, vw::anchor::bottom}) {
        for (const auto side : {vw::anchor::left, vw::anchor::right}) {
            app.per_output([&, anchor = edge | side](vw::Ui& ui, const vw::Output& output) {
                if (!current_cfg.disable_corners) JES::draw_screen_corner(ui, output, anchor);
            });
        }
    }

    // ── 11. on_event'ы ──
    if (sig_fd >= 0) {
        app.on_event(sig_fd, [&]() {
            struct signalfd_siginfo si;
            (void)read(sig_fd, &si, sizeof(si));
            std::cerr << "[main] got signal " << si.ssi_signo << "\n";
            cleanup_and_exit(0);
            return true;
        });
    }

    app.on_event(ui_update_fd, [&] {
        std::uint64_t count;
        return read(ui_update_fd, &count, sizeof(count)) == sizeof(count) && producer_changed();
    });

    app.on_event(actions.jwindow_blink_fd, [&] {
        std::uint64_t ticks = 0;
        if (read(actions.jwindow_blink_fd, &ticks, sizeof ticks) != sizeof ticks ||
            !actions.jwindow.open) return false;
        actions.jwindow.refresh_addons();
        if (ticks % 2 == 0) return true;
        actions.jwindow_caret = !actions.jwindow_caret;
        return true;
    });

    app.on_event(theme_frame_fd, [&] {
        std::uint64_t frames;
        if (read(theme_frame_fd, &frames, sizeof frames) != sizeof frames) return false;
        const bool changed = theme_motion.advance(JES::theme, JES::ThemeMotion::Clock::now());
        if (!theme_motion.running) set_theme_frame_timer(false);
        return changed;
    });

    if (launcher.previews.fd() >= 0) app.on_event(launcher.previews.fd(), [&] {
        std::uint64_t updates;
        return read(launcher.previews.fd(), &updates, sizeof updates) == sizeof updates && launcher.open && launcher.active == 1;
    });
    if (actions.wallpaper.picker_update_fd() >= 0) app.on_event(actions.wallpaper.picker_update_fd(), [&] {
        std::uint64_t updates;
        return read(actions.wallpaper.picker_update_fd(), &updates, sizeof updates) == sizeof updates;
    });

    app.on_event(timer_fd, [&] {
        std::uint64_t count;
        if (read(timer_fd, &count, sizeof(count)) != sizeof(count)) return false;
        save_ui();
        if (std::exchange(btime_save,false))
            btime_memory.save({{"btimeInk",std::string(bt::roles[btime_ink.index])}});
        const bool btime_changed=std::exchange(btime_repaint,false);
        osd.reload_plugins();
        const bool native_changed = actions.jwindow.addons.tick();
        const bool map_changed = actions.minimap.poll();
        const bool changed = actions.wallpaper.poll();
        if (changed) reload_theme();
        return (ui_update_fd < 0 && producer_changed()) || changed || map_changed || native_changed || btime_changed;
    });

    if (inotify_fd >= 0) {
        app.on_event(inotify_fd, [&]() {
            const auto previous = current_cfg;
            if (!handle_inotify_events()) return false;
            const bool plugins_changed = previous.plugins != current_cfg.plugins;
            if (plugins_changed) {
                bar_carousel.reload();
                actions.plugin_center.init();
                if (actions.plugin_center.open) actions.plugin_center.reload(true);
                actions.jwindow.refresh_addons();
                launcher.reload_addons();
                osd.reload_plugins(true);
            }
            if (notification_service.running) notification_cards.set_quiet(current_cfg.do_not_disturb);
            configure_aura();
            actions.wallpaper.enabled = !current_cfg.custom_wallpaper_engine;
            actions.wallpaper.double_matugen = current_cfg.user_matugen;
            if (actions.wallpaper.poll()) reload_theme();
            if (std::exchange(weather_cache_changed, false)) {
                if (auto weather = JES::read_weather_cache(); weather.is_object()) {
                    std::lock_guard lock(vars_rt.mtx);
                    state.vars.wthr = std::move(weather);
                    publish_lock_snapshot();
                }
            }
            if (previous.wm != current_cfg.wm || previous.wm_type != current_cfg.wm_type || plugins_changed) {
                bar_rt.stop();
                state.workspace_hover = false;
                state.bar.workspacesData.clear();
                state.bar.activeWindow.clear();
                state.bar.kbLayout.clear();
                bar_rt.rt_map_windows.store(nullptr);
                bar_rt.rt_cameraData.store(nullptr);
                bar_rt.rt_cameraStr.store(nullptr);
                bar_rt.wm = current_cfg.wm;
                bar_rt.wm_type = current_cfg.wm_type;
                bar_rt.start(state.bar);
            }
            const auto cava_height = static_cast<int>(JES::theme.panelHeight() - 2 * JES::theme.margins - 4);
            if (previous.disableCava != current_cfg.disableCava || cava_rt.type != current_cfg.cava_type ||
                cava_rt.max_bar_height_px != cava_height) {
                cava_rt.stop();
                cava_rt.type = current_cfg.cava_type;
                cava_rt.max_bar_height_px = cava_height;
                if (!current_cfg.disableCava) cava_rt.start(state.cava_data);
            }
            return true;
        });
    }


    app.on_event(ipc.fd(), [&] {
        const bool changed=ipc.dispatch();
        if (changed) save_ui();
        return changed;
    });

    const int rc = app.run();
    std::cerr << "[main] app.run() returned " << rc << "\n";
    return rc;
}
