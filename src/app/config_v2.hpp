#pragma once

#include "jes_lib/config_diagnostics.hpp"
#include <filesystem>
#include <map>
#include <set>
#include <string_view>
#include <cstdlib>
#include <utility>
#include <string>
#include <toml++/toml.hpp>

namespace JES::app::config_v2 {

// Project established v2 keys into the existing typed readers in memory;
// we never serialize this compatibility table or copy the credentials table.
inline toml::table settings(const toml::table& cfg, const std::filesystem::path& file,
                            ConfigDiagnostics& diagnostics) {
    std::map<std::string_view,std::set<std::string_view>> known;
    const auto checked=[&](const char* section,const char* key,const char* types) -> const toml::node* {
        known[section].insert(key);
        const auto* node=cfg[section][key].node();
        if (!node) return nullptr;
        const std::string_view t(types);
        if (((t.find('s')!=t.npos)&&node->is_string()) || ((t.find('b')!=t.npos)&&node->is_boolean()) ||
            ((t.find('a')!=t.npos)&&node->is_array()) || ((t.find('i')!=t.npos)&&node->is_integer()) ||
            ((t.find('n')!=t.npos)&&(node->is_integer()||node->is_floating_point()))) return node;
        diagnostics.add(file,"wrong type for ["+std::string(section)+"]."+key);
        return nullptr;
    };
    toml::table out;
    if(const auto* old=cfg["settings"].as_table()) out=*old;
    const auto copy=[&](const char* section,const char* key,const char* old,const char* types){
        if(const auto* node=checked(section,key,types)) out.insert_or_assign(old,*node);
    };
    const auto flip=[&](const char* section,const char* key,const char* old){
        if(const auto* node=checked(section,key,"b")) out.insert_or_assign(old,!node->value_or(false));
    };
    copy("window-manager","name","wm","s");
    copy("window-manager","type","wm_type","s");
    copy("window-manager","logout-command","logout_command","a");
    copy("spectralium","animation","animation","n");
    copy("spectralium","spacing","spacing","n");
    copy("spectralium","margins","margins","n");
    copy("spectralium","wtw","wtw","n");
    copy("spectralium","radius","mainRad","n");
    copy("spectralium","font-size","fontSize","n");
    (void)checked("spectralium","font-family","sa");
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
        else diagnostics.add(file,"[spectralium].font-family must contain nonempty font names");
    }
    copy("spectralium","icon-family","iconFamily","s");
    copy("tengine","mode","theme_mode","s");
    copy("tengine","enable-base16","enable_base16","b");
    copy("bar","position","bar-position","s");
    copy("bar","height","barHeight","n");
    copy("bar","mini","minibar","b");
    copy("bar","mini-size","minibar-size","n");
    flip("bar","cava","disableCava");
    copy("bar","cava-type","cava_type","s");
    copy("bar","nano-player","nanoPlayer","b");
    copy("bar","nano-player-size","nanoPlrSize","n");
    copy("bar","date-format","date_format","s");
    copy("bar","jwindow-button","jwindow_button","b");
    copy("bar","auto-workspaces","autoWS","b");
    copy("bar","show-workspaces","showWS","i");
    copy("bar","max-workspaces","maxWS","i");
    flip("wallpaper-engine","enabled","custom_wallpaper_engine");
    copy("notifications","do-not-disturb","doNotDisturb","b");
    copy("notifications","enable-screenshot-notif","enableScreenshotNotif","b");
    copy("launcher","change-shader","changeShader","s");
    flip("other","monitor-corners","disableCorners");
    copy("other","vsync","vsync","b");
    copy("other","tickrate","tickrate","i");
    copy("other","remember-ui","remember_ui","b");
    for (const auto* key:{"static-dirs","video-dirs","shader-dirs"})
        (void)checked("wallpaper-engine",key,"a");
    for (const auto* key:{"catalog-file","catalog-root","catalog-public-file","catalog-video-file"})
        (void)checked("wallpaper-engine",key,"s");
    (void)checked("wallpaper-engine","video-fps","i");
    (void)checked("wallpaper-engine","video-vaapi","b");
    (void)checked("tengine","style","s");
    (void)checked("tengine","contrast","s");
    (void)checked("tengine","user-gen","b");
    (void)checked("launcher","picture","b");
    (void)checked("launcher","picture-path","s");
    // Only warn about unknown keys in sections with a closed schema here.
    // Other sections (e.g. keys, and plugin-specific values) may be extended.
    for (const auto* section:{"window-manager","bar","spectralium","notifications"}) {
        const auto* node=cfg.get(section);
        if (!node) continue;
        if (const auto* table=node->as_table()) {
            for (const auto& [key,value]:*table)
                if (!known[section].contains(key.str()))
                    diagnostics.add(file,"unknown key ["+std::string(section)+"]."+std::string(key.str()));
        } else diagnostics.add(file,"["+std::string(section)+"] must be a table");
    }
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
