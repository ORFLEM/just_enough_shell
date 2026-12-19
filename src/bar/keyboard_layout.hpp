#pragma once
#include <string>
#include <string_view>

namespace JES::keyboard_layout {
// Accept an XKB layout ID (and optional variant), its registered description,
// or a compositor's existing short label. Unknown labels are kept verbatim.
std::string display(std::string_view raw, std::string_view variant = {});
}
