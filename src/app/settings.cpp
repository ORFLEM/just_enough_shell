#include "app/settings.hpp"
#include "app/user_templates.hpp"
#include <sys/stat.h>
#include <toml++/toml.hpp>
#include "bar/popups/weather.hpp"
#include "wallpaper/wallpaper.hpp"
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <tuple>
#include <sys/inotify.h>
#include <sys/timerfd.h>
#include <unistd.h>

namespace JES::app {

namespace {
using json = nlohmann::json;

void load_palette(JES::Theme& target, const std::filesystem::path& path, bool base16) {
    std::ifstream input(path);
    if (!input) return;

    try {
        const auto data = json::parse(input);
        auto theme = target;
        using Color = vw::Color JES::Theme::*;
        const std::array<std::tuple<Color, const char*, const char*>, 6> roles{{
            std::tuple<Color, const char*, const char*>{&JES::Theme::bg1, "background1", "base05"},
            {&JES::Theme::bg2, "backgroundAlt1", "base01"},
            {&JES::Theme::accent, "accent", "base08"},
            {&JES::Theme::accent2, "accent2", "base05"},
            {&JES::Theme::font, "font", "base06"},
            {&JES::Theme::fontDark, "fontDark", "base01"}
        }};
        for (const auto& [member, jes_key, base_key] : roles) {
            const auto hex = data.at(base16 ? base_key : jes_key).get<std::string>();
            const auto digits = std::string_view(hex).substr(hex.starts_with('#') ? 1 : 0);
            if (digits.size() != 6 || digits.find_first_not_of("0123456789abcdefABCDEF") != digits.npos)
                throw std::runtime_error("invalid palette color");
            theme.*member = JES::Theme::from_hex(hex);
        }
        target = std::move(theme);
    } catch (const std::exception& error) {
        std::cerr << "[theme] " << path << ": " << error.what() << '\n';
    }
}

void load_calendar_colors(JES::Theme& target_theme, const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) return;
    const auto palette = json::parse(input, nullptr, false);
    const auto colors = std::array{
        std::pair{"base05", &target_theme.base05}, std::pair{"base09", &target_theme.base09}, std::pair{"base10", &target_theme.base10},
        std::pair{"base12", &target_theme.base12}, std::pair{"base15", &target_theme.base15}
    };
    for (const auto& [role, target] : colors) {
        const auto value = palette.find(role);
        if (value == palette.end() || !value->is_string()) continue;
        const auto& hex = value->get_ref<const std::string&>();
        const auto digits = std::string_view(hex).substr(hex.starts_with('#') ? 1 : 0);
        if (digits.size() == 6 && digits.find_first_not_of("0123456789abcdefABCDEF") == digits.npos)
            *target = JES::Theme::from_hex(hex);
    }
}

static std::string hex_rgb(const vw::Color& color) {
    constexpr char digits[] = "0123456789abcdef";
    std::string hex = "#000000";
    for (int i = 0; i < 3; ++i) {
        const auto channel = static_cast<unsigned>(std::lround(255.f * std::clamp(color[i], 0.f, 1.f)));
        hex[1 + 2 * i] = digits[channel >> 4];
        hex[2 + 2 * i] = digits[channel & 15];
    }
    return hex;
}

static constexpr std::array saved_colors{
    std::pair{"background1", &JES::Theme::bg1}, std::pair{"backgroundAlt1", &JES::Theme::bg2},
    std::pair{"font", &JES::Theme::font}, std::pair{"fontDark", &JES::Theme::fontDark},
    std::pair{"accent", &JES::Theme::accent}, std::pair{"accent2", &JES::Theme::accent2},
    std::pair{"selection", &JES::Theme::selection}, std::pair{"selectionInk", &JES::Theme::selectionInk},
    std::pair{"dangerBg", &JES::Theme::dangerBg}, std::pair{"dangerText", &JES::Theme::dangerText},
    std::pair{"base05", &JES::Theme::base05}, std::pair{"base09", &JES::Theme::base09},
    std::pair{"base10", &JES::Theme::base10}, std::pair{"base12", &JES::Theme::base12},
    std::pair{"base15", &JES::Theme::base15},
};

static bool restore_color(const json& roles, const char* key, vw::Color& color) {
    auto item = roles.find(key);
    if (item == roles.end() || !item->is_string()) return false;
    const auto& hex = item->get_ref<const std::string&>();
    const auto digits = std::string_view(hex).substr(hex.starts_with('#') ? 1 : 0);
    if (digits.size() != 6 || digits.find_first_not_of("0123456789abcdefABCDEF") != digits.npos)
        return false;
    color = JES::Theme::from_hex(hex);
    return true;
}

static json startup_source(const Settings& settings) {
    const auto* wall = settings.theme_wallpaper;
    return {{"mode", wall ? wall->mode : ""}, {"image", wall ? wall->selected : ""},
            {"scheme", wall ? wall->scheme : ""}, {"base16", settings.current_cfg.enable_base16},
            {"highContrast",settings.current_cfg.high_contrast}};
}

static json export_color_roles(const JES::Theme& theme) {
    json roles;
    for (const auto& [key, member] : saved_colors) roles[key] = hex_rgb(theme.*member);
    roles["vividLauncherHover"] = theme.vivid_launcher_hover > .5f;
    return roles;
}

static JES::Theme make_light_palette(JES::Theme next, const JES::WallAppearance* sample) {
    JES::apply_light_palette(next);
    if (sample && sample->bright && sample->dim && sample->primary && sample->primary_container) {
        JES::apply_c5(next, *sample->bright, *sample->dim, *sample->primary, *sample->primary_container);
        next.font = sample->on_surface.value_or(next.font);
        next.base05 = sample->on_surface_variant.value_or(next.base05);
        next.fontDark = JES::accent_ink(sample->on_primary.value_or(next.fontDark), next.accent);
        next.selectionInk = JES::accent_ink(sample->on_primary_container.value_or(next.font), next.selection);
        if (sample->secondary) next.accent2 = JES::light_surface_ink(*sample->secondary, next);
    }
    next.font = JES::softer_light_ink(next.font, next, false);
    next.base05 = JES::softer_light_ink(next.base05, next, true);
    return next;
}

static void apply_native_roles(JES::Theme& theme,const ::spectralium::Roles& roles) {
    const auto color=[](::spectralium::Rgb c)->vw::Color{
        return {static_cast<float>(c.r),static_cast<float>(c.g),static_cast<float>(c.b),1.f};
    };
    theme.bg1=color(roles[0]); theme.bg2=color(roles[1]);
    theme.font=color(roles[2]); theme.fontDark=color(roles[3]);
    theme.accent=color(roles[4]); theme.accent2=color(roles[5]);
    theme.selection=color(roles[6]); theme.selectionInk=color(roles[7]);
    theme.base05=JES::light_surface_ink(JES::mix(theme.font,theme.accent2,.55f),theme);
    if(!theme.light_mode)
        theme.base05=JES::transition_ink(JES::mix(theme.font,theme.accent2,.55f),std::array{theme.bg1,theme.bg2});
}
} // namespace

