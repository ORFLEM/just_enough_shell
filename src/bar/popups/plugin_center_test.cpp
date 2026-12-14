#include "bar/popups/plugin_center.hpp"
#include "jes_lib/jes_bundled_fonts.hpp"
#include <iostream>
#include <stdexcept>
using Center = JES::PluginCenter;
namespace fs=std::filesystem;
void check(bool b, const char* text) { if (!b) throw std::runtime_error(text); }
void file(const fs::path& p,std::string_view content) { std::ofstream(p)<<content; }
struct Fixture {
    Center plugin_center;
    std::string opened;
    void close_panel() { plugin_center.set_visible(false); }
    void toggle_jwindow(std::string v) { opened=std::move(v); }
};
int main() {
    JES::register_bundled_fonts();
    const auto t=Center::geometry(1280,720,32,8,true,1,true);
    const auto b=Center::geometry(1280,720,32,8,false,1,true);
    check(t.width==700 && t.height==500 && t.y==8 && t.begin==8 && t.end==508 && t.interactive,"top geometry");
    check(b.y==0 && b.begin==0 && b.end==500 && b.interactive,"bottom geometry");
    check(t.bar_offset==40 && t.bar_offset+t.begin==48,"top popup starts exactly one gap below bar");
    check(b.bar_offset==40 && b.bar_offset+b.lane-b.end==48,"bottom popup ends exactly one gap above bar");
    const auto compact=Center::geometry(360,320,32,8,true,1,true);
    check(compact.height==272 && compact.bar_offset+compact.end==320,"popup shrinks to fit short output");
    check(!Center::geometry(1280,720,32,8,true,0,true).interactive,"hidden frame captured input");
    check(!Center::geometry(1280,720,32,8,false,.5f,false).interactive,"closing frame captured input");
    auto tmp=(fs::temp_directory_path()/"jes-center-fixture.XXXXXX").string();
    check(mkdtemp(tmp.data()),"fixture dir");
    struct Cleanup {fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{tmp};
    const fs::path root=fs::path(tmp)/"plugins";
    Fixture f;
    auto& center=f.plugin_center;
    center.plugins.root=root;
    JES::plugin_config=JES::PluginConfig::parse(toml::parse(R"toml(
        [[plugin]]
        name = "test"
        active = true
        tileLabel = "Configured"
        stray = "must not pass"
        apiToken = "must not pass"
        nested.password = "must not pass"
        nested.display = 38
        nested.hidden = "must not pass"
    )toml"));
    const auto declared=nlohmann::json::parse(R"({"required_settings":["tileLabel","apiToken","nested.password","nested.display","nested.hidden"],"secret_settings":["nested.hidden"]})");
    const auto settings=JES::PluginConfig::settings(*JES::plugin_config.find("test"),declared);
    check(settings.size()==2 && settings["tileLabel"]=="Configured" && settings["nested.display"]==38,
          "only declared public settings enter Facet");
    check(center.plugins.scan().empty() && !fs::exists(root),"startup cannot seed missing directory");
    fs::create_directory(root);
    const fs::path luar=root/"test";
    fs::create_directory(luar);
    const auto manifest=luar/"center.plugin.json", facet=luar/"entry.facet";
    const auto write_manifest = [&](const char* api_version) {
        auto j=nlohmann::json::parse(R"({"api":1,"enabled":true,"permissions":["jwindow.open"],"tiles":[{"id":"test","title":"Test","source":"entry.facet","view":"Panel","colSpan":1,"rowSpan":1}]})");
        if(api_version) j["api_version"]=api_version;
        file(manifest,j.dump());
    };
    write_manifest("1.0.0");
    const auto good=R"(
      let [ JES.spectralium as S ] in
      view Panel(width,height,pad,gap,font) {
        let ignore = openTab("lock")
        S.Rectangle(width: width + 280, height: height + 200, color: "accent") {
          S.Button(tag: "probe", label: "go", width: width, height: 20, on_click: openTab("about"))
        }
      }
    )";
    file(facet,good);
    auto tiles=center.plugins.scan();
    check(tiles.size()==1 && tiles.front().title=="Test","new runtime tile appears without rebuild");
    write_manifest("0.2.1");
    check(center.plugins.scan().empty(),"an explicit legacy API cannot leave a previously loaded Facet tile active");
    write_manifest(nullptr);
    check(center.plugins.scan().empty(),"an unversioned native draft is also incompatible");
    write_manifest("1.0.0");
    check(center.plugins.scan().size()==1,"explicit current API reloads after rejecting a legacy draft");
    file(facet,"view broken(");
    check(center.plugins.scan().size()==1,"broken view keeps last good");
    const auto saved=JES::plugin_config;
    JES::plugin_config={};
    check(center.plugins.scan().empty(),"unregistered plugin cannot survive as cached view");
    JES::plugin_config=saved;
    file(facet,good);
    center.open=true; center.reload(true); center.sample(true);
    check(center.memory!="—" && center.uptime!="—","real local proc metrics");
    vw::Scene scene; scene.width=700;scene.height=508;vw::Ui ui(scene);
    center.draw(ui,f,560,452);
    check(f.opened.empty(),"drawing must not execute a tile action");
    check(!scene.surface_configured,"tile cannot configure host");
    for (const auto& item:scene.interactions)
        check(!item.hover_key.starts_with("jes.plugin.center.nav."),"plugin content must not draw its own navigation");
    bool clipped=false,clicked=false;
    for (const auto& r:scene.rectangles)
        if (r.width>400 && r.clip[2]>0 && r.clip[2]<250) clipped=true;
    for (const auto& item:scene.interactions) {
        if (item.hover_key.ends_with(".probe") && item.on_click) {
            check(item.clip[2]>0 && item.clip[2]<250,"tile input bounds");
            item.on_click({.button=vw::mouse::left}); clicked=true;
        }
    }
    check(clipped && clicked && f.opened=="about" && !center.open,"tile is clipped and click is delivered");
    file(manifest,R"({"api":1,"api_version":"1.0.0","enabled":false})");
    check(center.plugins.scan().empty(),"manifest can disable a tile");
    fs::remove_all(luar);
    check(center.plugins.scan().empty(),"no hardcoded tiles and no reseed");
    std::cout << "CENTER_RUNTIME_EMPTY_RESCAN_LAST_GOOD_CLIP_ACTION_OK\n";
}
