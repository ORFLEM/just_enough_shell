#pragma once
#include "jes_lib/plugin_api.hpp"
#include "jes_lib/runtime_dycon.hpp"
#include "jes_lib/dycon_catalog_runtime.hpp"
#include "jes_lib/plugin_sources.hpp"
#include <nlohmann/json.hpp>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <functional>
#include <list>
#include <map>
#include <set>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace JES {
struct CenterPlugins {
    using Json = nlohmann::json;
    using Path = std::filesystem::path;
    struct Tile {
        std::string key, title, view, owner;
        int w=1,h=1,x=0,y=0,order=0;
        bool clipboard=false,jwindow=false;
        std::shared_ptr<facet::Plugin> plugin;
    };
    struct Folder { Path path; std::string manifest; Json identity, config; std::map<std::string,std::string> files; std::vector<Tile> tiles; };
    Path root;
    std::map<std::string,Folder> active;
    std::map<std::string,std::string> errors;
    std::function<void(std::string_view)> navigate;
    std::function<void(std::string_view)> copy;
    bool in_click=false;
    static constexpr int cols=3, rows=7;

    static Path user_root() {
        if (const char* path=std::getenv("XDG_CONFIG_HOME");path && Path(path).is_absolute())
            return Path(path)/"JES/plugins";
        if (const char* home=std::getenv("HOME");home && *home)
            return Path(home)/".config/JES/plugins";
        return {};
    }
    static bool directory(const Path& p) {
        std::error_code e; return std::filesystem::is_directory(std::filesystem::symlink_status(p,e));
    }
    static bool regular(const Path& p) {
        std::error_code e; return std::filesystem::is_regular_file(std::filesystem::symlink_status(p,e));
    }
    static bool token(std::string_view a,std::size_t max=80) {
        return !a.empty() && a.size()<=max && a!="." && a!=".." &&
            a.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==a.npos;
    }
    static std::string read(const Path& p,std::size_t cap) {
        struct Fd { int n; ~Fd(){ if(n>=0) ::close(n); } } fd{::open(p.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK)};
        struct stat st{};
        if (fd.n<0 || ::fstat(fd.n,&st)!=0 || !S_ISREG(st.st_mode) || st.st_size<0 ||
            static_cast<std::uintmax_t>(st.st_size)>cap)
            throw std::runtime_error("некорректный файл: "+p.filename().string());
        std::string text;
        char buf[4096];
        for (;;) {
            auto n=::read(fd.n,buf,sizeof buf);
            if (n<0 && errno==EINTR) continue;
            if (n<0) throw std::runtime_error("ошибка чтения файла");
            if (!n) break;
            if (text.size()+static_cast<std::size_t>(n)>cap) throw std::runtime_error("файл слишком большой");
            text.append(buf,n);
        }
        return text;
    }
    void report(const std::string& key,std::string message) {
        if (errors[key]==message) return;
        errors[key]=std::move(message);
        std::cerr << "[plugin-center] " << key << ": " << errors[key] << '\n';
    }
    static std::string string(const Json& j,const char* field,std::size_t max) {
        const auto value=j.at(field).get<std::string>();
        if (value.empty() || value.size()>max || value.find_first_of("\r\n\t")!=value.npos)
            throw std::runtime_error(std::string("некорректное поле ")+field);
        return value;
    }
    static bool permission(const Json& j,const char* name) {
        return j.is_array() && std::find(j.begin(),j.end(),Json(name))!=j.end();
    }
    static int small_int(const Json& j,const char* key,int value,int lo,int hi) {
        const auto i=j.find(key);
        if (i==j.end()) return value;
        if (!i->is_number_integer() || i->get<double>()<lo || i->get<double>()>hi)
            throw std::runtime_error(std::string("некорректный размер или порядок: ")+key);
        return i->get<int>();
    }
    static vw::Widget build(const Tile& t,vw::Ui& ui,float w,float h,float pad,float gap,float font) {
        const std::array<facet::Value,5> args{w,h,pad,gap,font};
        return t.plugin->view(ui,t.view,args);
    }
    static void check(vw::Scene& scene,const vw::Widget& widget) {
        if (scene.surface_configured || scene.toplevel || scene.session_lock)
            throw std::runtime_error("плитка не может создавать собственное окно");
        if (widget.end<=widget.begin || widget.end>scene.rectangles.size())
            throw std::runtime_error("view должен вернуть содержимое плитки");
        if (scene.rectangles.size()>1024 || scene.interactions.size()>256)
            throw std::runtime_error("превышен лимит элементов плитки");
    }
    static void attach_ui(facet::Plugin& p,const std::string& scope) {
        p.set("projectId", std::string(plugin_api::project_id));
        RuntimeSpectralium::attach(p,scope);
        plugin_dycon::Runtime::attach(p,scope);
        plugin_dycon::attach_catalog(p);
    }
    static void placeholder_data(facet::Plugin& p) {
        p.set("system",facet::Value::Object{{"cpu","—"},{"memory","—"},{"uptime","—"}})
         .set("palette",facet::Value::List{})
         .set("copied","")
         .set("openTab",[](facet::Arguments){return facet::Value{};})
         .set("copyColor",[](facet::Arguments){return facet::Value{};});
    }
    std::vector<Tile> scan() {
        std::erase_if(active,[&](const auto& e){return !plugin_config.authorized(e.first,e.second.identity);});
        if (root.empty()) return {};
        std::set<std::string> seen;
        for (const auto& dir:plugin_sources::paths(root,plugin_config.folders)) {
            if (seen.size()>=128) break;
            const auto name=dir.filename().string();
            if (!directory(dir) || !token(name) || !regular(dir/"center.plugin.json")) continue;
            seen.insert(name);
            if(const auto old=active.find(name);old!=active.end() && old->second.path!=dir)
                active.erase(old);
            try {
                Folder f;
                f.path=dir;
                f.manifest=read(dir/"center.plugin.json",16*1024);
                const auto j=Json::parse(f.manifest);
                if (!plugin_api::facet_manifest(j)) {
                    // An explicit version mismatch must not keep old code active.
                    active.erase(name);
                    throw std::runtime_error("неподдерживаемая версия манифеста");
                }
                const auto* entry=plugin_config.authorized(name,j);
                if (!entry || !j.value("enabled",false)) {active.erase(name);errors.erase(name);continue;}
                f.identity=j;
                f.config=PluginConfig::settings(*entry,j);
                const auto& declared=j.at("tiles");
                if (!declared.is_array() || declared.empty() || declared.size()>16)
                    throw std::runtime_error("ожидается от 1 до 16 плиток");
                for (const auto& t:declared) {
                    const auto src=string(t,"source",80);
                    if (!token(src) || !src.ends_with(".facet")) throw std::runtime_error("source должен быть именем .facet в папке плагина");
                    if (!f.files.contains(src)) f.files.emplace(src,read(dir/src,64*1024));
                }
                const auto old=active.find(name);
                if (old!=active.end() && old->second.manifest==f.manifest && old->second.files==f.files && old->second.config==f.config) continue;
                const auto capabilities=j.value("permissions",Json::array());
                std::set<std::string> ids;
                for (const auto& t:declared) {
                    const auto src=string(t,"source",80);
                    const auto id=string(t,"id",80);
                    if (!token(id) || !ids.insert(id).second) throw std::runtime_error("дублирующийся или некорректный id");
                    auto plugin=std::make_shared<facet::Plugin>(facet::Plugin::parse(f.files.at(src),(dir/src).string()));
                    Tile tile{.key=name+"."+id,.title=string(t,"title",120),.view=string(t,"view",80),.owner=name,
                       .w=small_int(t,"colSpan",1,1,cols),.h=small_int(t,"rowSpan",1,1,rows),
                       .order=small_int(t,"order",0,-100000,100000),
                       .clipboard=permission(capabilities,"clipboard.palette"),
                       .jwindow=permission(capabilities,"jwindow.open"),
                       .plugin=std::move(plugin)};
                    attach_ui(*tile.plugin,"center."+tile.key+".");
                    placeholder_data(*tile.plugin);
                    tile.plugin->set("settings",RuntimeSpectralium::settings(f.config));
                    tile.plugin->on_error([this,key=tile.key](const std::exception& e){ report(key,e.what()); });
                    vw::Scene scratch; vw::Ui ui(scratch);
                    auto result=build(tile,ui,float(tile.w*230),float(tile.h*70),6,4,14);
                    check(scratch,result);
                    f.tiles.push_back(std::move(tile));
                }
                active.insert_or_assign(name,std::move(f));
                errors.erase(name);
            } catch (const std::exception& err) {report(name,err.what());}
        }
        std::erase_if(active,[&](const auto& e){return !seen.contains(e.first);});
        std::vector<Tile> tiles;
        for (const auto& [name,f]:active) for (const auto& t:f.tiles) {
            if (tiles.size()>=128) break;
            tiles.push_back(t);
        }
        std::sort(tiles.begin(),tiles.end(),[](const Tile& a,const Tile& b) {
            return a.order!=b.order?a.order<b.order:a.key<b.key;
        });
        return tiles;
    }
    // Render in a private Scene. Import only bounded drawing and input;
    // a plugin cannot set the host surface's keyboard, layer, or namespace.
    void insert(vw::Ui& out,vw::Scene& src,float x,float y,float w,float h) {
        vw::Ui in(src);
        vw::Widget contents{.begin=0,.end=src.rectangles.size(),.width=w,.height=h};
        in.move(contents,x,y);
        in.clip(contents,{.x=x,.y=y,.width=w,.height=h});
        auto& dst=out.scene();
        const auto rb=dst.rectangles.size(),ib=dst.interactions.size(),tb=dst.text_fields.size();
        for (auto& r:src.rectangles) dst.rectangles.push_back(std::move(r));
        for (auto& r:src.rasters) {r.carrier+=rb;dst.rasters.push_back(std::move(r));}
        const auto guarded=[this](vw::ClickHandler action)->vw::ClickHandler {
            if (!action) return {};
            return [this,action=std::move(action)](const vw::ClickEvent& e) {
                struct Restore { bool& value; bool previous; ~Restore(){value=previous;} } restore{in_click,in_click};
                in_click=true; action(e);
            };
        };
        for (auto& i:src.interactions) {
            i.begin+=rb;i.end+=rb;
            i.on_click=guarded(std::move(i.on_click));
            i.on_right_click=guarded(std::move(i.on_right_click));
            i.on_middle_click=guarded(std::move(i.on_middle_click));
            if (i.text_field>=0) i.text_field+=static_cast<int>(tb);
            dst.interactions.push_back(std::move(i));
        }
        for (auto& f:src.text_fields) {f.interaction+=ib;dst.text_fields.push_back(std::move(f));}
        for (auto& a:src.scroll_areas) {a.begin+=rb;a.end+=rb;dst.scroll_areas.push_back(std::move(a));}
        dst.animating|=src.animating;
        dst.shader_time|=src.shader_time;
    }
};
}
