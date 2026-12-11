#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <vw/vw.hpp>

namespace JES {

class NotificationCards {
public:
    NotificationCards();
    ~NotificationCards();
    void set_quiet(bool quiet);
    void draw(vw::Ui& ui);

private:
    struct State;
    std::unique_ptr<State> state_;
};

}