JES::GeometryMotion::Values Settings::theme_geometry() {
    return {JES::theme.wtw,JES::theme.spacing,JES::theme.margins,JES::theme.barHeight};
}
void Settings::apply_geometry(const JES::GeometryMotion::Values& values) {
    auto& t=JES::theme;
    t.wtw=values[0];t.spacing=values[1];t.margins=values[2];t.barHeight=values[3];
    t.geometry_moving=geometry_motion.running;
}
bool Settings::set_theme_frame_timer(bool enabled) {
    if (theme_frame_fd < 0) return false;
    constexpr timespec step{0, 16'666'667};
    const itimerspec schedule = enabled ? itimerspec{step, step} : itimerspec{};
    return timerfd_settime(theme_frame_fd, 0, &schedule, nullptr) == 0;
}

void Settings::export_palettes(const JES::Theme& light, const JES::Theme& dark, bool use_light) {
    if (theme_path.empty()) return;
    json palettes{{"light", export_color_roles(light)}, {"dark", export_color_roles(dark)},
                  {"startup", {{"active", use_light ? "light" : "dark"}, {"source", startup_source(*this)}}}};
    const auto file = std::filesystem::path(theme_path).parent_path() / "JES_palettes.json";
    std::error_code ec;
    if (palettes == last_export && std::filesystem::is_regular_file(file, ec)) return;
    std::filesystem::create_directories(file.parent_path(), ec);
    if (ec) return;

    const auto data = palettes.dump(2) + "\n";
    auto temporary = file.string() + ".XXXXXX";
    const int fd = ::mkstemp(temporary.data());
    if (fd < 0) return;
    size_t written = 0;
    while (written < data.size()) {
        const auto n = ::write(fd, data.data() + written, data.size() - written);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        written += static_cast<size_t>(n);
    }
    const bool closed = ::close(fd) == 0;
    if (closed && written == data.size() && ::rename(temporary.c_str(), file.c_str()) == 0) {
        if(current_cfg.user_theme_templates && !config_path.empty())
            user_templates::render(std::filesystem::path(config_path).parent_path()/"templates",
                file.parent_path()/"templates",use_light,palettes[use_light?"light":"dark"],palettes,
                theme_wallpaper?std::string_view(theme_wallpaper->selected):std::string_view{});
        last_export = std::move(palettes);
    } else
        ::unlink(temporary.c_str());
}

