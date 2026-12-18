#pragma once

#include "jes_lib/plugin_config.hpp"
#include "utils/utils.hpp"
#include <map>
#include <mutex>
#include <vector>

namespace JES::plugin_sources {
using Path = std::filesystem::path;

// Only the daemon stages bundles; readers share the resulting source list.
inline std::mutex guard;
inline Path staged_root;
inline std::map<std::string, Path> bundles;

inline bool token(std::string_view s) {
    return !s.empty() && s.size()<=80 && s!="." && s!=".." &&
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==s.npos;
}
inline std::string quote(std::string_view s) {
    std::string result="'";
    for(char c:s) { if(c=='\'') result+="'\\''"; else result+=c; }
    return result+"'";
}
inline Path cache_dir() {
    if(const char* xdg=std::getenv("XDG_CACHE_HOME");xdg && Path(xdg).is_absolute())
        return Path(xdg)/"JES/runtime-bundles";
    if(const char* home=std::getenv("HOME");home && Path(home).is_absolute())
        return Path(home)/".cache/JES/runtime-bundles";
    return {};
}
inline void refresh(const PluginConfig& config, const Path& scripts) {
    const auto root=config.root();
    const auto cache=cache_dir();
    std::map<std::string, Path> next;
    if(config.enabled && !root.empty() && !cache.empty() && !scripts.empty() &&
       std::ranges::any_of(config.entries,[](const auto& entry){return entry.second.active;})) {
        const auto output=exec_command("python3 -B " + quote((scripts/"plugin_bundle.py").string()) +
            " " + quote(root.string()) + " " + quote(cache.string()));
        const auto data=nlohmann::json::parse(output,nullptr,false);
        if(data.is_array() && data.size()<=64) for(const auto& item:data) {
            if(!item.is_string()) continue;
            const Path path=item.get<std::string>();
            const auto name=path.filename().string();
            if(token(name) && path.parent_path().parent_path()==cache)
                next.emplace(name,path);
        }
    }
    const std::lock_guard lock(guard);
    staged_root=root;
    bundles=std::move(next);
}

inline std::vector<Path> paths(const Path& root, bool folders) {
    std::map<std::string, Path> sources;
    {
        const std::lock_guard lock(guard);
        if(root==staged_root) sources=bundles;
    }
    if(folders && !root.empty()) {
        std::error_code ec;
        for(std::filesystem::directory_iterator i(root,ec),end;!ec&&i!=end;i.increment(ec)) {
            if(sources.size()>=256) break;
            const auto name=i->path().filename().string();
            std::error_code status;
            if(token(name) && std::filesystem::is_directory(i->symlink_status(status)))
                sources.try_emplace(name,i->path()); // A package and its unpacked copy must not both run.
        }
    }
    std::vector<Path> result;
    result.reserve(sources.size());
    for(const auto& [name,path]:sources) result.push_back(path);
    return result;
}
}
