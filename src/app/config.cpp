#include "app/config.hpp"
#include "app/config_v2.hpp"
#include <cctype>
#include "jes_lib/jes_font_settings.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <toml++/toml.hpp>

namespace JES::app {

std::optional<AppConfig> load_app_config(JES::ConfigDiagnostics& diagnostics) {
    AppConfig cfg;
    JES::Theme defaults;
    const char* home = std::getenv("HOME");
    if (!home) return cfg;

    std::filesystem::path config_path = std::filesystem::path(home) / ".config/JES/config.toml";
    if (!std::filesystem::exists(config_path)) {
        std::cerr << "[config] " << config_path << " not found, using defaults." << std::endl;
        return cfg;
    }
    try {
        auto tbl = toml::parse_file(config_path.string());
        const auto aura=config_v2::aura(tbl);
        const auto wall_dirs=[&](const char* key) -> std::optional<std::vector<std::string>> {
            const auto* list=tbl["wallpaper-engine"][key].as_array();
            if(!list) return std::nullopt;
            std::vector<std::string> out;
            for(const auto& value:*list) {
                if(out.size()>=64)break;
                if(auto item=value.value_exact<std::string>();item&&!item->empty())
                    out.push_back(config_v2::path(*item,config_path));
            }
            return out;
        };
        cfg.wallpaper_static_dirs=wall_dirs("static-dirs");
        cfg.wallpaper_video_dirs=wall_dirs("video-dirs");
        cfg.wallpaper_shader_dirs=wall_dirs("shader-dirs");
        if (const auto* wall=tbl["wallpaper-engine"].as_table()) {
            const auto path=[&](const char* key) -> std::optional<std::string> {
                if (auto v=(*wall)[key].value<std::string>()) return config_v2::path(*v,config_path);
                return std::nullopt;
            };
            const auto fps=(*wall)["video-fps"].value<int>();
            cfg.wallpaper_engine=JES::Wallpaper::EngineConfig{
                .catalog_file=path("catalog-file"),.catalog_root=path("catalog-root"),
                .catalog_public_file=path("catalog-public-file"),.video_catalog_file=path("catalog-video-file"),
                .video_fps=fps?std::optional(std::clamp(*fps,0,60)):std::nullopt,
                .video_vaapi=(*wall)["video-vaapi"].value<bool>()};
        }
        const auto te=tbl["tengine"];
        if(auto v=te["style"].value_exact<std::string>();v&&(*v=="classic"||*v=="vibrant")) cfg.theme_style=*v;
        if(auto v=te["mode"].value_exact<std::string>();v&&(*v=="dark"||*v=="light"||*v=="auto")) cfg.v2_theme_mode=*v;
        cfg.user_theme_templates=te["user-gen"].value_or(false);
        cfg.high_contrast=te["contrast"].value_or(std::string{})=="high";
        if(tbl["launcher"]["picture"].value_or(false))
            cfg.launcher_picture=config_v2::path(tbl["launcher"]["picture-path"].value_or(std::string{}),config_path);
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
        cfg.core_aura.resource_poll_interval_sec = std::clamp(aura["resource-poll-interval-sec"].value_or(1),1,60);
        cfg.plugins = JES::PluginConfig::load(tbl,config_path);
        cfg.timezone=config_timezone::read(tbl,config_path,cfg.plugins.diagnostics);
        cfg.dycon=config_dycon::read(tbl,config_path,cfg.plugins.diagnostics);
        const auto both=config_v2::settings(tbl,config_path,cfg.plugins.diagnostics);
        const auto* settings=&both;
        {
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
            cfg.enableScreenshotNotif = (*settings)["enableScreenshotNotif"].value_or(true);
            cfg.wm = (*settings)["wm"].value_or(std::string("auto"));
            if(tbl["window-manager"]["name"].is_string())
                std::transform(cfg.wm.begin(),cfg.wm.end(),cfg.wm.begin(),[](unsigned char c){return char(std::tolower(c));});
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
            cfg.jwindow_button = (*settings)["jwindow_button"].value_or(false);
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
            JES::apply_font_settings(defaults,*settings);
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
        const auto where=err.source().begin;
        diagnostics.add(config_path,"invalid TOML at line "+std::to_string(where.line)+
            ", column "+std::to_string(where.column));
        return std::nullopt;
    }
    return cfg;
}

} // namespace JES::app
