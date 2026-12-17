#pragma once

#include "jes_lib/config_diagnostics.hpp"
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <toml++/toml.hpp>

namespace JES::app::config_timezone {

struct Zone {
    std::string name;
    std::filesystem::path file;
};

inline std::optional<Zone> read(const toml::table& cfg, const std::filesystem::path& file,
                                ConfigDiagnostics& diagnostics) {
    const auto node=cfg["other"]["timezone"];
    if(!node) return {};
    const auto name=node.value_exact<std::string>();
    if(name && name->empty()) return {};
    if(name && name->size()<=128 && !name->starts_with('/') && !name->ends_with('/') &&
       name->find("//")==std::string::npos &&
       name->find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_+-/")==std::string::npos) {
        const char* roots[]={std::getenv("TZDIR"),"/etc/zoneinfo","/usr/share/zoneinfo"};
        for(const auto* root:roots) {
            if(!root || root[0]!='/') continue;
            const auto path=std::filesystem::path(root) / *name;
            std::error_code ec;
            if(!std::filesystem::is_regular_file(path,ec)) continue;
            std::ifstream input(path,std::ios::binary);
            char magic[4];
            if(input.read(magic,sizeof(magic)) && std::string_view(magic,sizeof(magic))=="TZif")
                return Zone{*name,path};
        }
    }
    diagnostics.add(file,"[other].timezone must be an installed IANA timezone (e.g. Asia/Tomsk), or an empty string");
    return {};
}

// Call only at process startup, before any worker threads use the environment.
inline void apply(const std::optional<Zone>& zone) {
    if(!zone) return;
    const auto tz=":"+zone->file.string();
    if(setenv("TZ",tz.c_str(),1)==0) {
        setenv("JES_CONFIG_TIMEZONE",zone->name.c_str(),1);
        tzset();
    }
}

}
