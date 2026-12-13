#pragma once
#include <cstdint>
#include <string>
#include <nlohmann/json.hpp>
#include <mutex>
#include <thread>
#include <vector>
#include <atomic>
#include <memory>
#include "utils/cava.hpp"

namespace JES {

inline constexpr int max_workspace_slots = 15;

struct BarData {
    nlohmann::json workspacesData;
    std::string activeWindow, kbLayout, user_avatar, username;
    std::string wm, wm_type;

    std::shared_ptr<const nlohmann::json> cameraData;
    std::shared_ptr<const std::string>    cameraStr;
    std::vector<float> cava_bars;

    std::string get_camera_str() const {
        return cameraStr ? *cameraStr : "x: 0 y: 0 z: 0";
    }

    std::string workspace_field(int id, const char* field, const char* fallback) const {
        const auto workspace = workspacesData.find("ws" + std::to_string(id));
        if (workspace == workspacesData.end() || !workspace->is_object()) return fallback;
        const auto value = workspace->find(field);
        return value != workspace->end() && value->is_string() ? value->get<std::string>() : fallback;
    }

    std::string get_ws_icon(int id) const { return workspace_field(id, "icon", ""); }
    std::string get_ws_class(int id) const { return workspace_field(id, "class", "empty"); }

    std::string workspace_color(int id) const {
        const auto state = get_ws_class(id);
        if (state == "active") return "accent";
        if (state == "occupied") return "font";
        if (state == "urgent") return "dangerBg";
        return "accent2";
    }

    std::string workspace_text_color(int id) const {
        const auto state = get_ws_class(id);
        if (state == "urgent") return "dangerText";
        return state == "active" ? "fontDark" : "bg2";
    }

    const std::string& get_active_window_str() const { return activeWindow; }

};

struct WmProfile {
    std::string name, wm_type;
    std::string workspaces_cmd, camera_cmd, active_window_cmd, kb_layout_cmd;
};

struct BarRuntime {
    int update_fd = -1;
    std::atomic<std::uint64_t> revision{0};
    std::mutex mtx;
    std::vector<std::jthread> threads;
    std::string scripts_path, wm, wm_type = "auto";
    std::vector<std::string> workspace_action;
    bool external_profile = false;
    void change_workspace(int id);

    std::atomic_bool map_visible{false};
    std::atomic<std::shared_ptr<const nlohmann::json>> rt_map_windows{nullptr};
    void map_windows(const nlohmann::json& rows);
    std::atomic<std::shared_ptr<const nlohmann::json>> rt_cameraData{nullptr};
    std::atomic<std::shared_ptr<const std::string>>    rt_cameraStr{nullptr};

    void start(BarData& data);
    void start_driftwm(BarData& data);
    void stop();                     // <— добавлено
    ~BarRuntime() { stop(); }

};

const WmProfile* find_wm_profile(std::string name);
std::string detect_wm();
void change_workspace(const std::string& wm, int id);

} // namespace JES
