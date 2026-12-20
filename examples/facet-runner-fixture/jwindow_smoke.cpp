#include "jes_lib/external_addons.hpp"
#include <fontconfig/fontconfig.h>
#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

using namespace JES;
using namespace std::chrono_literals;

static void spin(JwindowAddons& window,mvp::Session& session,unsigned generation) {
    auto limit=std::chrono::steady_clock::now()+8s;
    while(session.generation<generation && std::chrono::steady_clock::now()<limit) {
        window.tick();
        if(!session.failure.empty()) throw std::runtime_error(session.failure);
        std::this_thread::sleep_for(8ms);
    }
    if(!session.failure.empty()) throw std::runtime_error(session.failure);
    assert(session.generation>=generation);
}

int main(int argc,char** argv) {
    assert(argc==3);
    auto* cfg=FcConfigCreate();
    assert(cfg && FcConfigAppFontAddDir(cfg,reinterpret_cast<const FcChar8*>(argv[2])) &&
        FcConfigSetCurrent(cfg));
    FcConfigDestroy(cfg);
    plugin_config.folders=true;
    plugin_config.entries["5a12717f-03ae-4db4-b460-7c936eb8c459"]={
        .active=true,.uuid="5a12717f-03ae-4db4-b460-7c936eb8c459"};
    plugin_config.entries["8fcc517b-1e1b-47ff-86c6-69470eabf67a"]={
        .active=true,.uuid="8fcc517b-1e1b-47ff-86c6-69470eabf67a"};
    JwindowAddons window;
    window.root=argv[1];
    window.refresh();
    assert(window.find("pure")>=2 && window.find("counter")>=2);
    auto build=[&](int tab) {
        vw::Scene scene;
        scene.width=340;scene.height=240;
        vw::Ui ui(scene);
        window.draw(ui,tab,0,0,340,240,6,4,14);
        return scene;
    };
    {
        const auto tab=window.find("pure");
        const auto plugin=window.at(tab)->isolated;
        assert(plugin && plugin->entry.empty() && plugin->policy.requested.empty());
        window.visible(tab);
        build(tab);
        spin(window,*plugin,1);
        assert(!build(tab).rasters.empty());
    }
    {
        const auto tab=window.find("counter");
        const auto plugin=window.at(tab)->isolated;
        assert(plugin && !plugin->entry.empty());
        window.visible(tab);
        build(tab);
        spin(window,*plugin,1);
        assert(plugin->state["count"]==1);
        auto scene=build(tab);
        assert(!scene.rasters.empty() && scene.text_fields.size()==1);
        const auto hit=std::ranges::find_if(scene.interactions,[](const auto& interaction) {
            return interaction.on_click && interaction.hover_key.ends_with("plus");
        });
        assert(hit!=scene.interactions.end());
        hit->on_click({.x=277,.y=213,.button=vw::mouse::left});
        spin(window,*plugin,2);
        assert(plugin->state["count"]==2);
        assert(plugin->nodes[0]["children"][0]["props"]["text"]=="Counter: 2");
        assert(!build(tab).rasters.empty());
    }
    std::cout<<"MVP_JWINDOW_PURE_FACET_BACKEND_BUTTON_PASS\n";
}
