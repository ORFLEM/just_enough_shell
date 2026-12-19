#pragma once

#include "jes_components.hpp"
#include "jes_lib/config_diagnostics.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace JES {

// An independent, click-through layer surface. It stays until the configuration
// is corrected, regardless of Plugin Center state or Do Not Disturb.
class ConfigNotice {
public:
    float height(const vw::Output& output, const ConfigDiagnostics& diagnostics) {
        const auto& issues = diagnostics.messages;
        if (issues.empty() && body_.empty()) return 0.f;
        if (!issues.empty()) {
            body_ = issues.front();
            if (issues.size() > 1) body_ += " (+" + std::to_string(issues.size() - 1) + ")";
        }
        const float full = full_height(output);
        if (full < 1.f || usable_width(output) < 1.f) return 0.f;
        const double animated = vw::animate("jes.config-notice." + output.name, issues.empty() ? 0.f : full,
            {.duration = .24 * std::max(0.f, theme.animations), .initial = 0.});
        // Map at least one pixel on the first frame; animate away on repair.
        return std::ceil(std::clamp(float(animated), issues.empty() ? 0.f : 1.f, full));
    }

    float osd_inset(const vw::Output& output, const ConfigDiagnostics& diagnostics) {
        const float visible = height(output, diagnostics);
        return visible > 0 ? visible + edge_gap() : 0.f;
    }

    void draw(vw::Ui& ui, const vw::Output& output, const ConfigDiagnostics& diagnostics) {
        const float visible = height(output, diagnostics);
        if (visible < 1.f) return;
        namespace S = spectralium;
        const int side = edge_gap();
        const float w = usable_width(output), h = full_height(output);
        const float pad = padding(), font = font_size();
        const float inset = std::min(pad * 2.f, w / 4.f);
        const float text_width = std::max(1.f, w - 2.f * inset);
        const float radius = std::clamp(theme.mainRad, 0.f, std::min(w, h) / 2.f);
        S::Rectangle(ui, {.color = "bg2", .width = w, .height = h, .radius = radius, .depth = 0});
        const auto stripe = S::Rectangle(ui, {.color = "dangerBg",
            .width = std::min(3.f, w), .height = h, .radius = 0.f, .depth = 0});
        ui.clip(stripe, {.width = w, .height = h, .radius = radius});
        S::Text(ui, {.text = "JES config needs attention", .place = {.x = inset, .y = pad},
            .size = font, .bold = true, .width = text_width, .max_lines = 1});
        S::Text(ui, {.text = body_, .place = {.x = inset, .y = pad + font * 1.4f},
            .size = font, .width = text_width, .max_lines = 2});
        S::Text(ui, {.text = "jes-cli getLog  |  jes-cli configRef  |  jes-cli configRef plugins",
            .place = {.x = inset, .y = pad + font * 4.f},
            .size = font - 2.f, .width = text_width, .max_lines = 1});
        ui.surface({.width = 0, .height = visible,
            .anchor = vw::anchor::bottom | vw::anchor::left | vw::anchor::right,
            .layer = vw::Layer::overlay, .margin = {0, side, bottom_margin(), side}, .exclusive_zone = -1,
            .surface_namespace = "jes-config-notice", .output = output.name,
            .input_regions = std::vector<std::array<std::int32_t, 4>>{}});
    }

private:
    std::string body_;

    static float font_size() { return std::clamp(theme.fontSize, 11.f, 19.f); }
    static float padding() { return std::clamp(theme.margins, 4.f, 12.f); }
    static int edge_gap() { return int(std::ceil(std::max(0.f, theme.wtw))); }
    static float usable_width(const vw::Output& output) {
        return float(output.width) - 2.f * edge_gap();
    }
    static int bottom_margin() {
        return edge_gap() + (theme.barOnTop ? 0 : static_cast<int>(std::ceil(theme.panelHeight())));
    }
    static float full_height(const vw::Output& output) {
        return std::min(std::ceil(5.5f * font_size() + 2.f * padding()),
            float(output.height) - bottom_margin());
    }
};

} // namespace JES
