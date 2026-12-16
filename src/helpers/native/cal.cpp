#include <nlohmann/json.hpp>

#include <array>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;
using Number = std::int64_t;

constexpr std::array<std::string_view, 13> months{
    "", "january", "february", "march", "april", "may", "june",
    "july", "august", "september", "october", "november", "december",
};

struct Date { Number year; int month; int day; };
struct State { Number year = 0, month = 0; std::string mode; };
struct Holiday { Number day, month, year; std::string name; };

Date local_today() {
    const auto now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    return {Number(local.tm_year) + 1900, local.tm_mon + 1, local.tm_mday};
}

State today_state() {
    const auto now = local_today();
    return {now.year, now.month, "month"};
}

Number parse_int(std::string_view str) {
    if (str.starts_with('+')) {
        str.remove_prefix(1);
        if (str.starts_with('-')) return 0;
    }
    Number value = 0;
    const auto [end, error] = std::from_chars(str.data(), str.data() + str.size(), value);
    if (end != str.data() + str.size()) return 0;
    if (error == std::errc::result_out_of_range)
        return str.starts_with('-') ? std::numeric_limits<Number>::min() : std::numeric_limits<Number>::max();
    return error == std::errc{} ? value : 0;
}

// Go adds native signed integers with two's complement wrapping.
Number step(Number year, int delta) {
    return static_cast<Number>(static_cast<std::uint64_t>(year) + static_cast<std::uint64_t>(delta));
}

State load_state(const fs::path& path) {
    std::ifstream input(path);
    if (!input) return today_state();
    State result;
    for (std::string line; std::getline(input, line);) {
        const auto sep = line.find('=');
        if (sep == line.npos) continue;
        const std::string_view key(line.data(), sep), val(line.data() + sep + 1, line.size() - sep - 1);
        if (key == "year") result.year = parse_int(val);
        else if (key == "month") result.month = parse_int(val);
        else if (key == "mode") result.mode = val;
    }
    return input.bad() ? today_state() : result;
}

void save_state(const fs::path& path, const State& state) {
    const auto parent = path.parent_path();
    std::error_code ec;
    fs::create_directories(parent.parent_path(), ec);
    (void)mkdir(parent.c_str(), 0755);
    const int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return;
    const std::string data = "year=" + std::to_string(state.year) + "\nmonth=" +
                             std::to_string(state.month) + "\nmode=" + state.mode + "\n";
    std::string_view remaining = data;
    while (!remaining.empty()) {
        const auto n = write(fd, remaining.data(), remaining.size());
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        remaining.remove_prefix(static_cast<std::size_t>(n));
    }
    close(fd);
}

std::vector<Holiday> load_holidays(const fs::path& path) {
    std::ifstream input(path);
    std::vector<Holiday> result;
    for (std::string line; std::getline(input, line);) {
        if (line.size() >= 65536) break; // Go's default Scanner token limit.
        if (line.ends_with('\r')) line.pop_back();
        const auto dash = line.find('-');
        if (dash == line.npos) continue;
        const std::string_view date(line.data(), dash);
        const auto first = date.find('|');
        if (first == date.npos) continue;
        const auto second = date.find('|', first + 1);
        if (second == date.npos || date.find('|', second + 1) != date.npos) continue;
        const auto year = date.substr(second + 1);
        result.push_back({parse_int(date.substr(0, first)), parse_int(date.substr(first + 1, second - first - 1)),
                          year == "*" ? 0 : parse_int(year), line.substr(dash + 1)});
    }
    return result;
}

std::string_view holiday_name(const std::vector<Holiday>& holidays, Date date) {
    for (const auto& h : holidays)
        if (h.day == date.day && h.month == date.month && h.year == date.year)
            return h.name;
    for (const auto& h : holidays)
        if (h.day == date.day && h.month == date.month && h.year == 0)
            return h.name;
    return {};
}

int cycle_year(Number year) {
    // All Gregorian weekdays and leap years repeat every 400 years.
    return 2000 + static_cast<int>((year % 400 + 400) % 400);
}

std::chrono::year_month civil_month(Number year, int month) {
    using namespace std::chrono;
    return std::chrono::year(cycle_year(year)) / January + std::chrono::months(month - 1);
}

int month_length(Number year, int month) {
    return static_cast<unsigned>(std::chrono::year_month_day_last(civil_month(year, month) / std::chrono::last).day());
}

int monday_index(Number year, int month) {
    using namespace std::chrono;
    return weekday(sys_days(civil_month(year, month) / 1)).iso_encoding() - 1;
}

