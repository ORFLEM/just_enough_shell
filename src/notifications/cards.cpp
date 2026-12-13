#include "notifications/cards.hpp"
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
    float edge, small, header, capsule, time_y, close_size, text_x, summary_y, body_y, height;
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
    const float header = std::max(14.f, std::ceil(time_height + 2));
    const float capsule = std::ceil(time_width) + 22;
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
    return {edge, small, header, capsule, (header - time_height) / 2, std::max(9.f, theme.fs("caption")),
            text_x, summary_y, body_y, std::max(y, edge + (has_image ? 40 : 0)) + edge,
            std::move(buttons)};
}

struct CardActions {
    void dismiss(std::uint32_t id) const { notifications::dismiss(id); }
    void clear() const { notifications::clear(); }
    void invoke(std::uint32_t id, const std::string& key) const { notifications::invoke(id, key); }
};

const CardActions card_actions;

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

void NotificationCards::draw(vw::Ui& ui, const std::function<void(const std::string&,float)>& pulse) {
    auto& state = *state_;
    state.sync();
    if (state.cards.empty()) return;

    spectralium::ButtonFrame frame(state.buttons);
    const auto now = Clock::now();
    const float inset = std::max(0.f, theme.wtw);
    const auto output = vw::current_output();
    const float available = output.height
        ? std::max(1.f, float(output.height) - theme.panelHeight() - inset * 3) : 900.f;
    const bool with_image = std::ranges::any_of(state.cards, [](const Card& card) {
        return !image_file(card.notification).empty();
    });
    const float width = std::clamp(output.width ? float(output.width) - 2 * inset : 380.f, 200.f, with_image ? 380.f : 360.f);
    const float gap = std::max(0.f, theme.spacing);
    float next_y = 0, surface_height = 0;
    std::vector<std::array<std::int32_t, 4>> regions;
    for (auto& card : state.cards) {
        if (!card.leaving && next_y >= available) continue;
        const auto image = image_file(card.notification);
        const auto layout = measure(card, width, !image.empty());
        const float y_target = card.leaving ? card.vertical.target : next_y;
        if (!card.leaving) next_y += layout.height + gap;
        if (y_target + layout.height > available) continue;
        if (!card.placed) {
            card.vertical = {y_target, y_target};
            card.placed = true;
            if (!state.quiet && !card.leaving && pulse) pulse(output.name,inset+y_target+layout.height*.5f);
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
                .on_click = [id, has_default](const vw::ClickEvent& event) {
                    if (!event.left()) return;
                    if (has_default) card_actions.invoke(id, "default");
                    else card_actions.dismiss(id);
                },
                .on_right_click = [](const vw::ClickEvent&) { card_actions.clear(); }
            }});
            if (std::ceil(x) < width)
                regions.push_back({static_cast<int>(std::ceil(x)), static_cast<int>(std::floor(y)),
                    static_cast<int>(std::ceil(width) - std::ceil(x)), static_cast<int>(std::ceil(layout.height))});
        }
        views::NotificationCard(ui, card, card_actions, width, layout.height, layout);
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
    if (surface_height <= 0) return;
    ui.surface({.width = width, .height = std::min(available, std::ceil(surface_height)),
        .anchor = vw::anchor::top | vw::anchor::right, .layer = vw::Layer::top,
        .margin = {static_cast<int>(inset), static_cast<int>(inset), 0, 0},
        .exclusive_zone = 0, .surface_namespace = "jes-notifications", .output=output.name, .input_regions = std::move(regions)});
}
}
