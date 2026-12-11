#include "bar/popups/calendar.hpp"

#include <array>
#include <charconv>
#include <ctime>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string_view>

namespace JES {
namespace {
using namespace std::chrono;

constexpr std::array months{
    "january", "february", "march", "april", "may", "june",
    "july", "august", "september", "october", "november", "december"
};

bool number(std::string_view text, int& out) {
    const auto* end = text.data() + text.size();
    const auto [ptr, error] = std::from_chars(text.data(), end, out);
    return error == std::errc{} && ptr == end;
}

}

std::chrono::year_month_day Calendar::local_today() {
    const auto now = std::time(nullptr);
    std::tm time{};
    localtime_r(&now, &time);
    return year(time.tm_year + 1900) / month(time.tm_mon + 1) / day(time.tm_mday);
}

void Calendar::load_holidays() {
    holidays_.clear();
    const char* home = std::getenv("HOME");
    if (!home) return;
    std::ifstream input(std::filesystem::path(home) / ".config/JES/holidays.txt");
    std::string line;
    while (std::getline(input, line)) {
        const auto first = line.find('|');
        const auto second = first == line.npos ? line.npos : line.find('|', first + 1);
        const auto separator = second == line.npos ? line.npos : line.find('-', second + 1);
        if (separator == line.npos) continue;
        const std::string_view prefix(line);
        const auto year_text = prefix.substr(second + 1, separator - second - 1);
        int d, m, y = 0;
        if (!number(prefix.substr(0, first), d) || !number(prefix.substr(first + 1, second - first - 1), m))
            continue;
        if (year_text != "*" && !number(year_text, y)) continue;
        if (d < 1 || d > 31 || m < 1 || m > 12) continue;
        holidays_.push_back({static_cast<unsigned>(d), static_cast<unsigned>(m), y,
                             line.substr(separator + 1)});
    }
}

void Calendar::toggle() {
    open = !open;
    if (open) {
        today();
        load_holidays();
    }
}

void Calendar::today() {
    const auto date = local_today();
    month_ = date.year() / date.month();
}

void Calendar::move(int direction) { month_ += std::chrono::months(direction); }

void Calendar::move_year(int direction) { month_ += years(direction); }

CalendarModel Calendar::model() const {
    const auto current = local_today();
    CalendarModel result;
    const auto year_number = static_cast<int>(month_.year());
    const auto month_number = static_cast<unsigned>(month_.month());
    result.title = std::string(months[month_number - 1]) + " | " + std::to_string(year_number);
    const sys_days first(month_ / day(1));
    const auto start = first - days(weekday(first).iso_encoding() - 1);
    for (int i = 0; i < 42; ++i) {
        const year_month_day date(start + days(i));
        const int y = int(date.year());
        const unsigned m = unsigned(date.month()), d = unsigned(date.day());
        std::string holiday;
        for (const auto& entry : holidays_) {
            if (entry.day != d || entry.month != m) continue;
            if (entry.year == y || (entry.year == 0 && holiday.empty())) holiday = entry.name;
            if (entry.year == y) break;
        }
        const bool same_month = date.month() == month_.month();
        const bool selected = date == current;
        const bool weekend = i % 7 >= 5;
        const auto* fg = selected ? "fontDark"
            : !same_month && (!holiday.empty() || weekend) ? "base09"
            : !same_month ? "base05"
            : holiday.empty() && weekend ? "base15" : "font";
        const auto* bg = selected ? "accent" : same_month && !holiday.empty() ? "base12" : "";
        const bool mark = !same_month && !holiday.empty() && !selected;
        result.cells.push_back({std::to_string(d), fg, std::move(holiday), bg, mark});
    }
    return result;
}

}
