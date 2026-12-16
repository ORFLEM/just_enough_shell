#pragma once
#include "jes_theme.hpp"
#include <toml++/toml.hpp>

namespace JES {
inline void apply_font_settings(Theme& theme,const toml::table& settings) {
    theme.fontFamily=settings["fontFamily"].value_or(theme.fontFamily);
    theme.iconFamily=settings["iconFamily"].value_or(theme.fontFamily);
}
}
