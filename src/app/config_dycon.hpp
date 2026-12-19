#pragma once

#include "app/config_v2.hpp"
#include "dycon/animation_options.hpp"

namespace JES::app::config_dycon {

struct Config {
    std::string monocolor_icons;
    dycon::AnimationOptions animation;
};

inline Config read(const toml::table& cfg,const std::filesystem::path& file,ConfigDiagnostics& diagnostics) {
    Config out;
    const auto* node=cfg.get("dycon");
    if(!node) return out;
    const auto* table=node->as_table();
    if(!table) { diagnostics.add(file,"[dycon] must be a table"); return out; }
    for(const auto& [key,value]:*table) {
        const auto name=key.str();
        const auto field="[dycon]."+std::string(name);
        if(name=="monocolor-icons") {
            if(auto path=value.value_exact<std::string>()) {
                auto resolved=config_v2::path(*path,file);
                std::error_code ec;
                if(resolved.empty() || (resolved.find('\0')==std::string::npos && std::filesystem::is_directory(resolved,ec)))
                    out.monocolor_icons=std::move(resolved);
                else diagnostics.add(file,field+" must point to an existing SVG icon directory");
            } else diagnostics.add(file,"wrong type for "+field);
        } else if(name=="animated" || name=="transitions") {
            if(auto enabled=value.value_exact<bool>())
                (name=="animated" ? out.animation.animated : out.animation.transitions)=*enabled;
            else diagnostics.add(file,"wrong type for "+field);
        } else diagnostics.add(file,"unknown key "+field);
    }
    return out;
}

} // namespace JES::app::config_dycon
