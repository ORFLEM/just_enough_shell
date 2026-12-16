#pragma once
#include <vw/vw.hpp>
#include <vw/applications.hpp>
#include "launch/icon_categories.hpp"
#include <unordered_map>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <optional>
#include <string_view>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <memory>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

extern char** environ;
namespace JES {
struct MiniMap {
    using Json = nlohmann::json;
    struct Point { double x=0,y=0; };
    struct Window { Point center, size; std::string id, app; bool focused=false; };
    struct Waypoint { Point position; std::string label; Json raw; };

    bool open=false, full=false, dragging=false, editing=false, deleting=false, follow=true;
    bool valid_camera=false;
    Point center{}, origin{}, camera{};
    double camera_zoom=1, scale=1;
    std::string wm, error, input_x, input_y, input_label;
    std::vector<std::string> focus_action, camera_action;
    unsigned form_epoch=0;
    float list_offset=0;
    std::vector<Window> windows;
    std::vector<Waypoint> waypoints;
    std::optional<Json> pending_delete;
    std::shared_ptr<const Json> seen_windows, seen_camera;
    struct AppIcon { std::string name, outline; };
    bool outline_icons = true;
    std::filesystem::path icons_path;
    std::vector<vw::applications::Application> icon_apps;
    std::unordered_map<std::string, AppIcon> app_icons;
    bool icon_apps_loaded = false;

    const AppIcon& app_icon(const std::string& id) {
        auto [it, fresh]=app_icons.try_emplace(id);
        if (!fresh) return it->second;
        auto& icon=it->second;
        icon.name=id;
        if (!icon_apps_loaded) {
            icon_apps_loaded=true;
            try { icon_apps=vw::applications::search(); } catch (...) {}
        }
        const auto key=[](std::string value) {
            std::ranges::transform(value,value.begin(),[](unsigned char c){return std::tolower(c);});
            if (value.ends_with(".desktop")) value.resize(value.size()-8);
            return value;
        };
        const auto wanted=key(id);
        auto app=std::ranges::find_if(icon_apps,[&](const auto& a){
            return key(a.id)==wanted || (!a.startup_wm_class.empty() && key(a.startup_wm_class)==wanted);
        });
        if (app!=icon_apps.end()) {
            const auto& name=app->display_name.empty()?app->name:app->display_name;
            if (!name.empty()) icon.name=name;
        }
        if (!icons_path.empty()) {
            const auto token=app==icon_apps.end()?launcher_icon_token(id,{}):launcher_icon_token(app->id,app->categories);
            auto file=icons_path/(std::string(token)+".svg");
            std::error_code ec;
            if (std::filesystem::is_regular_file(file,ec)) icon.outline=file.string();
        }
        return icon;
    }