void Settings::restore_startup_theme() {
    // Restore settled colors synchronously, before any surfaces mount. Do not
    // regenerate or overwrite the snapshot while wallpaper analysis is pending.
    if (!theme_path.empty()) {
        const auto cache = std::filesystem::path(theme_path).parent_path() / "JES_palettes.json";
        std::error_code error;
        if (std::filesystem::file_size(cache, error) <= 64 * 1024 && !error) {
            std::ifstream input(cache);
            const auto saved = json::parse(input, nullptr, false);
            if (saved.is_object()) {
                const auto meta = saved.find("startup");
                const bool legacy = meta == saved.end();
                const bool same_source = !legacy && meta->is_object() &&
                    meta->contains("source") && (*meta)["source"] == startup_source(*this);
                if (same_source || (legacy && !current_cfg.enable_base16)) {
                    const auto preference = theme_wallpaper
                        ? theme_wallpaper->theme_preference() : current_cfg.theme_mode;
                    bool light = preference == "light";
                    if (preference == "auto" && same_source) {
                        const auto active = meta->find("active");
                        light = active != meta->end() && *active == "light";
                    }
                    const auto roles = saved.find(light ? "light" : "dark");
                    if (roles != saved.end() && roles->is_object()) {
                        auto next = JES::theme;
                        if (light) JES::apply_light_palette(next);
                        bool valid = true;
                        for (std::size_t i = 0; i < saved_colors.size(); ++i) {
                            const auto& [key, member] = saved_colors[i];
                            if (!restore_color(*roles, key, next.*member) && i < 8) { valid = false; break; }
                        }
                        if (valid) {
                            const auto hover = roles->find("vividLauncherHover");
                            next.vivid_launcher_hover = hover != roles->end() && *hover == true ? 1.f : 0.f;
                            JES::copy_palette(JES::theme, next);
                            if (theme_wallpaper && preference == "auto") theme_wallpaper->startup_auto_light = light;
                            startup_palette_pending = theme_wallpaper != nullptr;
                            return;
                        }
                    }
                }
            }
        }
    }
    reload_theme();
}

void Settings::refresh_wallpaper_theme() {
    if (startup_palette_pending && theme_wallpaper && !theme_wallpaper->appearance()) return;
    reload_theme();
}

