#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <functional>
#include <string>
#include <vw/vw.hpp>

namespace JES {

class NotificationCards {
public:
    NotificationCards();
    ~NotificationCards();
    void set_quiet(bool quiet);
    void post_screenshot(std::string filename, std::string output);
    int screenshot_event_fd() const;
    bool drain_screenshot();
    void draw(vw::Ui& ui, const std::function<void(const std::string&,float)>& pulse = {},
              bool server_available = true);

private:
    struct State;
    std::unique_ptr<State> state_;
};

}
