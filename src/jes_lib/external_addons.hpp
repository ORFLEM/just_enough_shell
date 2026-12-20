#pragma once
#include "bar/popups/center_plugins.hpp"
#include "plugin_host/client.hpp"
#include "jwindow/isolated_panel_view.hpp"
#include "jwindow/sandbox_geometry.hpp"
#include "jes_lib/mvp_session.hpp"
#include "jes_lib/mvp_facet.hpp"
#include <cctype>
#include <set>
#include <thread>
#include <atomic>
#include <unordered_map>

namespace JES {
struct ExternalAddons {
    using Json = nlohmann::json;
    using Path = std::filesystem::path;
    struct Manifest { Path dir; std::string name, raw; Json json; };
    static std::vector<Manifest> discover(const Path& root=plugin_config.root(),bool include_sandbox=false) {
        std::vector<Manifest> result;
        if (root.empty()) return result;
        for (auto dir:plugin_sources::paths(root,plugin_config.folders)) {
            if (result.size()>=64) break;
            auto id=dir.filename().string();
            if (!CenterPlugins::token(id) || !CenterPlugins::directory(dir) ||
                !CenterPlugins::regular(dir/"addon.plugin.json")) continue;
            try {
                auto raw=CenterPlugins::read(dir/"addon.plugin.json",16*1024);
                auto j=Json::parse(raw);
                if ((plugin_api::facet_manifest(j) || (include_sandbox && plugin_api::sandbox_manifest(j)))
                    && plugin_config.authorized(id,j)) result.push_back({std::move(dir),std::move(id),std::move(raw),std::move(j)});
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
    struct Launcher { std::string key,title,placeholder,search; Json rows; std::string icon; std::shared_ptr<mvp::Session> isolated; };
    static std::vector<Launcher> launcher(const Path& root=plugin_config.root()) {
        std::vector<Launcher> out;
        for (const auto& m:discover(root,true)) try {
            if (!m.json.value("enabled",false)) continue;
            const auto v=m.json.find("launcher");
            if (v==m.json.end()) continue;
            const bool sandbox=plugin_api::sandbox_manifest(m.json);
            if(!sandbox && CenterPlugins::public_sandbox_package(m.dir)) continue;
            Launcher tab{"runtime."+m.name,CenterPlugins::string(*v,"title",80),
                sandbox ? std::string{} : CenterPlugins::string(*v,"placeholder",120),
                sandbox ? std::string{} : v->value("search_url",std::string{}),Json::array()};
            if(sandbox) {
                const auto uuid=PluginConfig::field(m.json,"uuid");
                const auto* consent=plugin_config.find_exact(uuid);
                if(!consent||v->contains("search_url")||v->contains("rows")) continue;
                tab.isolated=CenterPlugins::sandbox_session(m.dir,m.json,m.raw,*consent,*v,"launcher."+uuid+"/"+m.name);
                if(out.size()<8) out.push_back(std::move(tab));
                continue;
            }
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
    static std::set<std::string> event_osd(const Path& root=plugin_config.root()) {
        std::set<std::string> out, claimed, duplicate;
        for (const auto& m:discover(root)) try {
            const auto uuid=PluginConfig::field(m.json,"uuid");
            const auto name=PluginConfig::field(m.json,"name");
            const auto* consent=plugin_config.find_exact(uuid);
            if (!PluginConfig::valid_uuid(uuid) || name.empty() || !consent || !consent->osd ||
                !consent->active || consent->uuid!=uuid || !m.json.value("enabled",false) ||
                !plugin_api::bar_events(m.json)) continue;
            if (!claimed.insert(uuid).second) duplicate.insert(uuid);
            const auto osd=m.json.find("osd");
            if (osd==m.json.end() || !osd->is_object() || osd->value("events",Json{})!=Json(true) ||
                !CenterPlugins::regular(m.dir/"manifest.json")) continue;
            const auto public_manifest=Json::parse(CenterPlugins::read(m.dir/"manifest.json",16*1024));
            if (!plugin_api::bar_events(public_manifest) ||
                PluginConfig::field(public_manifest,"uuid")!=uuid ||
                PluginConfig::field(public_manifest,"name")!=name ||
                !CenterPlugins::permission(public_manifest.value("api_request",Json::array()),"osd")) continue;
            out.insert(uuid);
        } catch (const std::exception&) {}
        for (const auto& uuid:duplicate) out.erase(uuid);
        while(out.size()>8) out.erase(std::prev(out.end()));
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
    struct Worker {
        Path source_dir;
        std::string source,panel;
        Json config;
        std::future<isolated_panel::Result> pending;
        isolated_panel::Result view;
        isolated_panel::UiState ui;
        std::optional<std::pair<std::string,std::string>> queued;
        isolated_panel::Clock::time_point next_refresh{};
        std::string working_action;
        static inline std::atomic_uint inflight{};
        Json make_job(std::string action,std::string value) const {
            Json job{{"panel",panel},{"action",std::move(action)},{"settings",config},
                     {"plugin_dir",source_dir.string()},{"projectId",plugin_api::project_id}};
            if(view.composer)job["composer_action"]=view.composer->action;
            if(!value.empty())job["text"]=std::move(value);
            return job;
        }
        void request(std::string action={},std::string value={}) {
            if(value.size()>4096 || value.find(char(0))!=value.npos)return;
            if(pending.valid()) {
                if(working_action=="refresh"&&!action.empty()&&action!="refresh"&&!queued)
                    queued.emplace(std::move(action),std::move(value));
                return;
            }
            working_action=action;
            const auto payload=make_job(std::move(action),std::move(value))
                .dump(-1,' ',false,Json::error_handler_t::replace);
            auto dir=source_dir;
            auto src=source;
            if(inflight.fetch_add(1)>=8){inflight.fetch_sub(1);return;}
            try {
                std::packaged_task<isolated_panel::Result()> task(
                    [dir=std::move(dir),src=std::move(src),payload] {
                        struct Release {~Release(){Worker::inflight.fetch_sub(1);}} release;
                        return isolated_panel::run(dir,src,payload);
                    });
                pending=task.get_future();
                std::thread(std::move(task)).detach();
            } catch(...) { inflight.fetch_sub(1); pending={}; view={}; }
        }
        bool tick() {
            const auto now=isolated_panel::Clock::now();
            if(!pending.valid()) {
                if(view.refresh_ms>0&&now>=next_refresh)request("refresh");
                return false;
            }
            if(pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return false;
            isolated_panel::Result latest;
            try {latest=pending.get();}catch(...){}
            if(latest.ok||working_action!="refresh"||!view.ok) {
                if(view.timeline!=latest.timeline&&!latest.timeline.empty()) ui.timeline_changed=true;
                view=std::move(latest);
            }
            next_refresh=now+std::chrono::milliseconds(latest.ok?view.refresh_ms:2000);
            if(queued) {
                auto [action,value]=std::move(*queued);
                queued.reset();
                request(std::move(action),std::move(value));
            }
            return true;
        }
    };
    struct Tab : CenterPlugins::Tile {
        std::string manifest,script;
        Json config;
        std::string panel;
        int width=830,height=410;
        std::string group,group_title;
        std::shared_ptr<Worker> worker;
        bool blocked_legacy=false;
        Path source_dir;
    };
    std::shared_ptr<Worker> visible_worker;
    std::shared_ptr<mvp::Session> visible_isolated;
    void visible(int tab) {
        const auto* t=at(tab);
        const auto next=t?t->isolated:nullptr;
        if(visible_isolated && visible_isolated!=next)visible_isolated->stop();
        visible_isolated=next;
        auto worker=t?t->worker:nullptr;
        if(worker==visible_worker)return;
        visible_worker=worker;
        if(visible_worker)visible_worker->request();
    }
    bool tick() {
        const bool changed=visible_worker && visible_worker->tick();
        return (visible_isolated && visible_isolated->tick()) || changed;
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
        for (const auto& m:ExternalAddons::discover(root.empty()?plugin_config.root():root,true)) {
            if (int(tabs.size())>=limit) break;
            bool sandbox=plugin_api::sandbox_manifest(m.json);
            try {
                if(!sandbox && CenterPlugins::public_sandbox_package(m.dir)) {
                    sandbox=true;
                    throw std::runtime_error("sandbox package requires a sandbox Jwindow manifest");
                }
                if (!m.json.value("enabled",false)) continue;
                const auto v=m.json.find("jwindow");
                if (v==m.json.end()) continue;
                const auto* entry=plugin_config.authorized(m.name,m.json);
                if (!entry) continue;
                auto config=PluginConfig::settings(*entry,m.json);
                if(sandbox) {
                    const auto uuid=PluginConfig::field(m.json,"uuid");
                    auto session=CenterPlugins::sandbox_session(m.dir,m.json,m.raw,*entry,*v,
                        "jwindow.sandbox."+uuid);
                    if(const auto old=previous.find(m.name);old!=previous.end()&&
                       CenterPlugins::same_sandbox(old->second.isolated,session)) {
                        tabs.push_back(std::move(old->second)); continue;
                    }
                    CenterPlugins::Tile tile{.key=m.name,.title=CenterPlugins::string(*v,"title",120)};
                    tabs.push_back({std::move(tile),m.raw,{},config,{},
                        jwindow_geometry::size_hint(*v,"width"),jwindow_geometry::size_hint(*v,"height")});
                    tabs.back().source_dir=m.dir;
                    tabs.back().isolated_view=std::make_shared<mvp_facet::Replay>(session->key);
                    tabs.back().isolated=std::move(session);
                    continue;
                }
                if (v->contains("native_library")||v->contains("native_src")) {
                    const bool source=v->contains("native_src");
                    if(source && v->contains("native_library"))continue;
                    if(source) {
                        // Explicit opt-in is additionally tied to a folder. A human-facing
                        // name can differ from its location; old configs used the folder name.
                        const auto folder=entry->values.value("native_folder",std::string{});
                        if(!folder.empty()) {
                            if(!CenterPlugins::token(folder)||folder!=m.name)continue;
                        } else {
                            const auto* folder_consent=plugin_config.find_exact(m.name);
                            if(!folder_consent||folder_consent->record_id!=entry->record_id)continue;
                        }
                        if(entry->values.value("allow_native",Json{})!=Json(true))continue;
                    }
                    const auto name=CenterPlugins::string(*v,source?"native_src":"native_library",80);
                    if (!CenterPlugins::token(name))continue;
                    if (source && !(name.ends_with(".c")||name.ends_with(".cc")||
                                   name.ends_with(".cpp")||name.ends_with(".cxx")))continue;
                    if(source && !CenterPlugins::regular(m.dir/name))continue;
                    const auto& declared=v->at("tabs");
                    if (!declared.is_array() || declared.empty() || declared.size()>4) continue;
                    const auto group=v->contains("group")?CenterPlugins::string(*v,"group",120):std::string{};
                    std::vector<Tab> incoming;
                    std::set<std::string> ids;
                    for (const auto& decl:declared) {
                        auto panel=CenterPlugins::string(decl,"id",40);
                        if (!CenterPlugins::token(panel) || !ids.insert(panel).second)
                            throw std::runtime_error("некорректная нативная вкладка");
                        CenterPlugins::Tile tile{.key=m.name+"/"+panel,
                            .title=CenterPlugins::string(decl,"title",120)};
                        incoming.push_back({std::move(tile),m.raw,{},config,std::move(panel),
                            CenterPlugins::small_int(decl,"width",830,320,1600),
                            CenterPlugins::small_int(decl,"height",410,240,1200),
                            group.empty()?std::string{}:m.name,group});
                        incoming.back().blocked_legacy=!source;
                        if(source) {
                            auto& tab=incoming.back();
                            auto old=previous.find(tab.key);
                            if(old!=previous.end()&&old->second.worker&&old->second.worker->source_dir==m.dir&&
                               old->second.manifest==m.raw&&old->second.config==config)
                                tab.worker=old->second.worker;
                            else {
                                tab.worker=std::make_shared<Worker>();
                                tab.worker->panel=tab.panel;
                                tab.worker->config=config;
                                tab.worker->source_dir=m.dir;tab.worker->source=name;
                            }
                        }
                    }
                    for (auto& t:incoming) if (int(tabs.size())<limit) tabs.push_back(std::move(t));
                    continue;
                }
                const auto source=CenterPlugins::string(*v,"source",80);
                if (!CenterPlugins::token(source) || !source.ends_with(".facet")) continue;
                auto script=CenterPlugins::read(m.dir/source,64*1024);
                if (const auto old=previous.find(m.name);old!=previous.end()&&old->second.manifest==m.raw&&old->second.script==script&&old->second.config==config) {
                    if(old->second.source_dir==m.dir) { tabs.push_back(std::move(old->second)); continue; }
                }
                auto plug=std::make_shared<facet::Plugin>(facet::Plugin::parse(script,(m.dir/source).string()));
                CenterPlugins::attach_ui(*plug,"jwindow.addon."+m.name+".");
                plug->set("settings",RuntimeSpectralium::settings(config));
                CenterPlugins::Tile tile{.key=m.name,.title=CenterPlugins::string(*v,"title",120),
                    .view=CenterPlugins::string(*v,"view",80),.plugin=std::move(plug)};
                vw::Scene scratch; scratch.width=680;scratch.height=330;
                vw::Ui ui(scratch);
                auto w=CenterPlugins::build(tile,ui,680,330,6,4,16);
                CenterPlugins::check(scratch,w);
                tabs.push_back({std::move(tile),m.raw,std::move(script),std::move(config)});
                tabs.back().source_dir=m.dir;
            } catch (const std::exception& e) {
                renderer.report(m.name,e.what());
                if (auto old=previous.find(m.name);!sandbox&&old!=previous.end()&&old->second.source_dir==m.dir)
                    tabs.push_back(std::move(old->second));
            }
        }
        pages={0,1};
        for (int i=0;i<int(tabs.size());++i) pages.push_back(i+2);
    }
    int find(std::string_view key) const {
        for (int i=0;i<int(tabs.size());++i) if (tabs[i].key==key) return 2+i;
        for (int i=0;i<int(tabs.size());++i)
            if ((tabs[i].worker||tabs[i].blocked_legacy) && tabs[i].key.starts_with(std::string(key)+"/")) return 2+i;
        return -1;
    }
    const Tab* at(int i) const {
        return i>=2 && i-2<int(tabs.size()) ? &tabs[i-2] : nullptr;
    }
    vw::Widget draw(vw::Ui& ui,int tab,float x,float y,float width,float height,float pad,float gap,float font) {
        if (const auto* t=at(tab)) try {
            vw::Scene s; s.width=std::max(1.f,width); s.height=std::max(1.f,height);
            vw::Ui plugin(s);
            vw::Widget result;
            if(t->isolated) {
                result=CenterPlugins::build(*t,plugin,width,height,pad,gap,font,
                    [this,weak=std::weak_ptr(t->isolated)]{return visible_isolated&&visible_isolated==weak.lock();});
            } else if(t->blocked_legacy) {
                result=spectralium::Text(plugin,{.text="Legacy native ABI: migration required",
                    .place={.x=pad,.y=pad},.size=font,.max_width=std::max(1.f,width-2.f*pad),.max_lines=1});
            } else if(auto worker=t->worker) {
                if(worker->view.rich) {
                    result=isolated_panel::render(plugin,worker->view,worker->ui,
                        "jwindow.isolated."+t->key,width,height,pad,gap,font,
                        [worker](std::string action,std::string value){
                            worker->request(std::move(action),std::move(value));
                        });
                } else {
                const auto row_h=std::max(22.f,font+2.f*pad);
                const auto available=std::max(1.f,width-2.f*pad);
                const facet::Children body([&](vw::Ui& ui) {
                    const facet::Children empty([](vw::Ui&){return std::vector<vw::Widget>{};},ui);
                    std::vector<vw::Widget> items;
                    float top=pad;
                    if(!worker->view.ok || worker->view.rows.empty()) {
                        const char* message=worker->pending.valid()?"Загрузка…":
                            worker->view.ok?"Нет данных":"Нативная вкладка недоступна";
                        items.push_back(spectralium::Text(ui,{.text=message,.place={.x=pad,.y=top},.size=font,.max_width=available,.max_lines=1}));
                    }
                    for(const auto& row:worker->view.rows) {
                        if(top+row_h>height-pad)break;
                        if(row.action.empty())items.push_back(spectralium::Text(ui,{.text=row.text,.place={.x=pad,.y=top},.size=font,.max_width=available,.max_lines=1}));
                        else items.push_back(spectralium::Button(ui,{.id="jwindow.isolated."+t->key+"."+std::to_string(items.size()),
                            .label=row.text,.place={.x=pad,.y=top},.width=available,.height=row_h,
                            .on_click=[worker,action=row.action]{worker->request(action);}},empty));
                        top+=row_h+gap;
                    }
                    return items;
                },plugin);
                result=spectralium::Rectangle(plugin,{.color="bg1",.width=width,.height=height},body);
                }
            } else result=CenterPlugins::build(*t,plugin,width,height,pad,gap,font);
            CenterPlugins::check(s,result);
            const auto first=ui.scene().rectangles.size();
            renderer.insert(ui,s,x,y,width,height);
            return {.begin=first,.end=ui.scene().rectangles.size(),.width=width,.height=height};
        } catch (const std::exception& e) {renderer.report(t->key,e.what());}
        return spectralium::Text(ui,{.text="Вкладка плагина недоступна",.place={.x=x+pad,.y=y+pad},.size=font});
    }
};
}
