#include "jes_bundled_fonts.hpp"

#include <filesystem>
#include <fontconfig/fontconfig.h>
#include <iostream>

namespace JES {

void register_bundled_fonts() {
    namespace fs = std::filesystem;
    std::error_code ec;
    const auto exe = fs::read_symlink("/proc/self/exe", ec);
    if (ec) return;

    const auto bin = exe.parent_path();
    // Prefer installed resources (including Nix wrappers); support the build tree too.
    for (const auto& dir : {bin / JES_INSTALLED_FONTS, bin / "share/my-widget/fonts"}) {
        if (!fs::is_directory(dir, ec)) continue;
        if (auto* cfg = FcConfigGetCurrent(); cfg &&
            FcConfigAppFontAddDir(cfg, reinterpret_cast<const FcChar8*>(dir.c_str()))) {
            return;
        }
    }
    std::cerr << "jes: could not register bundled fonts; using system fonts only\n";
}

}
