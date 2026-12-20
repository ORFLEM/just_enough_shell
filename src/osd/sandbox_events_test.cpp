#include "osd/sandbox_events.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

using namespace std::chrono_literals;
namespace fs=std::filesystem;
namespace P=JES::plugin_events;
namespace V=JES::sandbox_osd;
using Json=nlohmann::json;

static void check(bool valid,const char* why) {
    if(!valid){std::cerr<<why<<'\n';std::exit(1);}
}
static Json scene(std::string type,Json props=Json::object(),Json ev=Json::object()) {
    return Json::array({{{"type",std::move(type)},{"props",std::move(props)},{"events",std::move(ev)},{"children",Json::array()}}});
}

int main(int argc,char**) {
    check(V::passive_nodes(scene("JES.dycon.Icon",{{"name","home"}})),"static Dycon ink allowed");
    check(!V::passive_nodes(scene("JES.spectralium.Input",{{"autofocus",true}})),"no editor even without callbacks");
    check(!V::passive_nodes(scene("JES.spectralium.Rectangle",Json::object(),{{"on_hover",0u}})),"no event callbacks");
    check(!V::passive_nodes(scene("JES.dycon.Preview",{{"name","home"}})),"no implicit gestures");
    check(!V::passive_nodes(scene("JES.spectralium.Scroll")),"no scroll capture");

    auto pattern=(fs::temp_directory_path()/"jes-sandbox-osd.XXXXXX").string();
    check(mkdtemp(pattern.data())!=nullptr,"temporary plugin root");
    const fs::path temp=pattern;
    struct Cleanup {fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{temp};
    const auto root=temp/"plugins", modern=root/"sandbox-osd", legacy=root/"legacy-osd", denied=root/"denied-osd";
    for(const auto& path:{modern,legacy,denied})fs::create_directories(path);
    setenv("XDG_STATE_HOME",(temp/"state").c_str(),1);
    const std::string uuid="d061de38-c50b-4454-a53c-00bbf1f41111";
    const std::string old_uuid="dfd5fcc3-7152-4a2a-a26f-0c44db391522";
    const std::string denied_uuid="dfd5fcc3-7152-4a2a-a26f-0c44db391533";
    const auto manifest=[&](const fs::path& dir,const std::string& id,const std::string& version,bool grant) {
        const auto name=dir.filename().string();
        std::ofstream(dir/"addon.plugin.json")<<Json{{"api",1},{"api_version",version},{"enabled",true},
            {"name",name},{"uuid",id},{"osd",{{"events",true},{"source","panel.facet"},{"view","Panel"}}}};
        Json pub{{"api_version",version},{"name",name},{"uuid",id},
            {"api_request",grant?Json::array({"osd","fs.read","model.chat","media.capture.audio"}):Json::array()}};
        if(version=="1.3.0-beta.2")pub["backend"]={{"entry","unused"}};
        std::ofstream(dir/"manifest.json")<<pub;
        std::ofstream(dir/"unused")<<"not an executable; OSD must not even attempt it";
        std::ofstream(dir/"panel.facet")<<R"(
          let [ JES.spectralium as S, JES.dycon as D ] in
          view Panel(width, height, pad, gap, font) {
            S.Rectangle(width: width, height: height, color: "bg2") {
              if state.event.text == "Nix done" {
                D.Icon(name: "check", size: 12)
              }
            }
          }
        )";
    };
    manifest(modern,uuid,"1.3.0-beta.2",true);
    manifest(legacy,old_uuid,"1.2.0",true);
    manifest(denied,denied_uuid,"1.3.0-beta.2",false);
    const auto data=temp/"chosen";
    std::ofstream(data)<<"synthetic";
    JES::plugin_config.folders=true;
    JES::plugin_config.entries[uuid]={.active=true,.osd=true,
        .values={{"mvp_read_file",data.string()},{"mvp_model_port",12345}},.uuid=uuid,.record_id=1};
    JES::plugin_config.entries[old_uuid]={.active=true,.osd=true,.uuid=old_uuid,.record_id=2};
    JES::plugin_config.entries[denied_uuid]={.active=true,.osd=true,.uuid=denied_uuid,.record_id=3};
    auto old=JES::ExternalAddons::event_osd(root);
    check(old==std::set<std::string>{old_uuid},"1.2 JSON route unchanged");
    auto views=V::discover(old,root);
    check(views.size()==1&&views.contains(uuid),"only declared + exact OSD consent");
    const auto& setup=*views.at(uuid);
    check(setup.entry.empty()&&!setup.chosen_file&&setup.model_port==0&&setup.policy.requested.empty(),
          "backend and file/media/model permissions absent");

    P::Inbox inbox;
    P::Clock::time_point now{};
    std::string id="before";
    const auto read=[&](std::string_view) {
        return Json{{"osd_event",{{"id",id},{"text","Nix done"}}}};
    };
    inbox.sync({uuid},read);
    int shown=0; std::shared_ptr<V::Frame> frame;
    const auto show=[&](const auto& owner,const auto& event) {
        ++shown;
        if(argc>1)frame=V::start(views,owner,event);
    };
    check(!inbox.refresh(now,false,read,show)&&shown==0,"baseline is not an event");
    id="while-quiet";
    check(!inbox.refresh(now,true,read,show)&&shown==0,"DND suppresses sandbox OSD");
    check(!inbox.refresh(now,false,read,show)&&shown==0,"DND event not replayed");
    id="visible";
    check(inbox.refresh(now+1s,false,read,show)&&shown==1,"one rate-limited event");
    id="too-fast";
    check(!inbox.refresh(now+2s,false,read,show)&&shown==1,"existing per-owner rate limit");
    if(argc>1) {
        check(frame && frame->session.entry.empty(),"starts only Facet session");
        for(int i=0;i<100 && frame->session.generation==0;++i) {
            frame->tick();
            std::this_thread::sleep_for(20ms);
        }
        check(frame->session.failure.empty()&&!frame->session.nodes.empty(),"out-of-process OSD Facet");
        auto ink=frame->draw();
        check(ink && ink->rasters.size()==1, "state.event produces native Dycon ink");
        vw::Scene row;vw::Ui ui(row);
        V::ink(ui,*ink,220,16);
        check(row.rasters.size()==1&&row.interactions.empty()&&row.text_fields.empty()&&row.scroll_areas.empty(),
              "only ink imported, never input");
    }
    JES::plugin_config.entries[uuid].osd=false;
    check(V::discover(old,root).empty(),"revoked local OSD permission");
    std::cout<<"MVP_OSD_PASSIVE_OWNER_DND_LEGACY_PASS\n";
}
