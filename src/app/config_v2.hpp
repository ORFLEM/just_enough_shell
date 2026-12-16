#pragma once

#include <filesystem>
#include <cstdlib>
#include <utility>
#include <string>
#include <toml++/toml.hpp>

namespace JES::app::config_v2 {

// Project established v2 keys into the existing typed readers in memory;
// we never serialize this compatibility table or copy the credentials table.
inline toml::table settings(const toml::table& cfg) {
    toml::table out;
    if(const auto* old=cfg["settings"].as_table()) out=*old;
    const auto copy=[&](const char* section,const char* key,const char* old){
        if(const auto* node=cfg[section][key].node()) out.insert_or_assign(old,*node);
    };
    const auto flip=[&](const char* section,const char* key,const char* old){
        if(auto v=cfg[section][key].value_exact<bool>()) out.insert_or_assign(old,!*v);
    };
    copy("window-manager","name","wm");
    copy("window-manager","type","wm_type");
    copy("window-manager","logout-command","logout_command");
    copy("spectralium","animation","animation");
    copy("spectralium","spacing","spacing");
    copy("spectralium","margins","margins");
    copy("spectralium","wtw","wtw");
    copy("spectralium","radius","mainRad");
    copy("spectralium","font-size","fontSize");
    const auto fonts=cfg["spectralium"]["font-family"];
    if(auto name=fonts.value_exact<std::string>();name && !name->empty()) out.insert_or_assign("fontFamily",*name);
    else if(const auto* names=fonts.as_array()) {
        std::string families;
        bool valid=!names->empty()&&names->size()<=16;
        for(const auto& item:*names) {
            auto n=item.value_exact<std::string>();
            if(!n || n->empty() || n->size()>128 || n->find_first_of("\r\n")!=n->npos) { valid=false; break; }
            if(!families.empty()) families+=", ";
            families+=*n;
        }
        if(valid) out.insert_or_assign("fontFamily",families);
    }
    copy("spectralium","icon-family","iconFamily");
    copy("tengine","mode","theme_mode");
    copy("tengine","enable-base16","enable_base16");
    copy("bar","position","bar-position");
    copy("bar","height","barHeight");
    copy("bar","mini","minibar");
    copy("bar","mini-size","minibar-size");
    flip("bar","cava","disableCava");
    copy("bar","cava-type","cava_type");
    copy("bar","nano-player","nanoPlayer");
    copy("bar","nano-player-size","nanoPlrSize");
    copy("bar","date-format","date_format");
    copy("bar","jwindow-button","jwindow_button");
    copy("bar","auto-workspaces","autoWS");
    copy("bar","show-workspaces","showWS");
    copy("bar","max-workspaces","maxWS");
    flip("wallpaper-engine","enabled","custom_wallpaper_engine");
    copy("notifications","do-not-disturb","doNotDisturb");
    copy("notifications","enable-screenshot-notif","enableScreenshotNotif");
    copy("launcher","change-shader","changeShader");
    flip("other","monitor-corners","disableCorners");
    copy("other","vsync","vsync");
    copy("other","tickrate","tickrate");
    copy("other","remember-ui","remember_ui");
    return out;
}

inline toml::table aura(const toml::table& cfg) {
    toml::table out;
    if(const auto* old=cfg["CoreAura"].as_table()) out=*old;
    if(const auto* modern=cfg["core-aura"].as_table())
        for(const auto& [key,v] : *modern) out.insert_or_assign(key,v);
    for(const auto& [key,old] : {std::pair{"kernel-priority-max","kernel_priority_max"},
        {"dedup-window-sec","dedup_window_sec"},{"enable-notif-glif","enableNotifGlif"},
        {"cpu-threshold-percent","cpu_threshold_percent"},{"gpu-threshold-percent","gpu_threshold_percent"},
        {"battery-health","battery_health"},{"full-charge","full_charge"},{"power-saver","power_saver"},
        {"red-over-25","red_over_25"},{"plugin-file","plugin_file"}})
        if(const auto* node=out[key].node()) {
            // Copy via a separate node: insert may invalidate references into out.
            toml::table field;field.insert("value",*node);out.insert_or_assign(old,*field.get("value"));
        }
    return out;
}

inline std::string path(std::string value,const std::filesystem::path& config) {
    if(value.empty())return {};
    if(value.starts_with("~/")) if(const char* h=std::getenv("HOME");h && *h)value.replace(0,1,h);
    const std::filesystem::path p(value);
    return (p.is_absolute()?p:config.parent_path()/p).lexically_normal().string();
}

} // namespace JES::app::config_v2
