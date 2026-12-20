#pragma once

#include "app/config.hpp"
#include "bar/adaptive_bar.hpp"
#include "bar/relocation.hpp"
#include "bar/vertical_bar.hpp"
#include "bar/snapshot.hpp"
#include "utils/utils.hpp"
#include <functional>

namespace JES::app {

struct AppActions;
using SteadyClock = std::chrono::steady_clock;

struct CornerPulse {
    int update_fd=-1;
    bool attached=false;
    SteadyClock::time_point detached{};
    void observe(float clearance,float visible,float gap) {
        const bool touches=JES::adaptive_bar::touches_bar(clearance,visible,gap);
        if(attached==touches)return;
        attached=touches;
        if(!attached)detached=SteadyClock::now();
        if(JES::theme.animations>0.f) {
            // A popup can repaint without repainting the bar beneath it.
            JES::wake_ui(update_fd);
            vw::request_animation_continuation();
        }
    }
    float sample(SteadyClock::time_point now) const {
        if(JES::theme.animations<=0.f)return 0.f;
        const double elapsed=std::chrono::duration<double>(now-detached).count();
        const auto flat=attached?1.f:JES::adaptive_bar::restore_corner(elapsed,.08*JES::theme.animations);
        if(flat>0.f&&!attached)vw::request_animation_continuation();
        return flat;
    }
};
// Owns rail draw state shared with docked popups. Outlives all mounted callbacks.
class BarPresentation {
public:
    BarPresentation(const AppConfig& cfg, const JES::bar_relocation::Motion& motion)
        : current_cfg(cfg), bar_relocation(motion) {}

    void mount(vw::App& app, AppActions& actions, AppState& state,
               const std::function<UiSnapshot()>& make_snapshot);
    void prime_spectrum(const AppState& state) { last_spectrum = state.cava_data.bars.load(); }
    bool update_spectrum(const AppState& state);
    void reload_plugins() { bar_carousel.reload(); }
    bool refresh_plugin_bar() { return bar_carousel.refresh_live(); }
    bool tick_plugin_popup() { return popup_visible()&&bar_carousel.tick_popup(); }

    bool side_bar() const;
    bool right_bar() const;
    bool popup_visible() const;
    std::uint32_t bar_edge() const;
    std::uint32_t side_anchor() const;
    vw::Margin side_margin(int top, int bottom, int aside) const;
    float side_clearance(float width, float progress) const;
    float side_slide(float width, float progress) const;
    float side_radius(float width, float progress) const;
    static void popup_input(std::vector<std::array<std::int32_t, 4>>& regions,
                            float x, float y, float w, float h, float sw, float sh);
    int popup_side_margin(std::string key, const vw::Output& output,
                          float extent, JES::vertical_bar::Dock dock) const;
    int popup_dock_margin(std::string key, const vw::Output& output,
                          float popup_width, float internal_gap, float clearance=0.f) const;
    vw::Clip lower_left_bounds(const vw::Output& output, float sw, float bottom,
                               float extent, std::string key, bool avoid_side) const;

    JES::bar_window::Hover window_hover;
    CornerPulse wall_corner, player_corner, panel_corner, map_corner, jwindow_corner;

private:
    float rail_cut_target() const;
    const AppConfig& current_cfg;
    const JES::bar_relocation::Motion& bar_relocation;
    SteadyClock::time_point cava_active_until{};
    decltype(std::declval<JES::CavaData>().bars.load()) last_spectrum;
    std::string painted_bar_output;
    float painted_bar_width = 0.f;
    float painted_rail_length = 0.f;
    JES::adaptive_bar::Carousel bar_carousel;
    JES::spectralium::ButtonFrame::States plugin_popup_buttons;
    JES::CenterPlugins sandbox_popup_renderer;
    // Keep only the last painted data, never its input handlers, for close.
    std::optional<JES::adaptive_bar::Carousel::Popup> painted_plugin_popup;
    std::string painted_popup_output;
    std::array<JES::spectralium::ButtonFrame::States, 4> rail_buttons;
    std::array<JES::bar_power::SettingsSpin, 2> settings_spins;
};

} // namespace JES::app
