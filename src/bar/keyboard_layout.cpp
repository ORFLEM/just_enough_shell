#include "bar/keyboard_layout.hpp"
#include <algorithm>
#include <unordered_map>
#include <utility>
#ifdef JES_HAVE_XKBREGISTRY
#include <xkbcommon/xkbregistry.h>
#endif

namespace JES::keyboard_layout {
namespace {
constexpr std::string_view spaces=" \t\n\r";
std::string_view trim(std::string_view value) {
    const auto first=value.find_first_not_of(spaces);
    return first==value.npos?std::string_view{}:
        value.substr(first,value.find_last_not_of(spaces)-first+1);
}
std::string lower(std::string_view value) {
    std::string s(trim(value));
    for(auto& c:s) if(c>='A'&&c<='Z') c=static_cast<char>(c-'A'+'a');
    return s;
}
std::string upper(std::string_view value) {
    std::string s(value);
    for(auto& c:s) if(c>='a'&&c<='z') c=static_cast<char>(c-'a'+'A');
    return s;
}
bool is_id(std::string_view s) {
    return !s.empty() && s.size()<=12 && std::ranges::all_of(s,[](char c) {
        return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';
    });
}
struct Registry {
    using Map=std::unordered_map<std::string,std::string>;
    Map ids, names, prefixes, briefs;
    static void add(Map& map,std::string key,const std::string& value) {
        if(key.empty()) return;
        auto [i,inserted]=map.try_emplace(std::move(key),value);
        // Never guess if one description maps to multiple abbreviations.
        if(!inserted && i->second!=value) i->second.clear();
    }
    static std::string find(const Map& map,const std::string& key) {
        auto i=map.find(key);
        return i==map.end()?std::string{}:i->second;
    }
    Registry() {
#ifdef JES_HAVE_XKBREGISTRY
        auto* ctx=rxkb_context_new(RXKB_CONTEXT_NO_FLAGS);
        if(!ctx) return;
        if(rxkb_context_parse_default_ruleset(ctx)) {
            for(auto* row=rxkb_layout_first(ctx);row;row=rxkb_layout_next(row)) {
                const auto* id=rxkb_layout_get_name(row);
                if(!id||!*id) continue;
                const auto* variant=rxkb_layout_get_variant(row);
                const auto* brief=rxkb_layout_get_brief(row);
                const auto* name=rxkb_layout_get_description(row);
                const auto base=lower(id);
                const auto value=upper(brief&&*brief?brief:id);
                add(ids,variant&&*variant?base+"("+lower(variant)+")":base,value);
                if(brief&&*brief) add(briefs,lower(brief),value);
                if(name&&*name) {
                    const auto key=lower(name);
                    add(names,key,value);
                    add(prefixes,std::string(trim(std::string_view(key).substr(0,key.find('(')))),value);
                }
            }
        }
        rxkb_context_unref(ctx);
#endif
    }
};
}

std::string display(std::string_view raw,std::string_view variant) {
    raw=trim(raw);
    if(raw.empty()) return {};
    static const Registry registry;
    const auto key=lower(raw);
    if(!variant.empty()) {
        if(auto v=Registry::find(registry.ids,key+"("+lower(variant)+")");!v.empty()) return v;
    }
    for(const auto* index:{&registry.ids,&registry.names,&registry.briefs,&registry.prefixes}) {
        if(auto v=Registry::find(*index,key);!v.empty()) return v;
    }
    // Older adapters sometimes send a locale (en_US), not an XKB ID.
    if(key.size()==5 && (key[2]=='_'||key[2]=='-')) {
        if(auto v=Registry::find(registry.briefs,key.substr(0,2));!v.empty()) return v;
    }
    if(is_id(key)) return upper(key);
    return std::string(raw);
}
}
