#include "player.hpp"

namespace JES {

void PlayerState::toggle() noexcept {
    open = !open;
}

void PlayerState::toggle_image() noexcept {
    show_image = !show_image;
}

} // namespace JES