void Settings::reload_theme() {
    startup_palette_pending = false;
    if (theme_wallpaper) theme_wallpaper->startup_auto_light.reset();
    // Load into the raw palette rather than sampling an in-progress frame.
    auto& source = source_palette;
    const auto path = current_cfg.enable_base16
        ? std::filesystem::path(config_path).parent_path() / "base16.json"
        : std::filesystem::path(theme_path);
    load_palette(source, path, current_cfg.enable_base16);
    if (!config_path.empty())
        load_calendar_colors(source, std::filesystem::path(config_path).parent_path() / "base16.json");
    const auto sample = theme_wallpaper ? theme_wallpaper->appearance() : nullptr;
    auto dark=source;
    dark.selection=dark.accent;
    dark.selectionInk=dark.fontDark;
    auto light=make_light_palette(source,sample.get());
    if(sample && sample->native_seed && !current_cfg.enable_base16){
        const int option=theme_wallpaper->accent_choice_for(*sample);
        const auto choice=[&](bool is_light){
            if(option==0 && sample->spatial_auto && theme_wallpaper->mode==(sample->native_video?"video":"image") &&
               sample->native_source==theme_wallpaper->selected)
                return (*sample->spatial_auto)[is_light?1:0];
            return ::spectralium::tengine::render_choice(*sample->native_seed,sample->native_second,
                sample->native_pair,sample->native_dark_field,sample->native_duo_fit?&*sample->native_duo_fit:nullptr,
                is_light,sample->native_vibrant,option);
        };
        apply_native_roles(dark,choice(false));
        apply_native_roles(light,choice(true));
        light.vivid_launcher_hover = sample->native_vibrant ? 1.f : 0.f;
    }
    if(current_cfg.high_contrast) {
        const auto strengthen=[](vw::Color ink,const vw::Color& a,const vw::Color& b) {
            const auto score=[&](const auto& c){return std::min(JES::color_contrast(c,a),JES::color_contrast(c,b));};
            if(score(ink)>=7.f)return ink;
            const vw::Color black{0,0,0,1},white{1,1,1,1};
            const auto extreme=score(black)>score(white)?black:white;
            if(score(extreme)<=score(ink))return ink;
            if(score(extreme)<7.f)return extreme;
            float lo=0.f,hi=1.f;
            for(int i=0;i<12;++i){
                const float mid=(lo+hi)*.5f;
                if(score(JES::mix(ink,extreme,mid))>=7.f)hi=mid;else lo=mid;
            }
            return JES::mix(ink,extreme,hi);
        };
        for(auto* t : {&light,&dark}) {
            t->font=strengthen(t->font,t->bg1,t->bg2);
            t->fontDark=strengthen(t->fontDark,t->accent,t->accent);
            t->selectionInk=strengthen(t->selectionInk,t->selection,t->selection);
        }
    }
    const bool use_light = theme_wallpaper ? theme_wallpaper->effective_light() : current_cfg.theme_mode == "light";
    export_palettes(light, dark, use_light);
    const auto& next = use_light ? light : dark;
    const auto now = JES::ThemeMotion::Clock::now();
    const float seconds = theme_frame_fd >= 0 ? .25f * JES::theme.animations : 0.f;
    const bool start = theme_motion.target(JES::theme, next, now, seconds);
    if (start && !set_theme_frame_timer(true)) theme_motion.target(JES::theme, next, now, 0.f);
    if (!theme_motion.running && !geometry_motion.running && !bar_relocation.running()) set_theme_frame_timer(false);
}

