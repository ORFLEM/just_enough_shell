#pragma once
#include <vw/vw.hpp>
#include <string>

namespace JES::spectralium {

struct DividerProps {
    std::string id;
    bool  vertical = false;
    float length   = 100.0f;
    vw::Placement place{};
};

vw::Widget Divider(vw::Ui& ui, const DividerProps& props);

} // namespace JES::spectralium
