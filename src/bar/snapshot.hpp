#pragma once

#include "app/state.hpp"
#include "CoreAura/overlay.hpp"
#include "bar/workspace_strip.hpp"
#include "jes_lib/jes_theme.hpp"

namespace JES::app {

struct AppConfig;

struct UiSnapshot {
    JES::VarsData vars;
    JES::BarData bar;
    std::string active_window_name, active_window_icon;
    int clicks = 0;
    bool workspace_hover = false;
    JES::workspace_strip::Options workspace_options;

    JES::workspace_strip::Layout horizontal_workspaces(float square,float room,float overlay_room) const {
        if (bar.wm_type != "workspaces") return {};
        return JES::workspace_strip::layout(bar,workspace_options,workspace_hover,square,
            room,overlay_room,"jes.hbar.ws",.2f*JES::theme.animations);
    }
    float preferred_workspace_extent(float square) const {
        return bar.wm_type=="workspaces"
            ? JES::workspace_strip::preferred_extent(bar,workspace_options,square) : 0.f;
    }
    std::string short_clock() const { return current_time.substr(0,5); }
    struct CavaBand {
        float width = 0.f, band_width = 0.f;
        std::vector<float> bands;
    };

    CavaBand horizontal_cava(float room, float height) const {
        constexpr float gap=2.f, pad=4.f, max_pitch=12.f, min_pitch=4.f;
        constexpr std::size_t min_bands=5;
        if (!show_cava || height < 1.f || room < pad+min_bands*min_pitch-gap ||
            bar.cava_bars.size() < min_bands) return {};
        const float available=std::min(room-pad, max_pitch*float(bar.cava_bars.size())-gap);
        const auto count=std::min(bar.cava_bars.size(),std::size_t((available+gap)/min_pitch));
        if (count < min_bands) return {};
        CavaBand out{.width=available,.band_width=(available+gap)/float(count)-gap};
        out.bands.reserve(count);
        for (std::size_t i=0;i<count;++i) {
            const auto first=bar.cava_bars.begin()+i*bar.cava_bars.size()/count;
            const auto last=bar.cava_bars.begin()+(i+1)*bar.cava_bars.size()/count;
            out.bands.push_back(std::clamp(*std::max_element(first,last),1.f,height));
        }
        return out;
    }
    bool show_date = false;
    bool jwindow_button = false;
    bool wallpaper_button = true;
    bool nano_player = false;
    float nano_player_size = 200;
    bool show_cava = true;
    JES::PlayerState player;
    std::string current_time;
    std::string current_date;
};

UiSnapshot snapshot_bar(AppState& state, JES::VarsRuntime& vars_rt, JES::BarRuntime& bar_rt,
                        const AppConfig& current_cfg, JES::CoreAuraOverlay& core_aura);

} // namespace JES::app
