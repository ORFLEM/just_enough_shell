#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <toml++/toml.hpp>
#include <unistd.h>

namespace JES {
struct LockPreview {
    using Clock = std::chrono::steady_clock;
    struct Node {
        bool enabled;
        float x, y, scale = 1.f;
        // Width and body height are independent fractions of the canvas.
        // Zero carries forward the dimensions of layouts saved before corner resizing.
        float width = 0.f, height = 0.f;
    };
    struct Box {
        float x, y, w, h;
        bool overlaps(const Box& other, float gap = 0.f) const {
            return x < other.x + other.w + gap && x + w + gap > other.x &&
                   y < other.y + other.h + gap && y + h + gap > other.y;
        }
    };
    using Layout = std::array<Node, 4>;
    std::array<Layout, 2> layouts{{
        Layout{{{true,.50f,.46f}, {true,.50f,.21f}, {false,.80f,.23f}, {false,.50f,.79f}}},
        Layout{{{true,.50f,.45f}, {false,.50f,.27f}, {false,.50f,.73f}, {false,.50f,.85f}}}
    }};
    bool open = false, aod = false, editing = false, grid = false, snap = true;
    bool hide_cursor = true, aod_enabled = true;
    int selected = 0, dragging = -1;
    Node origin{true,.50f,.50f};
    int resizing = -1;
    bool resize_dirty = false;
    Node resize_before{true,.50f,.50f};
    Box resize_from{};
    std::string clock, date, weather, track, artist, error, background;
    std::string background_kind = "image";
    Clock::time_point flashed{}, rejected{};
    inline static constexpr std::array names{"clock", "date", "weather", "music"};
    inline static constexpr std::array labels{"Часы", "Дата", "Погода", "Музыка"};

