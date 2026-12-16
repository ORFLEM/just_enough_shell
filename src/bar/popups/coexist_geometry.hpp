#pragma once
#include <algorithm>

namespace JES {

struct PluginClockDock {
    int panel_width, panel_height, clock_width, clock_left = -1;
    int panel_inset = 0, clock_side = 0;
};

// Keep normal positions unless their full lanes would overlap. The bridge
// stays one surface, so its two menus can still split and rejoin.
inline PluginClockDock plugin_clock_dock(int sw,int sh,int bar,int gap,bool side,bool coexist) {
    constexpr int max_clock=740,max_plugin=700,max_height=500,clock_panel_h=289;
    const int panel_room=side?std::max(1,sw-bar-2*gap):sw;
    PluginClockDock d{
        std::max(1,std::min(panel_room-gap,max_plugin)),
        std::max(1,std::min(sh-bar-2*gap,max_height)),
        std::min(side?380:max_clock+2*gap,std::max(2*gap+40,sw-(side?bar+3*gap:0)))
    };
    if (!coexist) return d;
    if (side) {
        // Put the centered clock lane inward of the bottom Plugins lane;
        // count both layer bounds, including the slide's internal gap.
        const int room=std::max(2,sw-bar-5*gap);
        d.clock_width=std::min(d.clock_width,std::max(1,room/2));
        d.panel_width=std::min(d.panel_width,std::max(1,room-d.clock_width));
        d.clock_side=d.panel_width+2*gap;
        return d;
    }
    const int panel_left=sw-gap-d.panel_width;
    const int center_right=(sw+d.clock_width+1)/2;
    if (center_right+gap<=panel_left) return d;
    if (panel_left-gap>=d.clock_width) {
        // Slide the whole joined layout left, keeping its dimensions.
        d.clock_left=std::max(0,panel_left-gap-d.clock_width);
        return d;
    }
    const int stack_inset=clock_panel_h+2*gap;
    if (sh-bar-2*gap-stack_inset>=220) {
        // Mirror across the output on bottom bars. Keep readable clock width.
        d.panel_inset=stack_inset;
        d.panel_height=std::min(d.panel_height,sh-bar-2*gap-stack_inset);
        return d;
    }
    // A very small output cannot stack readable panels. Divide the usable
    // horizontal lane instead, without allowing the two surfaces to intersect.
    const int room=std::max(2,sw-2*gap);
    d.clock_width=std::min(d.clock_width,std::max(1,room/2));
    d.panel_width=std::min(d.panel_width,std::max(1,room-d.clock_width));
    d.clock_left=std::max(0,sw-2*gap-d.panel_width-d.clock_width);
    return d;
}

} // namespace JES
