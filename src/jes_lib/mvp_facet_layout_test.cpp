#include "jes_lib/mvp_facet.hpp"
#include "jwindow/sandbox_geometry.hpp"
#include <iostream>

using JES::mvp_facet::Json;

static void check(bool passed,const char* why) {
    if(!passed)throw std::runtime_error(why);
}

static Json node(std::string type,Json props,Json children=Json::array()) {
    return {{"type","JES.spectralium."+type},{"props",std::move(props)},
        {"events",Json::object()},{"children",std::move(children)}};
}

int main() try {
    using namespace JES::jwindow_geometry;
    const auto top=available(3440,1440,6,36,Edge::top);
    const auto bottom=available(3440,1440,6,36,Edge::bottom);
    const auto left=available(3440,1440,6,36,Edge::left);
    const auto right=available(3440,1440,6,36,Edge::right);
    check(top.x==6 && top.y==42 && top.width==3428 && top.height==1392,"top rail bounds");
    check(bottom.x==6 && bottom.y==6 && bottom.width==3428 && bottom.height==1392,"bottom rail bounds");
    check(left.x==42 && left.y==6 && left.width==3392 && left.height==1428,"left rail bounds");
    check(right.x==6 && right.y==6 && right.width==3392 && right.height==1428,"right rail bounds");
    check(available(40,40,6,36,Edge::left).width==0,"no available width");
    check(target(top.width,0,JES::mvp_facet::viewport_limit)==top.width,"default uses available width");
    check(target(top.height,0,JES::mvp_facet::viewport_limit)==top.height,"default uses available height");
    check(target(top.width,1000,JES::mvp_facet::viewport_limit)==1000,"honor optional width");
    check(target(top.height,5000,JES::mvp_facet::viewport_limit)==top.height,"clamp optional height");
    check(target(available(7680,4320,6,36,Edge::top).width,0,JES::mvp_facet::viewport_limit)==7668,"8K work area");
    check(nav_width(80,6,3)<=40 && nav_width(1000,6,3)==200,"left nav yields space");
    check(size_hint(Json{{"w",620}},"w")==620 && size_hint(Json{{"w",-30}},"w")==0 &&
        size_hint(Json{{"w",42.5}},"w")==0 && size_hint(Json::object(),"w")==0,"size hint validation");

    const std::string id="layout-probe.scroll.chat";
    JES::mvp_facet::Replay replay("layout-probe");
    const auto render=[&](unsigned count,bool follow,unsigned revision) {
        auto rows=Json::array();
        for(unsigned i=0;i<count;++i)
            rows.push_back(node("Rectangle",{{"width",50},{"height",20}}));
        auto scene=vw::Scene{};
        scene.width=7600; scene.height=250;
        vw::Ui ui(scene);
        replay.render(ui,Json::array({node("Scroll",{{"tag","chat"},{"width",7600},
            {"height",100},{"padding",4},{"gap",2},{"follow_end",follow},
            {"scroll_to_end",revision}},std::move(rows))}),7600,250);
        check(scene.scroll_areas.size()==1,"scroll viewport registered");
        const auto& area=scene.scroll_areas.front();
        check(area.width==7600 && area.height==100,"wide viewport not capped at 4096");
        return std::pair{area.maximum,area.state->offset};
    };
    check(render(10,true,0)==std::pair{126.f,126.f},"initial follow uses VW's exact end");
    check(render(11,true,0)==std::pair{148.f,148.f},"end follows appended rows");
    vw::set_scroll_offset(id,39.f);
    check(render(12,true,0)==std::pair{170.f,39.f},"reading history is not disturbed");
    check(render(12,true,1)==std::pair{170.f,170.f},"explicit end revision");
    vw::set_scroll_offset(id,17.f);
    check(render(13,true,1)==std::pair{192.f,17.f},"same revision does not jump again");
    check(render(14,false,1)==std::pair{214.f,17.f},"wheel-only mode stays unchanged");
    vw::set_scroll_offset(id,211.f);
    check(render(15,true,1)==std::pair{236.f,236.f},"nearly at end follows again");
    for(const Json invalid:Json::array({-1,1.5,"yes",4294967296.0})) {
        check(!JES::mvp_facet::valid_nodes(Json::array({node("Scroll",
            {{"width",100},{"height",100},{"scroll_to_end",invalid}})})),"invalid revision accepted");
    }
    using namespace JES::spectralium;
    for(const bool vertical:{false,true}) {
        for(const float value:{0.f,300.f}) {
            const auto geometry=scroll_bar_geometry(126,100,value,300);
            check(geometry.thumb_length==30.f&&geometry.travel==90.f,"proportional thumb travel");
            check(geometry.thumb_offset==(value==0.f?3.f:93.f),"three pixel end inset");
            check(geometry.value_at(geometry.thumb_offset+1.f,value,300)==value,"dragging thumb preserves origin");
            check(geometry.value_at(value==0.f?126.f:0.f,value,300)==(value==0.f?300.f:0.f),"track jump reaches bounds");
            vw::Scene scene;
            vw::Ui ui(scene);
            ScrollBar(ui,{.width=vertical?10.f:126.f,.height=vertical?126.f:10.f,.vertical=vertical,
                .viewport=100.f,.value=value,.maximum=300.f,.pressed=true});
            const auto thumb=std::ranges::find_if(scene.rectangles,[&](const auto& r){
                return r.visible&&(vertical?r.height:r.width)==geometry.thumb_length;
            });
            check(thumb!=scene.rectangles.end(),"thumb rendered for both orientations");
            check(std::abs((vertical?thumb->y:thumb->x)-geometry.thumb_offset)<.01f,"rendered inset matches dragging");
        }
    }
    check(scroll_bar_geometry(6,100,0,180).travel==0.f,"tiny track hidden");
    check(scroll_bar_geometry(180,100,0,0).travel==0.f,"no overflow means no thumb");
    {
        auto rows=Json::array();
        for(int i=0;i<10;++i) rows.push_back(node("Rectangle",{{"height",20},{"width",50}}));
        vw::Scene scene;
        vw::Ui ui(scene);
        replay.render(ui,Json::array({node("Scroll",{{"tag","rail"},{"width",190},{"height",100},
            {"scrollbar",true}},std::move(rows))}),190,100);
        check(scene.scroll_areas.size()==1 && scene.scroll_areas.front().width==180,"scroll reserves its rail lane");
        const auto thumb=std::ranges::find_if(scene.interactions,[](const auto& i){return bool(i.on_drag);});
        check(thumb!=scene.interactions.end(),"native scrollbar thumb has a drag handler");
        thumb->on_drag({.delta_y=1000.});
        check(scene.scroll_areas.front().state->offset==scene.scroll_areas.front().maximum,"native drag uses clamped content offset");
    }
    std::cout<<"JES_FACET_WORKAREA_SCROLL_FOLLOW_PASS\n";
    std::cout<<"SPECTRALIUM_BOTH_AXES_3PX_NATIVE_DRAG_PASS\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
