#pragma once

#include <functional>
#include <string>
#include <vector>


namespace JES {

struct VarsData;

struct PanelRow {
    std::string label;
    std::string color = "font";
    int level = -1; // No progress track on non-audio rows.
    bool muted = false;
    std::vector<std::string> cells;
    std::vector<std::string> cell_colors;
    std::vector<std::function<void()>> actions;

    void activate(std::size_t index) const {
        if (index < actions.size() && actions[index]) actions[index]();
    }
};

struct PanelModel {
    std::string id;
    std::string title;
    std::vector<PanelRow> rows;
    bool password = false;
};

struct PanelState {
    std::string active;
    std::string password;
    std::string wifi;
    std::string scripts_path;

    void select(const std::string& id);
    void close();
    void set_password(const std::string& value) { password = value; }
    void run(std::size_t row, std::size_t cell, const PanelModel& view) const;
    PanelModel model(const VarsData& data);
};

} // namespace JES
