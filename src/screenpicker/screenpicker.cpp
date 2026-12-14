#include "screenpicker/screenpicker.hpp"
#include "screenpicker/selection.facet.hpp"
#include "jes_theme.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <format>
#include <fcntl.h>
#include <iostream>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace JES {
namespace {
namespace fs = std::filesystem;
using namespace std::chrono_literals;

bool run(std::vector<std::string> arguments, const char* input = nullptr) {
    std::vector<char*> argv;
    for (auto& argument : arguments) argv.push_back(argument.data());
    argv.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0) return false;
    int result = input ? posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, input, O_RDONLY, 0) : 0;
    pid_t pid;
    if (result == 0) result = posix_spawnp(&pid, argv.front(), &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    if (result != 0) return false;

    int status;
    pid_t reaped;
    do { reaped = waitpid(pid, &status, 0); } while (reaped < 0 && errno == EINTR);
    return reaped == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

fs::path capture_region(const std::string& geometry) {
    const auto* home = std::getenv("HOME");
    if (!home || !*home) throw std::runtime_error("HOME is unset");
    const auto dir = fs::path(home) / "Screenshots";
    fs::create_directories(dir);
    auto temporary = (dir / ".jes-XXXXXX.png").string();
    const int fd = mkstemps(temporary.data(), 4);
    if (fd < 0) throw std::runtime_error("could not create screenshot file");
    ::close(fd);
    struct Cleanup {
        const std::string& path;
        ~Cleanup() { std::error_code ec; fs::remove(path, ec); }
    } cleanup{temporary};

    if (!run({"grim", "-g", geometry, temporary}) || fs::file_size(temporary) == 0)
        throw std::runtime_error("grim could not capture the selected region");

    const auto now = std::chrono::system_clock::now();
    const auto seconds = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
    localtime_r(&seconds, &local);
    char date[32]{};
    std::strftime(date, sizeof(date), "%Y-%m-%d_%H-%M-%S", &local);
    auto dest = dir / (std::string(date) + "_screenshot.png");
    for (int suffix = 2;; ++suffix) {
        std::error_code ec;
        fs::create_hard_link(temporary, dest, ec);
        if (!ec) break;
        if (ec != std::errc::file_exists) throw std::system_error(ec, "save screenshot");
        dest = dir / std::format("{}_screenshot-{}.png", date, suffix);
    }
    return dest;
}
}

ScreenPicker::ScreenPicker(fs::path shader, Saved saved)
    : shader_(std::move(shader).string()), saved_(std::move(saved)) {}

void ScreenPicker::activate() {
    if (capturing_) return;
    selecting_output_.clear();
    selection_ = {};
    ++generation_;
    drawn_outputs_.clear();
    opened_at_ = std::chrono::steady_clock::now();
    open_ = true;
}

void ScreenPicker::close() {
    open_ = false;
    selecting_output_.clear();
    selection_ = {};
}

void ScreenPicker::update(const vw::Output& output, const vw::DragEvent& event) {
    if (!open_ || selecting_output_ != output.name) return;
    const auto clamp = [](double value, unsigned limit) {
        return static_cast<float>(std::clamp(value, 0.0, static_cast<double>(limit)));
    };
    const float x1 = clamp(event.start_x, output.width), x2 = clamp(event.x, output.width);
    const float y1 = clamp(event.start_y, output.height), y2 = clamp(event.y, output.height);
    selection_ = {std::min(x1, x2), std::min(y1, y2), std::abs(x2 - x1), std::abs(y2 - y1)};
}

void ScreenPicker::finish(const vw::Output& output, const vw::DragEvent& event) {
    if (!open_ || selecting_output_ != output.name) return;
    update(output, event);
    const auto selection = selection_;
    close();
    if (event.cancelled || selection.width <= 5 || selection.height <= 5) return;
    const auto x = std::lround(selection.x), y = std::lround(selection.y);
    const auto width = std::lround(selection.x + selection.width) - x;
    const auto height = std::lround(selection.y + selection.height) - y;
    const auto geometry = std::format("{},{} {}x{}", output.x + x, output.y + y, width, height);

    capturing_ = true;
    capture_ = std::jthread([this, geometry, output_name = output.name, notify = notifications_](std::stop_token stop) {
        struct Reset {
            std::atomic<bool>& flag;
            ~Reset() { flag = false; }
        } reset{capturing_};
        std::this_thread::sleep_for(150ms);
        if (stop.stop_requested()) return;
        try {
            const auto dest = capture_region(geometry);
            if (notify && saved_) saved_(dest, output_name);
            if (!run({"wl-copy", "--type", "image/png"}, dest.c_str()))
                std::cerr << "[screenpicker] wl-copy failed. Screenshot saved at " << dest << '\n';
        } catch (const std::exception& e) {
            std::cerr << "[screenpicker] " << e.what() << '\n';
        }
    });
}

