#include "bar/adaptive_bar.hpp"
#include "jes_lib/external_addons.hpp"
#include <cassert>

int main(int argc,char** argv) {
    if(argc!=3) return 2;
    constexpr auto uuid="11111111-2222-4333-8444-555555555555";
    constexpr auto folder_uuid="99999999-2222-4333-8444-555555555555";
    auto& config=JES::plugin_config;
    config.directory=argv[1];
    config.name_fallback=false;
    config.entries[uuid]={.active=true,.uuid=uuid};
    config.entries[folder_uuid]={.active=true,.uuid=folder_uuid};
    const auto assert_sources=[&](bool allow_folders) {
        config.folders=allow_folders;
        JES::plugin_sources::refresh(config,argv[2]);
        JES::adaptive_bar::Carousel bar;
        bar.reload();
        const auto samples=bar.samples();
        if(samples.size()!=(allow_folders?2:1) ||
           std::ranges::count(samples,std::string("Packed"),&JES::adaptive_bar::Carousel::Sample::label)!=1 ||
           !std::ranges::any_of(samples,[](const auto& v){return v.label=="Packed" && v.popup;})) std::abort();
        const auto addons=JES::ExternalAddons::discover();
        if(addons.size()!=samples.size() ||
           !std::ranges::any_of(addons,[](const auto& v){return v.name=="packed" && v.json.contains("jwindow");})) std::abort();
    };
    assert_sources(false);
    assert_sources(true);
    config.entries[uuid].active=false;
    JES::adaptive_bar::Carousel bar;
    bar.reload();
    if(bar.samples().size()!=1 || bar.samples()[0].label!="Folder") return 3;
    config.enabled=false;
    bar.reload();
    if(!bar.samples().empty()) return 4;
}