void Settings::sync_wallpaper_config(bool update_appearance) {
    auto* w=theme_wallpaper;
    if(!w) return;
    const auto scheme=w->scheme;
    const bool was_enabled=w->enabled;
    const bool changed=w->configured_engine!=current_cfg.wallpaper_engine ||
        w->configured_style!=current_cfg.theme_style ||
        w->configured_mode!=current_cfg.v2_theme_mode ||
        w->configured_images!=current_cfg.wallpaper_static_dirs ||
        w->configured_videos!=current_cfg.wallpaper_video_dirs ||
        w->configured_shaders!=current_cfg.wallpaper_shader_dirs;
    w->default_theme_mode=current_cfg.theme_mode;
    w->enabled=!current_cfg.custom_wallpaper_engine;
    w->configured_engine=current_cfg.wallpaper_engine;
    w->configured_style=current_cfg.theme_style;
    w->configured_mode=current_cfg.v2_theme_mode;
    w->configured_images=current_cfg.wallpaper_static_dirs;
    w->configured_videos=current_cfg.wallpaper_video_dirs;
    w->configured_shaders=current_cfg.wallpaper_shader_dirs;
    if(!w->enabled && was_enabled) { if(w->open)w->close(); w->stop(); }
    if(!update_appearance || changed || (w->enabled!=was_enabled)) w->refresh();
    if(update_appearance && w->enabled && (!was_enabled || scheme!=w->scheme)) w->refresh_appearance();
}

bool Settings::write_theme_setting(std::string_view key,std::string_view value) {
    if(config_path.empty() || (key!="style" && key!="mode")) return false;
    namespace fs=std::filesystem;
    std::error_code ec;
    // Keep symlinked (e.g. Home Manager) configurations declarative.
    if(!fs::is_regular_file(fs::symlink_status(config_path,ec)) || ec) return false;
    const auto stamp=fs::last_write_time(config_path,ec);
    if(ec || fs::file_size(config_path,ec)>262144 || ec) return false;
    std::ifstream input(config_path);
    if(!input) return false;
    const std::string before((std::istreambuf_iterator<char>(input)),{});
    std::string after;
    bool found=false, inside=false;
    for(std::size_t start=0;start<before.size();) {
        auto end=before.find('\n',start);
        if(end==std::string::npos)end=before.size();
        const std::string_view line(before.data()+start,end-start);
        auto trim=[](std::string_view s) {
            const auto first=s.find_first_not_of(" \t\r");
            if(first==s.npos)return std::string_view{};
            return s.substr(first,s.find_last_not_of(" \t\r")-first+1);
        };
        auto clean=trim(line.substr(0,line.find('#')));
        if(clean.starts_with('[')) inside=clean=="[tengine]";
        const auto eq=clean.find('=');
        if(inside && eq!=clean.npos && trim(clean.substr(0,eq))==key && !found) {
            const auto at=line.find('=');
            auto first=line.find_first_not_of(" \t",at+1);
            if(first==line.npos || (line[first]!='"' && line[first]!='\''))return false;
            const auto last=line.find(line[first],first+1);
            if(last==line.npos)return false;
            after.append(line.substr(0,first+1));
            after.append(value);
            after.append(line.substr(last));
            found=true;
        } else after.append(line);
        if(end<before.size())after+='\n';
        start=end+1;
    }
    if(!found)return false;
    try {
        auto prior=toml::parse(before), updated=toml::parse(after);
        auto* section=prior["tengine"].as_table();
        if(!section || !(*section)[key].is_string())return false;
        section->insert_or_assign(key,std::string(value));
        if(prior!=updated)return false;
    } catch(const toml::parse_error&) {return false;}
    if(after==before)return true;
    if(fs::last_write_time(config_path,ec)!=stamp || ec)return false;
    auto temporary=config_path+".XXXXXX";
    const auto fd=::mkstemp(temporary.data());
    if(fd<0)return false;
    size_t written=0;
    while(written<after.size()) {
        const auto n=::write(fd,after.data()+written,after.size()-written);
        if(n<0 && errno==EINTR)continue;
        if(n<=0)break;
        written+=static_cast<size_t>(n);
    }
    const bool closed=::close(fd)==0;
    if(closed && written==after.size() && fs::last_write_time(config_path,ec)==stamp && !ec &&
       ::rename(temporary.c_str(),config_path.c_str())==0)return true;
    ::unlink(temporary.c_str());
    return false;
}