Json month_calendar(const State& state, const std::vector<Holiday>& holidays) {
    if (state.month < 0 || state.month >= static_cast<Number>(months.size()))
        throw std::out_of_range("calendar month out of range");
    const auto now = local_today();
    const auto month = static_cast<int>(state.month);
    const int leading = monday_index(state.year, month);
    const Number prev_year = month == 1 ? step(state.year, -1) : state.year;
    const Number next_year = month == 12 ? step(state.year, 1) : state.year;
    const int prev_month = month == 1 ? 12 : month - 1, next_month = month == 12 ? 1 : month + 1;
    const int prev_days = month_length(prev_year, prev_month), days = month_length(state.year, month);
    std::map<std::string, Json> cells;
    for (int i = 0; i < 42; ++i) {
        const int offset = i - leading;
        const bool current = offset >= 0 && offset < days;
        const Date date = offset < 0 ? Date{prev_year, prev_month, prev_days + offset + 1}
                        : current    ? Date{state.year, month, offset + 1}
                                     : Date{next_year, next_month, offset - days + 1};
        const auto name = holiday_name(holidays, date);
        const char* style = date.year == now.year && date.month == now.month && date.day == now.day ? "today"
                          : !name.empty() ? (current ? "tholiday" : "oholiday")
                          : i % 7 >= 5 ? (current ? "tweekend" : "oweekend")
                          : (current ? "tmonth" : "omonth");
        Json cell{{"day", date.day}, {"style", style}};
        if (!name.empty()) cell["holiday"] = name;
        // The Go JSON encoder sorts keys in maps, but follows field order
        // inside each cell. Insert into the final object in sorted order.
        cells.emplace("day" + std::to_string(i), std::move(cell));
    }
    Json ordered = Json::object();
    for (auto& [key, val] : cells) ordered[key] = std::move(val);
    return {{"mode", "month"}, {"year", state.year}, {"month_name", months[month]}, {"Days", std::move(ordered)}};
}

Json year_calendar(const State& state) {
    const auto now = local_today();
    Json ordered = Json::object();
    constexpr std::array month_order{1, 10, 11, 12, 2, 3, 4, 5, 6, 7, 8, 9};
    for (const int m : month_order) {
        ordered["month" + std::to_string(m)] = {
            {"month", m}, {"name", months[m]}, {"cur", state.year == now.year && m == now.month},
        };
    }
    return {{"mode", "year"}, {"year", state.year}, {"Months", std::move(ordered)}};
}

std::string output(const State& state, const std::vector<Holiday>& holidays) {
    const auto data = (state.mode == "year" ? year_calendar(state) : month_calendar(state, holidays))
                          .dump(-1, ' ', false, Json::error_handler_t::replace);
    std::string out;
    out.reserve(data.size());
    for (std::size_t i = 0; i < data.size(); ++i) {
        if (data[i] == '<') out += "\\u003c";
        else if (data[i] == '>') out += "\\u003e";
        else if (data[i] == '&') out += "\\u0026";
        else if (std::string_view(data).substr(i, 3) == "\xe2\x80\xa8") { out += "\\u2028"; i += 2; }
        else if (std::string_view(data).substr(i, 3) == "\xe2\x80\xa9") { out += "\\u2029"; i += 2; }
        else out += data[i];
    }
    return out;
}

void listen(const fs::path& path, const std::vector<Holiday>& holidays) {
    const int fd = inotify_init1(IN_CLOEXEC);
    if (fd < 0) throw std::system_error(errno, std::generic_category(), "Failed to create watcher");
    std::error_code ec;
    if (!fs::exists(path, ec) && !ec) save_state(path, today_state());
    inotify_add_watch(fd, path.c_str(), IN_MODIFY);
    std::cout << output(load_state(path), holidays) << std::endl;
    std::string last;
    alignas(inotify_event) std::array<char, 4096> events;
    for (;;) {
        const auto n = read(fd, events.data(), events.size());
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        for (std::size_t i = 0; i + sizeof(inotify_event) <= static_cast<std::size_t>(n);) {
            const auto* event = reinterpret_cast<const inotify_event*>(events.data() + i);
            i += sizeof(inotify_event) + event->len;
            if (!(event->mask & IN_MODIFY)) continue;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            auto data = output(load_state(path), holidays);
            if (data == last) continue;
            std::cout << data << std::endl;
            last = std::move(data);
        }
    }
    close(fd);
}

} // namespace

int main(int argc, char** argv) try {
    const char* home = std::getenv("HOME");
    const fs::path root = home ? home : "";
    const auto state_path = root / ".cache/qs_calendar_state";
    const auto holidays_path = root / ".config/quickshell/holidays.txt";
    if (argc < 2) {
        std::cout << output(load_state(state_path), load_holidays(holidays_path)) << '\n';
        return 0;
    }

    const std::string_view cmd = argv[1];
    if (cmd == "listen") {
        listen(state_path, load_holidays(holidays_path));
    } else if (cmd == "today" || cmd == "reset") {
        save_state(state_path, today_state());
    } else if (cmd == "next" || cmd == "prev" || cmd == "next_year" || cmd == "prev_year") {
        auto state = load_state(state_path);
        const int delta = (cmd == "next" || cmd == "next_year") ? 1 : -1;
        if ((cmd == "next" || cmd == "prev") && state.mode == "month") {
            state.month = step(state.month, delta);
            if (state.month > 12) { state.month = 1; state.year = step(state.year, 1); }
            else if (state.month < 1) { state.month = 12; state.year = step(state.year, -1); }
        } else state.year = step(state.year, delta);
        save_state(state_path, state);
    } else if (cmd == "toggle_mode") {
        auto state = load_state(state_path);
        state.mode = state.mode == "month" ? "year" : "month";
        save_state(state_path, state);
    } else if (cmd == "select_month") {
        if (argc < 3) {
            std::cerr << "Укажите номер месяца (1-12)\n";
            return 1;
        }
        const Number month = parse_int(argv[2]);
        if (month >= 1 && month <= 12) {
            auto state = load_state(state_path);
            state.month = month;
            state.mode = "month";
            save_state(state_path, state);
        }
    } else {
        std::cerr << "Unknown command\n";
        return 1;
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
