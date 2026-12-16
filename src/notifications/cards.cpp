#include "notifications/cards.hpp"
#include "jes_lib/rounded_geometry.hpp"
#include "notifications/card.facet.hpp"

#include "jes_components.hpp"

#include <vw/notifications.hpp>
#include <vw/text.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <limits>
#include <ranges>
#include <string_view>
#include <vector>
#include <cerrno>
#include <mutex>
#include <optional>
#include <utility>
#include <sys/eventfd.h>
#include <unistd.h>

namespace JES {
namespace {
namespace notifications = vw::notifications;
using Clock = std::chrono::steady_clock;

struct Motion {
    float from = 0, target = 0;
    Clock::time_point started{};
    double seconds = 0;
    bool easing_in = false;

    float sample(float next, double duration, Clock::time_point now, bool exit = false) {
        const auto value_at = [&] {
            const double elapsed = std::chrono::duration<double>(now - started).count();
            const auto t = seconds <= 0 ? 1.f : static_cast<float>(std::clamp(elapsed / seconds, 0., 1.));
            const float u = 1 - t;
            return std::lerp(from, target, easing_in ? t * t * t : 1 - u * u * u);
        };
        if (next != target) {
            from = value_at();
            target = next;
            started = now;
            seconds = duration;
            easing_in = exit;
        }
        if (duration <= 0) seconds = 0;
        const float value = value_at();
        if (std::abs(value - target) > .01f) vw::request_animation_continuation();
        return value;
    }
};

// Facet displays plain text. Keep the text inside the supported notification
// tags and decode XML entities without treating arbitrary angle brackets as markup.
std::string plain_body(std::string_view input) {
    std::string output;
    output.reserve(input.size());
    for (std::size_t i = 0; i < input.size();) {
        if (input[i] == '<') {
            const auto end = input.find('>', i + 1);
            if (end != input.npos) {
                auto tag = input.substr(i + 1, end - i - 1);
                const auto name = tag.substr(0, tag.find_first_of(" \t/"));
                if (name == "a" || name == "b" || name == "i" || name == "u" || name == "img" ||
                    tag == "/a" || tag == "/b" || tag == "/i" || tag == "/u" || name == "br") {
                    if (name == "br") output += '\n';
                    i = end + 1;
                    continue;
                }
            }
        } else if (input[i] == '&') {
            const auto entity = input.substr(i);
            const auto entities = {std::pair{"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'},
                                   {"&quot;", '"'}, {"&apos;", '\''}};
            const auto found = std::ranges::find_if(entities, [&](const auto& entry) {
                return entity.starts_with(entry.first);
            });
            if (found != entities.end()) {
                output += found->second;
                i += std::string_view(found->first).size();
                continue;
            }
        }
        output += input[i++];
    }
    return output;
}

struct Card {
    notifications::Notification notification;
    std::string widget_id, app_name, summary, body, time;
    Motion horizontal{1, 1}, vertical;
    bool placed = false;
    bool leaving = false;

    void update(const notifications::Notification& next) {
        notification = next;
        widget_id = "notification." + std::to_string(next.id);
        app_name = next.app_name;
        summary = next.summary;
        body = plain_body(next.body);
        const auto timestamp = static_cast<std::time_t>(next.timestamp);
        std::tm local{};
        localtime_r(&timestamp, &local);
        char buffer[8]{};
        std::strftime(buffer, sizeof(buffer), "%H:%M", &local);
        time = buffer;
        leaving = false;
    }
};

struct ActionButton {
    std::string action_key, label;
    unsigned index;
    float x, y, width;
};

struct Layout {
    float edge, header_edge, small, header, capsule, time_y, close_size, close_width, capsule_radius;
    float text_x, summary_y, body_y, height;
    std::vector<ActionButton> buttons;
};

Layout measure(const Card& card, float width, bool has_image) {
    const float edge = std::clamp(theme.margins, 4.f, 18.f);
    const float gap = std::max(2.f, theme.spacing * .5f);
    const float small = std::max(8.f, theme.fontSize - 1);
    const float text_x = edge + (has_image ? 40 + gap : 0);
    const float text_width = width - text_x - edge;
    vw::Scene scratch;
    const auto [time_width, time_height] = vw::add_text(scratch, card.time, theme.fontFamily,
        theme.fs("caption"), vw::weight::regular, {});
    const float header = std::max(24.f, std::ceil(time_height + 4));
    const float close_width = header;
    const float capsule = std::ceil(time_width) + close_width + 10.f;
    const auto text_height = [&](const std::string& value, float font, int lines) {
        return value.empty() ? 0.f : vw::add_text(scratch, value, theme.fontFamily, font,
            vw::weight::regular, {}, {.max_width = text_width, .max_lines = lines}).second + gap;
    };
    const float summary_y = edge + header + gap;
    const float body_y = summary_y + text_height(card.summary, theme.fontSize, 1);
    float y = body_y + text_height(card.body, small, 3);
    std::vector<ActionButton> buttons;
    const auto& actions = card.notification.actions;
    const unsigned columns = std::max(1u, std::min(3u, static_cast<unsigned>(actions.size())));
    const float button_width = (text_width - (columns - 1) * gap) / columns;
    for (unsigned index = 0; index < actions.size() && index < 12; ++index) {
        const auto& action = actions[index];
        buttons.push_back({action.key, action.label, index,
            text_x + (index % columns) * (button_width + gap), y + (index / columns) * (28 + gap), button_width});
    }
    if (!buttons.empty()) y = buttons.back().y + 28;
    const float height=std::max(y,edge+(has_image?40.f:0.f))+edge;
    const float outer=rounded_geometry::fit_radius(theme.mainRad,width,height);
    const float header_edge=rounded_geometry::end_inset(outer,edge)+.5f;
    const float capsule_radius=rounded_geometry::inner_radius(outer,edge,capsule,header);
    return {edge, header_edge, small, header, capsule, (header - time_height) / 2,
            std::clamp(header-8.f,14.f,20.f), close_width, capsule_radius,
            text_x, summary_y, body_y, height,
            std::move(buttons)};
}

struct CardActions {
    std::function<void()> dismiss_local;
    void dismiss(std::uint32_t id) const {
        if (id) notifications::dismiss(id);
        else dismiss_local();
    }
    void clear() const { notifications::clear(); }
    void right_click(std::uint32_t id) const { if (id) clear(); else dismiss(id); }
    void invoke(std::uint32_t id, const std::string& key) const { notifications::invoke(id, key); }
};

void play_arrival_sound() {
    const auto* home = std::getenv("HOME");
    if (!home || !*home) return;
    for (const char* path : {".config/quickshell/notifications/mes.ogg", ".local/JES/quickshell/notifications/mes.ogg"}) {
        const auto sound = std::filesystem::path(home) / path;
        std::error_code ec;
        if (!std::filesystem::is_regular_file(sound, ec)) continue;
        try { vw::spawn({"pw-play", sound.string()}); }
        catch (const std::exception& e) { std::cerr << "[notifications] " << e.what() << '\n'; }
        break;
    }
}

std::string image_file(const notifications::Notification& item) {
    for (const auto* path : {&item.image, &item.icon}) {
        std::error_code ec;
        if (!path->empty() && std::filesystem::is_regular_file(*path, ec)) return *path;
    }
    return {};
}
}

struct NotificationCards::State {
    std::uint64_t generation = std::numeric_limits<std::uint64_t>::max();
    bool quiet = false;
    std::vector<Card> cards;
    spectralium::ButtonFrame::States buttons;
    const int screenshot_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    std::mutex screenshot_mutex;
    struct Pending { std::string filename, output; };
    std::optional<Pending> pending;
    std::optional<Card> screenshot;
    std::string screenshot_output;
    Clock::time_point screenshot_expires{};
    CardActions actions{[this] {
        if (!screenshot) return;
        screenshot->leaving = true;
    }};
    ~State() { if (screenshot_fd >= 0) ::close(screenshot_fd); }

