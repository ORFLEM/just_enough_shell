#pragma once

#include <atomic>
#include <filesystem>
#include <string>
#include <thread>
#include <vw/vw.hpp>

namespace JES {

class ScreenPicker {
public:
    explicit ScreenPicker(std::filesystem::path shader);
    void activate();
    void draw(vw::Ui& ui, const vw::Output& output);

private:
    struct Selection {
        float x = 0, y = 0, width = 0, height = 0;
    };

    Selection selection_;
    std::string selecting_output_;
    std::string shader_;
    unsigned generation_ = 0;
    bool open_ = false;
    std::atomic<bool> capturing_ = false;
    std::jthread capture_;

    void close();
    void update(const vw::Output& output, const vw::DragEvent& event);
    void finish(const vw::Output& output, const vw::DragEvent& event);
};

}
