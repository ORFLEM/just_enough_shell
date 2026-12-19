#include "dycon/widget.hpp"
#include "jes_components.hpp"

namespace JES::spectralium {

vw::Widget DyconIcon(vw::Ui& ui, const DyconIconProps& props) {
    const auto icon=[](float v) {
        return v>=0.f && v<static_cast<int>(dycon::Glyph::count)
            ? static_cast<dycon::Glyph>(static_cast<int>(v)) : dycon::Glyph::unknown;
    };
    const auto target=icon(props.kind);
    const auto from=props.previous<0.f?target:icon(props.previous);
    auto visual=dycon::Visual{.from=from,.to=target,.mix=props.progress};
    if(props.currentWeather) visual=dycon::current_weather_visual(target);
    else if(props.transport) visual=dycon::transport_visual(props.active);
    else if(!props.clockTime.empty()) visual=dycon::clock_visual(props.showCalendar,props.clockTime);
    else if(dycon::is_volume(target) && !props.volumeSlot.empty() && props.previous<0.f)
        visual=dycon::volume_visual(props.volumeSlot,target);
    else if(target==dycon::Glyph::power && !props.hoverButton.empty())
        visual=dycon::power_visual(props.hoverButton,button_hover_amount(props.hoverButton),props.powerCharging);
    else if(dycon::power_menu_glyph(target) && !props.menuSlot.empty())
        visual=dycon::menu_visual(target,props.menuSlot,props.active);
    else if(!props.toggleSlot.empty()) visual=dycon::toggle_visual(props.toggleSlot,from,target,props.active);
    return dycon::draw(ui,visual,
        std::clamp(props.size,1.f,dycon::power_menu_glyph(target)?250.f:112.f),
        text_color(props.color),props.place,props.animateWeather);
}
} // namespace JES::spectralium
