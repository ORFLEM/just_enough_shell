#include "jes_clip.hpp"
#include "rounded_geometry.hpp"
#include "jes_components.hpp"
#include "jes_theme.hpp"
#include <vector>

namespace JES::spectralium {

float slideRadius(float radius, float clearance, float gap) {
    if (gap <= 0) return 0.f;
    const float t = std::clamp(clearance / gap, 0.f, 1.f);
    return radius * t * t * (3.f - 2.f * t);
}

vw::Widget Clip(vw::Ui& ui, const ClipProps& props, const facet::Children& children) {
    const float radius = rounded_geometry::fit_radius(resolve_radius(props.radius, props.depth, 1),
        props.width, props.height);
    const vw::Placement final_place = resolve_place(props.place, props.depth, true);

    auto frame = ui.rectangle({
        .width  = props.width,
        .height = props.height,
        .radius = radius,
        .color  = {0.0f, 0.0f, 0.0f, 0.0f},
        .place  = final_place
    });

    const float px = final_place.x.value_or(0.0f);
    const float py = final_place.y.value_or(0.0f);
    for (const vw::Widget& child : children(ui)) {
        if (px != 0.0f || py != 0.0f) {
            ui.move(child, px, py);
        }
    }

    frame.end = ui.scene().rectangles.size();
    const auto& box = ui.scene().rectangles[frame.begin];
    ui.clip(frame, {.x = box.x, .y = box.y,
                    .width = props.width, .height = props.height, .radius = radius});
    return frame;
}

} // namespace JES::spectralium
