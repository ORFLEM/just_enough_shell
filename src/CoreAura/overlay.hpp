#pragma once

#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <vw/vw.hpp>

namespace JES {

class CoreAuraOverlay {
public:
    CoreAuraOverlay(int update_fd, std::string backend, std::string border_shader);
    ~CoreAuraOverlay();
    void stop();
    void test_flash();
    void draw(vw::Ui& ui, const vw::Output& output, bool errors = false, bool resources = false);

private:
    int update_fd_;
    std::string border_shader_;
    std::mutex mutex_;
    std::jthread listener_, initial_;
    std::chrono::steady_clock::time_point flash_{};
    int flashes_ = 0;
    bool overload_ = false;
    void event(const std::string& line);
};

}
