#pragma once

#include "jes_lib/external_addons.hpp"
#include "osd/plugin_events.hpp"

namespace JES::sandbox_osd {
using Json=nlohmann::json;

inline constexpr float content_width=208.f, content_height=14.f, inset_x=6.f, inset_y=1.f;
using Registry=std::map<std::string,std::shared_ptr<mvp::Session>,std::less<>>;

// The UUID must be authorized specifically for OSD. Source, entry view,
// and permission are from package manifests, never from a live event.
inline Registry discover(const std::set<std::string>& legacy,
                         const std::filesystem::path& root=plugin_config.root()) {
    Registry views;
    std::set<std::string> seen,dupes;
    for(const auto& item:ExternalAddons::discover(root,true)) try {
        if(!plugin_api::sandbox_manifest(item.json)||!item.json.value("enabled",false))continue;
        const auto uuid=PluginConfig::field(item.json,"uuid");
        const auto* consent=plugin_config.find_exact(uuid);
        if(!PluginConfig::valid_uuid(uuid)||!consent||!consent->active||!consent->osd||
           consent->uuid!=uuid||legacy.contains(uuid))continue;
        const auto spec=item.json.find("osd");
        if(spec==item.json.end()||!spec->is_object()||spec->value("events",Json{})!=Json(true))continue;
        if(!seen.insert(uuid).second){dupes.insert(uuid);continue;}
        const auto pub=mvp_facet::parse_wire(CenterPlugins::read(item.dir/"manifest.json",16*1024));
        if(!CenterPlugins::permission(pub.value("api_request",Json::array()),"osd"))continue;
        // Never allow the helper to open a local grant or model socket for
        // this passive surface, even if the package has grants elsewhere.
        auto passive=*consent;
        passive.values=Json::object();
        auto session=CenterPlugins::sandbox_session(item.dir,item.json,item.raw,passive,*spec,"osd.sandbox."+uuid);
        session->entry.clear();
        session->policy={};
        session->settings=Json::object();
        session->failure.clear();
        if(!session->disabled.empty()) {
            session->disabled+=".osd";
            std::error_code e;
            if(std::filesystem::exists(session->disabled,e)||e) session->failure="OSD view disabled";
        }
        views.emplace(uuid,std::move(session));
    } catch(const std::exception&) {}
    for(const auto& id:dupes)views.erase(id);
    while(views.size()+legacy.size()>8&&!views.empty())views.erase(std::prev(views.end()));
    return views;
}

inline bool passive_nodes(const Json& nodes) {
    if(!mvp_facet::valid_nodes(nodes))return false;
    std::size_t count=0;
    const auto visit=[&count](const auto& self,const Json& children)->bool {
        for(const auto& node:children) {
            if(++count>16||!node["events"].empty())return false;
            const auto& type=node["type"].get_ref<const std::string&>();
            if(type!="JES.spectralium.Rectangle"&&type!="JES.spectralium.Text"&&type!="JES.spectralium.Clip"&&
               type!="JES.dycon.Icon"&&type!="JES.dycon.Volume")return false;
            if(type=="JES.spectralium.Text") {
                const auto& p=node["props"];
                for(const char* key:{"text","value"})if(const auto value=p.find(key);value!=p.end()&&
                    !plugin_events::clean(value->get_ref<const std::string&>(),240))return false;
            }
            if(!self(self,node["children"]))return false;
        }
        return true;
    };
    return visit(visit,nodes);
}

struct Frame {
    mvp::Session session;
    mvp_facet::Replay replay;
    explicit Frame(const mvp::Session& setup,const plugin_events::Event& payload):replay(setup.key) {
        session.package=setup.package;
        session.disabled=setup.disabled;
        session.source=setup.source;
        session.view=setup.view;
        session.key=setup.key;
        session.state={{"event",{{"id",payload.id},{"title",payload.title},{"body",payload.body},{"text",payload.text},
            {"value",payload.level?Json(*payload.level):Json(nullptr)}}}};
        // No backend entry, grants, or gestures on the OSD surface.
        session.resize({content_width,content_height,0.f,2.f,12.f});
    }
    bool tick() {
        if(!session.tick()) return false;
        if(session.failure.empty()&&!passive_nodes(session.nodes))session.block("Non-passive OSD view");
        return true;
    }
    std::optional<vw::Scene> draw() {
        if(!session.failure.empty()||session.generation==0)return {};
        try {
            vw::Scene scratch;
            scratch.width=content_width;scratch.height=content_height;
            vw::Ui local(scratch);
            const auto rendered=replay.render(local,session.nodes,content_width,content_height);
            CenterPlugins::check(scratch,rendered);
            if(!scratch.interactions.empty()||!scratch.text_fields.empty()||!scratch.scroll_areas.empty())
                throw std::runtime_error("Interactive OSD view");
            return scratch;
        } catch(...) {
            session.block("Invalid OSD view");
            return {};
        }
    }
};

inline std::shared_ptr<Frame> start(const Registry& views,const std::string& owner,const plugin_events::Event& event) {
    const auto at=views.find(owner);
    if(at==views.end()||!at->second->failure.empty())return {};
    std::error_code e;
    if(!at->second->disabled.empty()&&(std::filesystem::exists(at->second->disabled,e)||e))return {};
    return std::make_shared<Frame>(*at->second,event);
}

// Deliberately do not use the regular importer: input, keyboard, surfaces,
// and any future scene side channels are not transferred into the OSD.
inline void ink(vw::Ui& ui,vw::Scene& src,float width,float height) {
    if(width<=2.f*inset_x||height<=inset_y)return;
    vw::Ui local(src);
    const vw::Widget group{0,src.rectangles.size(),content_width,content_height};
    local.move(group,inset_x,inset_y);
    local.clip(group,{.x=inset_x,.y=inset_y,.width=width-2.f*inset_x,
        .height=std::min(content_height,height-inset_y)});
    const auto start=ui.scene().rectangles.size();
    for(auto& rectangle:src.rectangles)ui.scene().rectangles.push_back(std::move(rectangle));
    for(auto& raster:src.rasters) {raster.carrier+=start;ui.scene().rasters.push_back(std::move(raster));}
}

}
