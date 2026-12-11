#pragma once

#include <string>
#include <vector>

namespace JES {

struct PowerMenu {
    bool open = false;
    int selected = -1;

    void toggle();
    void close();
    void move(int direction);
    void activate(int index, const std::vector<std::string>& logout_command);
};

}
