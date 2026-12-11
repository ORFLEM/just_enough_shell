#pragma once
#include <vw/vw.hpp>
#include <string>

namespace JES::spectralium {

struct SpacerProps {
    std::string id;
    float width  = 0.0f;
    float height = 0.0f;
    vw::Placement place{};
};

vw::Widget Spacer(vw::Ui& ui, const SpacerProps& props);

} // namespace JES::spectralium
