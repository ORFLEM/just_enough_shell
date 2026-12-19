#include "lock/preview.hpp"
#include "jes_lib/jes_bundled_fonts.hpp"
#include "jes_lib/jes_font_settings.hpp"
#include "app/config_v2.hpp"
#include "app/config_timezone.hpp"
#include "lock/appearance.hpp"
#include "lock/clock_transition.hpp"
#include "jes_lib/jes_theme.hpp"
#include "lock/lock_video.hpp"
#include "roundCorners/screen_corner_mask.hpp"
#include "lock/glance_feed.hpp"
#include "lock/session.facet.hpp"

#include <vw/app.hpp>
#include <vw/host.hpp>
#include <vw/image.hpp>
#include <vw/outputs.hpp>
#include <vw/text.hpp>

#include <filesystem>
#include <cstring>
#include <iostream>
#include <utility>
#include <sys/inotify.h>
#include <sys/timerfd.h>
#include <unistd.h>

namespace {
constexpr vw::Color invisible{0.f, 0.f, 0.f, 0.f};

vw::Bitmap prepare_background(const std::string& path) {
    namespace fs = std::filesystem;
    if (path.empty()) return {};
    try {
        if (!fs::is_regular_file(path) || fs::file_size(path) > 24U * 1024U * 1024U) return {};
        const auto ext = fs::path(path).extension().string();
        if (ext != ".png" && ext != ".jpg" && ext != ".jpeg" && ext != ".webp" &&
            ext != ".PNG" && ext != ".JPG" && ext != ".JPEG" && ext != ".WEBP") return {};
        vw::Scene scratch;
        vw::add_image(scratch, path, 1920, 0, vw::Rectangle{}, vw::ImageFit::contain);
        if (scratch.rasters.empty()) return {};
        const auto& raster = scratch.rasters.back();
        return {raster.width, raster.height, raster.rgba, raster.rgba16};
    } catch (const std::exception&) {
        return {};
    }
}

// This pinned VW invalidates an iterator when fitting a new in-memory
// image. Reuse the predecoded raster as wallpaper video does instead.
void draw_background(vw::Ui& ui, const vw::Bitmap& image, float w, float h) {
    const float scale = std::max(w / image.width, h / image.height);
    auto& scene = ui.scene();
    const auto index = scene.rectangles.size();
    scene.add({.x = (w - image.width * scale) / 2.f,
        .y = (h - image.height * scale) / 2.f,
        .width = image.width * scale, .height = image.height * scale,
        .color = {1, 1, 1, 1}, .clip = {0, 0, w, h}, .visible = false});
    scene.rasters.push_back({.carrier = index, .width = image.width, .height = image.height,
        .rgba = image.rgba, .rgba16 = image.rgba16, .use_tint = false});
}

JES::LockClockPose clock_pose(JES::LockPreview& model, bool aod, float w, float h) {
    model.aod = aod;
    const auto box = model.box(0, w, h);
    const auto size = model.text_size(0, w, h);
    return {box.x + box.w * .5f, box.y + (box.h - model.reserve(0)) * .5f, size};
}

void draw_clock(vw::Ui& ui, JES::LockPreview& model, float w, float h,
                const std::tm& time, float aod_mix) {
    const bool saved_aod = model.aod;
    const auto glance = clock_pose(model, false, w, h);
    const auto aod = clock_pose(model, true, w, h);
    model.aod = saved_aod;
    const auto pose = JES::mix_clock_pose(glance, aod, aod_mix);
    if (pose.size <= 0.f) return;

    char hm[8]{}, seconds[8]{};
    std::strftime(hm, sizeof hm, "%H:%M", &time);
    std::strftime(seconds, sizeof seconds, ":%S", &time);
    const auto& font = JES::theme.fontFamily;
    const auto width = [&](std::string_view text) {
        const auto stops = vw::caret_stops(text, font, pose.size, vw::weight::regular, vw::TextDirection::ltr);
        return stops.empty() ? 0.f : stops.back().x;
    };
    const float hm_width = width(hm);
    const float suffix_opacity = 1.f - aod_mix;
    const float seconds_width = suffix_opacity > 0.f ? width(seconds) : 0.f;
    const float x = JES::lock_clock_left(pose.center_x, hm_width, seconds_width, aod_mix);
    const float y = pose.center_y - pose.size * .5f;
    const auto ink = JES::mix(JES::theme.color("lockWhite"), JES::theme.color("lockQuiet"), aod_mix);
    const bool moving = aod_mix > 0.f && aod_mix < 1.f;
    const auto text = [&](const char* value, float left, vw::Color color) {
        ui.text({.text = value, .font = font, .size = pose.size, .color = color,
            .direction = vw::TextDirection::ltr, .pixel_snap = !moving, .place = {.x = left, .y = y}});
    };
    text(hm, x, ink);
    if (suffix_opacity > 0.f) {
        auto faded = ink;
        faded[3] *= suffix_opacity;
        text(seconds, x + hm_width, faded);
    }
}

struct CornerAppearance {
    float main_radius = 10.f;
    float gap = 6.f;
    bool enabled = true;