    void sync() {
        const auto version = notifications::generation();
        if (version == generation) return;
        generation = version;
        const auto popups = quiet ? std::vector<notifications::Notification>{} : notifications::popups();
        auto previous = std::exchange(cards, {});
        cards.reserve(popups.size() + previous.size());
        bool arrived = false;
        for (const auto& popup : popups) {
            auto existing = std::ranges::find_if(previous, [&](const Card& card) {
                return card.notification.id == popup.id;
            });
            if (existing == previous.end()) {
                cards.emplace_back();
                arrived = true;
            } else {
                cards.push_back(std::move(*existing));
                existing->notification.id = 0;
            }
            cards.back().update(popup);
        }
        for (auto& card : previous) if (card.notification.id && card.placed) {
            card.leaving = true;
            cards.push_back(std::move(card));
        }
        if (arrived) play_arrival_sound();
    }
};

NotificationCards::NotificationCards() : state_(std::make_unique<State>()) {}
NotificationCards::~NotificationCards() = default;

void NotificationCards::set_quiet(bool quiet) {
    if (state_->quiet == quiet) return;
    state_->quiet = quiet;
    state_->generation = std::numeric_limits<std::uint64_t>::max();
    notifications::set_do_not_disturb(quiet);
}

int NotificationCards::screenshot_event_fd() const { return state_->screenshot_fd; }

void NotificationCards::post_screenshot(std::string filename, std::string output) {
    auto& state = *state_;
    if (state.screenshot_fd < 0) return;
    {
        std::lock_guard lock(state.screenshot_mutex);
        state.pending = State::Pending{std::move(filename), std::move(output)};
    }
    const std::uint64_t one = 1;
    while (::write(state.screenshot_fd, &one, sizeof(one)) < 0 && errno == EINTR) {}
}

bool NotificationCards::drain_screenshot() {
    auto& state = *state_;
    std::uint64_t count;
    if (::read(state.screenshot_fd, &count, sizeof(count)) != sizeof(count)) return false;
    std::optional<State::Pending> item;
    {
        std::lock_guard lock(state.screenshot_mutex);
        item = std::exchange(state.pending, std::nullopt);
    }
    if (!item) return false;
    notifications::Notification notice{};
    notice.id = 0; // Internal screenshot card; not a desktop notification server ID.
    notice.app_name = "JES Screenpicker";
    notice.summary = "Screenshot saved";
    notice.timestamp = std::time(nullptr);
    state.screenshot.emplace().update(notice);
    state.screenshot->body = std::move(item->filename); // Literal filename, not markup.
    state.screenshot->widget_id = "notification.jes.screenshot";
    state.screenshot_output = std::move(item->output);
    state.screenshot_expires = Clock::now() + std::chrono::seconds(4);
    return true;
}

void NotificationCards::draw(vw::Ui& ui, const std::function<void(const std::string&,float)>& pulse,
                             bool server_available) {
    auto& state = *state_;
    if (server_available) state.sync();
    const auto now = Clock::now();
    if (state.screenshot && now >= state.screenshot_expires) state.screenshot->leaving = true;
    const auto output = vw::current_output();
    const bool show_screenshot = state.screenshot &&
        (state.screenshot_output.empty() || state.screenshot_output == output.name);
    std::vector<Card*> cards;
    if (show_screenshot) cards.push_back(&*state.screenshot);
    for (auto& card : state.cards) cards.push_back(&card);
    if (cards.empty()) return;

    spectralium::ButtonFrame frame(state.buttons);
    const float inset = std::max(0.f, theme.wtw);
    const float available = output.height
        ? std::max(1.f, float(output.height) - theme.panelHeight() - inset * 3) : 900.f;
    const bool with_image = std::ranges::any_of(state.cards, [](const Card& card) {
        return !image_file(card.notification).empty();
    });
    const float width = std::clamp(output.width ? float(output.width) - 2 * inset : 380.f, 200.f, with_image ? 380.f : 360.f);
    const float gap = std::max(0.f, theme.spacing);
    float next_y = 0, surface_height = 0;
    std::vector<std::array<std::int32_t, 4>> regions;
    for (auto* pointer : cards) {
        auto& card = *pointer;
        if (!card.leaving && next_y >= available) continue;
        const auto image = image_file(card.notification);
        const auto layout = measure(card, width, !image.empty());
        const float y_target = card.leaving ? card.vertical.target : next_y;
        if (!card.leaving) next_y += layout.height + gap;
        if (y_target + layout.height > available) continue;
        if (!card.placed) {
            card.vertical = {y_target, y_target};
            card.placed = true;
            if (card.notification.id && !state.quiet && !card.leaving && pulse) pulse(output.name,inset+y_target+layout.height*.5f);
        }

        const float y = card.vertical.sample(y_target, .25 * theme.animations, now);
        const float slide = card.horizontal.sample(card.leaving ? 1.f : 0.f,
            (card.leaving ? .30 : .35) * theme.animations, now, card.leaving);
        const float x = width * slide;
        if (card.leaving && slide >= .999f) continue;
        surface_height = std::max(surface_height, y + layout.height);
        const auto id = card.notification.id;
        const bool has_default = std::ranges::any_of(card.notification.actions,
            [](const auto& action) { return action.key == "default"; });
        const auto begin = ui.scene().rectangles.size();
        if (!card.leaving) {
            ui.hit_area({.width = width, .height = layout.height, .input = {
                .on_click = [id, has_default, actions = &state.actions](const vw::ClickEvent& event) {
                    if (!event.left()) return;
                    if (has_default) actions->invoke(id, "default");
                    else actions->dismiss(id);
                },
                .on_right_click = [id, actions = &state.actions](const vw::ClickEvent&) { actions->right_click(id); }
            }});
            if (std::ceil(x) < width)
                regions.push_back({static_cast<int>(std::ceil(x)), static_cast<int>(std::floor(y)),
                    static_cast<int>(std::ceil(width) - std::ceil(x)), static_cast<int>(std::ceil(layout.height))});
        }
        views::NotificationCard(ui, card, state.actions, width, layout.height, layout);
        if (!image.empty()) {
            try {
                ui.image({.path = image, .width = 40, .height = 40, .fit = vw::ImageFit::cover,
                    .radius = std::max(0.f, theme.mainRad - layout.edge), .place = {layout.edge, (layout.height - 40) / 2}});
            } catch (const std::exception&) {
                // App-provided artwork can be unreadable or disappear mid-frame.
            }
        }
        const vw::Widget group{begin, ui.scene().rectangles.size(), width, layout.height};
        ui.move(group, x, y);
        ui.clip(group, {.x = 0, .y = 0, .width = width, .height = available});
    }
    std::erase_if(state.cards, [&](Card& card) {
        return card.leaving && (!card.placed ||
            card.horizontal.sample(1, .30 * theme.animations, now, true) >= .999f);
    });
    if (show_screenshot && state.screenshot->leaving &&
            (!state.screenshot->placed ||
             state.screenshot->horizontal.sample(1, .30 * theme.animations, now, true) >= .999f))
        state.screenshot.reset();
    if (surface_height <= 0) return;
    ui.surface({.width = width, .height = std::min(available, std::ceil(surface_height)),
        .anchor = vw::anchor::top | vw::anchor::right, .layer = vw::Layer::top,
        .margin = {static_cast<int>(inset), static_cast<int>(inset), 0, 0},
        .exclusive_zone = 0, .surface_namespace = "jes-notifications", .output=output.name,
        .input_regions = std::move(regions), .refresh_interval = show_screenshot ? .25 : 1.0});
}
}
