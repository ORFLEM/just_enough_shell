#include "bar/popups/center_plugins.hpp"
#include "jes_lib/external_addons.hpp"
#include <fstream>
#include <stdexcept>

namespace fs=std::filesystem;
using JES::dycon::Glyph;
using namespace JES::plugin_dycon;

static void check(bool result,const char* why) {
    if(!result) throw std::runtime_error(why);
}
static const vw::Raster& sole(const vw::Scene& scene) {
    check(scene.rasters.size()==1,"native icon did not draw one raster");
    const auto& raster=scene.rasters.front();
    check(raster.rgba && raster.width==36 && raster.height==36 && raster.use_tint,
          "expected tintable 18px Dycon icon");
    return raster;
}

int main(int argc,char** argv) {
    check(argc==2,"pass the shipped Dycon example");
    const std::string source=R"(
      let [ JES.dycon as D ] in
      view Icon(name, previous, progress, time) {
        D.Icon(name: name, previous: previous, progress: progress, time: time, color: "fontDark",
               place: { x: 4, y: 5 })
      }
      view Volume(level, muted) { D.Volume(level: level, muted: muted) }
    )";
    auto plugin=facet::Plugin::parse(source);
    JES::CenterPlugins::attach_ui(plugin,"test.dycon.");
    auto build=[&](const char* view,facet::Arguments args) {
        vw::Scene scene; vw::Ui ui(scene);
        plugin.view(ui,view,args);
        return scene;
    };
    auto icon=[&](const char* name,const char* previous,float progress,const char* time="") {
        const std::array<facet::Value,4> args{name,previous,progress,time};
        return build("Icon",args);
    };
    auto volume=[&](int level,bool muted=false) {
        const std::array<facet::Value,2> args{level,muted};
        const auto scene=build("Volume",args);
        return *sole(scene).rgba;
    };
    const auto play=icon("play","",1), pause=icon("pause","",1);
    const auto mid=icon("pause","play",.5f);
    check(*sole(play).rgba!=*sole(mid).rgba && *sole(pause).rgba!=*sole(mid).rgba,
          "a public transition must render the native intermediate shape");
    const auto& r=mid.rectangles.at(sole(mid).carrier);
    check(r.x==4 && r.y==5 && r.color==JES::theme.fontDark,"position and Spectralium color");
    const auto unknown=icon("not-a-public-icon","",1), app=icon("app","",1);
    check(*sole(unknown).rgba==*sole(app).rgba,"unknown glyph should fall back to app");
    const auto clock=icon("clock","",1,"09:40"), later=icon("clock","",1,"09:45");
    check(*sole(clock).rgba!=*sole(later).rgba,"caller time should set the clock hands");
    JES::theme.animations=0;
    const auto reduced=icon("pause","play",.5f);
    check(*sole(reduced).rgba==*sole(pause).rgba,"reduced motion should show the destination pose");
    check(volume(0)==volume(25) && volume(25)!=volume(26) && volume(50)!=volume(51) &&
          volume(75)!=volume(76) && volume(0)!=volume(0,true),"public volume bands and mute");
    check(volume(100)==volume(150),"amplified volume stays in the three-wave band");

    auto pattern=(fs::temp_directory_path()/"jes-dycon-plugin.XXXXXX").string();
    check(mkdtemp(pattern.data())!=nullptr,"temporary plugin root");
    const fs::path root=pattern, dir=root/"dycon-preview";
    struct Cleanup {fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
    fs::create_directory(dir);
    fs::copy_file(fs::path(argv[1])/"center.plugin.json",dir/"center.plugin.json");
    auto fixture=JES::CenterPlugins::read(fs::path(argv[1])/"entry.facet",64*1024);
    fixture.insert(fixture.find("    S.Text("),R"(
    if projectId == "Just Enough Shell" {
      D.Icon(name: "app", size: 22, place: { x: pad, y: pad + 20 })
    }
)");
    std::ofstream(dir/"entry.facet")<<fixture;
    JES::JwindowAddons::Worker native;
    native.config={{"projectId","not the host"}};
    const auto request=native.make_job("","");
    check(request.at("projectId")=="Just Enough Shell" &&
          request.at("settings").at("projectId")=="not the host",
          "native request must keep host identity separate from user settings");
    JES::plugin_config.entries["dycon-preview"]={.active=true};
    JES::CenterPlugins center; center.root=root;
    const auto tiles=center.scan();
    check(tiles.size()==1,"example doesn't load in real Plugin Center loader");
    vw::Scene first;vw::Ui ui(first);
    JES::CenterPlugins::build(tiles[0],ui,230,70,6,4,14);
    const auto host_icon=[](const vw::Raster& r){ return r.use_tint && r.width==44 && r.height==44; };
    check(std::count_if(first.rasters.begin(),first.rasters.end(),host_icon)==1,
          "Plugin Center must expose the host projectId");
    std::ofstream(dir/"addon.plugin.json")<<R"({"api":1,"api_version":"1.0.0","enabled":true,"jwindow":{"title":"Dycon","source":"entry.facet","view":"Panel"},"settings":{"preview_volume":62},"required_settings":["preview_volume"]})";
    JES::JwindowAddons window; window.root=root; window.refresh();
    check(window.find("dycon-preview")==2,"Jwindow did not load the same Facet view");
    vw::Scene second;vw::Ui w(second);
    window.draw(w,2,20,20,550,350,6,4,14);
    check(std::count_if(second.rasters.begin(),second.rasters.end(),host_icon)==1,
          "Facet Jwindow must expose the host projectId");
    std::cout<<"DYCON_PLUGIN_CENTER_JWINDOW_NAMES_TINT_MORPH_MOTION_VOLUME_PASS\n";
}
