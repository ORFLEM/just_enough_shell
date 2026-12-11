#include "CoreAura/overlay.hpp"
#include "jes_theme.hpp"
#include "utils/utils.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>

namespace JES {
namespace {
using Clock = std::chrono::steady_clock;

float flash_alpha(Clock::time_point started, Clock::time_point now, int count, float delay) {
    const auto elapsed = std::chrono::duration<float>(now - started).count() - delay;
    if (elapsed < 0 || elapsed >= count * .3f) return 0.f;
    const auto phase = std::fmod(elapsed, .3f) / .15f;
    const float t = phase <= 1 ? phase : 2 - phase;
    return t * (2 - t);
}
}

CoreAuraOverlay::CoreAuraOverlay(int update_fd, std::string backend, std::string border_shader)
    : update_fd_(update_fd), border_shader_(std::move(border_shader)) {
    const auto quoted = "'" + backend + "'";
    listener_ = spawn_stream(quoted + " subscribe", [this](const std::string& line) { event(line); });
    initial_ = spawn_stream(quoted + " resources", [this](const std::string& line) {
        const auto data = nlohmann::json::parse(line, nullptr, false);
        if (!data.is_object()) return;
        {
            std::lock_guard lock(mutex_);
            overload_ = data.value("cpu", "") == "overload" || data.value("gpu", "") == "overload";
        }
        wake_ui(update_fd_);
    });
}

CoreAuraOverlay::~CoreAuraOverlay() { stop(); }

void CoreAuraOverlay::stop() {
    listener_.request_stop();
    initial_.request_stop();
    if (listener_.joinable()) listener_.join();
    if (initial_.joinable()) initial_.join();
}

void CoreAuraOverlay::test_flash() {
    {
        std::lock_guard lock(mutex_);
        flash_ = Clock::now();
        flashes_ = 3;
    }
    wake_ui(update_fd_);
}

void CoreAuraOverlay::event(const std::string& line) {
    const auto data = nlohmann::json::parse(line, nullptr, false);
    if (!data.is_object()) return;
    const auto signal = data.value("signal", "");
    const auto body = data.value("body", nlohmann::json::array());
    if (!body.is_array()) return;
    {
        std::lock_guard lock(mutex_);
        if (signal == "KernelError") {
            flash_ = Clock::now();
            flashes_ = 3;
        } else if (signal == "ServiceStateChanged" && body.size() > 1 && body[1] == "failed") {
            flash_ = Clock::now();
            flashes_ = 2;
        } else if (signal == "ResourceStatusChanged" && !body.empty() && body[0].is_object()) {
            overload_ = body[0].value("cpu", "") == "overload" || body[0].value("gpu", "") == "overload";
        } else return;
    }
    wake_ui(update_fd_);
}

void CoreAuraOverlay::draw(vw::Ui& ui, const vw::Output& output, bool errors, bool resources) {
    if (!output.width || !output.height) return;
    Clock::time_point started;
    int count;
    bool overloaded;
    {
        std::lock_guard lock(mutex_);
        started = flash_;
        count = flashes_;
        overloaded = overload_;
    }
    const auto now = Clock::now();
    const float outer = errors ? 1.f : flash_alpha(started, now, count, 0);
    const float inner = errors ? 1.f : flash_alpha(started, now, count, .25f);
    const bool flashing = count && now - started < std::chrono::milliseconds(count * 300 + 250);
    if (flashing) vw::request_animation_continuation();
    const float bars = vw::animate("coreaura.bars." + output.name, resources || overloaded ? 1 : 0,
        {.duration = .2, .easing = vw::Easing::in_out_cubic});
    const float margin = std::max(0.f, theme.wtw - 4);
    const float width = output.width, height = output.height;
    const auto border = [&](float inset, float radius, float opacity) {
        if (opacity <= 0 || border_shader_.empty() || width <= 2 * inset || height <= 2 * inset) return;
        auto color = theme.base09;
        color[3] = opacity;
        ui.rectangle({.width = width - 2 * inset, .height = height - 2 * inset,
            .radius = std::max(0.f, radius), .color = color, .shader = border_shader_, .place = {inset, inset}});
    };
    border(margin, theme.mainRad + 4, outer);
    border(margin + 8, theme.mainRad - 4, inner);
    if (bars > .001f) {
        auto color = theme.base10;
        color[3] = bars;
        const float bar_height = (height - 2 * margin) * 2 / 3;
        ui.rectangle({.width=4,.height=bar_height,.radius=2,.color=color,
            .place={margin, (height - bar_height) / 2}});
        ui.rectangle({.width=4,.height=bar_height,.radius=2,.color=color,
            .place={width - margin - 4, (height - bar_height) / 2}});
    }
    if (ui.scene().rectangles.empty()) {
        if (!flashing && !overloaded && !resources) return;
        ui.rectangle({.width = 1, .height = 1, .color = vw::rgba(0)});
    }
    ui.surface({.width=0,.height=0,.anchor=vw::anchor::top|vw::anchor::bottom|vw::anchor::left|vw::anchor::right,
        .layer=vw::Layer::overlay,.exclusive_zone=-1,.surface_namespace="CoreAura",
        .output=output.name,.input_regions=std::vector<std::array<std::int32_t,4>>{}});
}
}
