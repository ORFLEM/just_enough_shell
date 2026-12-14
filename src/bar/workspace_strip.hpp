#pragma once

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <vw/animation.hpp>
#include "bar.hpp"

namespace JES::workspace_strip {

struct Options {
    bool automatic = false;
    int shown = 5;
    int maximum = 10;
};

// Real compositor focus can exceed the user-configured strip. Pin it
// without making that slot available whenever it is not the active one.
inline int active_id(const BarData& bar) {
    for (int id=1; id<=max_workspace_slots; ++id)
        if (bar.get_ws_class(id)=="active") return id;
    if (!bar.workspacesData.is_object()) return 0;
    for (auto i=bar.workspacesData.begin(); i!=bar.workspacesData.end(); ++i) {
        const auto& key=i.key();
        if (!key.starts_with("ws") || !i->is_object()) continue;
        int id=0;
        const auto parse=std::from_chars(key.data()+2,key.data()+key.size(),id);
        if (parse.ec==std::errc{} && parse.ptr==key.data()+key.size() && id>max_workspace_slots &&
            bar.get_ws_class(id)=="active") return id;
    }
    return 0;
}

struct Selection {
    std::vector<int> slots;
    std::size_t base_count = 0;
};

inline Selection select(const BarData& bar,Options options,int capacity,int overlay_capacity=-1) {
    const int maximum=std::clamp(options.maximum,1,max_workspace_slots);
    const int shown=std::clamp(options.shown,1,maximum);
    capacity=std::clamp(capacity,0,maximum);
    if (!capacity) return {};
    overlay_capacity=std::clamp(overlay_capacity<0?capacity:overlay_capacity,capacity,maximum);
    const int active=active_id(bar);
    std::vector<int> base, hidden;
    int empty=0;
    for (int id=1; id<=maximum; ++id) {
        const auto cls=bar.get_ws_class(id);
        if (cls=="invisible") continue;
        const bool present=cls=="active" || cls=="occupied" || cls=="urgent";
        if (id==active || (options.automatic ? present : id<=shown)) {
            base.push_back(id);
        } else {
            if (options.automatic && cls=="empty" && !empty) empty=id;
            hidden.push_back(id);
        }
    }
    if (active>maximum) base.push_back(active);
    if (empty && base.size()<static_cast<std::size_t>(capacity)) {
        base.push_back(empty);
        std::erase(hidden,empty);
        std::ranges::sort(base);
    }
    if (base.size()>static_cast<std::size_t>(capacity)) {
        const auto pinned=std::ranges::find(base,active);
        const bool keep=pinned!=base.end() && pinned-base.begin()>=capacity;
        hidden.insert(hidden.end(),base.begin()+capacity,base.end());
        base.resize(capacity);
        if (keep) {
            hidden.push_back(base.back());
            base.back()=active;
            std::erase(hidden,active);
        }
        std::ranges::sort(hidden);
    }
    const auto base_count=base.size();
    for (int id:hidden) {
        if (base.size()>=static_cast<std::size_t>(overlay_capacity)) break;
        base.push_back(id);
    }
    return {std::move(base),base_count};
}

struct Tile {
    int id = 0;
    float offset = 0, extent = 0;
};
struct Layout {
    std::vector<Tile> tiles;
    float base_extent = 0, extent = 0;
};

inline float preferred_extent(const BarData& bar,Options options,float square,float active_scale=2.f) {
    const auto selected=select(bar,options,max_workspace_slots);
    if (!selected.base_count) return 0.f;
    float length=float(selected.base_count)*square+float(selected.base_count-1)*2.f;
    if (active_id(bar)) length+=square*(active_scale-1.f);
    return length;
}

// The trailing tiles unpack from zero extent into one shared clipped strip.
// Animate each active-axis extent with a stable workspace ID independent of
// hover; the same cumulative offsets slide rightwards and downwards.
inline Layout layout(const BarData& bar,Options options,bool hover,
                     float square,float room,float overlay_room,std::string_view key,float seconds,float active_scale=2.f) {
    constexpr float gap=2.f;
    room=std::max(0.f,room);
    overlay_room=std::max(room,overlay_room);
    if (room<1.f || square<1.f) return {};
    const int active=active_id(bar);
    // Keep an active tile clickable even in the last sliver that fits the bar.
    const float unit=std::min(square,room/(active?active_scale:1.f));
    const float active_extra=active?unit*(active_scale-1.f):0.f;
    const auto capacity=[&](float available) {
        return std::clamp(int((available+gap-active_extra+.005f)/(unit+gap)),1,max_workspace_slots);
    };
    const auto selected=select(bar,options,capacity(room),capacity(overlay_room));
    if (selected.slots.empty()) return {};
    const vw::AnimationOptions animation{.duration=seconds,.easing=vw::Easing::out_cubic};
    const std::string prefix(key);
    const float reveal=std::clamp(float(vw::animate(prefix+".reveal",
        hover && selected.slots.size()>selected.base_count?1.f:0.f,animation)),0.f,1.f);
    Layout out;
    float end=0.f;
    for (std::size_t n=0;n<selected.slots.size();++n) {
        const int id=selected.slots[n];
        const float stretch=std::clamp(float(vw::animate(prefix+"."+std::to_string(id),
            id==active?1.f:0.f,animation)),0.f,1.f);
        const float portion=n<selected.base_count?1.f:reveal;
        if (n) end+=gap*portion;
        const float width=unit*(1.f+(active_scale-1.f)*stretch)*portion;
        if (width>0.f) out.tiles.push_back({id,end,width});
        end+=width;
        if (n<selected.base_count) out.base_extent=std::min(end,room);
    }
    // Only the resting width is reserved in the bar's normal layout.
    // The independently clipped overlay may use the remaining rail.
    out.extent=std::min(end,overlay_room);
    if (active && std::getenv("JES_TEST_WS_GEOMETRY")) {
        for (const auto& tile : out.tiles) {
            if (tile.id==active) {
                std::cerr << "[jes-ws-geometry] " << key << ' ' << active << ' '
                          << unit << ' ' << tile.extent << '\n';
                break;
            }
        }
    }
    return out;
}

} // namespace JES::workspace_strip
