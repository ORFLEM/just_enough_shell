#pragma once
#include <vw/vw.hpp>
#include <vw/applications.hpp>
#include <string>
#include <vector>
#include <unordered_map>
#include <cstdint>
#include <memory>
#include <nlohmann/json.hpp>
#include "launch/clipboard_previews.hpp"
#include "jes_lib/card_selection.hpp"
#include "dycon/geometry.hpp"
namespace JES {
struct LauncherRow {
    std::string id, name, icon, color;
    float y;
    bool is_image = false;
    std::string clipboard_id;
    float preview_height = 0;
    bool symbolic = false;
};
struct VisibleLauncherRow { std::size_t index; float y; };
struct LauncherSandbox;
struct CenterPlugins;
struct LauncherTab { std::string id, name, placeholder, color; float x, width; nlohmann::json info; std::string search_url; std::string icon; std::shared_ptr<LauncherSandbox> sandbox; };
struct LauncherState {
    std::vector<LauncherTab> tabs;
    std::vector<nlohmann::json> items;
    std::size_t active = 0;
    std::string placeholder = "Search...";
    void load_tabs();
    bool sandbox_active() const { return open && active<tabs.size() && bool(tabs[active].sandbox); }
    bool tick_sandbox();
    void cancel_sandbox();
    vw::Widget draw_sandbox(vw::Ui& ui);
    std::uint64_t sandbox_epoch=0;
    std::shared_ptr<CenterPlugins> sandbox_compositor;
    void reload_addons();
    void switch_tab(int delta);
    void select_tab(const std::string& id);
    bool open = false;
    bool mono_icons = false;
    std::string icons_path, custom_icons_path;
    std::string themed_icon(std::string_view token, std::string app_id={}) const;
    std::string search_symbolic() const;
    struct AppOutline { std::string name, path; };
    const AppOutline& app_outline(const std::string& id);
    std::vector<vw::applications::Application> outline_apps;
    std::unordered_map<std::string,AppOutline> outline_cache;
    bool outline_apps_loaded=false;
    int dycon_search_kind() const { return static_cast<int>(active == 1 ? dycon::Glyph::clipboard : dycon::Glyph::search); }
    int dycon_app_fallback_kind() const { return static_cast<int>(dycon::Glyph::app_fallback); }
    bool use_custom_search_icon() const { return active >= 2 && active < tabs.size() && !tabs[active].icon.empty(); }
    std::string query, error, shader_path, picture_path;
    CardSelection selection;
    std::vector<LauncherRow> rows;
    std::vector<vw::applications::Application> apps;
    std::unordered_map<std::string, std::uint64_t> frequency;
    void toggle();
    void close();
    void search(const std::string& value);
    void move(int delta);
    void launch(const std::string& id);
    void click(std::size_t index);
    void submit();
    void refresh_rows();
    std::vector<VisibleLauncherRow> visible_rows(float height) const;
    void scroll(double delta, float height);
    std::string search_icon() const {
        if (active == 1) return "󰅍";
        if (active < tabs.size() && !tabs[active].icon.empty()) return tabs[active].icon;
        return "󰍉";
    }
    ClipboardPreviews previews;
    ClipboardImage clipboard_preview(const LauncherRow& row) { return previews.get(row.clipboard_id); }
    float row_height(std::size_t i) const { return rows[i].is_image ? rows[i].preview_height + 30.f : 48.f; }
};
struct LauncherActions {
    LauncherState* state;
    void search(const std::string& value) { state->search(value); }
    void submit(const std::string&) { state->submit(); }
    void click(std::size_t index) { state->click(index); }
    void close() { state->close(); }
    void tab(const std::string& id) { state->select_tab(id); }
};
}