void Settings::watch_plugins() {
    if(inotify_fd<0)return;
    const auto dir=current_cfg.plugins.source_path.parent_path();
    const auto next=dir.empty()?-1:dir==std::filesystem::path(config_path).parent_path()?watch_desc:
        inotify_add_watch(inotify_fd,dir.c_str(),IN_CLOSE_WRITE|IN_MOVED_TO|IN_DELETE|IN_MOVED_FROM|IN_MASK_ADD);
    if(plugin_watch_desc>=0 && plugin_watch_desc!=next && plugin_watch_desc!=watch_desc &&
       plugin_watch_desc!=theme_watch_desc && plugin_watch_desc!=weather_watch_desc &&
       plugin_watch_desc!=plugin_directory_watch_desc)
        inotify_rm_watch(inotify_fd,plugin_watch_desc);
    plugin_watch_desc=next;
    const auto root=current_cfg.plugins.root();
    const auto source_watch=root.empty()?-1:inotify_add_watch(inotify_fd,root.c_str(),
        IN_CLOSE_WRITE|IN_MOVED_TO|IN_CREATE|IN_DELETE|IN_MOVED_FROM|IN_MASK_ADD);
    if(plugin_directory_watch_desc>=0 && plugin_directory_watch_desc!=source_watch &&
       plugin_directory_watch_desc!=plugin_watch_desc && plugin_directory_watch_desc!=watch_desc &&
       plugin_directory_watch_desc!=theme_watch_desc && plugin_directory_watch_desc!=weather_watch_desc)
        inotify_rm_watch(inotify_fd,plugin_directory_watch_desc);
    plugin_directory_watch_desc=source_watch;
}

void Settings::reload_config(bool with_theme) {
    const auto previous_geometry=theme_geometry();
    JES::ConfigDiagnostics diagnostics;
    if (auto config = load_app_config(diagnostics)) {
        const auto target_geometry=theme_geometry();
        const auto now=JES::GeometryMotion::Clock::now();
        const float duration=theme_frame_fd>=0?.22f*JES::theme.animations:0.f;
        apply_geometry(geometry_motion.target(previous_geometry,target_geometry,now,duration));
        if(geometry_motion.running && !set_theme_frame_timer(true))
            apply_geometry(geometry_motion.target(previous_geometry,target_geometry,now,0.f));
        if(current_cfg.user_theme_templates != config->user_theme_templates) last_export={};
        current_cfg = *config;
        JES::dycon::animation_options=current_cfg.dycon.animation;
        JES::plugin_config = current_cfg.plugins;
        watch_plugins();
        sync_wallpaper_config(with_theme);
        if (with_theme) reload_theme();
    } else {
        // Preserve the last good shell settings, but never stale plugin grants.
        current_cfg.plugins.entries.clear();
        current_cfg.plugins.ambiguous.clear();
        current_cfg.plugins.diagnostics=std::move(diagnostics);
        JES::plugin_config=current_cfg.plugins;
    }
}

