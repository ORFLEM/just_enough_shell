#include "jes_lib/plugin_config.hpp"
#include "jes_lib/plugin_api.hpp"
#include "bar/bar.hpp"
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
    {"hyprland", "workspaces",
        "workspace-hypr.sh stream-ws-json", "",
        "active_window-hypr.sh", "kb_layout-hypr.sh"},
    {"sway", "workspaces",
        "workspace-sway.sh stream-ws-json", "",
        "active_window-sway.sh", "kb_layout-sway.sh"},
    {"niri", "workspaces",
        "workspace-niri.sh stream-ws-json", "",
        "active_window-niri.sh", "kb_layout-niri.sh"},
    {"driftwm", "coordinates",
        "", "camera-driftwm.sh stream-json",
        "active_window-driftwm.sh stream-window",
        "kb_layout-driftwm.sh stream-layout"},
    {"zwwm", "workspaces",
        "workspace-zwwm.sh stream-json", "camera-zwwm.sh stream-json",
        "active_window-zwwm.sh stream-window",
        "kb_layout-zwwm.sh stream-layout"},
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

void change_workspace(const std::string& wm, int id) {
    if (id < 1 || id > max_workspace_slots || (wm == "zwwm" && id > 9)) return;
    const auto suffix = std::to_string(id);
    if (wm == "hyprland") vw::spawn({"hyprctl", "dispatch", "workspace", suffix});
    if (wm == "sway") vw::spawn({"swaymsg", "workspace", "number", suffix});
    if (wm == "niri") vw::spawn({"niri", "msg", "action", "focus-workspace", suffix});
    if (wm == "zwwm") vw::spawn({"zwwmctl", "dispatch", "tag", suffix});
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
    if (workspace_action.empty()) {
        if (!external_profile)
            if (const auto* profile = find_wm_profile(wm))
                JES::change_workspace(profile->name, id);
        return;
    }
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

void BarRuntime::start_driftwm(BarData& data) {
    threads.push_back(spawn_stream("exec stdbuf -oL driftwm msg subscribe --json",
        [this, &data](const std::string& line) {
            const auto event = nlohmann::json::parse(line, nullptr, false);
            const auto state = event.find("State");
            if (state == event.end() || !state->is_object()) return;

            std::string name;
            const auto windows = state->find("windows");
            if (windows != state->end() && windows->is_array()) {
                map_windows(*windows);
                for (const auto& window : *windows) {
                    if (!window.is_object()) continue;
                    const auto focused = window.find("is_focused");
                    if (focused == window.end() || *focused != true) continue;
                    for (const auto* key : {"app_id", "title"}) {
                        if (auto field = window.find(key); field != window.end() && field->is_string()) {
                            name = field->get<std::string>();
                            if (!name.empty()) break;
                        }
                    }
                    if (name.ends_with(".desktop")) name.resize(name.size() - 8);
                    if (const auto dot = name.rfind('.'); dot != name.npos) name.erase(0, dot + 1);
                    std::replace(name.begin(), name.end(), '_', ' ');
                    break;
                }
            }

            std::string layout;
            if (const auto field = state->find("layout_short"); field != state->end() && field->is_string())
                layout = field->get<std::string>();
            if (layout == "us" || layout == "en" || layout == "english" || layout == "usa" || layout == "English(US)")
                layout = "EN";
            if (layout == "ru" || layout == "russian" || layout == "Russian") layout = "RU";

            const auto camera = state->find("camera");
            const auto zoom = state->find("zoom");
            if (camera != state->end() && camera->is_array() && camera->size() >= 2 &&
                (*camera)[0].is_number() && (*camera)[1].is_number() &&
                zoom != state->end() && zoom->is_number()) {
                const auto x = std::format("{:.4f}", (*camera)[0].get<double>());
                const auto y = std::format("{:.4f}", (*camera)[1].get<double>());
                const auto z = std::format("{:.4f}", zoom->get<double>());
                auto next = std::make_shared<const std::string>("x: " + x + " y: " + y + " z: " + z);
                const auto previous = rt_cameraStr.load();
                if (!previous || *previous != *next) {
                    rt_cameraData.store(std::make_shared<const nlohmann::json>(
                        nlohmann::json{{"x", x}, {"y", y}, {"zoom", z}}));
                    rt_cameraStr.store(std::move(next));
                    ++revision;
                    wake_ui(update_fd);
                }
            }

            std::lock_guard lock(mtx);
            if (data.activeWindow != name || data.kbLayout != layout) {
                data.activeWindow = std::move(name);
                data.kbLayout = std::move(layout);
                ++revision;
                wake_ui(update_fd);
            }
        }));
}

void BarRuntime::start(BarData& data) {
    if (wm.empty() || wm == "auto" || wm == "custom") wm = detect_wm();
    std::cerr << "[bar] wm = " << wm
              << ", scripts_path = " << scripts_path << std::endl;

    auto script = [&](const std::string& name) { return scripts_path + "/" + name; };

    data.user_avatar = find_avatar(data.username);
    workspace_action.clear();
    external_profile = false;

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
        std::string shell = "exec";
        for (const auto& arg : stream) shell += " " + shell_argument(arg);
        external_profile = true;
        data.wm = wm;
        data.wm_type = wm_type == "auto" ? type : wm_type;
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
                set_string("active_window", data.activeWindow);
                set_string("keyboard_layout", data.kbLayout);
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
                    if (it->is_number()) return std::to_string(it->get<double>());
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
        std::cerr << "[wm_connect] loaded " << source << "/" << profile_path << '\n';
        return;
    }

    auto launch_json = [&](const std::string& cmd, nlohmann::json& target) {
        if (cmd.empty()) return;
        threads.push_back(spawn_stream(script(cmd), [this, &target](const std::string& line) {
            try {
                auto j = nlohmann::json::parse(line);
                std::lock_guard lock(mtx);
                if (target != j) {
                    target = std::move(j);
                    ++revision;
                    wake_ui(update_fd);
                }
            } catch (...) {}
        }));
    };
    auto launch_str = [&](const std::string& cmd, std::string& target) {
        if (cmd.empty()) return;
        threads.push_back(spawn_stream(script(cmd), [this, &target](const std::string& line) {
            auto value = nlohmann::json::parse(line, nullptr, false);
            auto out = value.is_string() ? value.get<std::string>() : line;
            out.erase(out.find_last_not_of(" \n\r\t") + 1);
            std::lock_guard lock(mtx);
            if (target != out) {
                target = std::move(out);
                ++revision;
                wake_ui(update_fd);
            }
        }));
    };

    if (const WmProfile* p = find_wm_profile(wm)) {
        data.wm = p->name;
        data.wm_type = wm_type == "auto" ? p->wm_type : wm_type;
        std::cerr << "[bar] профиль найден: " << p->name
                  << " (wm_type=" << p->wm_type << ")" << std::endl;

        if (p->name == "driftwm") {
            start_driftwm(data);
            return;
        }
        if (scripts_path.empty()) return;

        launch_json(p->workspaces_cmd,    data.workspacesData);
        launch_str (p->active_window_cmd, data.activeWindow);
        launch_str (p->kb_layout_cmd,     data.kbLayout);

        if (p->name == "zwwm") {
            threads.push_back(spawn_stream(script("minimap-zwwm.sh")+" stream-json",
                [this](const std::string& line) {
                    const auto j=Json::parse(line,nullptr,false);
                    if (const auto w=j.find("windows");w!=j.end()) map_windows(*w);
                }));
        }
        if (!p->camera_cmd.empty()) {
            threads.push_back(spawn_stream(script(p->camera_cmd),
                [this](const std::string& line) {
                    try {
                        auto j = nlohmann::json::parse(line);
                        auto pick = [&](const char* k) -> std::string {
                            if (!j.contains(k)) return "0";
                            if (j[k].is_string()) return j[k].get<std::string>();
                            if (j[k].is_number()) return std::to_string(j[k].get<double>());
                            return "0";
                        };
                        auto new_str = std::make_shared<const std::string>(
                            "x: " + pick("x") + " y: " + pick("y") + " z: " + pick("zoom"));
                        auto new_json = std::make_shared<const nlohmann::json>(j);
                        const auto previous = rt_cameraStr.load();
                        if (!previous || *previous != *new_str) {
                            rt_cameraStr.store(std::move(new_str));
                            rt_cameraData.store(std::move(new_json));
                            ++revision;
                            wake_ui(update_fd);
                        }
                    } catch (...) {}
                }));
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
