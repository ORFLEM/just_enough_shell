#include "jes_lib/external_addons.hpp"
#include <fstream>
#include <stdexcept>
#include <unistd.h>
using JES::ExternalAddons;
using JES::JwindowAddons;
namespace fs=std::filesystem;
static void check(bool ok,const char* why) { if(!ok) throw std::runtime_error(why); }
static void write(const fs::path& p,const nlohmann::json& j) {
    std::ofstream f(p);f<<j.dump();check(bool(f),"fixture write failed");
}
int main(int argc,char** argv) {
    check(argc==2,"pass huizabro package path");
    std::string pattern=(fs::temp_directory_path()/"jes-addons.XXXXXX").string();
    check(mkdtemp(pattern.data())!=nullptr,"temporary directory");
    const fs::path root=pattern;
    struct Cleanup {fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
    const auto addon=root/"renamed-for-test";
    fs::create_directory(addon);
    for(const char* f:{"addon.plugin.json","jwindow.facet","center.plugin.json","center.facet"})
        fs::copy_file(fs::path(argv[1])/f,addon/f);
    JES::plugin_config.entries["renamed-for-test"]={.active=true,.osd=true};
    auto manifest=nlohmann::json::parse(std::ifstream(addon/"addon.plugin.json"));
    manifest["required_settings"]={"view","tileLabel","tileSize","tileBg"};
    auto center_manifest=nlohmann::json::parse(std::ifstream(addon/"center.plugin.json"));
    center_manifest["api_version"]=std::string(JES::plugin_api::version);
    write(addon/"center.plugin.json",center_manifest);
    auto legacy=manifest;
    legacy["api_version"]="0.2.1";
    write(addon/"addon.plugin.json",legacy);
    check(ExternalAddons::discover(root).empty(),"legacy addon rejected");
    legacy.erase("api_version");
    write(addon/"addon.plugin.json",legacy);
    check(ExternalAddons::discover(root).empty(),"unversioned addon rejected");
    manifest["api_version"]=std::string(JES::plugin_api::version);
    write(addon/"addon.plugin.json",manifest);
    const auto tabs=ExternalAddons::launcher(root);
    check(tabs.size()==1 && tabs.front().key=="runtime.renamed-for-test" && tabs.front().title=="Wallhaven","generic launcher discovery");
    const auto url=ExternalAddons::url_for(tabs.front().search,"кот & x=1");
    check(url.find("%D0%BA%D0%BE%D1%82%20%26%20x%3D1")!=url.npos,"UTF-8 query escaping");
    check(ExternalAddons::url_for("https://{query}.example.com/test","bad").empty(),"placeholder in host rejected");
    check(!ExternalAddons::https("https://example.com@evil.example/") && !ExternalAddons::https("file:///etc/passwd"),"unsafe URL rejected");
    check(ExternalAddons::osd(root).empty(),"OSD must start disabled");
    manifest["osd"]["enabled"]=true;
    write(addon/"addon.plugin.json",manifest);
    const auto feeds=ExternalAddons::osd(root);
    check(feeds.size()==2 && feeds[0].interval==3 && feeds[1].interval==5 &&
        feeds[0].samples[10]["value"]==100 && feeds[1].samples.size()==4,"classic demo timeline");
    JES::CenterPlugins center;center.root=root;
    const auto center_tabs=center.scan();
    check(center_tabs.size()==2 && center_tabs[0].key=="renamed-for-test.system","external center tiles");
    JwindowAddons jw;jw.root=root;jw.refresh();
    check(jw.pages.size()==3 && jw.find("renamed-for-test")==2 && jw.at(2)->title=="API Test","external Jwindow tab");
    auto draw=[&]{
        vw::Scene scene;scene.width=1000;scene.height=800;
        vw::Ui ui(scene);
        auto rect=jw.draw(ui,2,20,20,630,360,6,4,16);
        check(rect.end>rect.begin,"native window received no Facet pixels");
        return scene;
    };
    auto initial=draw();bool tint=false;
    for(const auto& r:initial.rectangles)
        tint|=r.color[0]>.999f && std::abs(r.color[1]-.4f)<.001f && std::abs(r.color[2]-.666667f)<.001f;
    check(tint,"migrated #ff66aa tile theme");
    for(auto mode:{"aura","dump","jwindow"}) {
        manifest["settings"]["view"]=mode;
        write(addon/"addon.plugin.json",manifest);
        jw.refresh();check(jw.at(2)!=nullptr,"view mode rejected");draw();
    }
    std::ofstream(addon/"jwindow.facet")<<"view Panel(";
    jw.refresh();check(jw.at(2)!=nullptr,"script failure lost Jwindow tab");draw();
    manifest["enabled"]=false;write(addon/"addon.plugin.json",manifest);
    jw.refresh();check(jw.pages.size()==2 && ExternalAddons::launcher(root).empty() && ExternalAddons::osd(root).empty(),"disabled add-on still active");
    std::cout << "External add-on: center 2 tiles, Jwindow 3 modes + RGB, URL search, OSD opt-in, malformed script rollback: OK\n";
}
