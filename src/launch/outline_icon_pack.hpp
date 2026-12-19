#pragma once

#include "launch/icon_categories.hpp"
#include <filesystem>

namespace JES {

inline std::string outline_icon_path(const std::filesystem::path& overrides,
                                     const std::filesystem::path& builtin,
                                     std::string_view token,std::string id={}) {
    const auto find=[](const std::filesystem::path& dir,std::string_view name) -> std::string {
        if(dir.empty() || name.empty() || name=="." || name==".." || name.size()>200 ||
           !std::ranges::all_of(name,[](unsigned char ch) {
               return (ch>='A'&&ch<='Z')||(ch>='a'&&ch<='z')||(ch>='0'&&ch<='9')||
                      ch=='.'||ch=='_'||ch=='-';
           })) return {};
        const auto file=dir/(std::string(name)+".svg");
        std::error_code ec;
        return std::filesystem::is_regular_file(file,ec)?file.string():std::string{};
    };
    if(!overrides.empty()) {
        auto key=desktop_icon_key(id);
        if(key.size()<id.size()) id.resize(key.size());
        if(auto match=find(overrides,id);!match.empty()) return match;
        if(key!=id) if(auto match=find(overrides,key);!match.empty()) return match;
    }
    return find(builtin,token);
}

} // namespace JES
