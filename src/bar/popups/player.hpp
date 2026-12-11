#pragma once

namespace JES {

struct PlayerState {
    bool open = false;
    bool show_image = false;

    void toggle() noexcept;
    void toggle_image() noexcept;
};

} // namespace JES
