// jes_spacer.cpp
#include "jes_spacer.hpp"

namespace JES::spectralium {

vw::Widget Spacer(vw::Ui& ui, const SpacerProps& props) {
    return ui.rectangle({
        .width  = props.width,
        .height = props.height,
        .color  = {0.0f, 0.0f, 0.0f, 0.0f},
        .place  = props.place
    });
}

} // namespace JES::spectralium
