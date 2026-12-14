#pragma once

#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <unordered_set>
#include <vw/vw.hpp>

namespace JES {

class ScreenPicker {
public:
    using Saved = std::function<void(const std::filesystem::path&, const std::string&)>;
    explicit ScreenPicker(std::filesystem::path shader, Saved saved = {});
    void set_notifications(bool enabled) { notifications_ = enabled; }
    void activate();
    void draw(vw::Ui& ui, const vw::Output& output);

private:
    struct Selection {
        float x = 0, y = 0, width = 0, height = 0;
    };

    Selection selection_;
    std::string selecting_output_;
    std::string shader_;
    std::chrono::steady_clock::time_point opened_at_;
    std::unordered_set<std::string> drawn_outputs_;
    unsigned generation_ = 0;
    bool open_ = false;
    bool notifications_ = true;
    Saved saved_;
    std::atomic<bool> capturing_ = false;
    std::jthread capture_;

    void close();
    void update(const vw::Output& output, const vw::DragEvent& event);
    void finish(const vw::Output& output, const vw::DragEvent& event);
};

}
