#include "launcher.hpp"
#include "outline_icon_pack.hpp"
#include "utils/utils.hpp"
#include "jes_lib/external_addons.hpp"
#include "jes_lib/jes_theme.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <iostream>
#include <cstdio>
#include <regex>
#include <sstream>
#include <cctype>
#include <vw/process.hpp>
namespace JES {
struct LauncherSandbox { CenterPlugins::Tile tile; };
namespace {
constexpr auto list_id = "jes.launch.list";
float list_spacing() { return std::max(0.f,JES::theme.spacing); }
float list_viewport() { return std::max(1.f,513.f-2.f*JES::theme.margins); }
std::string safe_icon(std::string path) {
    std::error_code ec;
    if (!path.empty() && std::filesystem::is_regular_file(path, ec)) return path;
    return {};
}
std::filesystem::path history_path() {
    if (const char* home = std::getenv("HOME"))
        return std::filesystem::path(home) / ".local/state/JES-launch-freq.json";
    return {};
}
using json = nlohmann::json;
std::string capture(const std::string& cmd) {
    FILE* f=popen(cmd.c_str(),"r"); if(!f) throw std::runtime_error("popen failed");
    std::string out; char b[4096]; while(auto n=fread(b,1,sizeof b,f)) out.append(b,n);
    if(pclose(f)!=0) throw std::runtime_error("command failed: "+cmd); return out;
}
std::string quote(const std::string& s) { std::string r="'"; for(char c:s) r+=c=='\''?"'\\''":std::string(1,c); return r+"'"; }
std::string lower(std::string s) { for(auto& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }
bool matches(const json& j,const std::string& q) {
    if(j.is_object()) {for(auto i=j.begin();i!=j.end();++i) if(!i.key().starts_with("_")&&i.key()!="objectName"&&matches(i.value(),q))return true;return false;}
    if(j.is_array()){for(auto& v:j)if(matches(v,q))return true;return false;}
    return !j.is_null() && lower(j.is_string()?j.get<std::string>():j.dump()).find(q)!=std::string::npos;
}
std::string str(const json& j,const char* k,std::string fallback={}) {auto i=j.find(k);if(i==j.end()||i->is_null())return fallback;return i->is_string()?i->get<std::string>():i->dump();}
json clipboard() {
    json result=json::array(); std::istringstream in(capture("cliphist list")); std::string line;
    const std::regex image(R"RX(^\[\[ binary data .* (jpeg|jpg|png|bmp|webp|gif) ([0-9]{1,6})x([0-9]{1,6}) \]\]$)RX",std::regex::icase);
    while(std::getline(in,line)){
      const auto t=line.find('\t'); if(t==std::string::npos||t==0)continue;
      auto id=line.substr(0,t); if(id.find_first_not_of("0123456789")!=std::string::npos)continue;
      auto name=line.substr(t+1);
      std::smatch dimensions;
      const bool is_image = std::regex_match(name,dimensions,image);
      float preview_height = 150;
      if(is_image) {
          const float w = std::stof(dimensions[2].str()), h = std::stof(dimensions[3].str());
          if (w > 0 && h > 0) preview_height = std::clamp(std::floor(h * std::min({1.f,498.f/w,150.f/h})), 1.f, 150.f);
          name="Image "+id;
      }
      else if(name.size()>120){size_t n=120;while(n>0&&(static_cast<unsigned char>(name[n])&0xc0)==0x80)--n;name.resize(n);}
      result.push_back({{"id",id},{"name",name},{"is_image",is_image},{"preview_height",preview_height},{"exec","printf '%s' "+quote(line)+" | cliphist decode | wl-copy"}});
    }return result;
}

}
std::string LauncherState::themed_icon(std::string_view token,std::string app_id) const {
    const std::filesystem::path overrides=app_id.empty()?std::string{}:custom_icons_path;
    return outline_icon_path(overrides,icons_path,token,std::move(app_id));
}
const LauncherState::AppOutline& LauncherState::app_outline(const std::string& id) {
    const auto key=desktop_icon_key(id);
    if(outline_cache.size()>=256 && !outline_cache.contains(key)) outline_cache.clear();
    auto [entry,fresh]=outline_cache.try_emplace(key);
    auto& result=entry->second;
    if(!fresh || key.empty()) return result;
    if(!outline_apps_loaded) {
        outline_apps_loaded=true;
        try { outline_apps=vw::applications::search(); } catch(const std::exception&) {}
    }
    const auto app=std::ranges::find_if(outline_apps,[&](const auto& a){return matches_desktop_icon_key(a,key);});
    const auto token=app==outline_apps.end()?launcher_icon_token(id,{}):launcher_icon_token(app->id,app->categories);
    if(app!=outline_apps.end()) result.name=app->display_name.empty()?app->name:app->display_name;
    result.path=themed_icon(token,app==outline_apps.end()?id:app->id);
    return result;
}

std::string LauncherState::search_symbolic() const {
    if (active == 1) return themed_icon("clipboard");
    if (active == 0) return themed_icon("search");
    return {}; // Add-on authors keep their own icon.
}
void LauncherState::close() {
    cancel_sandbox();
    open = false; query.clear(); error.clear();
    previews.reset();
    decltype(rows){}.swap(rows);
    decltype(apps){}.swap(apps);
    decltype(tabs){}.swap(tabs);
    decltype(items){}.swap(items);
    active=0;
    selection.clear();
    vw::reset_text_field("jes.launch.query");
}
void LauncherState::toggle() {
    if (open) { close(); return; }
    frequency.clear();
    try {
        std::ifstream f(history_path());
        if (f) frequency = nlohmann::json::parse(f).get<decltype(frequency)>();
    } catch (const std::exception& e) { std::cerr << "[launcher history] " << e.what() << '\n'; }
    open = true; active=0; load_tabs();
    search("");
}
void LauncherState::load_tabs() {
    tabs={{"applications","Applications","Search...","",0,0,json::array()},{"clipboard","Clipboard","Clipboard...","",0,0,json::array()}};
    for (auto& addon:ExternalAddons::launcher()) {
        std::shared_ptr<LauncherSandbox> sandbox;
        if(addon.isolated) {
            sandbox=std::make_shared<LauncherSandbox>();
            sandbox->tile.isolated_view=std::make_shared<mvp_facet::Replay>(addon.isolated->key);
            sandbox->tile.isolated=std::move(addon.isolated);
        }
        tabs.push_back({std::move(addon.key),std::move(addon.title),std::move(addon.placeholder),"",0,0,
                        std::move(addon.rows),std::move(addon.search),std::move(addon.icon),std::move(sandbox)});
    }
    active=std::min(active,tabs.size()-1);
    float w=468.f/static_cast<float>(tabs.size());for(size_t i=0;i<tabs.size();++i){tabs[i].x=3+i*w;tabs[i].width=w-3;tabs[i].color=i==active?"accent":"bg2";}
    placeholder=tabs[active].placeholder;
}
void LauncherState::reload_addons() {
    if (!open || tabs.empty()) return;
    const auto selected_id=tabs[active].id;
    const auto old_query=query;
    cancel_sandbox();
    load_tabs();
    if (std::ranges::any_of(tabs,[&](const auto& t){return t.id==selected_id;})) select_tab(selected_id);
    else select_tab("applications");
    search(old_query);
}
void LauncherState::select_tab(const std::string& id){auto it=std::find_if(tabs.begin(),tabs.end(),[&](auto& t){return t.id==id;});if(it==tabs.end())return;if(active!=static_cast<std::size_t>(it-tabs.begin())) cancel_sandbox();active=it-tabs.begin();for(size_t i=0;i<tabs.size();++i)tabs[i].color=i==active?"accent":"bg2";placeholder=tabs[active].placeholder;if(active==1)try{tabs[1].info=clipboard();}catch(const std::exception& e){std::cerr<<"[clipboard] "<<e.what()<<'\n';tabs[1].info=json::array();}search(query);}
void LauncherState::switch_tab(int delta){if(tabs.empty())return;auto n=static_cast<int>(tabs.size());select_tab(tabs[(static_cast<int>(active)+delta+n)%n].id);}
void LauncherState::cancel_sandbox() {
    ++sandbox_epoch;
    if(sandbox_active()) tabs[active].sandbox->tile.isolated->canceled->store(true);
}
bool LauncherState::tick_sandbox() {
    return sandbox_active() && tabs[active].sandbox->tile.isolated->tick();
}
vw::Widget LauncherState::draw_sandbox(vw::Ui& ui) {
    if(!sandbox_active())return {};
    const auto sandbox=tabs[active].sandbox;
    const auto visible=[this,epoch=sandbox_epoch] {
        return sandbox_active() && epoch==sandbox_epoch;
    };
    const float pad=std::clamp(JES::theme.margins,0.f,240.f);
    const float x=480.f+pad, w=520.f-2.f*pad, h=513.f-2.f*pad;
    vw::Scene scene;
    scene.width=w;scene.height=h;
    vw::Ui inner(scene);
    try {
        CenterPlugins::build(sandbox->tile,inner,w,h,pad,JES::theme.spacing,JES::theme.fontSize,visible);
    } catch(...) {
        // Discard the whole partial frame, including any input callbacks.
        scene=vw::Scene{};
        scene.width=w;scene.height=h;
        CenterPlugins::build(sandbox->tile,inner,w,h,pad,JES::theme.spacing,JES::theme.fontSize,visible);
    }
    const auto begin=ui.scene().rectangles.size();
    if(!sandbox_compositor) sandbox_compositor=std::make_shared<CenterPlugins>();
    sandbox_compositor->insert(ui,scene,x,pad,w,h);
    return {.begin=begin,.end=ui.scene().rectangles.size(),.width=w,.height=h};
}
void LauncherState::search(const std::string& value) {
    query = value; error.clear(); selection.clear();
    previews.reset();
    items.clear();
    vw::set_scroll_offset(list_id, 0);
    if(sandbox_active()) {rows.clear();return;}
    try {
        if (active!=0) {
            const auto& tab=tabs[active];
            if (!query.empty() && tab.id.starts_with("runtime.")) {
                if (auto url=ExternalAddons::url_for(tab.search_url,query);!url.empty())
                    items.push_back({{"name","Искать: "+query},{"_addon_url",std::move(url)}});
            }
            for (const auto& item:tab.info) if (item.is_object() && matches(item,lower(query))) items.push_back(item);
            refresh_rows();return;
        }
        apps = vw::applications::search(query);
        if (query.empty()) {
            auto count = [&](const auto& a) { auto i = frequency.find(a.name); return i == frequency.end() ? std::uint64_t{0} : i->second; };
            std::stable_sort(apps.begin(), apps.end(), [&](const auto& a, const auto& b) { return count(a) > count(b); });
        }
    } catch (const std::exception& e) { apps.clear(); error = e.what(); }
    for (const auto& a : apps) if (active == 0) {
        auto icon = safe_icon(a.icon_path);
        bool symbolic = false;
        if (mono_icons || !custom_icons_path.empty() || icon.empty()) {
            auto fallback = themed_icon(launcher_icon_token(a.id, a.categories),a.id);
            if (!fallback.empty()) { icon = std::move(fallback); symbolic = true; }
        }
        items.push_back({{"id",a.id},{"name",a.display_name.empty()?a.name:a.display_name},
                         {"icon",std::move(icon)},{"symbolic",symbolic}});
    }
    refresh_rows();
}
void LauncherState::refresh_rows() {
    rows.clear();
    for (std::size_t i = 0; i < items.size(); ++i) {
        const auto& a = items[i];
        rows.push_back({std::to_string(i), str(a,"name"), safe_icon(str(a,"icon")),
                        selection.index == i ? "accent" : "bg2", 0.f,
                        active == 1 && a.value("is_image",false),
                        active == 1 && a.value("is_image",false) ? str(a,"id") : std::string{},
                        active == 1 ? a.value("preview_height",150.f) : 0.f,
                        active == 0 && a.value("symbolic",false)});
    }
}
std::vector<VisibleLauncherRow> LauncherState::visible_rows(float height) const {
    float total = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) total += row_height(i)+list_spacing();
    const auto offset = std::clamp(vw::scroll_offset(list_id), 0.f, std::max(0.f,total-list_spacing()-height));
    std::vector<VisibleLauncherRow> visible;
    float y = -offset;
    for (std::size_t i = 0; i < rows.size() && y < height; ++i) {
        if (y + row_height(i) > 0) visible.push_back({i,y});
        y += row_height(i)+list_spacing();
    }
    return visible;
}
void LauncherState::scroll(double delta, float height) {
    if (!std::isfinite(delta)) return;
    float total = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) total += row_height(i)+list_spacing();
    vw::set_scroll_offset(list_id, std::clamp(vw::scroll_offset(list_id) + float(delta), 0.f,
                                              std::max(0.f,total-list_spacing()-height)));
}
void LauncherState::move(int delta) {
    selection.move(0,delta,1,items.size());
    if (!selection.index) return;
    const auto selected=*selection.index;
    float top = 0;
    for (std::size_t i = 0; i < selected; ++i) top += row_height(i) + list_spacing();
    const float bottom = top + row_height(selected);
    const float offset = vw::scroll_offset(list_id);
    if (top < offset) vw::set_scroll_offset(list_id, top);
    else if (bottom > offset + list_viewport()) vw::set_scroll_offset(list_id, bottom - list_viewport());
    refresh_rows();
}
void LauncherState::click(std::size_t index) {
    if (selection.click(index,items.size())) launch(std::to_string(index));
    else refresh_rows();
}
void LauncherState::submit() {
    const auto selected=selection.index.value_or(0);
    if (selected<items.size()) launch(std::to_string(selected));
}
void LauncherState::launch(const std::string& id) {
    size_t index;try{index=std::stoull(id);}catch(...){return;}if(index>=items.size())return;
    auto item=items[index];auto item_id=str(item,"id");
    if (active<tabs.size() && tabs[active].id.starts_with("runtime.")) {
        const auto url=str(item,"_addon_url");
        if (ExternalAddons::https(url)) {
            try { JES::exec_detached("exec xdg-open "+quote(url), true);close(); }
            catch (const std::exception& e){error=e.what();}
        }
        return;
    }
    if(active!=0){try{auto cmd=str(item,"exec");if(cmd.empty())return;JES::exec_detached("id="+quote(item_id)+"; "+cmd, true);close();}catch(const std::exception& e){error=e.what();}return;}
    auto it = std::find_if(apps.begin(), apps.end(), [&](const auto& a){return a.id == item_id;});
    if (it == apps.end()) return;
    try { vw::spawn({"/proc/self/exe", "--launch-desktop", it->id}); }
    catch (const std::exception& e) { error = e.what(); return; }
    ++frequency[it->name];
    try {
        auto path = history_path();
        if (!path.empty()) {
            std::filesystem::create_directories(path.parent_path());
            auto tmp = path; tmp += ".tmp";
            std::ofstream f(tmp); f.exceptions(std::ios::failbit | std::ios::badbit);
            f << nlohmann::json(frequency).dump(); f.close();
            std::filesystem::rename(tmp,path);
        }
    } catch (const std::exception& e) { std::cerr << "[launcher history] " << e.what() << '\n'; }
    close();
}
}
