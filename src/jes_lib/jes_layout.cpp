#include "jes_layout.hpp"

namespace JES::spectralium {
namespace {
vw::LayoutProps layout(const RowProps& props) {
    auto align = vw::Align::center;
    if (props.align == "start" || props.align == "left" || props.align == "top") align = vw::Align::start;
    if (props.align == "end" || props.align == "right" || props.align == "bottom") align = vw::Align::end;
    return {.gap = props.spacing < 0.f ? theme.spacing : props.spacing,
        .width = props.width, .height = props.height, .align = align, .place = props.place};
}

vw::Widget place_group(vw::Ui& ui, vw::Widget group, const RowProps& props) {
    if (props.right_edge)
        ui.move(group, *props.right_edge - group.width - props.place.x.value_or(0.f), 0);
    return group;
}
}

vw::Widget Row(vw::Ui& ui, const RowProps& props, const facet::Children& children) {
    const auto kids = children(ui);
    return place_group(ui, facet::row(ui, kids, layout(props)), props);
}

vw::Widget Column(vw::Ui& ui, const ColumnProps& props, const facet::Children& children) {
    const auto kids = children(ui);
    return place_group(ui, facet::column(ui, kids, layout(props)), props);
}

}