    void load() {
        const auto lock_config = JES::LockPreview::file();
        if (lock_config.empty()) return;
        try {
            const auto config_file = lock_config.parent_path() / "config.toml";
            const auto doc = toml::parse_file(config_file.string());
            JES::ConfigDiagnostics diagnostics;
            JES::app::config_timezone::apply(JES::app::config_timezone::read(doc, config_file, diagnostics));
            const auto settings = JES::app::config_v2::settings(doc, config_file, diagnostics);
            JES::apply_font_settings(JES::theme,settings);
            const auto size = [&](const char* key, float fallback) {
                if (auto v = settings[key].value<double>(); v && std::isfinite(*v))
                    return float(std::clamp(*v, 0., 100.));
                return fallback;
            };
            enabled = !settings["disableCorners"].value_or(false);
            main_radius = size("mainRad", main_radius);
            gap = size("wtw", gap);
        } catch (const std::exception&) {}
    }

    void draw(vw::Ui& ui, const vw::LockSurfaceContext& output) const {
        if (!enabled) return;
        const auto size = JES::screen_corner_extent(main_radius, gap, output.width, output.height);
        if (!size) return;
        const auto monitor = vw::output(output.output);
        const double scale = monitor ? monitor->scale : 1.;
        for (const bool top : {true, false}) {
            for (const bool left : {true, false}) {
                JES::put_screen_corner_mask(ui, output.output, left ? 0.f : float(output.width - size),
                    top ? 0.f : float(output.height - size), size, scale, left, top);
            }
        }
    }
};

struct FeedWatch {
    int fd = -1;
    std::string name;

    FeedWatch() {
        const auto path = JES::lock_feed::path();
        if (path.empty()) return;
        name = path.filename().string();
        fd = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
        if (fd >= 0 && inotify_add_watch(fd, path.parent_path().c_str(),
                IN_MOVED_TO | IN_MOVED_FROM | IN_DELETE | IN_CLOSE_WRITE | IN_ATTRIB) < 0) {
            close(fd); fd = -1;
        }
    }
    ~FeedWatch() { if (fd >= 0) close(fd); }
    bool drain() const {
        alignas(inotify_event) std::array<char, 4096> buffer{};
        bool changed = false;
        for (;;) {
            const ssize_t n = read(fd, buffer.data(), buffer.size());
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) break;
            for (std::size_t offset = 0; offset + sizeof(inotify_event) <= std::size_t(n);) {
                const auto* event = reinterpret_cast<const inotify_event*>(buffer.data() + offset);
                if (event->mask & IN_Q_OVERFLOW) changed = true;
                if (event->len && std::string_view(event->name) == name) changed = true;
                offset += sizeof(inotify_event) + event->len;
            }
        }
        return changed;
    }
};

struct ClockTimer {
    int fd = -1;
    ClockTimer() {
        fd = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
        const itimerspec schedule{{1, 0}, {1, 0}};
        if (fd >= 0 && timerfd_settime(fd, 0, &schedule, nullptr) < 0) {
            close(fd); fd = -1;
        }
    }
    ~ClockTimer() { if (fd >= 0) close(fd); }
    bool drain() const { std::uint64_t ticks = 0; return read(fd, &ticks, sizeof ticks) == sizeof ticks; }
};
}

