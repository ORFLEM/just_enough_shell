#include "bar/popups/panels.hpp"
#include "vars.hpp"
#include <vw/vw.hpp>
#include <fstream>
#include <filesystem>
#include <cstdlib>
#include <algorithm>

namespace JES {
namespace {

using Json = nlohmann::json;
using Args = std::vector<std::string>;

const Json& list(const Json& node, const char* key) {
    static const Json empty = Json::array();
    const auto it = node.find(key);
    return it != node.end() && it->is_array() ? *it : empty;
}

bool flag(const Json& node, const char* key) {
    const auto it = node.find(key);
    return it != node.end() && it->is_boolean() && it->get<bool>();
}

std::string value(const Json& node, const char* key, std::string fallback = {}) {
    return VarsData{}.safe_str(node, key, fallback);
}

std::function<void()> launch(Args args) {
    return [args = std::move(args)] { vw::spawn(args); };
}

void action(PanelRow& row, std::string label, std::function<void()> callback,
            std::string color = "font") {
    row.cells.push_back(std::move(label));
    row.cell_colors.push_back(std::move(color));
    row.actions.push_back(std::move(callback));
}

} // namespace

void PanelState::close() {
    active.clear();
    wifi.clear();
    password.clear();
    vw::reset_text_field("jes.panel.wifi.password");
}

void PanelState::select(const std::string& id) {
    if (active == id) return;
    wifi.clear();
    password.clear();
    vw::reset_text_field("jes.panel.wifi.password");
    active = id;
}

void PanelState::run(std::size_t row, std::size_t cell, const PanelModel& view) const {
    if (active == view.id && row < view.rows.size()) view.rows[row].activate(cell);
}

PanelModel PanelState::model(const VarsData& data) {
    PanelModel view{.id = active};
    auto helper = [this](const char* name, Args args) {
        args.insert(args.begin(), scripts_path + "/" + name);
        return launch(std::move(args));
    };
    auto add = [&view](std::string label) -> PanelRow& {
        return view.rows.emplace_back(PanelRow{.label = std::move(label)});
    };

    if (active == "audio") {
        view.title = "Audio";
        for (const auto* group : {"sinks", "sources"}) {
            const bool sink = std::string_view(group) == "sinks";
            add(sink ? "Output devices" : "Input devices").color = "accent";
            for (const auto& device : list(data.audio, group)) {
                const auto name = value(device, "name");
                if (name.empty()) continue;
                const auto kind = value(device, "kind", sink ? "sink" : "source");
                const int level = std::clamp(std::atoi(value(device, "volume", "0").c_str()), 0, 150);
                auto& meter = add(value(device, "description", name) + (flag(device, "default") ? " ●" : ""));
                meter.level = level;
                meter.muted = flag(device, "muted");
                auto& row = add("");
                action(row, "−5", helper("audio", {"set-volume", name, std::to_string(std::max(0, level - 5)), kind}));
                action(row, "+5", helper("audio", {"set-volume", name, std::to_string(std::min(150, level + 5)), kind}));
                action(row, flag(device, "muted") ? "Unmute" : "Mute", helper("audio", {"toggle-mute", name, kind}));
                if (sink) action(row, "Make default", helper("audio", {"set-default", name}));
            }
        }
        for (const auto& card : list(data.audio, "cards")) {
            const auto name = value(card, "name");
            add(name).color = "accent";
            for (const auto& profile : list(card, "profiles")) {
                const auto id = value(profile, "name");
                auto& row = add(value(profile, "description", id));
                if (flag(profile, "available") && !flag(profile, "active"))
                    action(row, "Select", helper("audio", {"set-profile", name, id}));
                if (flag(profile, "active")) row.color = "accent";
            }
        }
    } else if (active == "network") {
        view.title = "Network";
        for (const auto& dev : list(data.network, "devices")) {
            const auto name = value(dev, "device");
            auto& row = add(name + " · " + value(dev, "type") + " · " + value(dev, "state"));
            if (name != "lo" && value(dev, "state") == "connected")
                action(row, "Disconnect", helper("network", {"disconnect", name}));
        }
        add("Wi-Fi").color = "accent";
        action(view.rows.back(), "Rescan", launch({"nmcli", "device", "wifi", "rescan"}));
        for (const auto& ap : list(data.network, "wifi")) {
            const auto ssid = value(ap, "ssid");
            if (ssid.empty()) continue;
            const auto security = value(ap, "security");
            const auto& profiles = list(data.network, "connections");
            const auto saved = std::find_if(profiles.begin(), profiles.end(), [&](const Json& profile) {
                return value(profile, "name") == ssid;
            });
            auto& row = add(ssid + "  " + value(ap, "signal") + "%  " + security);
            if (flag(ap, "in_use")) {
                row.color = "accent";
                continue;
            }
            if (saved != profiles.end()) {
                action(row, "Connect", helper("network", {"up", ssid}));
            } else if (!security.empty() && security != "--") {
                if (wifi == ssid) {
                    view.password = true;
                    action(row, "Connect", [this, ssid] {
                        if (password.empty()) return;
                        vw::spawn({scripts_path + "/network", "connect", ssid, password});
                        password.clear();
                        wifi.clear();
                        vw::reset_text_field("jes.panel.wifi.password");
                    });
                } else {
                    action(row, "Password…", [this, ssid] {
                        wifi = ssid;
                        password.clear();
                        vw::reset_text_field("jes.panel.wifi.password");
                    });
                }
            } else {
                action(row, "Connect", helper("network", {"connect", ssid}));
            }
        }
        add("Saved connections").color = "accent";
        for (const auto& profile : list(data.network, "connections")) {
            const auto name = value(profile, "name");
            if (name.empty()) continue;
            add(name + " · " + value(profile, "type"));
            auto& row = add("");
            action(row, "Activate", helper("network", {"up", name}));
            if (value(profile, "device", "--") != "--")
                action(row, "Deactivate", helper("network", {"down", name}));
            const bool automatic = flag(profile, "autoconnect");
            action(row, automatic ? "Auto: on" : "Auto: off",
                   helper("network", {"set-autoconnect", name, automatic ? "no" : "yes"}));
            action(row, "Forget", helper("network", {"forget", name}), "dangerBg");
        }
    } else if (active == "bluetooth") {
        view.title = "Bluetooth";
        auto& controls = add(value(data.bluetooth, "name", "Adapter"));
        const bool powered = flag(data.bluetooth, "powered");
        action(controls, powered ? "Turn off" : "Turn on", helper("bluetooth", {"power", powered ? "off" : "on"}));
        if (powered) action(controls, "Scan", helper("bluetooth", {"scan", "8"}));
        for (const auto& device : list(data.bluetooth, "devices")) {
            const auto mac = value(device, "mac");
            if (mac.empty()) continue;
            auto& head = add(value(device, "name", mac) + " · " + mac +
                             (value(device, "battery").empty() ? "" : " · " + value(device, "battery") + "%"));
            const bool connected = flag(device, "connected");
            if (connected) head.color = "accent";
            auto& row = add("");
            action(row, connected ? "Disconnect" : "Connect", helper("bluetooth", {connected ? "disconnect" : "connect", mac}));
            if (!flag(device, "paired")) action(row, "Pair", helper("bluetooth", {"pair", mac}));
            const bool trusted = flag(device, "trusted");
            action(row, trusted ? "Untrust" : "Trust", helper("bluetooth", {trusted ? "untrust" : "trust", mac}));
        }

    }
    return view;
}

} // namespace JES
