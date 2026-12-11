#pragma once
#include <vw/vw.hpp>
#include <vw/facet.hpp>
#include <string>

namespace JES::spectralium {

float slideRadius(float radius, float clearance, float gap);

struct ClipProps {
    std::string id;
    float depth  = -1.0f;   // -1 → default_depth (1), поддержка .2
    float radius = -1.0f;   // -1 → theme.rad(depth)
    float width  = 100.0f;
    float height = 100.0f;
    vw::Placement place{};
};

vw::Widget Clip(vw::Ui& ui, const ClipProps& props, const facet::Children& children);

} // namespace JES::spectralium
