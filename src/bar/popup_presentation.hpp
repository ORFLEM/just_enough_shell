#pragma once

#include "bar/presentation.hpp"
#include "bar/popups/bridge_motion.hpp"
#include "bar/popups/popup_handoff.hpp"
#include "bar/popups/weather.hpp"
#include "dycon/motion.hpp"
#include "launch/launcher.hpp"

namespace JES::app {

// Owns animation and styling state for popups mounted for this daemon run.
class PopupPresentation {
public:
    void mount(vw::App& app, AppActions& actions, AppState& state,
               const AppConfig& current_cfg, BarPresentation& rails,
               JES::LauncherState& launcher, JES::LauncherActions& launcher_actions,
               JES::VarsRuntime& vars_rt, JES::BarRuntime& bar_rt,
               const std::function<UiSnapshot()>& make_snapshot);

private:
    JES::PopupHandoff::Frame sample_right_popup(
        const AppState& state, const AppActions& actions, const BarPresentation& rails);
    JES::PopupHandoff right_popup_handoff;
    std::string player_art_path;
    std::filesystem::file_time_type player_art_mtime{};
    float player_art_ratio = 1.f;
    JES::spectralium::ButtonFrame::States player_buttons, launcher_buttons;
    std::filesystem::path bridge_shader;
    bool has_bridge_shader = false;
    JES::dycon::Motion weather_glyph_motion, forecast_glyph_motion;
    JES::WeatherHeadlineFit weather_headline;
    nlohmann::json weather_model_source;
    bool weather_model_ready=false;
    JES::BridgeLayout current_bridge_layout{};
    JES::BridgeFrame bridge_from, bridge_to, bridge_frame;
    std::array<bool, 2> bridge_open{};
    SteadyClock::time_point bridge_started{};
    float bridge_duration = 0;
    JES::spectralium::ButtonFrame::States minimap_buttons;
    JES::spectralium::ButtonFrame::States lock_preview_buttons;
    JES::spectralium::ButtonFrame::States popup_buttons;
    JES::spectralium::ButtonFrame::States calendar_buttons, power_buttons;
    JES::spectralium::ButtonFrame::States wallpaper_buttons;
};

} // namespace JES::app
