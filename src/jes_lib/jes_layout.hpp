#pragma once
#include <vw/vw.hpp>
#include <vw/facet.hpp>
#include "jes_theme.hpp"
#include <optional>
#include <string>

namespace JES::spectralium {

struct RowProps {
    std::string id;
    float spacing = -1.0f;
    std::optional<float> width, height;
    std::string align = "center";
    std::optional<float> right_edge;
    vw::Placement place{};
};

using ColumnProps = RowProps;

vw::Widget Row(vw::Ui& ui, const RowProps& props, const facet::Children& children);
vw::Widget Column(vw::Ui& ui, const ColumnProps& props, const facet::Children& children);

} // namespace JES::spectralium