bool Settings::handle_inotify_events() {
    alignas(inotify_event) char buffer[8192];
    bool config_changed=false, theme_changed=false, wallpaper_changed=false;
    const auto theme_filename=std::filesystem::path(theme_path).filename().string();

    for (;;) {
        const ssize_t len = read(inotify_fd, buffer, sizeof(buffer));
        if (len < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (len == 0) break;

        ssize_t offset = 0;
        while (offset < len) {
            const auto* event = reinterpret_cast<const inotify_event*>(buffer + offset);
            offset += sizeof(inotify_event) + event->len;
            if (event->mask & IN_Q_OVERFLOW) {
                config_changed=theme_changed=wallpaper_changed=weather_cache_changed=plugin_sources_changed=true;
                continue;
            }
            if (!event->len) continue;

            const std::string_view filename(event->name);
            const bool written=event->mask & (IN_CLOSE_WRITE | IN_MOVED_TO);
            if ((written || (event->mask & IN_DELETE)) && event->wd == watch_desc) {
                if (filename == "config.toml") config_changed=true;
                if (filename == "base16.json") theme_changed=true;
                if (filename == "wallpaper.toml") wallpaper_changed=true;

            }
            if ((written || (event->mask & (IN_DELETE|IN_MOVED_FROM))) && event->wd==plugin_watch_desc &&
                !current_cfg.plugins.source_path.empty() && filename==current_cfg.plugins.source_path.filename().string())
                config_changed=true;
            if (written && !current_cfg.enable_base16 && event->wd == theme_watch_desc && filename == theme_filename)
                theme_changed=true;
            if(event->wd==plugin_directory_watch_desc &&
               ((written && filename.ends_with(".jes.pb")) ||
                ((event->mask & (IN_DELETE|IN_MOVED_FROM)) && filename.ends_with(".jes.pb")) ||
                ((event->mask & IN_ISDIR) && (event->mask & (IN_CREATE|IN_DELETE|IN_MOVED_TO|IN_MOVED_FROM)))))
                plugin_sources_changed=true;
            if (written && event->wd == weather_watch_desc && filename == "JES_weather_cache.json")
                weather_cache_changed=true;
        }
    }

    // Only named inputs reach the global refresh. State, image caches and
    // unrelated app writes in the same directories are not UI changes.
    if (config_changed) reload_config();
    else if (theme_changed) reload_theme();
    return config_changed || theme_changed || wallpaper_changed || weather_cache_changed || plugin_sources_changed;
}

void Settings::watch_inputs() {
    if (!config_path.empty()) {
        inotify_fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
        if (inotify_fd >= 0) {
            const auto config_dir = std::filesystem::path(config_path).parent_path();
            const auto cache = JES::weather_cache_path().parent_path();
            if (!cache.empty()) {
                std::error_code error;
                std::filesystem::create_directories(cache, error);
                if (!error) weather_watch_desc = inotify_add_watch(inotify_fd, cache.c_str(), IN_CLOSE_WRITE | IN_MOVED_TO);
            }
            watch_desc = inotify_add_watch(inotify_fd, config_dir.c_str(),
                                           IN_CLOSE_WRITE | IN_MOVED_TO | IN_DELETE | IN_MOVED_FROM);
            watch_plugins();
            if (watch_desc < 0) {
                std::cerr << "[main] Не удалось установить inotify watch на "
                          << config_path << std::endl;
            }

            // Следим за каталогом, а не самим JSON: внешние генераторы
            // могут записывать файл через временный файл + rename().
            const std::filesystem::path theme_file(theme_path);
            const std::string theme_dir = theme_file.parent_path().string();
            if (!theme_path.empty() && std::filesystem::exists(theme_dir)) {
                theme_watch_desc = inotify_add_watch(
                    inotify_fd, theme_dir.c_str(), IN_CLOSE_WRITE | IN_MOVED_TO);
                if (theme_watch_desc < 0) {
                    std::cerr << "[theme] Не удалось установить inotify watch на "
                              << theme_dir << std::endl;
                } else {
                    std::cout << "[theme] Hot-reload включён: " << theme_path << std::endl;
                }
            }
        }
    }
}

bool Settings::advance_frame() {
    std::uint64_t frames;
    if (read(theme_frame_fd, &frames, sizeof frames) != sizeof frames) return false;
    const auto now=JES::ThemeMotion::Clock::now();
    const bool geometry_changed=geometry_motion.running;
    if(geometry_changed)apply_geometry(geometry_motion.advance(now));
    const bool changed=theme_motion.advance(JES::theme,now);
    const bool bar_changed=bar_relocation.advance(now);
    JES::theme.barOnTop=bar_relocation.active()!=JES::bar_relocation::Edge::bottom;
    if (!theme_motion.running && !geometry_motion.running && !bar_relocation.running()) set_theme_frame_timer(false);
    return changed||geometry_changed||bar_changed;
}

} // namespace JES::app