void ScreenPicker::draw(vw::Ui& ui, const vw::Output& output) {
    if (!open_ || !output.width || !output.height) return;
    const float width = output.width, height = output.height;
    const bool selecting = selecting_output_ == output.name &&
        (selection_.width > 2 || selection_.height > 2);
    const float seconds = .30f * theme.animations;
    const auto age = std::chrono::duration<float>(vw::animation_time() - opened_at_).count();
    const float entrance = seconds > 0.f ? std::clamp(age / seconds, 0.f, 1.f) : 1.f;
    if (entrance < 1.f) vw::request_animation_continuation();

    // Reset each output's existing tweens when reopened; don't allocate
    // permanent VW tween keys for every picker generation.
    const bool first_frame = drawn_outputs_.insert(output.name).second;
    const vw::AnimationOptions selection_animation{
        .duration = first_frame ? 0. : .18 * theme.animations, .initial = .55};
    const std::string key = "jes.screenpicker." + output.name + ".";
    if (!shader_.empty()) {
        const int columns = static_cast<int>(std::ceil(width / 131.f)) + 3;
        const int rows = static_cast<int>(std::ceil(height / 222.50635f));
        std::vector<float> alphas;
        alphas.reserve(columns * rows);
        for (int row = 0; row < rows; ++row) {
            for (int col = 0; col < columns; ++col) {
                const float x = (col - 1) * 131.f, y = row * 222.50635f;
                const bool overlap = selecting && x + 250 >= selection_.x && x <= selection_.x + selection_.width &&
                    y + 216.50635f >= selection_.y && y <= selection_.y + selection_.height;
                const auto alpha = vw::animate(key + std::to_string(row * columns + col), overlap ? 0. : selecting ? .45 : .55,
                    selection_animation);
                alphas.push_back(static_cast<float>(alpha));
            }
        }
        ui.rectangle({.width = width, .height = height, .color = theme.accent2,
            .shader = shader_, .shader_params = {static_cast<float>(columns), width, height, entrance}, .shader_data = std::move(alphas)});
    } else {
        const auto shade_alpha = vw::animate(key + "fallback-shade", selecting ? .45 : .55, selection_animation);
        const auto hole_alpha = vw::animate(key + "fallback-hole", selecting ? 0. : .55, selection_animation);
        const auto rect = [&](float x, float y, float w, float h, float alpha) {
            if (w <= 0.f || h <= 0.f || alpha <= 0.f) return;
            auto shade = theme.accent2;
            shade[3] = alpha;
            ui.rectangle({.width = w, .height = h, .color = shade, .place = {x, y}});
        };
        // Match the shader wave when the packaged shader is unavailable.
        const int strips = entrance < 1.f ? 64 : 1;
        for (int i = 0; i < strips; ++i) {
            const float x = i * width / strips, end = (i + 1) * width / strips;
            const float distance = 1.f - std::abs((x + end) / width - 1.f);
            const float t = std::clamp((entrance - .65f * distance) / .35f, 0.f, 1.f);
            const float wave = t * t * (3.f - 2.f * t);
            const float left = std::max(x, selection_.x);
            const float right = std::min(end, selection_.x + selection_.width);
            if (!selecting || right <= left) {
                rect(x, 0, end - x, height, shade_alpha * wave);
                continue;
            }
            const float bottom = selection_.y + selection_.height;
            rect(x, 0, left - x, height, shade_alpha * wave);
            rect(right, 0, end - right, height, shade_alpha * wave);
            rect(left, 0, right - left, selection_.y, shade_alpha * wave);
            rect(left, bottom, right - left, height - bottom, shade_alpha * wave);
            rect(left, selection_.y, right - left, selection_.height, hole_alpha * wave);
        }
    }

    const bool outline = selecting && selection_.width > 4 && selection_.height > 4;
    const float outline_alpha = vw::animate(key + "border", outline ? .75 : 0.,
        {.duration = selection_animation.duration, .initial = 0.});
    if (outline)
        views::ScreenSelection(ui, selection_, outline_alpha);

    ui.hit_area({.width = width, .height = height, .input = {
        .on_right_click = [this](const vw::ClickEvent&) { close(); },
        .on_drag_start = [this, output](const vw::DragEvent& event) {
            selecting_output_ = output.name;
            update(output, event);
        },
        .on_drag = [this, output, generation = generation_](const vw::DragEvent& event) {
            if (generation == generation_) update(output, event);
        },
        .on_drag_end = [this, output, generation = generation_](const vw::DragEvent& event) {
            if (generation == generation_) finish(output, event);
        }
    }});
    ui.keyboard([this](const vw::KeyEvent& event) {
        if (event.name != "Escape") return false;
        close();
        return true;
    }, vw::Keyboard::exclusive);
    ui.surface({.width = 0, .height = 0,
        .anchor = vw::anchor::top | vw::anchor::bottom | vw::anchor::left | vw::anchor::right,
        .layer = vw::Layer::overlay, .exclusive_zone = -1,
        .surface_namespace = "screenpicker", .output = output.name});
}
}
