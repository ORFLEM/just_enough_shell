#include "bar/snapshot.hpp"
#include "app/config.hpp"
#include <ctime>

namespace JES::app {

namespace {

std::string format_date(const std::tm& time, std::string_view pattern) {
    constexpr std::array<std::pair<std::string_view, std::string_view>, 10> tokens{{
        std::pair<std::string_view, std::string_view>{"yyyy", "%Y"},
        {"yy", "%y"}, {"dddd", "%A"}, {"ddd", "%a"}, {"dd", "%d"}, {"d", "%-d"},
        {"MMMM", "%B"}, {"MMM", "%b"}, {"MM", "%m"}, {"M", "%-m"}
    }};
    if (pattern.empty()) pattern = "dd.MM.yyyy";
    std::string format;
    bool literal = false;
    while (!pattern.empty()) {
        if (pattern.starts_with("''")) {
            format += '\'';
            pattern.remove_prefix(2);
            continue;
        }
        if (pattern.front() == '\'') {
            literal = !literal;
            pattern.remove_prefix(1);
            continue;
        }
        const auto token = std::find_if(tokens.begin(), tokens.end(), [&](const auto& entry) {
            return !literal && pattern.starts_with(entry.first);
        });
        if (token != tokens.end()) {
            format += token->second;
            pattern.remove_prefix(token->first.size());
        } else {
            if (pattern.front() == '%') format += '%';
            format += pattern.front();
            pattern.remove_prefix(1);
        }
    }
    char buffer[256]{};
    std::strftime(buffer, sizeof(buffer), format.c_str(), &time);
    return buffer;
}

} // namespace

UiSnapshot snapshot_bar(AppState& state, JES::VarsRuntime& vars_rt, JES::BarRuntime& bar_rt,
                        const AppConfig& current_cfg, JES::CoreAuraOverlay& core_aura) {
    UiSnapshot snapshot;

    {
        std::lock_guard l(vars_rt.mtx);
        snapshot.vars = state.vars;
    }
    const int battery_percent = core_aura.battery_percent();
    snapshot.vars.lbat = {{"its_laptop", battery_percent >= 0},
                          {"capacity", std::max(0, battery_percent)}};

    {
        std::lock_guard l(bar_rt.mtx);

        snapshot.bar.workspacesData = state.bar.workspacesData;
        snapshot.bar.activeWindow   = state.bar.activeWindow;
        snapshot.bar.kbLayout       = state.bar.kbLayout;

        if (!current_cfg.disableCava) snapshot.bar.cava_bars = *state.cava_data.get_bars();

        snapshot.bar.user_avatar    = state.bar.user_avatar;
        snapshot.bar.username       = state.bar.username;
        snapshot.bar.wm_type        = state.bar.wm_type;

        auto now = std::time(nullptr);
        auto tm = *std::localtime(&now);

        char time_buf[16];
        std::strftime(time_buf, sizeof(time_buf), "%H:%M:%S", &tm);

        state.current_time = time_buf;
        state.current_date = format_date(tm, JES::theme.dateFormat);
    }

    snapshot.bar.cameraData = bar_rt.rt_cameraData.load();
    snapshot.bar.cameraStr  = bar_rt.rt_cameraStr.load();

    snapshot.clicks       = state.clicks;
    snapshot.workspace_hover = state.workspace_hover;
    snapshot.workspace_options = current_cfg.workspaces;
    snapshot.show_date = state.show_date;
    snapshot.jwindow_button = current_cfg.jwindow_button;
    snapshot.wallpaper_button = !current_cfg.custom_wallpaper_engine;
    snapshot.nano_player = current_cfg.nanoPlayer;
    snapshot.nano_player_size = current_cfg.nanoPlrSize;
    snapshot.show_cava = !current_cfg.disableCava;
    snapshot.player       = state.player;
    snapshot.current_time = state.current_time;
    snapshot.current_date = state.current_date;

    return snapshot;
}

} // namespace JES::app
