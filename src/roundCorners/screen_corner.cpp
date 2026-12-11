#include "roundCorners/screen_corner.hpp"
#include "roundCorners/screen_corner_mask.hpp"
#include "jes_theme.hpp"

namespace JES {

void draw_screen_corner(vw::Ui& ui, const vw::Output& output, std::uint32_t anchor) {
    const auto size = screen_corner_extent(theme.mainRad, theme.wtw, output.width, output.height);
    if (!size) return;
    put_screen_corner_mask(ui, output.name, 0, 0, size, output.scale,
        (anchor & vw::anchor::left) != 0, (anchor & vw::anchor::top) != 0);
    ui.surface({.width = float(size), .height = float(size), .anchor = anchor, .layer = vw::Layer::overlay,
        .exclusive_zone = -1, .surface_namespace = "screen-corner", .output = output.name,
        .input_regions = std::vector<std::array<std::int32_t, 4>>{}, .refresh_interval = 3600});
}
}
