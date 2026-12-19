#include "jes_lib/plugin_config.hpp"
#include "jes_lib/plugin_api.hpp"
#include "bar/bar.hpp"
#include "bar/keyboard_layout.hpp"
#include "utils/utils.hpp"
#include <iostream>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <cctype>
#include <format>
#include <string_view>
#include <vw/process.hpp>

namespace JES {

static const std::vector<WmProfile> kBuiltinWms = {
    {"hyprland", "workspaces", "wm-connect-hypr.sh"},
    {"sway", "workspaces", "wm-connect-sway.sh"},
    {"niri", "workspaces", "wm-connect-niri.sh"},
    {"driftwm", "coordinates", "wm-connect-driftwm.sh"},
    {"zwwm", "workspaces", "wm-connect-zwwm.sh"},
};

const WmProfile* find_wm_profile(std::string name) {
    for (auto& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    for (const auto& profile : kBuiltinWms)
        if (profile.name == name) return &profile;
    return nullptr;
}

std::string detect_wm() {
    if (const char* desktop = std::getenv("XDG_CURRENT_DESKTOP")) {
        std::string_view names(desktop);
        while (!names.empty()) {
            const auto end = names.find(':');
            if (const auto* profile = find_wm_profile(std::string(names.substr(0, end))))
                return profile->name;
            if (end == names.npos) break;
            names.remove_prefix(end + 1);
        }
    }
    return "sway";
}

namespace {
using Json = nlohmann::json;

std::vector<std::string> command(const Json& value, const std::filesystem::path& source) {
    if (!value.is_array() || value.empty()) return {};
    std::vector<std::string> args;
    for (const auto& entry : value) {
        if (!entry.is_string()) return {};
        args.push_back(entry.get<std::string>());
    }
    if (args.front().empty()) return {};
    if (args.front().starts_with("./")) args.front() = (source / args.front()).lexically_normal().string();
    return args;
}

std::string shell_argument(const std::string& value) {
    std::string result = "'";
    for (const char c : value) result += c == '\'' ? "'\\''" : std::string(1, c);
    return result + "'";
}

Json read_json(const std::filesystem::path& path) {
    std::ifstream input(path);
    return input ? Json::parse(input, nullptr, false) : Json{};
}
}

void BarRuntime::change_workspace(int id) {
    if (id < 1 || id > max_workspace_slots) return;
    if (workspace_action.empty()) return;
    auto args = workspace_action;
    for (auto& arg : args) {
        const auto pos = arg.find("{workspace}");
        if (pos != std::string::npos) arg.replace(pos, 11, std::to_string(id));
    }
    try { vw::spawn(args); }
    catch (const std::exception& error) { std::cerr << "[wm_connect] action: " << error.what() << '\n'; }
}

static std::string find_avatar(const std::string& user) {
    const char* home = std::getenv("HOME");
    const auto home_dir = home && *home ? std::filesystem::path(home)
                                         : std::filesystem::path("/home") / user;
    const auto account = std::filesystem::path("/var/lib/AccountsService/icons") / user;
    for (const auto& path : {account, std::filesystem::path(account.string() + ".png"),
                             home_dir / ".face", home_dir / ".face.icon"}) {
        std::error_code error;
        if (std::filesystem::is_regular_file(path, error) && access(path.c_str(), R_OK) == 0)
            return path.string();
    }
    return {};
}

void BarRuntime::map_windows(const nlohmann::json& rows) {
    if (!rows.is_array()) return;
    const auto old=rt_map_windows.load();
    if (old && *old==rows) return;
    rt_map_windows.store(std::make_shared<const nlohmann::json>(rows));
    if (map_visible.load()) {
        ++revision;
        wake_ui(update_fd);
    }
}

void BarRuntime::launch_wm_stream(const std::vector<std::string>& stream, BarData& data) {
    std::string shell = "exec";
    for (const auto& arg : stream) shell += " " + shell_argument(arg);
    threads.push_back(spawn_stream(shell, [this, &data](const std::string& line) {
        const auto update = Json::parse(line, nullptr, false);
        if (!update.is_object()) return;
        if (const auto w=update.find("windows");w!=update.end()) map_windows(*w);
        bool changed = false;
        {
            std::lock_guard lock(mtx);
            const auto set_string = [&](const char* name, std::string& target) {
                const auto it = update.find(name);
                if (it != update.end() && it->is_string() && target != it->get<std::string>()) {
                    target = it->get<std::string>();
                    changed = true;
                }
            };
            const auto prior_window=data.activeWindow;
            set_string("active_window", data.activeWindow);
            set_string("active_app_id", data.activeAppId);
            if(prior_window!=data.activeWindow && !update.contains("active_app_id"))
                data.activeAppId.clear();
            const auto code=update.find("keyboard_layout_id");
            const auto name=update.find("keyboard_layout");
            if(code!=update.end() || name!=update.end()) {
                const auto string_at=[&](Json::const_iterator it)->std::string_view {
                    return it!=update.end()&&it->is_string()?it->get_ref<const std::string&>():std::string_view{};
                };
                const auto id=string_at(code);
                const auto label=keyboard_layout::display(id.empty()?string_at(name):id,
                    string_at(update.find("keyboard_layout_variant")));
                if(label!=data.kbLayout) {
                    data.kbLayout=label;
                    changed=true;
                }
            }
            const auto workspaces = update.find("workspaces");
            if (workspaces != update.end() && workspaces->is_object() && data.workspacesData != *workspaces) {
                data.workspacesData = *workspaces;
                changed = true;
            }
        }
        const auto camera = update.find("camera");
        if (camera != update.end() && camera->is_object()) {
            const auto coord = [&](const char* key) {
                const auto it = camera->find(key);
                if (it == camera->end()) return std::string("0");
                if (it->is_string()) return it->get<std::string>();
                if (it->is_number()) return std::format("{:.4f}", it->get<double>());
                return std::string("0");
            };
            const auto text = "x: " + coord("x") + " y: " + coord("y") + " z: " + coord("zoom");
            const auto previous = rt_cameraStr.load();
            if (!previous || *previous != text) {
                rt_cameraData.store(std::make_shared<const Json>(*camera));
                rt_cameraStr.store(std::make_shared<const std::string>(text));
                changed = true;
            }
        }
        if (changed) { ++revision; wake_ui(update_fd); }
    }));
}

void BarRuntime::start(BarData& data) {
    if (wm.empty() || wm == "auto" || wm == "custom") wm = detect_wm();
    std::cerr << "[bar] wm = " << wm
              << ", scripts_path = " << scripts_path << std::endl;

    data.user_avatar = find_avatar(data.username);
    workspace_action.clear();
    focus_action.clear();
    camera_action.clear();
    const auto* builtin = find_wm_profile(wm);
    const auto adapter = builtin && !scripts_path.empty()
        ? (std::filesystem::path(scripts_path) / builtin->adapter).string() : std::string{};
    if (!adapter.empty() && builtin->name == "driftwm") {
        focus_action = {adapter, "focus-window", "{window}"};
        camera_action = {adapter, "move-camera", "{x}", "{y}"};
    }

    // Profiles are declared in the plugin manifest. The registry decides
    // activation and retains the existing plugin cache contract.
    const char* home = std::getenv("HOME");
    const auto registry = home ? read_json(std::filesystem::path(home) / ".cache/JES/JES_plugin_list.json") : Json{};
    if (registry.is_array()) for (const auto& plugin : registry) {
        if (!plugin_api::matches(plugin) || !plugin.value("active", false)) continue;
        const auto* consent=plugin_config.find(PluginConfig::field(plugin,"name"),PluginConfig::field(plugin,"uuid"));
        if (!consent || !consent->active) continue;
        const auto requests = plugin.value("api_request", Json::array());
        if (!requests.is_array() || std::find(requests.begin(), requests.end(), Json("wm_connect")) == requests.end()) continue;
        const auto source = std::filesystem::path(plugin.value("source", ""));
        const auto manifest = read_json(source / "manifest.json");
        if (!plugin_api::matches(manifest) || !manifest.contains("wm_connect") || !manifest["wm_connect"].is_object()) continue;
        const auto& config = manifest["wm_connect"];
        if (!config.contains("profiles") || !config["profiles"].is_object()) continue;
        const auto& profiles = config["profiles"];
        if (!profiles.contains(wm) || !profiles[wm].is_string()) continue;
        const auto profile_path = std::filesystem::path(profiles[wm].get<std::string>());
        const auto profile = read_json(source / profile_path);
        if (!profile.is_object()) continue;
        const auto type = profile.value("type", "");
        const auto stream = command(profile.value("stream", Json{}), source);
        if ((type != "coordinates" && type != "workspaces") || stream.empty()) {
            std::cerr << "[wm_connect] invalid profile: " << profile_path << '\n';
            continue;
        }
        if (profile.contains("actions") && profile["actions"].is_object())
            workspace_action = command(profile["actions"].value("change_workspace", Json{}), source);
        if (profile.contains("actions") && profile["actions"].is_object()) {
            const auto& actions = profile["actions"];
            if (actions.contains("focus_window"))
                focus_action = command(actions["focus_window"], source);
            if (actions.contains("move_camera"))
                camera_action = command(actions["move_camera"], source);
        }
        data.wm = wm;
        data.wm_type = wm_type == "auto" ? type : wm_type;
        launch_wm_stream(stream, data);
        std::cerr << "[wm_connect] loaded " << source << "/" << profile_path << '\n';
        return;
    }

    if (builtin) {
        data.wm = builtin->name;
        data.wm_type = wm_type == "auto" ? builtin->wm_type : wm_type;
        if (!adapter.empty()) {
            if (builtin->name != "driftwm") workspace_action = {adapter, "change-workspace", "{workspace}"};
            launch_wm_stream({adapter, "stream"}, data);
        }
    } else {
        data.wm.clear();
        data.wm_type = wm_type == "auto" ? "" : wm_type;
        std::cerr << "[bar] неизвестный WM: " << wm
                  << " — WM-стримы не запущены" << std::endl;
    }
}

void BarRuntime::stop() {
    for (auto& t : threads) t.request_stop();
    threads.clear();
}

} // namespace JES
