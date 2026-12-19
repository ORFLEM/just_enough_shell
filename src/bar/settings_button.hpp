#pragma once

#include "dycon/widget.hpp"
#include "jes_components.hpp"

namespace JES::bar_power {

using SettingsSpin = dycon::GearSpin;

struct SettingsButtonProps {
    std::string id;
    vw::Placement place{};
    float width = 0.f, height = 0.f;
    SettingsSpin* spin = nullptr;
    std::function<void()> on_click;
};

inline vw::Widget SettingsButton(vw::Ui& ui, const SettingsButtonProps& p) {
    namespace S = spectralium;
    const auto visual = p.spin->visual();
    const float size = std::min({p.width, p.height, 15.f});
    const facet::Children gear([&](vw::Ui& u) {
        return std::vector<vw::Widget>{dycon::draw(u, visual,
            size, S::text_color("accent"), {.x = (p.width - size) * .5f, .y = (p.height - size) * .5f})};
    }, ui);
    return S::Button(ui, {.id = p.id, .variant = "power-morph", .place = p.place,
        .depth = 1, .width = p.width, .height = p.height,
        .on_click = p.on_click,
        .on_hover = [spin=p.spin](bool inside) { spin->hover(inside); }}, gear);
}

} // namespace JES::bar_power
