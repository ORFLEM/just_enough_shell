#pragma once

#include "dycon/geometry.hpp"

namespace JES::dycon {

// One authoritative catalog for the Facet API and icon pickers. Empty partner
// means no authored preview. Multi-state icons advertise one useful pairing.
struct CatalogIcon {
    std::string_view name;
    Glyph glyph;
    std::string_view category;
    std::string_view partner;
};

inline constexpr std::array catalog{
    // Navigation
    CatalogIcon{"app",Glyph::app_fallback,"Navigation",""},
    CatalogIcon{"user",Glyph::user,"Navigation",""},
    CatalogIcon{"search",Glyph::search,"Navigation",""},
    CatalogIcon{"keyboard",Glyph::keyboard,"Navigation",""},
    CatalogIcon{"map-expand",Glyph::map_expand,"Navigation","map-shrink"},
    CatalogIcon{"map-shrink",Glyph::map_shrink,"Navigation","map-expand"},
    CatalogIcon{"map-center",Glyph::map_center,"Navigation",""},
    CatalogIcon{"arrow-left",Glyph::arrow_left,"Navigation","arrow-right"},
    CatalogIcon{"arrow-right",Glyph::arrow_right,"Navigation","arrow-left"},
    CatalogIcon{"arrow-up",Glyph::arrow_up,"Navigation","arrow-down"},
    CatalogIcon{"arrow-down",Glyph::arrow_down,"Navigation","arrow-up"},
    CatalogIcon{"chevron-left",Glyph::chevron_left,"Navigation","chevron-right"},
    CatalogIcon{"chevron-right",Glyph::chevron_right,"Navigation","chevron-left"},
    CatalogIcon{"chevron-up",Glyph::chevron_up,"Navigation","chevron-down"},
    CatalogIcon{"chevron-down",Glyph::chevron_down,"Navigation","chevron-up"},
    CatalogIcon{"ellipsis",Glyph::ellipsis,"Navigation",""},
    CatalogIcon{"external-link",Glyph::external_link,"Navigation",""},
    CatalogIcon{"menu",Glyph::menu,"Navigation",""},
    CatalogIcon{"home",Glyph::home,"Navigation",""},
    CatalogIcon{"jwindow",Glyph::jwindow,"Navigation",""},
    // Actions
    CatalogIcon{"clipboard",Glyph::clipboard,"Actions",""},
    CatalogIcon{"close",Glyph::close,"Actions",""},
    CatalogIcon{"refresh",Glyph::refresh,"Actions",""},
    CatalogIcon{"add",Glyph::add,"Actions","check"},
    CatalogIcon{"remove",Glyph::remove,"Actions",""},
    CatalogIcon{"check",Glyph::check,"Actions","add"},
    CatalogIcon{"copy",Glyph::copy,"Actions",""},
    CatalogIcon{"edit",Glyph::edit,"Actions",""},
    CatalogIcon{"trash",Glyph::trash,"Actions",""},
    CatalogIcon{"save",Glyph::save,"Actions",""},
    CatalogIcon{"undo",Glyph::undo,"Actions",""},
    CatalogIcon{"redo",Glyph::redo,"Actions",""},
    CatalogIcon{"settings",Glyph::settings_gear,"Actions",""},
    CatalogIcon{"filter",Glyph::filter,"Actions",""},
    // Files
    CatalogIcon{"wallpaper",Glyph::wallpaper,"Files",""},
    CatalogIcon{"image",Glyph::image,"Files",""},
    CatalogIcon{"film",Glyph::film,"Files",""},
    CatalogIcon{"shader",Glyph::shader,"Files",""},
    CatalogIcon{"file",Glyph::file,"Files",""},
    CatalogIcon{"folder",Glyph::folder,"Files",""},
    CatalogIcon{"download",Glyph::download,"Files",""},
    CatalogIcon{"upload",Glyph::upload,"Files",""},
    CatalogIcon{"paperclip",Glyph::paperclip,"Files",""},
    CatalogIcon{"link",Glyph::link,"Files",""},
    // Status
    CatalogIcon{"plug",Glyph::plug,"Status",""},
    CatalogIcon{"selected-dot",Glyph::selected_dot,"Status",""},
    CatalogIcon{"info",Glyph::info,"Status",""},
    CatalogIcon{"help",Glyph::help,"Status",""},
    CatalogIcon{"warning",Glyph::warning,"Status",""},
    CatalogIcon{"error",Glyph::error,"Status",""},
    CatalogIcon{"loading",Glyph::loading,"Status",""},
    CatalogIcon{"bell",Glyph::bell,"Status","bell-off"},
    CatalogIcon{"bell-off",Glyph::bell_off,"Status","bell"},
    CatalogIcon{"lightning",Glyph::lightning,"Status",""},
    // Chat
    CatalogIcon{"microphone",Glyph::microphone,"Chat","microphone-muted"},
    CatalogIcon{"microphone-muted",Glyph::microphone_muted,"Chat","microphone"},
    CatalogIcon{"waveform",Glyph::waveform,"Chat",""},
    CatalogIcon{"send",Glyph::send,"Chat","stop"},
    CatalogIcon{"stop",Glyph::stop,"Chat","send"},
    CatalogIcon{"message-circle",Glyph::message_circle,"Chat",""},
    CatalogIcon{"code",Glyph::code,"Chat",""},
    CatalogIcon{"brain",Glyph::brain,"Chat",""},
    // Media
    CatalogIcon{"clock",Glyph::clock,"Media","calendar"},
    CatalogIcon{"calendar",Glyph::calendar,"Media","clock"},
    CatalogIcon{"play",Glyph::transport_play,"Media","pause"},
    CatalogIcon{"pause",Glyph::transport_pause,"Media","play"},
    CatalogIcon{"skip-back",Glyph::skip_back,"Media",""},
    CatalogIcon{"skip-forward",Glyph::skip_forward,"Media",""},
    CatalogIcon{"repeat",Glyph::repeat,"Media",""},
    CatalogIcon{"shuffle",Glyph::shuffle,"Media",""},
    CatalogIcon{"volume-mute",Glyph::volume_mute,"Media","volume-quiet"},
    CatalogIcon{"volume-quiet",Glyph::volume_quiet,"Media","volume-mute"},
    CatalogIcon{"volume-low",Glyph::volume_low,"Media","volume-medium"},
    CatalogIcon{"volume-medium",Glyph::volume_medium,"Media","volume-high"},
    CatalogIcon{"volume-high",Glyph::volume_high,"Media","volume-medium"},
    // Session
    CatalogIcon{"power",Glyph::power,"Session",""},
    CatalogIcon{"shutdown",Glyph::menu_shutdown,"Session",""},
    CatalogIcon{"restart",Glyph::menu_restart,"Session",""},
    CatalogIcon{"logout",Glyph::menu_logout,"Session",""},
    CatalogIcon{"sleep",Glyph::menu_sleep,"Session",""},
    CatalogIcon{"lock",Glyph::menu_lock,"Session",""},
    // Weather
    CatalogIcon{"sun",Glyph::sun,"Weather","partly-cloudy"},
    CatalogIcon{"moon",Glyph::moon,"Weather",""},
    CatalogIcon{"partly-cloudy",Glyph::partly,"Weather","sun"},
    CatalogIcon{"cloud",Glyph::cloud,"Weather","rain"},
    CatalogIcon{"rain",Glyph::rain,"Weather","cloud"},
    CatalogIcon{"storm",Glyph::storm,"Weather","cloud"},
    CatalogIcon{"snow",Glyph::snow,"Weather","cloud"},
    CatalogIcon{"fog",Glyph::fog,"Weather","cloud"},
};

constexpr const CatalogIcon* catalog_find(std::string_view name) {
    for(const auto& icon:catalog)if(icon.name==name)return &icon;
    return nullptr;
}

constexpr Glyph catalog_glyph(std::string_view name) {
    if(const auto* icon=catalog_find(name))return icon->glyph;
    return Glyph::app_fallback;
}

// Pairs are bidirectional. Seconds are a preview default; progress is always
// normalized: 0 is the first requested state, 1 is the second.
struct CatalogTransition { Glyph from,to; float seconds; };

inline constexpr auto catalog_transitions=[] {
    std::array pairs{
        CatalogTransition{Glyph::map_expand,Glyph::map_shrink,.18f},
        CatalogTransition{Glyph::add,Glyph::check,.18f},
        CatalogTransition{Glyph::clock,Glyph::calendar,clock_recipe::duration},
        CatalogTransition{Glyph::transport_play,Glyph::transport_pause,transport_recipe::duration},
        CatalogTransition{Glyph::microphone,Glyph::microphone_muted,.22f},
        CatalogTransition{Glyph::send,Glyph::stop,.22f},
        CatalogTransition{Glyph::bell,Glyph::bell_off,.22f},
        CatalogTransition{Glyph::sun,Glyph::partly,.36f},
        CatalogTransition{Glyph::sun,Glyph::cloud,.36f},
    };
    constexpr std::array clouds{Glyph::partly,Glyph::cloud,Glyph::rain,Glyph::storm,Glyph::snow,Glyph::fog};
    constexpr std::array levels{Glyph::volume_mute,Glyph::volume_quiet,Glyph::volume_low,Glyph::volume_medium,Glyph::volume_high};
    std::array<CatalogTransition,pairs.size()+6+6+15+10> all{};
    std::size_t next=0;
    for(const auto& pair:pairs)all[next++]=pair;
    const auto append_pairs=[&](const auto& glyphs,float seconds) {
        for(std::size_t i=0;i<glyphs.size();++i)
            for(std::size_t j=i+1;j<glyphs.size();++j)all[next++]={glyphs[i],glyphs[j],seconds};
    };
    append_pairs(arrow_headings,.18f);
    append_pairs(chevron_headings,.18f);
    append_pairs(clouds,.36f);
    append_pairs(levels,volume_recipe::duration);
    return all;
}();

constexpr bool catalog_self_preview(Glyph glyph) { return glyph==Glyph::external_link; }

constexpr float catalog_transition_seconds(Glyph a,Glyph b) {
    for(const auto& pair:catalog_transitions)
        if((a==pair.from && b==pair.to) || (a==pair.to && b==pair.from))return pair.seconds;
    return 0.f;
}
} // namespace JES::dycon
