#pragma once

#include <chrono>
#include <string>
#include <vector>

namespace JES {

struct CalendarCell {
    std::string label;
    std::string color;
    std::string holiday;
    std::string background;
    bool mark = false;
};

struct CalendarModel {
    std::string title;
    std::string tooltip;
    std::vector<CalendarCell> cells;
};

class Calendar {
public:
    Calendar() { today(); }
    bool open = false;
    void toggle();
    void close() { open = false; }
    void today();
    void move(int direction);
    void move_year(int direction);
    CalendarModel model() const;

private:
    struct Holiday {
        unsigned day;
        unsigned month;
        int year;
        std::string name;
    };

    static std::chrono::year_month_day local_today();
    void load_holidays();

    std::chrono::year_month month_{};
    std::vector<Holiday> holidays_;
};

}
