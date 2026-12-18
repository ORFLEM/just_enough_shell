#pragma once
#include "jes_lib/config_diagnostics.hpp"
#include <nlohmann/json.hpp>
#include <toml++/toml.hpp>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <iostream>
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
    Path directory, source_path;
    ConfigDiagnostics diagnostics;
    bool folders=true, name_fallback=true, enabled=true;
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
    static PluginConfig parse(const toml::table& cfg, const Path& file = {}) {
        PluginConfig p;
        p.folders=cfg["settings"]["enableFolders"].value_or(true);
        p.name_fallback=cfg["settings"]["nameFallback"].value_or(true);
        auto dir=cfg["settings"]["directory"].value_or(std::string{});
        if (dir.starts_with("~/")) if (const char* h=std::getenv("HOME");h && *h) dir.replace(0,1,h);
        if (!dir.empty() && Path(dir).is_absolute()) p.directory=Path(dir).lexically_normal();
        std::size_t record=0;
        if (const auto* list=cfg["plugin"].as_array()) for (const auto& node:*list)
            if (const auto* t=node.as_table())
                p.add(*t, (*t)["name"].value_or(std::string{}), ++record, file);
        return p;
    }
    void add(const toml::table& t, const std::string& name, std::size_t record,
             const Path& file = {}) {
        if (!file.empty()) {
            const auto key="plugin."+name+".";
            for (const auto* flag:{"active","osd","bar","popup_input","allow_native"})
                if (const auto* node=t.get(flag); node && !node->is_boolean())
                    diagnostics.add(file,key+flag+" must be true or false");
            if (const auto* node=t.get("uuid"); node &&
                !valid_uuid((*node).value_or(std::string{})))
                diagnostics.add(file,key+"uuid must be a UUID");
            if (const auto* node=t.get("native_folder"); node && !node->is_string())
                diagnostics.add(file,key+"native_folder must be a string");
        }
        Entry e{.active=t["active"].value_exact<bool>().value_or(false),
            .osd=t["osd"].value_exact<bool>().value_or(false),.values=public_value(t),
            .uuid=t["uuid"].value_or(std::string{}),.record_id=record};
        for (const auto* key:{"name","uuid","active","osd"}) e.values.erase(key);
        std::set<std::string> ids;
        for (const auto& id:{name,e.uuid})
            if (!id.empty() && id.size()<=128) ids.insert(id);
        for (const auto& id:ids) if (!entries.emplace(id,e).second) ambiguous.insert(id);
    }
    static PluginConfig load(const toml::table& cfg, const Path& config_path) {
        const auto* settings=cfg["plugins"].as_table();
        if (!settings) {
            if (!cfg.contains("plugins")) return parse(cfg,config_path);
            PluginConfig p;
            p.enabled=false;
            p.diagnostics.add(config_path,"plugins must be a table");
            return p;
        }
        PluginConfig p;
        for (const auto& [key,node]:*settings) {
            const auto k=key.str();
            const auto label="[plugins]."+std::string(k);
            if (k=="enabled" || k=="enable-folders" || k=="name-fallback") {
                if (!node.is_boolean()) p.diagnostics.add(config_path,label+" must be true or false");
            } else if (k=="directory" || k=="config") {
                if (!node.is_string()) p.diagnostics.add(config_path,label+" must be a path string");
            } else p.diagnostics.add(config_path,"unknown key "+label);
        }
        p.enabled=(*settings)["enabled"].value_or(true);
        p.folders=(*settings)["enable-folders"].value_or(true);
        p.name_fallback=(*settings)["name-fallback"].value_or(true);
        const auto resolve=[&](std::string value) {
            if (value.empty() || value.find(char(0))!=std::string::npos) return Path{};
            if (value.starts_with("~/")) {
                const auto* home=std::getenv("HOME");
                if (!home || !*home) return Path{};
                value.replace(0,1,home);
            }
            return (config_path.parent_path()/Path(value)).lexically_normal();
        };
        p.directory=resolve((*settings)["directory"].value_or(std::string{}));
        if (!settings->contains("config")) {
            auto legacy=parse(cfg, config_path);
            p.entries=std::move(legacy.entries);
            p.ambiguous=std::move(legacy.ambiguous);
            for (const auto& issue:legacy.diagnostics.messages)
                if (p.diagnostics.messages.size()<32) p.diagnostics.messages.push_back(issue);
            return p;
        }
        const auto path=(*settings)["config"].value<std::string>();
        if (path) p.source_path=resolve(*path);
        if (!p.enabled) return p;
        // An explicitly configured external file never falls back to inline grants.
        if (p.source_path.empty()) {
            if (path) p.diagnostics.add(config_path,"[plugins].config must point to a file");
            return p;
        }
        try {
            std::error_code ec;
            if (!std::filesystem::is_regular_file(p.source_path,ec)) {
                p.diagnostics.add(p.source_path,"configured plugin file is missing or not readable");
                return p;
            }
            const auto external=toml::parse_file(p.source_path.string());
            for (const auto& [key,node]:external) {
                if (key.str()!="plugin")
                    p.diagnostics.add(p.source_path,"unknown key "+std::string(key.str())+"; use [plugin.\"Name\"]");
                else if (const auto* list=node.as_table()) {
                    std::size_t record=0;
                    for (const auto& [name,entry]:*list) {
                        if (const auto* t=entry.as_table())
                            p.add(*t,std::string(name.str()),++record,p.source_path);
                        else p.diagnostics.add(p.source_path,"plugin."+std::string(name.str())+" must be a table");
                    }
                } else p.diagnostics.add(p.source_path,"use [plugin.\"Name\"] tables, not [[plugin]]");
            }
        } catch (const toml::parse_error& err) {
            const auto where=err.source().begin;
            if (where.line)
                p.diagnostics.add(p.source_path,"invalid TOML at line "+std::to_string(where.line)+
                    ", column "+std::to_string(where.column));
            else p.diagnostics.add(p.source_path,"cannot read plugin configuration");
        } catch (const std::exception&) {
            p.diagnostics.add(p.source_path,"cannot read plugin configuration");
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
        if(!enabled||id.empty()||ambiguous.contains(id))return nullptr;
        const auto it=entries.find(id);
        return it==entries.end()?nullptr:&it->second;
    }
    const Entry* find(std::string_view name,std::string_view uuid={}) const {
        if (!enabled) return nullptr;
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
        // Source discovery applies enable-folders; authorization applies to both source kinds.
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
