#include "launch/launcher.hpp"
#include "jes_lib/external_addons.hpp"
#include "launcher.facet.hpp"
#include <fontconfig/fontconfig.h>
#include <chrono>
#include <fstream>
#include <thread>

using namespace JES;
using namespace std::chrono_literals;
namespace fs=std::filesystem;
using Json=nlohmann::json;

static void check(bool result,const char* why) {
    if(!result) throw std::runtime_error(why);
}
static void write(const fs::path& path,const std::string& bytes) {
    std::ofstream out(path);
    out<<bytes;
    check(bool(out),"fixture file write failed");
}
static constexpr auto source=R"(
let [ JES.spectralium as S, JES.dycon as D ] in
view Panel(width,height,pad,gap,font) {
  S.Rectangle(width: width,height: height, color: "bg2") {
    D.Icon(name: "check", size: 18)
    S.Text(text: "Sandbox tab", size: font, place: { x: 28, y: 1 })
    S.Input(tag: "test", width: 120, height: 24, place: { x: 8, y: 25 })
    S.Button(tag: "wide", label: "+1", width: 150, height: 24,
             place: { x: width - 18, y: 50 }, on_click: () => actions.call("test", 1))
  }
})";
static void fixture(const fs::path& root,const char* name,const char* uuid,bool broken) {
    const auto dir=root/name;
    fs::create_directories(dir);
    plugin_config.entries[uuid]={.active=true,.uuid=uuid};
    write(dir/"manifest.json",Json{{"api_version","1.3.0-beta.1"},{"uuid",uuid},{"name",name}}.dump());
    write(dir/"addon.plugin.json",Json{{"api",1},{"api_version","1.3.0-beta.1"},{"uuid",uuid},
        {"name",name},{"enabled",true},{"launcher",{{"title",name},{"view","Panel"},
        {"source","entry.facet"}}}}.dump());
    write(dir/"entry.facet",broken?"view broken(":source);
}
int main(int argc,char** argv) {
    check(argc==2,"pass bundled fonts directory");
    auto* config=FcConfigCreate();
    check(config&&FcConfigAppFontAddDir(config,reinterpret_cast<const FcChar8*>(argv[1]))&&FcConfigSetCurrent(config),
        "test font initialization");
    FcConfigDestroy(config);
    auto tmp=(fs::temp_directory_path()/"jes-launcher-sandbox.XXXXXX").string();
    check(mkdtemp(tmp.data()),"fixture dir");
    struct Cleanup {fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{tmp};
    setenv("XDG_STATE_HOME",tmp.c_str(),1);
    setenv("XDG_CACHE_HOME",tmp.c_str(),1);
    plugin_config.directory=fs::path(tmp)/"plugins";
    fixture(plugin_config.directory,"healthy","7e4cbecc-1b33-4592-9aad-2c2fdf6bb89b",false);
    fixture(plugin_config.directory,"broken","67aa7955-7860-4b77-a526-7596c0dc2151",true);
    constexpr auto legacy_name="example";
    constexpr auto legacy_id="944f508e-fd89-4bb2-a1a0-83cbbcec23a1";
    fs::create_directories(plugin_config.directory/legacy_name);
    plugin_config.entries[legacy_id]={.active=true,.uuid=legacy_id};
    write(plugin_config.directory/legacy_name/"addon.plugin.json",
        Json{{"api",1},{"api_version","1.2.0"},{"uuid",legacy_id},{"name",legacy_name},{"enabled",true},
             {"launcher",{{"title","Existing tab"},{"placeholder","Search example..."},{"search_url","https://example.org/?q={query}"}}}}.dump());

    LauncherState launcher;
    launcher.open=true;
    launcher.load_tabs();
    check(launcher.tabs.size()==5,"built-in/legacy/sandbox tabs not discovered");
    LauncherActions actions{&launcher};
    auto frame=[&] {
        vw::Scene scene;
        scene.width=1000;scene.height=513;
        vw::Ui ui(scene);
        views::Launcher(ui,launcher,actions);
        if(launcher.sandbox_active()) launcher.draw_sandbox(ui);
        return scene;
    };
    launcher.select_tab("runtime.example");
    launcher.search("a b");
    check(!launcher.sandbox_active()&&launcher.items.at(0).at("_addon_url")=="https://example.org/?q=a%20b",
        "legacy search tab regressed");
    launcher.select_tab("runtime.healthy");
    check(launcher.sandbox_active()&&launcher.rows.empty(),"isolated tab not active");
    (void)frame();
    auto wait=[](LauncherState& l) {
        const auto limit=std::chrono::steady_clock::now()+8s;
        while(std::chrono::steady_clock::now()<limit) {
            if(l.tick_sandbox())return true;
            std::this_thread::sleep_for(8ms);
        }
        return false;
    };
    check(wait(launcher),"sandbox tab did not finish evaluating");
    auto ready=frame();
    check(ready.text_fields.size()==2 && ready.text_fields[0].id=="jes.launch.query" &&
        ready.text_fields[1].id.starts_with("launcher."),"launcher chrome or isolated input missing");
    const auto callback=std::ranges::find_if(ready.interactions,[](const auto& i) {
        return i.x>900.f&&bool(i.on_click);
    });
    check(callback!=ready.interactions.end(),"isolated button missing");
    const auto clip=callback->clip;
    check(clip[0]>=480.f && clip[0]+clip[2]<=1000.f && clip[1]+clip[3]<=513.f,
        "plugin interaction can escape result pane");
    launcher.select_tab("runtime.broken");
    callback->on_click({});
    (void)frame();
    check(wait(launcher),"broken sandbox did not finish");
    const auto blocked=ExternalAddons::launcher();
    const auto bad=std::ranges::find(blocked,"runtime.broken",&ExternalAddons::Launcher::key);
    check(bad!=blocked.end()&&bad->isolated&&!bad->isolated->failure.empty(),
        "broken launcher tab was not persistently quarantined");
    launcher.select_tab("runtime.example");
    launcher.search("ok");
    check(!launcher.sandbox_active()&&launcher.rows.size()==1,"legacy search lost after sandbox failure");
    launcher.close();
    check(!launcher.tick_sandbox(),"closed launcher evaluates a plugin");
    std::cout<<"LAUNCHER_SANDBOX_NATIVE_TAB_CLIPPING_QUARANTINE_LEGACY_PASS\n";
}
