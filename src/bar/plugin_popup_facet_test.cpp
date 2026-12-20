#include "bar/adaptive_bar.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

using Json=nlohmann::json;
namespace fs=std::filesystem;
using namespace std::chrono_literals;
namespace P=JES::plugin_popup;

static void check(bool valid,const char* why) {
    if(!valid) {
        std::cerr<<why<<'\n';
        std::exit(1);
    }
}

int main(int argc,char**) {
    auto spec=P::facet_spec(Json{{"source","panel.facet"},{"view","Panel"},{"width",480},{"height",400}});
    check(bool(spec),"valid popup spec");
    check(!P::facet_spec({{"source","../panel.facet"},{"view","Panel"}}),"reject escaping Facet entry");
    check(!P::facet_spec({{"source","panel.facet"},{"view","Panel"},{"height",4096}}),"reject oversized popup");
    check(!P::facet_spec({{"source","panel.facet"},{"view","Panel"},{"path","outside"}}),"reject extra inputs");
    for(auto edge:{P::Edge::top,P::Edge::left,P::Edge::bottom,P::Edge::right}) {
        const P::Rect anchor{130,70,80,40};
        const auto viewport=P::facet_viewport(anchor,edge,320,220,4,*spec);
        check(bool(viewport),"clamp to all four sides");
        check(bool(P::place(anchor,edge,320,220,viewport->w,viewport->h,4)),"place fits actual output");
    }

    auto temp=fs::temp_directory_path()/"jes-popup-facet.XXXXXX";
    auto pattern=temp.string();
    check(mkdtemp(pattern.data())!=nullptr,"temporary plugin root");
    temp=pattern;
    struct Cleanup {
        fs::path p;
        ~Cleanup(){std::error_code e;fs::remove_all(p,e);}
    } cleanup{temp};
    const auto root=temp/"plugins", addon=root/"sandbox-popup", legacy=root/"legacy-popup";
    fs::create_directories(addon);fs::create_directories(legacy);
    setenv("XDG_STATE_HOME",(temp/"state").c_str(),1);
    const std::string uuid="d061de38-c50b-4454-a53c-00bbf1f41111";
    const std::string old_uuid="dfd5fcc3-7152-4a2a-a26f-0c44db391522";
    const auto write=[&](const fs::path& dir,const std::string& id,const std::string& api,const Json& popup) {
        const auto name=dir.filename().string();
        std::ofstream(dir/"manifest.json")<<Json{{"api_version",api},{"name",name},{"uuid",id},
            {"api_request",Json::array({"bar","popup_input"})}};
        std::ofstream(dir/"addon.plugin.json")<<Json{{"api",1},{"api_version",api},{"name",name},{"uuid",id},
            {"enabled",true},{"bar",{{"widgets",Json::array({Json{{"id","main"},{"text","Demo"},
                {"on_click",{{"action","toggle_popup"}}},{"popup",popup}}})}}}};
    };
    write(addon,uuid,"1.3.0-beta.2",{{"source","panel.facet"},{"view","Panel"}});
    write(legacy,old_uuid,"1.2.0",{{"title","Legacy"},{"lines",Json::array({"Legacy card"})}});
    std::ofstream(addon/"panel.facet")<<R"(
      let [ JES.spectralium as S, JES.dycon as D ] in
      view Panel(width, height, pad, gap, font) {
        S.Rectangle(width: width, height: height, color: "bg2") {
          D.Icon(name: "home", size: 20)
        }
      }
    )";
    JES::plugin_config.folders=true;
    JES::plugin_config.entries[uuid]={.active=true,.values={{"popup_input",true}},
        .uuid=uuid,.record_id=1};
    JES::plugin_config.entries[old_uuid]={.active=true,.values={{"popup_input",true}},
        .uuid=old_uuid,.record_id=2};
    JES::adaptive_bar::Carousel carousel;
    carousel.reload(root);
    check(carousel.samples().size()==2,"discover 1.3 and legacy 1.2");
    const auto opening=[&](const std::string& key) {
        carousel.toggle_popup(key+"/main","test");
        vw::Scene rail;
        vw::Ui ui(rail);
        const auto item=ui.rectangle({.width=80,.height=26,.place={.x=60.f,.y=2.f}});
        const auto plate=ui.rectangle({.width=160,.height=32,.place={.x=10.f,.y=0.f}});
        carousel.begin_anchors();
        carousel.add_anchor(key+"/main",item.begin);
        carousel.update_anchors(ui,"test",0,0,true,plate.begin,P::Edge::top);
        return carousel.popup("test");
    };
    auto old=opening(old_uuid);
    check(old && !old->sandbox && old->card.title=="Legacy","legacy popup unchanged");
    auto isolated=opening(uuid);
    check(isolated && isolated->sandbox && isolated->interactive,"sandbox popup uses exact consent");
    check(isolated->anchor.h==30.f,"uses actual inner rail edge");
    check(!carousel.popup("other"),"not available on other output");
    if(argc>1) {
        isolated->sandbox->session->resize({280,120,0,4,14});
        for(int i=0;i<100 && isolated->sandbox->session->generation==0;++i) {
            carousel.tick_popup();
            std::this_thread::sleep_for(20ms);
        }
        check(isolated->sandbox->session->failure.empty() &&
            !isolated->sandbox->session->nodes.empty(),"real out-of-process Facet render");
        vw::Scene body;
        body.width=280;body.height=120;
        vw::Ui ui(body);
        const auto rendered=isolated->sandbox->replay->render(ui,isolated->sandbox->session->nodes,280,120);
        JES::CenterPlugins::check(body,rendered);
        check(body.rasters.size()==1,"native Dycon ink in sandbox popup");
    }
    const auto stale=isolated->revision;
    carousel.close_popup();
    carousel.facet_popup_action(uuid+"/main",stale,0,Json::object());
    check(!carousel.popup("test"),"stale interaction cannot re-open popup");
    JES::plugin_config.entries[uuid].values["popup_input"]=false;
    carousel.reload(root);
    const auto passive=opening(uuid);
    check(passive && passive->sandbox && !passive->interactive,"view available without backend event consent");
    JES::plugin_config.entries[uuid].uuid=old_uuid;
    carousel.reload(root);
    check(!opening(uuid),"exact configured UUID required");
    std::cout<<"MVP_POPUP_LEGACY_SANDBOX_GEOMETRY_CONSENT_PASS\n";
}