int main(int argc, char** argv) {
    vw::SessionLockProps session;
#ifdef JES_LOCK_LAB
    // Not installed in normal builds; local fake PAM only in the isolated lab.
    if (argc != 2 || !std::filesystem::path(argv[1]).is_absolute()) return 2;
    session.pam_conf = argv[1];
#else
    (void)argv;
    if (argc != 1) return 2;
#endif
    // The production binary takes no PAM override and exposes no unlock IPC.
    JES::register_bundled_fonts();
    JES::LockPreview model;
    model.load();
    CornerAppearance corners;
    corners.load();
    const auto photo = prepare_background(model.image());
    const std::filesystem::path video_path = model.video();
    JES::LockVideo video;
    if (!video_path.empty()) video.set(video_path, true);

    using Clock = JES::LockAppearance::Clock;
#ifdef JES_LOCK_LAB
    constexpr auto aod_idle = std::chrono::seconds(5);
#else
    constexpr auto aod_idle = JES::LockAppearance::production_idle;
#endif
    JES::LockAppearance appearance(Clock::now(), aod_idle);
    auto data = JES::lock_feed::read_snapshot();
    std::weak_ptr<vw::TextFieldState> input_field;
    const auto update_content = [&](Clock::time_point now) {
        appearance.playback(data.playing, now, data.quiet_since_ms);
        model.weather = data.weather.empty() ? "Погода недоступна" : data.weather;
        model.track = appearance.show_track(!data.track.empty(), now) ? data.track : "";
        model.artist = model.track.empty() ? "" : data.artist;
    };
    update_content(Clock::now());
    const ClockTimer timer;
    const FeedWatch feed_watch;
    vw::App app([&](vw::Ui& ui) {
        ui.session_lock(session);
        ui.lock_surface({.hide_cursor = model.hide_cursor});
        const auto output = vw::lock_surface_context();
        if (output.width == 0 || output.height == 0) return;
        const float w = output.width, h = output.height;
        const auto frame_time = Clock::now();
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_r(&now, &local);
        char date[32]{};
        std::strftime(date, sizeof date, "%d.%m.%Y", &local);
        model.date = date;
        const float flash = model.pulse(), failure = model.failure();
        const float aod_mix = appearance.mix(frame_time);
        if (flash > 0 || failure > 0 || appearance.animating(frame_time))
            vw::request_animation_continuation();
        ui.rectangle({.width = w, .height = h, .color = vw::rgb(0)});
        if (!video_path.empty()) video.set(video_path, !appearance.aod() || aod_mix < 1.f);
        if (aod_mix < 1.f) {
            const auto frame = video_path.empty() ? nullptr : video.frame();
            const auto* background = frame && !frame->empty() ? frame.get() : &photo;
            if (!background->empty()) {
                draw_background(ui, *background, w, h);
                ui.rectangle({.width = w, .height = h, .color = {0, 0, 0, .60f + .40f * aod_mix}});
            }
        }
        const auto layout = [&](bool aod, float opacity) {
            if (opacity <= 0.f) return;
            model.aod = aod;
            const auto start = ui.scene().rectangles.size();
            const float drawn_flash = aod ? 0.f : flash;
            const float drawn_failure = aod ? 0.f : failure;
            views::SessionLockScreen(ui, model, w, h, drawn_flash, drawn_failure);
            if (opacity < 1.f) for (auto i = start; i < ui.scene().rectangles.size(); ++i)
                ui.scene().rectangles[i].color[3] *= opacity;
        };
        layout(false, 1.f - aod_mix);
        layout(true, aod_mix);
        model.aod = appearance.aod();
        draw_clock(ui, model, w, h, local, aod_mix);
        corners.draw(ui, output);

        // Only VW receives or stores the secret. No glyph, caret or selection
        // is visible, and the Facet view never sees the value.
        ui.text_field({.id = "jes-session-auth", .width = w, .height = h,
            .radius = 0, .border_width = 0, .padding = 0, .color = invisible,
            .border_color = invisible, .focus_color = invisible, .text_color = invisible,
            .placeholder_color = invisible, .caret_color = invisible, .selection_color = invisible,
            .password = true, .authenticate = true, .autofocus = true, .max_length = 512,
            .on_authenticated = [&](bool ok) {
                if (!ok) model.reject();
#ifdef JES_LOCK_LAB
                std::cerr << (ok ? "LAB_AUTH_OK\n" : "LAB_AUTH_DENIED\n");
#endif
            }});
        input_field = ui.scene().text_fields.back().state;
        ui.keyboard([&](const vw::KeyEvent& key) {
            if (!key.repeat) {
                const auto now = Clock::now();
                appearance.activity(now);
                if (appearance.update(false, now)) {
                    model.aod = false;
                    if (!video_path.empty()) video.set(video_path, true);
                }
            }
            if (key.name == "Escape") model.reset_feedback(); // VW clears the value.
            else if (!key.repeat && !key.super && !key.alt &&
                     ((!key.ctrl && !key.text.empty()) || key.name == "BackSpace" ||
                      key.name == "Delete")) model.flash();
            return false; // Enter and editing stay in VW's authenticated field.
        });
    });
    app.on_event(timer.fd, [&] {
        if (!timer.drain()) return false;
        data = JES::lock_feed::read_snapshot();
        const auto now = Clock::now();
        update_content(now);
        const bool next = appearance.wants_aod(model.aod_enabled, now);
        if (appearance.update(next, now) && next) {
            // Same verified VW field on every output. Wipe partial input
            // without exposing it to Facet or moving it into another string.
            if (auto field = input_field.lock()) {
                if (!field->value.empty()) explicit_bzero(field->value.data(), field->value.size());
                field->value.clear();
                field->caret = field->preedit_start = field->preedit_length = 0;
                field->anchor.reset();
                field->scroll = 0.f;
            }
            model.reset_feedback();
            model.aod = true;
        }
        return true;
    });
    if (feed_watch.fd >= 0) app.on_event(feed_watch.fd, [&] {
        if (!feed_watch.drain()) return false;
        data = JES::lock_feed::read_snapshot();
        update_content(Clock::now());
        return true;
    });
    if (video.fd() >= 0) app.on_event(video.fd(), [&] { return video.drain(); });
    return app.run();
}
