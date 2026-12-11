#include "jes_slider.hpp"
#include "jes_components.hpp"
#include "jes_theme.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace JES::spectralium {

vw::Widget Slider(vw::Ui& ui, const SliderProps& props) {
    const float height = 16.0f;
    const float inner = std::clamp(JES::theme.margins, 0.f, height * .5f);
    const float value = std::isfinite(props.value) ? std::clamp(props.value, 0.f, 100.f) : 0.f;

    const float d      = (props.depth >= 0.0f) ? props.depth : 1.0f;
    const float r_bg   = resolve_radius(props.radius, d, 1);
    const float r_fill = JES::theme.rad(d + 1.0f, 2);
    const bool  sub    = is_sub_depth(d, 1);
    const vw::Placement final_place = resolve_place(props.place, props.depth, sub);

    auto bg = ui.rectangle({
        .width  = props.width, .height = height,
        .radius = r_bg,
        .color  = JES::theme.bg2
    });

    const float reserve_icon    = props.icon.empty() ? 0.0f : 20.0f;
    const float reserve_percent = props.show_percent ? 30.0f : 0.0f;
    const float avail  = std::max(0.0f, props.width - inner * 2.0f - reserve_icon - reserve_percent);
    const float fill_w = value / 100.f * avail;

    auto fill = ui.rectangle({
        .width  = fill_w, .height = height - inner * 2.0f,
        .radius = r_fill,
        .color  = JES::theme.accent,
        .place  = { inner + reserve_icon, inner }
    });

    std::vector<vw::Widget> items = { bg, fill };

    if (!props.icon.empty()) {
        items.push_back(ui.text({
            .text = props.icon, .font = JES::theme.iconFamily,
            .size = JES::theme.fs("body"), .color = JES::theme.accent, .place = {inner, 0.f}
        }));
    }

    if (props.show_percent) {
        items.push_back(Text(ui, {
            .text = std::to_string(static_cast<int>(std::round(value))) + "%",
            .place = {std::max(0.f, props.width - reserve_percent - inner), 0.f},
            .color = "accent", .role = "caption",
            .width = reserve_percent, .max_lines = 1, .align = "end"
        }));
    }

    if (props.interactive && !props.read_only && props.on_value_changed && avail > 0) {
        const auto apply = [changed = props.on_value_changed, value](float delta) {
            changed(std::clamp(value + delta, 0.f, 100.f));
        };
        items.push_back(ui.hit_area({
            .width = props.width, .height = height,
            .input = {
                .on_drag = [apply, avail](const vw::DragEvent& event) {
                    apply(static_cast<float>(event.dx) * 100.f / avail);
                },
                .on_scroll = [apply](const vw::ScrollEvent& event) {
                    if (event.delta != 0) apply(event.delta < 0 ? 5.f : -5.f);
                }
            }
        }));
    }

    return ui.stack(items, { .width = props.width, .height = height, .place = final_place });
}

} // namespace JES::spectralium
