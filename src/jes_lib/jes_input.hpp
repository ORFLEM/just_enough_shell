#pragma once
#include <vw/vw.hpp>
#include <string>
#include <functional>
#include <cstddef>

namespace JES::spectralium {

struct InputProps {
    std::string id;
    std::string text;
    std::string placeholder;
    float width  = 200.0f;
    float height = -1.0f;
    float radius = -1.0f;
    float depth  = -1.0f;
    bool  flat   = false;
    bool autofocus = false;
    bool password = false;
    bool multiline = false;
    std::size_t max_length = 4096;
    vw::Placement place{};
    std::function<void(const std::string&)> on_text_changed = nullptr;
    std::function<void(const std::string&)> on_submit = nullptr;
};

vw::Widget Input(vw::Ui& ui, const InputProps& props);

} // namespace JES::spectralium
