#pragma once
#include <array>
#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace JES {
inline std::string desktop_icon_key(std::string id) {
    std::ranges::transform(id,id.begin(),[](unsigned char ch){return std::tolower(ch);});
    if(id.ends_with(".desktop")) id.resize(id.size()-8);
    return id;
}

template<class App>
inline bool matches_desktop_icon_key(const App& app,std::string_view key) {
    return desktop_icon_key(app.id)==key ||
        (!app.startup_wm_class.empty() && desktop_icon_key(app.startup_wm_class)==key);
}

// Prefer a specific application role over broad desktop categories such as AudioVideo.
inline std::string_view launcher_icon_token(std::string id, const std::vector<std::string>& values) {
    id=desktop_icon_key(std::move(id));
    using Mapping = std::pair<std::string_view, std::string_view>;
    static constexpr std::array known{
        Mapping{"firefox", "globe"}, Mapping{"org.mozilla.firefox", "globe"},
        Mapping{"chromium-browser","globe"}, Mapping{"chromium","globe"}, Mapping{"org.chromium.chromium","globe"},
        Mapping{"foot","terminal"}, Mapping{"footclient","terminal"}, Mapping{"org.codeberg.dnkl.foot","terminal"},
        Mapping{"org.kde.dolphin","folders"}, Mapping{"thunar","folders"}, Mapping{"org.gnome.nautilus","folders"},
        Mapping{"org.kde.kdenlive","clapperboard"}, Mapping{"org.blender.blender","palette"}, Mapping{"blender","palette"},
        Mapping{"io.github.qalculate.qalculate-qt","calculator"}, Mapping{"org.kde.kcalc","calculator"},
        Mapping{"org.telegram.desktop","messages-square"}, Mapping{"discord","messages-square"}, Mapping{"equibop","messages-square"},
        Mapping{"steam","gamepad-2"}, Mapping{"com.valvesoftware.steam","gamepad-2"},
    };
    for (const auto& [key, icon] : known) if (id == key) return icon;
    static constexpr std::array categories{
        Mapping{"WebBrowser","globe"}, Mapping{"TerminalEmulator","terminal"}, Mapping{"FileManager","folders"},
        Mapping{"Calculator","calculator"}, Mapping{"VideoEditing","clapperboard"}, Mapping{"Video","clapperboard"},
        Mapping{"AudioVideoEditing","clapperboard"}, Mapping{"Audio","headphones"},
        Mapping{"Photography","camera"}, Mapping{"InstantMessaging","messages-square"},
        Mapping{"Chat","messages-square"}, Mapping{"Email","mail"}, Mapping{"Game","gamepad-2"},
        Mapping{"IDE","code-xml"}, Mapping{"Development","code-xml"}, Mapping{"TextEditor","file-text"},
        Mapping{"News","newspaper"}, Mapping{"Education","graduation-cap"}, Mapping{"Graphics","palette"},
        Mapping{"Office","file-text"}, Mapping{"Network","globe"}, Mapping{"AudioVideo","clapperboard"},
        Mapping{"Settings","settings"}, Mapping{"System","settings"},
    };
    for (const auto& [key, icon] : categories)
        if (std::ranges::find(values, key) != values.end()) return icon;
    return "app-window";
}
}
