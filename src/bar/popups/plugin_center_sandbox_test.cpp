#include "bar/popups/plugin_center.hpp"
#include <fontconfig/fontconfig.h>

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <thread>

using namespace JES;
using namespace std::chrono_literals;
namespace fs=std::filesystem;
using Json=nlohmann::json;

static void check(bool result,const char* why) {
    if(!result) throw std::runtime_error(why);
}
struct Actions {
    void close_panel() {}
    void toggle_jwindow(std::string) {}
};
static void write(const fs::path& path,const std::string& bytes) {
    std::ofstream out(path);
    out<<bytes;
    check(bool(out),"fixture file write failed");
}
static constexpr std::string_view pure=R"(
let [ JES.spectralium as S, JES.dycon as D ] in
view Panel(width,height,pad,gap,font) {
  S.Rectangle(width: width,height: height, color: "bg2") {
    D.Icon(name: "check", size: 18)
    S.Text(text: "Sandbox tile", size: font, place: { x: 28, y: 1 })
    S.Button(tag: "increment", label: "+1", width: 60, height: 24,
             place: { x: 4, y: 27 }, on_click: () => actions.call("increment", { by: 1 }))
  }
})";
static void fixture(const fs::path& root,const char* key,const char* uuid,bool broken) {
    const auto dir=root/key;
    fs::create_directories(dir);
    plugin_config.entries[uuid]={.active=true,.uuid=uuid};
    write(dir/"manifest.json",Json{{"api_version","1.3.0-beta.1"},{"uuid",uuid},{"name",key},
        {"api_request",Json::array()}}.dump());
    write(dir/"center.plugin.json",Json{{"api",1},{"api_version","1.3.0-beta.1"},{"uuid",uuid},
        {"name",key},{"enabled",true},{"tiles",Json::array({{{"id","main"},{"title",key},
        {"view","Panel"},{"source","entry.facet"},{"colSpan",1},{"rowSpan",1},{"order",broken?1:0}}})}}.dump());
    write(dir/"entry.facet",broken?"view broken(":std::string(pure));
}
int main(int argc,char** argv) {
    check(argc==2,"pass bundled fonts directory");
    auto* config=FcConfigCreate();
    check(config&&FcConfigAppFontAddDir(config,reinterpret_cast<const FcChar8*>(argv[1]))&&FcConfigSetCurrent(config),
        "test font initialization");
    FcConfigDestroy(config);

    // Check exactly 7 rows × 3 columns, and that page 2 starts at (0,0).
    const auto pages=PluginCenter::pack(std::vector<PluginCenter::Tile>(22));
    check(PluginCenter::cols==3 && PluginCenter::rows==7 && pages.size()==2 &&
          pages[0].size()==21 && pages[1].size()==1,"Plugin Center grid changed");
    for(size_t i=0;i<pages[0].size();++i)
        check(pages[0][i].x==int(i%3) && pages[0][i].y==int(i/3),"tile placement changed");
    check(pages[1][0].x==0 && pages[1][0].y==0,"pagination changed");

    auto tmp=(fs::temp_directory_path()/"jes-center-sandbox.XXXXXX").string();
    check(mkdtemp(tmp.data()),"fixture dir");
    struct Cleanup {fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{tmp};
    const fs::path root=fs::path(tmp)/"plugins";
    const auto state=(fs::path(tmp)/"state").string();
    setenv("XDG_STATE_HOME",state.c_str(),1);
    plugin_config.folders=true;
    fixture(root,"healthy","7e4cbecc-1b33-4592-9aad-2c2fdf6bb89b",false);
    fixture(root,"broken","67aa7955-7860-4b77-a526-7596c0dc2151",true);
    PluginCenter center;
    center.plugins.root=root;
    center.set_visible(true);
    check(center.pages.size()==1 && center.pages[0].size()==2,"sandbox tiles did not register");
    const auto good=center.pages[0][0].isolated;
    const auto bad=center.pages[0][1].isolated;
    check(good && bad && !center.pages[0][0].plugin && good->policy.requested.empty(),
          "sandbox content ran in a legacy interpreter or requested privileges");
    Actions a;
    auto build=[&] {
        vw::Scene scene;
        scene.width=560;scene.height=452;
        vw::Ui ui(scene);
        center.draw(ui,a,560,452);
        return scene;
    };
    (void)build();
    const auto limit=std::chrono::steady_clock::now()+8s;
    while((good->generation==0||bad->failure.empty())&&std::chrono::steady_clock::now()<limit) {
        center.tick();
        std::this_thread::sleep_for(8ms);
    }
    if(!good->failure.empty()) throw std::runtime_error(good->failure);
    check(good->generation>0 && !good->nodes.empty(),"sandbox tile did not produce its ready tree");
    check(!bad->failure.empty()&&fs::is_regular_file(bad->disabled),"bad tile was not quarantined");
    check(!build().rasters.empty(),"healthy tile not drawn");
    center.reload(true);
    check(center.pages[0][0].isolated==good && center.pages[0][1].isolated==bad,
          "rescan rebooted unchanged sandbox session");
    center.set_visible(false);
    check(!center.tick(),"hidden page requested a redraw");
    PluginCenter restart;
    restart.plugins.root=root;
    restart.set_visible(true);
    check(!restart.pages[0][1].isolated->failure.empty()&&
          restart.pages[0][1].isolated->generation==0,"new instance retried quarantined bad code");
    check(restart.pages[0][0].isolated->failure.empty(),"broken tile disturbed neighboring tile");

    auto public_manifest=Json::parse(std::ifstream(root/"healthy"/"manifest.json"),nullptr,false);
    public_manifest["uuid"]="ded836d0-41aa-424f-9249-1df9a7580a21";
    write(root/"healthy"/"manifest.json",public_manifest.dump());
    restart.reload(true);
    check(restart.pages[0].size()==1&&restart.pages[0][0].owner=="broken",
          "identity mismatch retained a previously authorized session");
    std::cout<<"PLUGIN_CENTER_7x3_SANDBOX_TILE_AND_QUARANTINE_PASS\n";
}
