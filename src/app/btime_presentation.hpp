#pragma once

#include "btime/regional_ink.hpp"
#include "jes_lib/ui_state.hpp"
#include <memory>

namespace vw { class App; }
namespace JES { struct Wallpaper; struct WallAppearance; struct ThemeMotion; }

namespace JES::app {

class BtimePresentation {
public:
    void mount(vw::App& app, const JES::Wallpaper& wall, const JES::ThemeMotion& motion);
    bool tick();

private:
    JES::UiState memory;
    JES::btime::Ink ink;
    bool repaint = false, save = false;
    std::string restored;
    std::shared_ptr<const JES::WallAppearance> last_sample;
    std::array<JES::btime::Rect, 2> last_zones{};
    JES::btime::Palette last_palette{};
};

} // namespace JES::app