    Layout& page() { return layouts[aod ? 1 : 0]; }
    const Layout& page() const { return layouts[aod ? 1 : 0]; }
    std::string label(int i) const { return labels.at(i); }
    bool enabled(int i) const { return page().at(i).enabled; }
    float scale(int i) const { return page().at(i).scale; }
    std::string scale_label() const { return std::to_string(int(std::lround(100.f * scale(selected)))) + "%"; }
    float position(float normal, float area, float box) const {
        return std::clamp(normal * area - box * .5f, 0.f, std::max(0.f, area - box));
    }
    float feedback_height() const { return 36.f; }
    float reserve(int i) const { return i == 0 && !aod ? feedback_height() : 0.f; }
    float min_width(int i, float w) const { return std::min(w, i == 0 ? 116.f : 64.f); }
    float max_body(int i, float h) const {
        return std::max(0.f, i == 0 ? std::min(h * .72f, h * .80f - reserve(i)) : h);
    }
    float min_body(int i, float h) const { return std::min(max_body(i,h), i == 0 ? 42.f : 29.f); }
    Box raw_box(int i, float w, float h) const {
        const auto& node = page().at(i);
        const float frac_w = node.width > 0 ? node.width : (i == 0 ? .72f : .38f) * node.scale;
        const float frac_h = node.height > 0 ? node.height : (i == 0 ? .28f : .12f) * node.scale;
        const float bw = std::clamp(w * frac_w, min_width(i,w), w);
        const float body = std::clamp(h * frac_h, min_body(i,h), max_body(i,h));
        const float bh = body + reserve(i);
        const float y = std::clamp(node.y * h - body * .5f, 0.f, std::max(0.f, h - bh));
        return {position(node.x, w, bw), y, bw, bh};
    }
    Box box(int i, float w, float h) const {
        const Box target = raw_box(i, w, h);
        if (i == 0) return target;
        constexpr float gap = 5.f;
        const Box protected_area = raw_box(0, w, h);
        if (!target.overlaps(protected_area, gap)) return target;
        // Fit to the nearest free strip. Prefer moving the whole widget;
        // shrink only if no strip has room for its saved size on this output.
        const float right = protected_area.x + protected_area.w + gap;
        const float bottom = protected_area.y + protected_area.h + gap;
        const std::array strips{
            Box{0, 0, w, protected_area.y - gap},
            Box{0, bottom, w, h - bottom},
            Box{0, 0, protected_area.x - gap, h},
            Box{right, 0, w - right, h},
        };
        Box best{};
        float best_cost = INFINITY;
        bool best_full = false;
        for (const auto& strip : strips) {
            if (strip.w <= 0.f || strip.h <= 0.f) continue;
            const float bw = std::min(target.w, strip.w), bh = std::min(target.h, strip.h);
            const bool full = bw == target.w && bh == target.h;
            if (best_full && !full) continue;
            const float bx = strip.x + std::clamp(target.x - strip.x, 0.f, strip.w - bw);
            const float by = strip.y + std::clamp(target.y - strip.y, 0.f, strip.h - bh);
            const float dx = bx - target.x, dy = by - target.y;
            const float dw = bw - target.w, dh = bh - target.h;
            const float cost = dx * dx + dy * dy + 4.f * (dw * dw + dh * dh);
            if ((full && !best_full) || cost < best_cost) {
                best = {bx, by, bw, bh};
                best_cost = cost;
                best_full = full;
            }
        }
        return best;
    }
    float box_x(int i, float w, float h) const { return box(i, w, h).x; }
    float box_y(int i, float w, float h) const { return box(i, w, h).y; }
    float box_w(int i, float w, float h) const { return box(i, w, h).w; }
    float box_h(int i, float w, float h) const { return box(i, w, h).h; }
    float text_size(int i, float w, float h) const {
        const auto b = box(i, w, h);
        if (i != 0) return std::min(b.h * .32f, b.w * .17f);
        const float body_h = b.h - reserve(i);
        return std::min(body_h * .78f, b.w * (aod ? .196f : .149f));
    }
    void select(int i) { if (i >= 0 && i < 4) selected = i; }
    void toggle_preview(const std::string& mode) {
        if (open && (mode == "pulse" || mode == "error")) {
            if (mode == "pulse") flash(); else reject();
            return;
        }
        if (mode == "close" || (mode.empty() && open)) { close(); return; }
        if (!open) load();
        open = true;
        aod = mode == "aod" || mode == "aod-edit";
        editing = mode == "edit" || mode == "aod-edit";
        selected = 0;
        if (mode == "pulse") flash();
        if (mode == "error") reject();
    }
    void reset_feedback() { flashed = {}; rejected = {}; }
    void close() { end_drag(); end_resize(); open = false; reset_feedback(); }
    void switch_mode() { end_drag(); end_resize(); aod = !aod; reset_feedback(); }
    void toggle_editor() { end_drag(); end_resize(); editing = !editing; }
    void toggle_grid() { grid = !grid; }
    void toggle_snap() { snap = !snap; }
    void toggle_cursor() {
        hide_cursor = !hide_cursor;
        if (!save()) hide_cursor = !hide_cursor;
    }
    void flash() { if (!aod) { rejected = {}; flashed = Clock::now(); } }
    void reject() { if (!aod) { flashed = {}; rejected = Clock::now(); } }
    float feedback(Clock::time_point since, float hold, float fade) const {
        if (aod || since == Clock::time_point{}) return 0.f;
        const float elapsed = std::chrono::duration<float>(Clock::now() - since).count();
        return std::clamp(1.f - (elapsed - hold) / fade, 0.f, 1.f);
    }
    float pulse() const { return feedback(flashed, 0.f, .36f); }
    float failure() const { return feedback(rejected, 1.f, .25f); }
    void update_clock() {
        const auto now = std::time(nullptr);
        std::tm time{};
        localtime_r(&now, &time);
        char buffer[32]{};
        std::strftime(buffer, sizeof(buffer), aod ? "%H:%M" : "%H:%M:%S", &time);
        clock = buffer;
    }
    void toggle_module(int i) {
        if (i <= 0 || i >= 4) return;
        select(i);
        auto& node = page()[i];
        node.enabled = !node.enabled;
        save();
    }
    void resize(float by) {
        if (!std::isfinite(by)) return;
        auto& node = page()[selected];
        const auto next = std::clamp(node.scale + by, .65f, 1.55f);
        const auto ratio = next / node.scale;
        if (node.width > 0) node.width = std::min(1.f, node.width * ratio);
        if (node.height > 0) node.height = std::min(1.f, node.height * ratio);
        node.scale = next;
        save();
    }
    void start_drag(int i, float w, float h) {
        if (!editing || resizing >= 0 || !enabled(i) || w <= 0 || h <= 0) return;
        select(i);
        dragging = i;
        origin = page()[i];
        const Box visible = box(i, w, h);
        origin.x = (visible.x + visible.w * .5f) / w;
        origin.y = (visible.y + (visible.h - (!aod && i == 0 ? feedback_height() : 0.f)) * .5f) / h;
    }
    static float snapped(float value, bool grid, bool snap, int divisions, float box_fraction) {
        if (snap && grid) value = std::round(value * divisions) / divisions;
        else if (snap && std::abs(value - .5f) < .024f) value = .5f;
        const float edge = std::clamp(box_fraction * .5f, .025f, .5f);
        return std::clamp(value, edge, 1.f - edge);
    }
    void drag(int i, double dx, double dy, float w, float h) {
        if (dragging != i || w <= 0 || h <= 0 || !std::isfinite(dx) || !std::isfinite(dy)) return;
        auto& item = page()[i];
        const auto b = raw_box(i, w, h);
        item.x = snapped(origin.x + float(dx) / w, grid, snap, 8, b.w / w);
        const float reserve = (!aod && i == 0) ? feedback_height() / h : 0.f;
        const float body = b.h / h - reserve;
        item.y = std::min(snapped(origin.y + float(dy) / h, grid, snap, 6, body),
                          std::max(.5f, 1.f - reserve - body * .5f));
    }
    void end_drag() {
        if (dragging < 0) return;
        dragging = -1;
        save();
    }
    void start_resize(int i, float w, float h) {
        if (!editing || dragging >= 0 || resizing >= 0 || !enabled(i) || w <= 0 || h <= 0) return;
        select(i);
        resizing = i;
        resize_dirty = false;
        resize_before = page()[i];
        resize_from = box(i, w, h);
    }
    void drag_resize(int i, double dx, double dy, float w, float h) {
        if (resizing != i || w <= 0 || h <= 0 || !std::isfinite(dx) || !std::isfinite(dy)) return;
        if (dx == 0. && dy == 0.) {
            page()[i] = resize_before;
            resize_dirty = false;
            return;
        }
        const float left = resize_from.x;
        const float bottom = resize_from.y + resize_from.h;
        const float reserved = reserve(i);
        const float max_w = std::max(0.f, w - left);
        const float max_h = std::max(0.f, std::min(bottom - reserved, max_body(i,h)));
        const float smallest_w = std::min({min_width(i,w), max_w, resize_from.w});
        const float smallest_h = std::min({min_body(i,h), max_h, resize_from.h - reserved});
        float bw = std::clamp(resize_from.w + float(dx), smallest_w, max_w);
        float body = std::clamp(resize_from.h - reserved - float(dy), smallest_h, max_h);
        if (i != 0) {
            constexpr float gap = 5.f;
            const Box clock_box = raw_box(0, w, h);
            if (Box{left, bottom - body, bw, body}.overlaps(clock_box, gap)) {
                const float allowed_w = clock_box.x - gap - left;
                const float allowed_h = bottom - clock_box.y - clock_box.h - gap;
                const bool can_limit_w = resize_from.w <= allowed_w + .01f;
                const bool can_limit_h = resize_from.h <= allowed_h + .01f;
                if (can_limit_w && (!can_limit_h || bw - allowed_w <= body - allowed_h))
                    bw = std::max(0.f, allowed_w);
                else if (can_limit_h)
                    body = std::max(0.f, allowed_h);
                else
                    return;
            }
        }
        if (bw <= 0.f || body <= 0.f) return;
        auto& item = page()[i];
        item.width = bw / w;
        item.height = body / h;
        item.x = (left + bw * .5f) / w;
        item.y = (bottom - reserved - body * .5f) / h;
        resize_dirty = true;
    }
    void end_resize(bool cancelled = false) {
        if (resizing < 0) return;
        const int i = resizing;
        resizing = -1;
        if (resize_dirty && (cancelled || !save())) page()[i] = resize_before;
        resize_dirty = false;
    }
    std::string image() const { return aod || background_kind != "image" ? "" : background; }
    std::string video() const { return aod || background_kind != "video" ? "" : background; }
    bool set_background(const std::string& path, const std::string& kind = "image") {
        if (aod || (kind != "image" && kind != "video")) return false;
        if (!path.empty()) {
            const std::filesystem::path media(path);
            std::error_code ec;
            if (!media.is_absolute() || !std::filesystem::is_regular_file(media, ec)) {
                error = "Файл фона недоступен";
                return false;
            }
        }
        const auto previous = background, previous_kind = background_kind;
        background = path;
        background_kind = path.empty() ? "image" : kind;
        if (save()) return true;
        background = previous;
        background_kind = previous_kind;
        return false;
    }
    void reset_background() { set_background(""); }
    void toggle_aod_enabled() {
        aod_enabled = !aod_enabled;
        if (!save()) aod_enabled = !aod_enabled;
    }
    static std::filesystem::path file() {
        const auto* home = std::getenv("HOME");
        return home && *home ? std::filesystem::path(home) / ".config/JES/lock-preview.toml" : std::filesystem::path{};
    }
    void load() {
        const auto path = file();
        if (path.empty() || !std::filesystem::exists(path)) return;
        try {
            const auto doc = toml::parse_file(path.string());
            const int version = doc["version"].value_or(0);
            auto decoded = layouts;
            for (std::size_t page = 0; page < 2; ++page) {
                const auto key = page ? "aod" : "glance";
                if (version == 1) {
                    const auto* slots = doc[key].as_array();
                    if (!slots || slots->size() != 6) { error = "Неверная старая раскладка"; return; }
                    for (int i = 1; i < 4; ++i) decoded[page][i].enabled = false;
                    for (std::size_t slot = 0; slot < 6; ++slot) {
                        auto name = (*slots)[slot].value_or(std::string{});
                        for (int i = 1; i < 4; ++i) {
                            if (name != names[i] || decoded[page][i].enabled) continue;
                            decoded[page][i] = {true, (float(slot % 3) + .5f) / 3.f, slot < 3 ? .19f : .81f};
                        }
                    }
                } else if (version == 2) {
                    for (int i = 0; i < 4; ++i) {
                        auto entry = doc[key][names[i]];
                        auto& node = decoded[page][i];
                        const auto safe = [&](const char* name, float fallback, float low, float high) {
                            auto n = entry[name].value<double>();
                            return n && std::isfinite(*n) ? std::clamp(float(*n), low, high) : fallback;
                        };
                        node = {i == 0 || entry["enabled"].value_or(node.enabled),
                                safe("x",node.x,.0f,1.f), safe("y",node.y,.0f,1.f),
                                safe("scale",node.scale,.65f,1.55f),
                                safe("width",0.f,0.f,1.f), safe("height",0.f,0.f,1.f)};
                    }
                } else { error = "Неизвестная версия раскладки"; return; }
            }
            layouts = decoded;
            if (version == 2) background = doc["background"].value_or(std::string{});
            background_kind = doc["background_kind"].value_or(std::string("image")) == "video" ? "video" : "image";
            aod_enabled = doc["aod_enabled"].value_or(true);
            hide_cursor = doc["hide_cursor"].value_or(true);
            error.clear();
        } catch (const std::exception&) { error = "Не удалось прочитать раскладку"; }
    }
    bool save() {
        const auto path = file();
        if (path.empty()) return false;
        const auto tmp = path.string() + "." + std::to_string(getpid()) + ".tmp";
        try {
            std::filesystem::create_directories(path.parent_path());
            toml::table root{{"version", 2}, {"background", background}, {"hide_cursor", hide_cursor}, {"background_kind", background_kind}, {"aod_enabled", aod_enabled}};
            for (std::size_t page = 0; page < 2; ++page) {
                toml::table group;
                for (int i = 0; i < 4; ++i) {
                    const auto& node = layouts[page][i];
                    toml::table entry{{"enabled", node.enabled},
                        {"x", double(node.x)}, {"y", double(node.y)}, {"scale", double(node.scale)}};
                    if (node.width > 0) entry.insert("width", double(node.width));
                    if (node.height > 0) entry.insert("height", double(node.height));
                    group.insert(names[i], std::move(entry));
                }
                root.insert(page ? "aod" : "glance", std::move(group));
            }
            std::ofstream out(tmp);
            out.exceptions(std::ios::failbit | std::ios::badbit);
            out << "# Центр, ширина и высота содержимого: доли 0…1. AOD всегда на чёрном фоне.\n"
                << toml::toml_formatter{root} << '\n';
            out.close();
            std::filesystem::rename(tmp, path);
            error.clear();
            return true;
        } catch (const std::exception&) {
            std::error_code ec;
            std::filesystem::remove(tmp, ec);
            error = "Не удалось сохранить раскладку";
            return false;
        }
    }
};
}