    static const Json& field(const Json& j,const char* k) {
        static const Json none;
        if (!j.is_object()) return none;
        const auto i=j.find(k); return i==j.end()?none:*i;
    }
    static std::string str(const Json& j,const char* k) {
        const auto& v=field(j,k); return v.is_string()?v.get<std::string>():std::string{};
    }
    static std::optional<double> number(const Json& v) {
        double n=0;
        if (v.is_number()) n=v.get<double>();
        else if (v.is_string()) {
            const auto& s=v.get_ref<const std::string&>();
            if (s.empty() || s.size()>32) return std::nullopt;
            char* end=nullptr; n=std::strtod(s.c_str(),&end);
            if (end!=s.c_str()+s.size()) return std::nullopt;
        } else return std::nullopt;
        return std::isfinite(n)&&std::abs(n)<=1000000000. ? std::optional(n):std::nullopt;
    }
    static std::optional<Point> pair(const Json& a) {
        if (!a.is_array() || a.size()<2) return std::nullopt;
        const auto x=number(a[0]),y=number(a[1]);
        if (!x || !y) return std::nullopt;
        return Point{*x,*y};
    }
    void reset() {
        full=dragging=editing=deleting=false; follow=true; center=camera; scale=1; list_offset=0; pending_delete.reset();
    }
    void toggle() {
        open=!open; reset(); error.clear();
        if (open) {
            app_icons.clear(); icon_apps.clear(); icon_apps_loaded=false;
            load(true);
        }
    }
    void close() {
        open=false; reset();
    }
    void expand() {
        full=!full; follow=true; center=camera; scale=1; editing=deleting=false; pending_delete.reset();
    }
    void ingest(std::shared_ptr<const Json> w, std::shared_ptr<const Json> c,
                std::string_view compositor, const std::vector<std::string>& focus,
                const std::vector<std::string>& move) {
        wm=compositor;
        if (focus_action != focus) focus_action = focus;
        if (camera_action != move) camera_action = move;
        if (seen_windows!=w) {
            seen_windows=std::move(w);
            windows.clear();
            if (seen_windows && seen_windows->is_array()) for (const auto& win:*seen_windows) {
                if (windows.size()>=256) break;
                const auto p=pair(field(win,"position")), sz=pair(field(win,"size"));
                const auto& i=field(win,"id");
                if (!p || !sz || sz->x<1 || sz->y<1 || !(i.is_number_unsigned() || i.is_number_integer())) continue;
                if (i.is_number_integer() && !i.is_number_unsigned() && i.get<std::int64_t>()<0) continue;
                auto app=str(win,"app_id");
                if (app.size()>128) app.clear();
                windows.push_back({*p,*sz,i.dump(),std::move(app),field(win,"is_focused")==true});
            }
        }
        if (seen_camera!=c) {
            seen_camera=std::move(c); valid_camera=false;
            if (seen_camera) {
                auto x=number(field(*seen_camera,"x")),y=number(field(*seen_camera,"y")),z=number(field(*seen_camera,"zoom"));
                if (x && y && z && *z>0) {
                    camera={*x,*y}; camera_zoom=std::clamp(*z,.005,50.); valid_camera=true;
                    if (follow && !dragging) center=camera;
                }
            }
        }
    }
    double ratio() const { return std::clamp(camera_zoom*scale/20.,.002,4.); }
    void zoom(double delta) {
        scale=std::clamp(scale*std::exp(std::clamp(-delta/160.,-1.,1.)),.08,60.);
    }
    void drag_start() { origin=center; dragging=true; follow=false; }
    void drag(const vw::DragEvent& e) { center={origin.x-e.dx/ratio(),origin.y+e.dy/ratio()}; }
    void drag_end(const vw::DragEvent& e) {
        if (e.cancelled) center=origin;
        dragging=false;
    }
    void re_center() { follow=true; center=camera; scale=1; }
    static void substitute(std::vector<std::string>& args, std::string_view key,
                           const std::string& value) {
        for (auto& arg : args) {
            for (std::size_t pos = 0; (pos = arg.find(key, pos)) != std::string::npos;
                 pos += value.size())
                arg.replace(pos, key.size(), value);
        }
    }
    void focus(std::string id) {
        if (focus_action.empty()) { error="Фокус с карты не поддерживается."; return; }
        auto args = focus_action;
        substitute(args, "{window}", id);
        command(std::move(args));
    }
    void jump(Point p) {
        if (camera_action.empty()) { error="Перемещение камеры с карты не поддерживается."; return; }
        auto args = camera_action;
        substitute(args, "{x}", std::to_string(p.x));
        substitute(args, "{y}", std::to_string(p.y));
        command(std::move(args));
        follow=true;
    }
    bool poll() {
        bool changed=false;
        for (auto i=children_.begin();i!=children_.end();) {
            int status=0; const auto p=waitpid(*i,&status,WNOHANG);
            if (p>0 || (p<0 && errno==ECHILD)) {
                if (p>0 && (!WIFEXITED(status) || WEXITSTATUS(status)!=0)) {
                    error="Команда оконного менеджера не прошла."; changed=true;
                }
                i=children_.erase(i);
            } else ++i;
        }
        if (open) changed=load(false)||changed;
        return changed;
    }
    void begin_add() {
        input_x=std::to_string(std::llround(center.x)); input_y=std::to_string(std::llround(center.y));
        input_label.clear(); ++form_epoch; editing=true; pending_delete.reset();
    }
    bool add() {
        const auto x=number(Json(input_x)), y=number(Json(input_y));
        if (!x || !y) { error="Укажи числовые координаты X и Y."; return false; }
        auto label=input_label;
        const auto first=label.find_first_not_of(" \t"), last=label.find_last_not_of(" \t");
        label=first==label.npos?"point":label.substr(first,last-first+1);
        auto j=read_file();
        if (!j.is_array()) { error="Не удалось прочитать waypoints.json."; return false; }
        if (j.size()>=512) { error="Лимит точек: 512."; return false; }
        j.push_back({{"x",*x},{"y",*y},{"label",label}});
        if (!save(j)) return false;
        editing=false; error.clear(); load(true); return true;
    }
    void erase_waypoint(const Json& target) {
        if (!pending_delete || *pending_delete!=target) { pending_delete=target; return; }
        auto j=read_file();
        if (!j.is_array()) { error="Не удалось прочитать waypoints.json."; return; }
        auto i=std::find(j.begin(),j.end(),target);
        if (i==j.end()) { pending_delete.reset(); load(true); return; }
        j.erase(i);
        if (save(j)) { pending_delete.reset(); error.clear(); load(true); }
    }

private:
    std::vector<pid_t> children_;
    std::filesystem::file_time_type mtime_{};
    bool file_present_=false;
    std::filesystem::path path() const {
        if (const char* config=std::getenv("XDG_CONFIG_HOME");config && *config && config[0]=='/')
            return std::filesystem::path(config)/"JES/waypoints.json";
        if (const char* home=std::getenv("HOME");home && *home)
            return std::filesystem::path(home)/".config/JES/waypoints.json";
        return {};
    }
    void command(std::vector<std::string> args) {
        if (children_.size()>=8) return;
        std::vector<char*> argv;
        for (auto& a:args) argv.push_back(a.data());
        argv.push_back(nullptr);
        pid_t pid=-1;
        if (posix_spawnp(&pid,argv.front(),nullptr,nullptr,argv.data(),environ)!=0)
            error="Оконный менеджер недоступен.";
        else { error.clear(); children_.push_back(pid); }
    }
    Json read_file() const {
        const auto file=path(); std::error_code e;
        if (file.empty()) return Json{};
        if (!std::filesystem::exists(file,e) && !e) return Json::array();
        const auto size=std::filesystem::file_size(file,e);
        if (e || size>131072) return Json{};
        std::ifstream in(file);
        return in ? Json::parse(in,nullptr,false) : Json{};
    }
    bool load(bool force) {
        const auto file=path(); std::error_code e;
        const auto mt=std::filesystem::last_write_time(file,e);
        if (!force && file_present_==!e && (e || mt==mtime_)) return false;
        auto j=read_file();
        file_present_=!e; mtime_=mt;
        if (!j.is_array()) { error="Некорректный waypoints.json."; return true; }
        waypoints.clear();
        for (const auto& w:j) {
            if (waypoints.size()>=512) break;
            auto x=number(field(w,"x")),y=number(field(w,"y"));
            if (x && y) waypoints.push_back({{*x,*y},str(w,"label"),w});
        }
        return true;
    }
    bool save(const Json& data) {
        const auto file=path(); std::error_code e;
        if (!file.empty()) std::filesystem::create_directories(file.parent_path(),e);
        if (file.empty() || e) { error="Не удалось сохранить waypoints.json."; return false; }
        auto stage=file.string()+".XXXXXX";
        const int fd=mkstemp(stage.data());
        if (fd<0) { error="Не удалось создать файл точек."; return false; }
        auto text=data.dump(2)+"\n";
        std::string_view remaining=text;
        while (!remaining.empty()) {
            const auto n=write(fd,remaining.data(),remaining.size());
            if (n<0 && errno==EINTR) continue;
            if (n<=0) break;
            remaining.remove_prefix(static_cast<std::size_t>(n));
        }
        bool ok=remaining.empty() && fsync(fd)==0;
        if (::close(fd)!=0) ok=false;
        if (ok) { std::filesystem::rename(stage,file,e); ok=!e; }
        if (!ok) { std::filesystem::remove(stage,e); error="Не удалось сохранить waypoints.json."; }
        return ok;
    }
};
}
