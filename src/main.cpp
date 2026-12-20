#include "app/actions.hpp"
#include "app/settings.hpp"
#include "app/user_templates.hpp"
#include "bar/popup_presentation.hpp"
#include "bar/plugin_feed.hpp"
#include "app/btime_presentation.hpp"
#include "jes_lib/jes_bundled_fonts.hpp"
#include "jes_lib/ui_state.hpp"
#include "jes_shader_manager.hpp"
#include "lock/appearance.hpp"
#include "lock/glance_feed.hpp"
#include "notifications/cards.hpp"
#include "osd/osd.hpp"
#include "osd/config_notice.hpp"
#include "roundCorners/screen_corner.hpp"
#include "screenpicker/screenpicker.hpp"
#include "utils/jes_ipc.hpp"
#include "utils/utils.hpp"
#include <vw/applications.hpp>
#include <vw/notifications.hpp>
#include <iostream>
#include <csignal>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <unistd.h>

int main(int argc, char** argv) {
    using namespace JES::app;
    // Desktop applications get a private subprocess with quiet stdio; the
    // daemon and its helpers keep the normal JES diagnostic stream.
    if (argc == 3 && std::string_view(argv[1]) == "--launch-desktop") {
        const int report = fcntl(STDERR_FILENO, F_DUPFD_CLOEXEC, 3);
        if (!JES::quiet_child_stdio()) {
            if (report >= 0) dprintf(report, "[launcher] cannot redirect application output\n");
            return 1;
        }
        try {
            vw::applications::launch(argv[2]);
            return 0;
        } catch (const std::exception& e) {
            if (report >= 0) dprintf(report, "[launcher] %s\n", e.what());
            return 1;
        }
    }
    if(argc==3 && (std::string_view(argv[1])=="--trust-template" || std::string_view(argv[1])=="--revoke-template"))
        return user_templates::trust_cli(std::string_view(argv[1])=="--revoke-template",argv[2]);
    JES::register_bundled_fonts();
    // ── 1. SIGINT/SIGTERM блокируем ДО всех потоков, ловим через signalfd ──
    sigset_t sigmask;
    sigemptyset(&sigmask);
    sigaddset(&sigmask, SIGINT);
    sigaddset(&sigmask, SIGTERM);
    sigprocmask(SIG_BLOCK, &sigmask, nullptr);
    const int sig_fd = signalfd(-1, &sigmask, SFD_NONBLOCK | SFD_CLOEXEC);
    if (sig_fd < 0) std::cerr << "[main] signalfd failed (Ctrl+C will rely on vw)\n";

    // ── 2. Тема ──
    Settings settings;
    auto& current_cfg = settings.current_cfg;
    auto& bar_relocation = settings.bar_relocation;
    const char* home = std::getenv("HOME");
    if (home) {
        settings.theme_path = std::string(home) + "/.local/state/JES_colors.json";
        settings.config_path = std::string(home) + "/.config/JES/config.toml";
    }

    // ── 3. Конфиг ──
    settings.reload_config(false);
    config_timezone::apply(current_cfg.timezone);

    // ── 4. State и Actions ──
    AppState state;
    if (const char* u = std::getenv("USER")) state.bar.username = u;
    JES::LauncherState launcher;
    AppActions actions{.settings = settings, .state = &state, .launcher = &launcher};
    actions.scripts_path = JES::get_scripts_path();
    JES::plugin_sources::refresh(current_cfg.plugins,actions.scripts_path);
    launcher.icons_path = (std::filesystem::path(actions.scripts_path).parent_path() / "launcher-icons").string();
    launcher.mono_icons = true; // Use the approved accent-outline launcher by default.
    if (const char* mono = std::getenv("JES_LAUNCHER_LUCIDE")) launcher.mono_icons = std::string_view(mono) == "1";
    actions.minimap.icons_path=launcher.icons_path;
    const auto apply_icon_pack=[&] {
        launcher.custom_icons_path=current_cfg.dycon.monocolor_icons;
        actions.minimap.custom_icons_path=launcher.custom_icons_path;
        actions.minimap.outline_icons=launcher.mono_icons || !launcher.custom_icons_path.empty();
        launcher.outline_cache.clear();
        actions.minimap.app_icons.clear();
        if(launcher.open && launcher.active==0) launcher.search(launcher.query);
    };
    apply_icon_pack();
    actions.plugin_center.init();
    settings.theme_wallpaper = &actions.wallpaper;
    settings.sync_wallpaper_config(false);
    settings.restore_startup_theme();
    actions.wallpaper.refresh_appearance();
    actions.panels.scripts_path = actions.scripts_path;

    // -- 5. ipc --
    JES::IPC ipc;

    ipc.bind("ping", [] {});

    auto screenpicker_shader = std::filesystem::path(JES::get_exe_dir()) / "screenpicker.vws";
    if (!std::filesystem::is_regular_file(screenpicker_shader))
        screenpicker_shader = std::filesystem::path(actions.scripts_path).parent_path() / "shaders/screenpicker.vws";
    JES::NotificationCards notification_cards; // Outlives the capture worker.
    JES::ScreenPicker screenpicker(std::filesystem::is_regular_file(screenpicker_shader)
        ? screenpicker_shader : std::filesystem::path{}, [&](const auto& file, const auto& output) {
            notification_cards.post_screenshot(file.filename().string(), output);
        });
    screenpicker.set_notifications(current_cfg.enableScreenshotNotif);
    ipc.bind("screenpicker", [&] { screenpicker.activate(); });

    ipc.bind("toggleWallPicker", [&] { actions.wall_toggle(); });
    ipc.bind("lockPreview", [&](const std::string& mode) {
        if (actions.jwindow.open && actions.jwindow.tab == 1 && (mode == "pulse" || mode == "error"))
            actions.lock_preview.toggle_preview(mode);
        else {
            if (actions.jwindow.open) actions.jwindow_close();
            actions.lock_preview.toggle_preview(mode);
        }
    });
    ipc.bind("toggleJwindow", [&](const std::string& tab) { actions.toggle_jwindow(tab); });
    ipc.bind("toggleMap", [&] { actions.toggle_map(); });
    ipc.bind("cycleTheme", [&] { actions.wall_theme(); });
    ipc.bind("refreshTemplates", [&] { settings.refresh_templates(); });
    ipc.bind("cycleAccent", [&] { actions.wall_accent(); });
    ipc.bind("cycleWallpaperHue", [&] { actions.wall_hue(); });
    ipc.bind("wallType", [&](const std::string& type) {
        if (type == "1") actions.wallpaper.mode = "image";
        else if (type == "2") actions.wallpaper.mode = "shader";
        else if (type == "3") actions.wallpaper.mode = "video";
    });
    ipc.bind("wallShader", [&](const std::string& name) { actions.wallpaper.shader = name; });
    ipc.bind("togglePlayer", [&] {
        actions.toggle_player();
    });

    auto scripts_dir = std::filesystem::path(actions.scripts_path).lexically_normal();
    if (scripts_dir.filename().empty()) scripts_dir = scripts_dir.parent_path();
    JES::spectralium::ShaderManager::instance().set_builtin((scripts_dir.parent_path() / "shaders/bg.jes.comp").string());
    JES::LauncherActions launcher_actions{&launcher};
    ipc.bind("toggleLauncher", [&] { actions.toggle_launcher(); });
    ipc.bind("toggleLaunch", [&] { actions.toggle_launcher(); });
    for (const auto& [command, panel] : std::array{
            std::pair{"toggleCal", "calendar"}, std::pair{"toggleWeather", "weather"},
            std::pair{"toggleAudio", "audio"}, std::pair{"toggleNetwork", "network"},
            std::pair{"toggleBluetooth", "bluetooth"}, std::pair{"togglePower", "power"},
            std::pair{"togglePlugin", "plugin"}}) {
        ipc.bind(command, [&, panel] { actions.show_panel(panel); });
    }
    ipc.start();

    // ── 6. Runtimes ──
    JES::VarsRuntime vars_rt;
    JES::BarRuntime  bar_rt;
    JES::CavaRuntime cava_rt;
    actions.wm_runtime = &bar_rt;
    vars_rt.scripts_path = JES::get_scripts_path();
    bar_rt.scripts_path  = vars_rt.scripts_path;
    std::cout << "[init] Скрипты найдены в: " << vars_rt.scripts_path << std::endl;

    // cava: max_bar_height_px должен считаться после того, как тема загружена
    cava_rt.type = current_cfg.cava_type;
    cava_rt.max_bar_height_px = static_cast<int>(
        JES::theme.panelHeight() - JES::theme.margins * 2 - 4
    );
    std::cout << "[cava] max_bar_height_px = " << cava_rt.max_bar_height_px << "\n";

    const int ui_update_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    vars_rt.update_fd = bar_rt.update_fd = cava_rt.update_fd = ui_update_fd;
    const int aura_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    auto aura_shader = std::filesystem::path(JES::get_exe_dir()) / "coreaura-border.vws";
    if (!std::filesystem::is_regular_file(aura_shader))
        aura_shader = std::filesystem::path(actions.scripts_path).parent_path() / "shaders/coreaura-border.vws";
    JES::CoreAuraOverlay core_aura(aura_fd,
        std::filesystem::is_regular_file(aura_shader) ? aura_shader.string() : std::string{});
    const auto configure_aura=[&] {
        auto options=current_cfg.core_aura;
        if (home && options.plugin_path.starts_with("~/")) options.plugin_path.replace(0,1,home);
        core_aura.configure(std::move(options));
        core_aura.quiet(current_cfg.do_not_disturb);
    };
    configure_aura();
    ipc.bind("testCoreAura", [&] { core_aura.test_flash(); });
    JES::Osd osd(ui_update_fd, actions.scripts_path,
        home ? std::filesystem::path(home) / ".cache/JES/JES_osd_plugins.json" : std::filesystem::path{},
        current_cfg.do_not_disturb);
    vars_rt.start(state.vars);
    std::optional<JES::lock_feed::Snapshot> last_lock_snapshot;
    // Called with vars_rt.mtx held, only publishes display fields on change.
    const auto publish_lock_snapshot = [&] {
        const auto& vars = state.vars;
        JES::lock_feed::Snapshot next{vars.get_wthr_str(),
                                     vars.get_plr_title(), vars.get_plr_artist(),
                                     vars.is_plr_playing()};
        if (!next.playing) {
            next.quiet_since_ms = last_lock_snapshot && last_lock_snapshot->quiet_since_ms
                ? *last_lock_snapshot->quiet_since_ms : JES::LockAppearance::monotonic_ms();
        }
        if (next != last_lock_snapshot) {
            JES::lock_feed::publish(next);
            last_lock_snapshot = std::move(next);
        }
    };
    {
        std::lock_guard lock(vars_rt.mtx);
        publish_lock_snapshot();
    }
    bar_rt.wm = current_cfg.wm;
    bar_rt.wm_type = current_cfg.wm_type;
    bar_rt.start(state.bar);
    if (!current_cfg.disableCava) cava_rt.start(state.cava_data);

    // ── 7. Таймер ──
    int timer_fd = -1;
    actions.jwindow_blink_fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    settings.theme_frame_fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    timer_fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (timer_fd >= 0) {
        const itimerspec watchdog{{0, 450'000'000}, {0, 450'000'000}};
        timerfd_settime(timer_fd, 0, &watchdog, nullptr);
    }

    JES::UiState ui_state;
    const auto save_ui = [&] {
        if (!current_cfg.remember_ui) return;
        std::string tab;
        if (actions.jwindow.open && actions.jwindow.tab!=1) {
            if (const auto* addon=actions.jwindow.addons.at(actions.jwindow.tab)) tab="addon:"+addon->key;
            else tab="about";
        }
        ui_state.save({
            {"jwindow",tab}, {"jwindow_group_open",actions.jwindow.inside_group}, {"player",state.player.open}, {"player_image",state.player.show_image},
            {"calendar",actions.calendar.open}, {"weather",actions.weather_open},
            {"weather_last",actions.weather_last}, {"minimap",actions.minimap.open},
            {"minimap_full",actions.minimap.full}, {"minimap_outline_icons",actions.minimap.outline_icons},
            {"plugin_center",actions.plugin_center.open},
            {"wall_picker",actions.wallpaper.open && !actions.picking_lock_background},
            {"wall_tab",actions.wallpaper.tab}, {"wall_anime",actions.wallpaper.remembers_anime()}, {"launcher",launcher.open},
            {"clock_date",state.show_date}});
    };
    if (current_cfg.remember_ui) {
        using Memory=JES::UiState;
        const auto prior=ui_state.load();
        state.show_date=Memory::yes(prior,"clock_date");
        state.player.open=Memory::yes(prior,"player");
        state.player.show_image=Memory::yes(prior,"player_image");
        actions.calendar.open=Memory::yes(prior,"calendar");
        actions.weather_open=Memory::yes(prior,"weather");
        actions.weather_last=Memory::yes(prior,"weather_last");
        if (Memory::yes(prior,"plugin_center")) actions.show_panel("plugin");
        actions.wallpaper.restore_collection(Memory::yes(prior,"wall_anime"));
        if (Memory::yes(prior,"wall_picker")) {
            actions.wall_toggle();
            const auto tab=Memory::text(prior,"wall_tab");
            if (tab=="image" || tab=="video" || tab=="shader") actions.wall_tab(tab);
        }
        if (Memory::yes(prior,"launcher")) actions.toggle_launcher(); // no query or clipboard mode restored
        if (const auto i=prior.find("minimap_outline_icons"); i!=prior.end() && i->is_boolean())
            actions.minimap.outline_icons=i->get<bool>();
        if (Memory::yes(prior,"minimap")) {
            actions.toggle_map();
            if (Memory::yes(prior,"minimap_full")) actions.minimap.expand();
        } else {
            const auto tab=Memory::text(prior,"jwindow");
            if (tab=="about" || tab.starts_with("addon:")) {
                actions.toggle_jwindow(tab);
                if (prior.contains("jwindow_group_open") && !Memory::yes(prior,"jwindow_group_open"))
                    actions.jwindow.inside_group=false;
            }
        }
    }

    // ── 8. inotify для hot-reload ──
    settings.watch_inputs();

    // ── 9. Cleanup: убиваем детей, гасим runtime'ы, выходим принудительно ──
    //
    // _exit, а не return: не хотим запускать деструкторы jthread-ов, которые
    // могут висеть на join() из-за блокирующего read() в spawn_stream.
    //
    // pkill -P <pid> — убивает прямых детей. Если spawn_stream форкает
    // sh -c "cmd", sh транслирует SIGTERM команде — обычно хватает. Идеал —
    // setsid() + PR_SET_PDEATHSIG в ребёнке, но это правка utils/utils.cpp.
    //
    auto cleanup_and_exit = [&](int code) {
        save_ui();
        std::cerr << "[main] cleanup, exit=" << code << "\n";
        
        // 1. Сначала просим все runtime'ы остановиться
        // Это выставит stop_token для всех jthread'ов
        actions.jwindow.stop_extras();
        core_aura.stop();
        osd.stop();
        actions.wallpaper.stop();
        cava_rt.stop();
        bar_rt.stop();
        vars_rt.stop();
        ipc.stop();
        
        // 2. Даём потокам время завершиться и убить своих детей
        // spawn_stream делает kill(-pid, SIGTERM) при выходе из цикла
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        
        _exit(code);
    };

    // ── 10. App ──
    
    const std::function<UiSnapshot()> make_snapshot = [&] {
        return snapshot_bar(state, vars_rt, bar_rt, current_cfg, core_aura);
    };
    BarPresentation bar(current_cfg, bar_relocation);
    bar.window_hover.update_fd = ui_update_fd;
    PopupPresentation popups;

    vw::App app;
    const auto notification_service = vw::notifications::start();
    if (notification_service.running) {
        notification_cards.set_quiet(current_cfg.do_not_disturb);
        app.on_event(vw::notifications::event_fd(), vw::notifications::drain_events);
    } else {
        std::cerr << "[notifications] " << notification_service.error << '\n';
    }
    if (notification_cards.screenshot_event_fd() >= 0)
        app.on_event(notification_cards.screenshot_event_fd(), [&] { return notification_cards.drain_screenshot(); });
    app.surface([&](vw::Ui& ui) {
        notification_cards.draw(ui,[&](const std::string& output,float y){core_aura.notice(output,y);},
                                notification_service.running);
    });
    
    app.per_output([&](vw::Ui& ui, const vw::Output& output) {
        actions.wallpaper.draw(ui, output);
    });

    BtimePresentation btime;
    btime.mount(app, actions.wallpaper, settings.theme_motion);

    using JES::bar_relocation::Edge;
    bar_relocation.reset(JES::bar_relocation::edge(current_cfg.bar_position));
    bar.prime_spectrum(state);
    // A changed spectrum wakes the bar, which then consumes frames at CAVA's
    // own rate. Other surfaces only see the first frame after a quiet period.
    auto last_vars_revision = vars_rt.revision.load();
    auto last_bar_revision = bar_rt.revision.load();
    const auto producer_changed = [&] {
        const auto vars_revision = vars_rt.revision.load();
        const auto bar_revision = bar_rt.revision.load();
        const bool vars_changed = std::exchange(last_vars_revision, vars_revision) != vars_revision;
        const bool bar_changed = std::exchange(last_bar_revision, bar_revision) != bar_revision;
        const bool spectrum_started = bar.update_spectrum(state);
        bool osd_changed;
        if (vars_changed) {
            std::lock_guard lock(vars_rt.mtx);
            osd_changed = osd.consume(&state.vars);
            publish_lock_snapshot();
        } else {
            osd_changed = osd.consume();
        }
        return vars_changed || bar_changed || spectrum_started || osd_changed;
    };

    JES::plugin_bar::Monitor plugin_bar_updates;
    const int plugin_bar_fd=plugin_bar_updates.start();
    bar.mount(app, actions, state, make_snapshot);
    if(plugin_bar_fd>=0) app.on_event(plugin_bar_fd,[&]{
        if (!plugin_bar_updates.drain()) return false;
        const bool changed=bar.refresh_plugin_bar();
        return osd.refresh_events() || changed;
    });
    popups.mount(app, actions, state, current_cfg, bar, launcher, launcher_actions,
                 vars_rt, bar_rt, make_snapshot);

    app.per_output([&](vw::Ui& ui, const vw::Output& output) {
        screenpicker.draw(ui, output);
    });

    JES::ConfigNotice config_notice;
    app.per_output([&](vw::Ui& ui, const vw::Output& output) {
        config_notice.draw(ui, output, current_cfg.plugins.diagnostics);
    });
    app.per_output([&](vw::Ui& ui, const vw::Output& output) {
        osd.draw(ui, output, config_notice.osd_inset(output, current_cfg.plugins.diagnostics));
    });
    for (const bool load_surface : {true,false}) app.per_output([&,load_surface](vw::Ui& ui,const vw::Output& output) {
        const auto appearance=actions.wallpaper.appearance();
        const std::vector<JES::aura::EdgeInks> no_inks;
        const auto& inks=appearance ? appearance->coreaura_inks : no_inks;
        core_aura.draw(ui,output,inks,load_surface);
    });
    app.on_event(aura_fd, [&] {
        std::uint64_t count;
        return read(aura_fd, &count, sizeof(count)) == sizeof(count);
    });
    {
        std::lock_guard lock(vars_rt.mtx);
        osd.consume(&state.vars);
    }
    app.on_event(osd.deadline_fd(), [&] { return osd.expire(); });

    for (const auto edge : {vw::anchor::top, vw::anchor::bottom}) {
        for (const auto side : {vw::anchor::left, vw::anchor::right}) {
            app.per_output([&, anchor = edge | side](vw::Ui& ui, const vw::Output& output) {
                if (!current_cfg.disable_corners) JES::draw_screen_corner(ui, output, anchor);
            });
        }
    }

    // ── 11. on_event'ы ──
    if (sig_fd >= 0) {
        app.on_event(sig_fd, [&]() {
            struct signalfd_siginfo si;
            (void)read(sig_fd, &si, sizeof(si));
            std::cerr << "[main] got signal " << si.ssi_signo << "\n";
            cleanup_and_exit(0);
            return true;
        });
    }

    app.on_event(ui_update_fd, [&] {
        std::uint64_t count;
        return read(ui_update_fd, &count, sizeof(count)) == sizeof(count) && producer_changed();
    });

    app.on_event(actions.jwindow_blink_fd, [&] {
        std::uint64_t ticks = 0;
        if (read(actions.jwindow_blink_fd, &ticks, sizeof ticks) != sizeof ticks ||
            !actions.jwindow.open) return false;
        actions.jwindow.refresh_addons();
        if (ticks % 2 == 0) return true;
        actions.jwindow_caret = !actions.jwindow_caret;
        return true;
    });

    app.on_event(settings.theme_frame_fd, [&] {
        return settings.advance_frame();
    });

    if (launcher.previews.fd() >= 0) app.on_event(launcher.previews.fd(), [&] {
        std::uint64_t updates;
        return read(launcher.previews.fd(), &updates, sizeof updates) == sizeof updates && launcher.open && launcher.active == 1;
    });
    if (actions.wallpaper.picker_update_fd() >= 0) app.on_event(actions.wallpaper.picker_update_fd(), [&] {
        return actions.wallpaper.consume_picker_updates();
    });

    app.on_event(timer_fd, [&] {
        std::uint64_t count;
        if (read(timer_fd, &count, sizeof(count)) != sizeof(count)) return false;
        save_ui();
        const bool btime_changed = btime.tick();
        osd.reload_plugins();
        const bool native_changed = actions.jwindow.addons.tick();
        const bool launcher_changed = launcher.tick_sandbox();
        const bool center_changed = actions.plugin_center.tick();
        const bool sandbox_popup_changed = bar.tick_plugin_popup();
        const bool map_changed = actions.minimap.poll();
        const bool changed = actions.wallpaper.poll();
        if (changed) settings.refresh_wallpaper_theme();
        return (ui_update_fd < 0 && producer_changed()) || changed || map_changed || native_changed || launcher_changed || center_changed || sandbox_popup_changed || btime_changed;
    });

    if (settings.inotify_fd >= 0) {
        app.on_event(settings.inotify_fd, [&]() {
            const auto previous = current_cfg;
            if (!settings.handle_inotify_events()) return false;
            if(previous.dycon.monocolor_icons!=current_cfg.dycon.monocolor_icons) apply_icon_pack();
            if(previous.bar_position!=current_cfg.bar_position || (bar_relocation.running() && JES::theme.animations<=0.f)) {
                const auto edge=JES::bar_relocation::edge(current_cfg.bar_position);
                const bool bridge=actions.weather_open || actions.calendar.open;
                const bool popups=state.player.open || !actions.panels.active.empty() || actions.minimap.open ||
                    actions.jwindow.open || actions.wallpaper.open;
                // The joined weather/calendar close can take .55 s; the
                // other docked popups use .25 s. Allow two frame intervals.
                bar_relocation.request(edge,JES::theme.animations,bridge?.59f:popups?.29f:0.f,SteadyClock::now());
                if(bar_relocation.running() && !settings.set_theme_frame_timer(true)) bar_relocation.reset(edge);
            }
            JES::theme.barOnTop=bar_relocation.active()!=Edge::bottom;
            osd.set_quiet(current_cfg.do_not_disturb);
            const bool plugins_changed = previous.plugins != current_cfg.plugins;
            if (std::exchange(settings.plugin_sources_changed,false) || plugins_changed) {
                JES::plugin_sources::refresh(current_cfg.plugins,actions.scripts_path);
                bar.reload_plugins();
                actions.plugin_center.init();
                if (actions.plugin_center.open) actions.plugin_center.reload(true);
                actions.jwindow.refresh_addons();
                launcher.reload_addons();
                osd.reload_plugins(true);
            }
            if (notification_service.running) notification_cards.set_quiet(current_cfg.do_not_disturb);
            screenpicker.set_notifications(current_cfg.enableScreenshotNotif);
            configure_aura();
            if (actions.wallpaper.poll()) settings.refresh_wallpaper_theme();
            if (std::exchange(settings.weather_cache_changed, false)) {
                if (auto weather = JES::read_weather_cache(); weather.is_object()) {
                    std::lock_guard lock(vars_rt.mtx);
                    state.vars.wthr = std::move(weather);
                    publish_lock_snapshot();
                }
            }
            if (previous.wm != current_cfg.wm || previous.wm_type != current_cfg.wm_type || plugins_changed) {
                bar_rt.stop();
                state.workspace_hover = false;
                state.bar.workspacesData.clear();
                state.bar.activeWindow.clear();
                state.bar.activeAppId.clear();
                state.bar.kbLayout.clear();
                bar_rt.rt_map_windows.store(nullptr);
                bar_rt.rt_cameraData.store(nullptr);
                bar_rt.rt_cameraStr.store(nullptr);
                bar_rt.wm = current_cfg.wm;
                bar_rt.wm_type = current_cfg.wm_type;
                bar_rt.start(state.bar);
            }
            const auto cava_height = static_cast<int>(settings.geometry_motion.end[3] - 2.f * settings.geometry_motion.end[2] - 4.f);
            if (previous.disableCava != current_cfg.disableCava || cava_rt.type != current_cfg.cava_type ||
                cava_rt.max_bar_height_px != cava_height) {
                cava_rt.stop();
                cava_rt.type = current_cfg.cava_type;
                cava_rt.max_bar_height_px = cava_height;
                if (!current_cfg.disableCava) cava_rt.start(state.cava_data);
            }
            return true;
        });
    }


    app.on_event(ipc.fd(), [&] {
        const bool changed=ipc.dispatch();
        if (changed) save_ui();
        return changed;
    });

    const int rc = app.run();
    std::cerr << "[main] app.run() returned " << rc << "\n";
    return rc;
}
