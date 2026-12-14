#pragma once
#include "bar/popups/center_plugins.hpp"
#include "jes_lib/native_addon.hpp"
#include <dlfcn.h>
#include <cctype>
#include <set>
#include <unordered_map>

namespace JES {
struct ExternalAddons {
    using Json = nlohmann::json;
    using Path = std::filesystem::path;
    struct Manifest { Path dir; std::string name, raw; Json json; };
    static std::vector<Manifest> discover(const Path& root=plugin_config.root()) {
        std::vector<Manifest> result;
        if (root.empty()) return result;
        std::error_code ec;
        for (auto i=std::filesystem::directory_iterator(root,ec),end=std::filesystem::directory_iterator{}; !ec && i!=end; i.increment(ec)) {
            if (result.size()>=64) break;
            auto dir=i->path();
            auto id=dir.filename().string();
            if (!CenterPlugins::token(id) || !CenterPlugins::directory(dir) ||
                !CenterPlugins::regular(dir/"addon.plugin.json")) continue;
            try {
                auto raw=CenterPlugins::read(dir/"addon.plugin.json",16*1024);
                auto j=Json::parse(raw);
                if (plugin_api::facet_manifest(j) && plugin_config.authorized(id,j)) result.push_back({std::move(dir),std::move(id),std::move(raw),std::move(j)});
            } catch (const std::exception&) {}
        }
        std::ranges::sort(result,{},&Manifest::name);
        return result;
    }
    static bool https(std::string_view s) {
        if (!s.starts_with("https://") || s.size()>2048 || s.find_first_of("\r\n\t \\\"'")!=s.npos) return false;
        s.remove_prefix(8);
        const auto host=s.substr(0,s.find_first_of("/?#"));
        return !host.empty() && host.find('.')!=host.npos &&
            host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")==host.npos &&
            host.front()!='.' && host.back()!='.';
    }
    static std::string url_for(std::string pattern,std::string_view query) {
        const auto mark=pattern.find("{query}");
        if (mark==pattern.npos || pattern.find("{query}",mark+7)!=pattern.npos || query.size()>512 ||
            !https(pattern)) return {};
        const auto host_end=pattern.find_first_of("/?#",8);
        if (host_end==pattern.npos || mark<=host_end) return {};
        std::string encoded;
        constexpr const char* hex="0123456789ABCDEF";
        for (const unsigned char ch:query) {
            if ((ch>='A'&&ch<='Z') || (ch>='a'&&ch<='z') || (ch>='0'&&ch<='9') || ch=='-' || ch=='_' || ch=='.' || ch=='~')
                encoded+=ch;
            else { encoded+='%'; encoded+=hex[ch>>4]; encoded+=hex[ch&15]; }
        }
        pattern.replace(mark,7,encoded);
        return https(pattern)?pattern:std::string{};
    }
    struct Launcher { std::string key,title,placeholder,search; Json rows; std::string icon; };
    static std::vector<Launcher> launcher(const Path& root=plugin_config.root()) {
        std::vector<Launcher> out;
        for (const auto& m:discover(root)) try {
            if (!m.json.value("enabled",false)) continue;
            const auto v=m.json.find("launcher");
            if (v==m.json.end()) continue;
            Launcher tab{"runtime."+m.name,CenterPlugins::string(*v,"title",80),
                CenterPlugins::string(*v,"placeholder",120),v->value("search_url",std::string{}),Json::array()};
            if (!tab.search.empty() && url_for(tab.search,"probe").empty()) continue;
            // An optional glyph in the configured icon font, not a file or command.
            if (const auto i = v->find("icon"); i != v->end() && i->is_string()) {
                auto glyph = i->get<std::string>();
                if (!glyph.empty() && glyph.size() <= 8 && glyph.find_first_of("\r\n\t") == std::string::npos)
                    tab.icon = std::move(glyph);
            }
            if (const auto rows=v->find("rows");rows!=v->end() && rows->is_array()) for (const auto& row:*rows) {
                if (tab.rows.size()>=24) break;
                const auto url=CenterPlugins::string(row,"url",2048);
                if (!https(url)) continue;
                tab.rows.push_back({{"name",CenterPlugins::string(row,"label",120)},{"_addon_url",url}});
            }
            if (out.size()<8) out.push_back(std::move(tab));
        } catch (const std::exception&) {}
        return out;
    }
    struct Feed {
        std::string id,type;
        int interval;
        std::vector<Json> samples;
        bool operator==(const Feed&) const = default;
    };
    static std::vector<Feed> osd(const Path& root=plugin_config.root()) {
        std::vector<Feed> out;
        for (const auto& m:discover(root)) try {
            if (!m.json.value("enabled",false)) continue;
            const auto v=m.json.find("osd");
            const auto* config=plugin_config.authorized(m.name,m.json);
            if (v==m.json.end() || !v->is_object() || !config || !config->osd) continue;
            const auto& list=v->at("feeds");
            if (!list.is_array() || list.size()>8) continue;
            std::set<std::string> ids;
            for (const auto& f:list) {
                auto id=CenterPlugins::string(f,"id",40), type=CenterPlugins::string(f,"type",12);
                if (!CenterPlugins::token(id) || !ids.insert(id).second || (type!="text"&&type!="percent")) continue;
                Feed feed{"addon."+m.name+"."+id,std::move(type),CenterPlugins::small_int(f,"interval_seconds",5,2,300),{}};
                const auto& items=f.at("samples");
                if (!items.is_array() || items.empty() || items.size()>64) continue;
                for (const auto& i:items) {
                    if (feed.type=="text") feed.samples.push_back({{"text",CenterPlugins::string(i,"text",256)}});
                    else {
                        const int d=CenterPlugins::small_int(i,"value",-1,0,100);
                        if (d>=0) feed.samples.push_back({{"value",d},{"sign",CenterPlugins::string(i,"sign",32)}});
                    }
                }
                if (!feed.samples.empty() && out.size()<16) out.push_back(std::move(feed));
            }
        } catch (const std::exception&) {}
        return out;
    }
};

struct JwindowAddons {
    using Path = std::filesystem::path;
    using Json = nlohmann::json;
    struct Native { const NativeAddonApi* api; void* state; };
    struct Tab : CenterPlugins::Tile {
        std::string manifest,script;
        Json config;
        Native* native=nullptr;
        std::string panel;
        int width=830,height=410;
        std::string group,group_title;
    };
    // Keep a loaded instance alive for callbacks that still belong to an old scene.
    // Turning it off hides the view and stops its polling, but never unloads code
    // under an outstanding C++ callback.
    std::map<Path,Native> modules;
    Native* visible_module=nullptr;
    std::string visible_panel;
    Native* load_native(const Path& file) {
        if (auto old=modules.find(file);old!=modules.end()) return &old->second;
        if (modules.size()>=8 || !CenterPlugins::regular(file))
            throw std::runtime_error("некорректный файл нативного модуля");
        void* handle=::dlopen(file.c_str(),RTLD_NOW|RTLD_LOCAL|RTLD_NODELETE);
        if (!handle) throw std::runtime_error(::dlerror());
        const auto entry=reinterpret_cast<NativeAddonEntry>(::dlsym(handle,"jes_native_addon_v1"));
        const auto* api=entry?entry():nullptr;
        if (!api || api->abi!=native_addon_abi || !api->create || !api->draw || !api->tick || !api->visible) {
            const std::string found=api?std::to_string(api->abi):"missing";
            ::dlclose(handle);
            throw std::runtime_error("Incompatible Jwindow native ABI (found "+found+
                ", expected "+std::to_string(native_addon_abi)+"); rebuild the plugin for this JES build");
        }
        auto* state=api->create(file.parent_path().c_str());
        if (!state) { ::dlclose(handle); throw std::runtime_error("не удалось открыть модуль Jwindow"); }
        return &modules.emplace(file,Native{api,state}).first->second;
    }
    void visible(int tab) {
        const auto* t=at(tab);
        auto* native=t?t->native:nullptr;
        auto panel=native?t->panel:std::string{};
        if (native==visible_module && panel==visible_panel) return;
        if (visible_module) visible_module->api->visible(visible_module->state,nullptr);
        visible_module=native; visible_panel=std::move(panel);
        if (native) native->api->visible(native->state,visible_panel.c_str());
    }
    bool tick() {
        return visible_module && visible_module->api->tick(visible_module->state);
    }
    Path root;
    std::vector<int> pages{0,1};
    std::vector<Tab> tabs;
    CenterPlugins renderer;
    static constexpr int limit=8;
    void refresh() {
        // Broken edits keep last good tab for that add-on. Missing manifests remove it.
        std::unordered_map<std::string,Tab> previous;
        for (auto& t:tabs) previous.emplace(t.key,std::move(t));
        tabs.clear();
        for (const auto& m:ExternalAddons::discover(root.empty()?plugin_config.root():root)) {
            if (int(tabs.size())>=limit) break;
            try {
                if (!m.json.value("enabled",false)) continue;
                const auto v=m.json.find("jwindow");
                if (v==m.json.end()) continue;
                const auto* entry=plugin_config.authorized(m.name,m.json);
                if (!entry) continue;
                auto config=PluginConfig::settings(*entry,m.json);
                if (const auto lib=v->find("native_library");lib!=v->end()) {
                    // A manifest cannot grant itself access to native code.
                    const auto name=CenterPlugins::string(*v,"native_library",80);
                    if (!CenterPlugins::token(name) || !name.ends_with(".so")) continue;
                    if (entry->values.value("native",Json{})!=Json(m.name+"/"+name)) continue;
                    const auto& declared=v->at("tabs");
                    if (!declared.is_array() || declared.empty() || declared.size()>4) continue;
                    const auto group=v->contains("group")?CenterPlugins::string(*v,"group",120):std::string{};
                    auto* native=load_native(m.dir/name);
                    std::vector<Tab> incoming;
                    std::set<std::string> ids;
                    for (const auto& decl:declared) {
                        auto panel=CenterPlugins::string(decl,"id",40);
                        if (!CenterPlugins::token(panel) || !ids.insert(panel).second)
                            throw std::runtime_error("некорректная нативная вкладка");
                        CenterPlugins::Tile tile{.key=m.name+"/"+panel,
                            .title=CenterPlugins::string(decl,"title",120)};
                        incoming.push_back({std::move(tile),m.raw,{},config,native,std::move(panel),
                            CenterPlugins::small_int(decl,"width",830,320,1600),
                            CenterPlugins::small_int(decl,"height",410,240,1200),
                            group.empty()?std::string{}:m.name,group});
                    }
                    for (auto& t:incoming) if (int(tabs.size())<limit) tabs.push_back(std::move(t));
                    continue;
                }
                const auto source=CenterPlugins::string(*v,"source",80);
                if (!CenterPlugins::token(source) || !source.ends_with(".facet")) continue;
                auto script=CenterPlugins::read(m.dir/source,64*1024);
                if (const auto old=previous.find(m.name);old!=previous.end()&&old->second.manifest==m.raw&&old->second.script==script&&old->second.config==config) {
                    tabs.push_back(std::move(old->second)); continue;
                }
                auto plug=std::make_shared<facet::Plugin>(facet::Plugin::parse(script,(m.dir/source).string()));
                RuntimeSpectralium::attach(*plug,"jwindow.addon."+m.name+".");
                plug->set("settings",RuntimeSpectralium::settings(config));
                CenterPlugins::Tile tile{.key=m.name,.title=CenterPlugins::string(*v,"title",120),
                    .view=CenterPlugins::string(*v,"view",80),.plugin=std::move(plug)};
                vw::Scene scratch; scratch.width=680;scratch.height=330;
                vw::Ui ui(scratch);
                auto w=CenterPlugins::build(tile,ui,680,330,6,4,16);
                CenterPlugins::check(scratch,w);
                tabs.push_back({std::move(tile),m.raw,std::move(script),std::move(config)});
            } catch (const std::exception& e) {
                renderer.report(m.name,e.what());
                if (auto old=previous.find(m.name);old!=previous.end()) tabs.push_back(std::move(old->second));
            }
        }
        pages={0,1};
        for (int i=0;i<int(tabs.size());++i) pages.push_back(i+2);
    }
    int find(std::string_view key) const {
        for (int i=0;i<int(tabs.size());++i) if (tabs[i].key==key) return 2+i;
        for (int i=0;i<int(tabs.size());++i)
            if (tabs[i].native && tabs[i].key.starts_with(std::string(key)+"/")) return 2+i;
        return -1;
    }
    const Tab* at(int i) const {
        return i>=2 && i-2<int(tabs.size()) ? &tabs[i-2] : nullptr;
    }
    vw::Widget draw(vw::Ui& ui,int tab,float x,float y,float width,float height,float pad,float gap,float font) {
        if (const auto* t=at(tab)) try {
            vw::Scene s; s.width=std::max(1.f,width); s.height=std::max(1.f,height);
            vw::Ui plugin(s);
            const auto result=t->native?t->native->api->draw(t->native->state,t->panel.c_str(),plugin,
                width,height,pad,gap,font):CenterPlugins::build(*t,plugin,width,height,pad,gap,font);
            CenterPlugins::check(s,result);
            const auto first=ui.scene().rectangles.size();
            renderer.insert(ui,s,x,y,width,height);
            return {.begin=first,.end=ui.scene().rectangles.size(),.width=width,.height=height};
        } catch (const std::exception& e) {renderer.report(t->key,e.what());}
        return spectralium::Text(ui,{.text="Вкладка плагина недоступна",.place={.x=x+pad,.y=y+pad},.size=font});
    }
};
}
