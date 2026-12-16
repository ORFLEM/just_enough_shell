#pragma once
#include <nlohmann/json.hpp>
#include <toml++/toml.hpp>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace JES {
struct PluginConfig {
    using Json=nlohmann::json;
    using Path=std::filesystem::path;
    struct Entry {
        bool active=false, osd=false;
        Json values=Json::object();
        std::string uuid;
        std::size_t record_id=0;
        bool operator==(const Entry&) const = default;
    };
    Path directory;
    bool folders=true, name_fallback=true;
    std::map<std::string,Entry,std::less<>> entries;
    std::set<std::string,std::less<>> ambiguous;
    bool operator==(const PluginConfig&) const = default;

    static Path default_root() {
        if (const char* x=std::getenv("XDG_CONFIG_HOME");x && Path(x).is_absolute())
            return Path(x)/"JES/plugins";
        if (const char* h=std::getenv("HOME");h && *h) return Path(h)/".config/JES/plugins";
        return {};
    }
    Path root() const { return directory.empty()?default_root():directory; }
    static bool private_key(std::string_view key) {
        std::string compact;
        for (const unsigned char c:key) if (std::isalnum(c)) compact+=char(std::tolower(c));
        if (compact=="key" || compact=="keys" || compact=="appid" ||
            compact=="secret" || compact=="secrets") return true;
        constexpr std::string_view private_suffixes[]{"apikey","accesskey","accesskeyid","secretkey","privatekey",
            "openweatherkey","searchkey","password","passwd","passphrase","token","clientsecret","credential","credentials"};
        return std::ranges::any_of(private_suffixes,[&](auto s){return compact.ends_with(s);});
    }
    static Json public_value(const toml::node& node,unsigned depth=0) {
        if (depth>5) return nullptr;
        if (const auto* t=node.as_table()) {
            Json obj=Json::object();
            for (const auto& [key,v]:*t) {
                if (obj.size()>=128) break;
                if (!private_key(key.str())) obj[std::string(key.str())]=public_value(v,depth+1);
            }
            return obj;
        }
        if (const auto* a=node.as_array()) {
            Json out=Json::array();
            for (const auto& v:*a) {
                if (out.size()>=32) break;
                out.push_back(public_value(v,depth+1));
            }
            return out;
        }
        if (auto v=node.value_exact<bool>()) return *v;
        if (auto v=node.value_exact<int64_t>()) return *v;
        if (auto v=node.value_exact<double>();v && std::isfinite(*v)) return *v;
        if (auto v=node.value_exact<std::string>();v && v->size()<=512) return *v;
        return nullptr;
    }
    static PluginConfig parse(const toml::table& cfg) {
        PluginConfig p;
        p.folders=cfg["settings"]["enableFolders"].value_or(true);
        p.name_fallback=cfg["settings"]["nameFallback"].value_or(true);
        auto dir=cfg["settings"]["directory"].value_or(std::string{});
        if (dir.starts_with("~/")) if (const char* h=std::getenv("HOME");h && *h) dir.replace(0,1,h);
        if (!dir.empty() && Path(dir).is_absolute()) p.directory=Path(dir).lexically_normal();
        std::size_t record=0;
        if (const auto* list=cfg["plugin"].as_array()) for (const auto& node:*list) {
            if (const auto* t=node.as_table()) {
                Entry e{.active=(*t)["active"].value_or(false),.osd=(*t)["osd"].value_or(false),.values=public_value(*t)};
                e.uuid=(*t)["uuid"].value_or(std::string{});
                e.record_id=++record;
                for (const auto* key:{"name","uuid","active","osd"}) e.values.erase(key);
                std::set<std::string> ids;
                for (const auto* field:{"name","uuid"}) {
                    auto name=(*t)[field].value_or(std::string{});
                    if (!name.empty() && name.size()<=128) ids.insert(std::move(name));
                }
                for (const auto& id:ids) if (!p.entries.emplace(id,e).second) p.ambiguous.insert(id);
            }
        }
        return p;
    }
    static std::string field(const Json& m,const char* key) {
        const auto i=m.find(key);
        return i!=m.end()&&i->is_string() ? i->get<std::string>() : std::string{};
    }
    static bool valid_uuid(std::string_view id) {
        if(id.size()!=36)return false;
        for(std::size_t i=0;i<id.size();++i) {
            if(i==8||i==13||i==18||i==23) { if(id[i]!='-')return false; }
            else if(std::string_view("0123456789abcdefABCDEF").find(id[i])==std::string_view::npos)return false;
        }
        return true;
    }
    const Entry* find_exact(std::string_view id) const {
        if(id.empty()||ambiguous.contains(id))return nullptr;
        const auto it=entries.find(id);
        return it==entries.end()?nullptr:&it->second;
    }
    const Entry* find(std::string_view name,std::string_view uuid={}) const {
        if(!name_fallback) {
            const auto* entry=valid_uuid(uuid)?find_exact(uuid):nullptr;
            return entry&&entry->uuid==uuid?entry:nullptr;
        }
        for (const auto id:{uuid,name}) {
            if (id.empty()) continue;
            if (ambiguous.contains(id)) return nullptr;
            if (const auto it=entries.find(id);it!=entries.end()) return &it->second;
        }
        return nullptr;
    }
    const Entry* authorized(std::string_view folder,const Json& m) const {
        if (!folders) return nullptr;
        const auto name=field(m,"name");
        const auto* entry=find(name.empty()?folder:std::string_view(name),field(m,"uuid"));
        return entry&&entry->active?entry:nullptr;
    }
    static Json settings(const Entry& e,const Json& manifest) {
        Json out=Json::object();
        const auto req=manifest.find("required_settings");
        if (req==manifest.end() || !req->is_array()) return out;
        const auto secrets=manifest.find("secret_settings");
        const auto defaults=manifest.find("settings");
        for (const auto& k:*req) {
            if (out.size()>=32) break;
            if (!k.is_string()) continue;
            const auto key=k.get<std::string>();
            if (key.empty() || key.size()>120) continue;
            bool secret=false;
            if (secrets!=manifest.end()&&secrets->is_array()) for (const auto& s:*secrets) if (s.is_string()) {
                const auto prefix=s.get<std::string>();
                if (!prefix.empty() && (key==prefix || key.starts_with(prefix+".") || prefix.starts_with(key+"."))) secret=true;
            }
            if (secret) continue;
            auto lookup=[&](const Json& source) -> const Json* {
                std::string_view path=key;
                auto* cur=&source;
                for (;;) {
                    const auto dot=path.find('.');
                    const auto sub=path.substr(0,dot);
                    if (sub.empty() || private_key(sub) || !cur->is_object()) return nullptr;
                    const auto found=cur->find(std::string(sub));
                    if (found==cur->end()) return nullptr;
                    cur=&*found;
                    if (dot==path.npos) return cur->is_null()?nullptr:cur;
                    path.remove_prefix(dot+1);
                }
            };
            // Only scalar preferences are exposed; nested leaves can be requested explicitly.
            const auto* val=lookup(e.values);
            if (!val && defaults!=manifest.end()) val=lookup(*defaults);
            if (val && (val->is_primitive() || (val->is_array() && val->size()<=32 &&
                 std::ranges::all_of(*val,[](const auto& v){return v.is_primitive();})))) out[key]=*val;
        }
        return out;
    }
};
inline PluginConfig plugin_config;
}
