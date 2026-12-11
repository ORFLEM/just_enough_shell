#include "jes_divider.hpp"
#include "jes_theme.hpp"

namespace JES::spectralium {

vw::Widget Divider(vw::Ui& ui, const DividerProps& props) {
    vw::Color c = JES::theme.font;
    c[3] = 0.15f;

    const float w = props.vertical ? 1.0f : props.length;
    const float h = props.vertical ? props.length : 1.0f;

    return ui.rectangle({
        .width  = w, .height = h, .radius = 0.0f,
        .color  = c, .place = props.place
    });
}

} // namespace JES::spectralium
