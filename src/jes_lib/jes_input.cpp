#include "jes_input.hpp"
#include "jes_components.hpp"
#include "jes_theme.hpp"
namespace JES::spectralium {
vw::Widget Input(vw::Ui& ui, const InputProps& p) {
    auto dark_placeholder = JES::theme.font;
    dark_placeholder[3] *= .5f;
    const auto placeholder = JES::mix(dark_placeholder, JES::theme.base05, JES::theme.light_strength);
    auto selection = JES::theme.accent; selection[3] *= .25f;
    return ui.text_field({
        .id = p.id, .value = p.text, .placeholder = p.placeholder,
        .width = p.width, .height = p.height > 0 ? p.height : JES::theme.fs("body") + JES::theme.margins * 4,
        .radius = resolve_radius(p.radius,p.depth,1), .border_width = 0,
        .padding = JES::theme.margins * 2,
        .color = p.flat ? vw::Color{0,0,0,0} : JES::theme.bg2,
        .focus_color = JES::theme.accent, .text_color = JES::theme.font,
        .placeholder_color = placeholder, .caret_color = JES::theme.accent,
        .selection_color = selection, .font = JES::theme.fontFamily,
        .size = JES::theme.fs("body"), .password = p.password,
        .autofocus = p.autofocus, .multiline = p.multiline, .max_length = p.max_length,
        .on_change = p.on_text_changed, .on_submit = p.on_submit,
        .place = resolve_place(p.place,p.depth,is_sub_depth(p.depth,1))
    });
}
}
