#include "osd/osd.hpp"
#include "osd/plugin_events.hpp"
#include "osd/sandbox_events.hpp"
#include "osd/osd.facet.hpp"

#include "jes_theme.hpp"
#include "utils/utils.hpp"
#include "jes_lib/external_addons.hpp"
#include "vars.hpp"

#include <vw/text.hpp>
#include <algorithm>
#include <charconv>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <sys/timerfd.h>
#include <utility>

namespace JES {
namespace {
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
using Json = nlohmann::json;

std::string value(const Json& item, const char* field, std::string fallback = {}) {
    const auto found = item.find(field);
    if (found == item.end()) return fallback;
    if (found->is_string()) return found->get<std::string>();
    if (found->is_number_integer()) return std::to_string(found->get<int>());
    return fallback;
}

std::string shell_word(const std::string& value) {
    std::string escaped = "'";
    for (char ch : value) {
        if (ch == '\'') escaped += "'\\''";
        else escaped += ch;
    }
    return escaped + "'";
}

struct Entry {
    std::string id, output, icon, label, animation_id;
    bool percent = false;
    int amount = 0;
    Clock::time_point expires{};
    int dycon_icon = -1;
    std::string body;
    bool compact_event = false;
    std::shared_ptr<sandbox_osd::Frame> facet_event;
};

struct Input {
    std::string id, type, icon;
    Json data;
};
}

struct Osd::State {
    int update_fd;
    int timer = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    fs::path plugins_path;
    std::optional<fs::file_time_type> plugin_stamp;
    std::mutex mutex;
    std::vector<Input> pending;
    std::vector<Entry> entries;
    std::map<std::string, std::string> brightness;
    std::string volume, device;
    bool got_device = false;
    std::jthread brightness_stream;
    std::vector<std::jthread> plugins;
    struct Demo { ExternalAddons::Feed data; Clock::time_point next{}; std::size_t sample=0; };
    std::vector<Demo> demos;
    Clock::time_point addon_scan{};
    plugin_events::Inbox events;
    sandbox_osd::Registry facet_events;
    bool quiet=false;

    bool refresh_events() {
        const auto changed=events.refresh(Clock::now(),quiet,plugin_bar::read_payload,
            [this](const auto& owner,const auto& event) {
                const auto now=Clock::now();
                if (std::ranges::any_of(entries,[&](const Entry& e){
                        return e.expires>now && (e.id=="volume" || e.id=="brightness");
                    })) return;
                // Keep one add-on row at a time; it never becomes a queue.
                std::erase_if(entries,[&](const Entry& e){
                    return e.id.starts_with("event.") && e.id!="event."+owner;
                });
                Entry row{.id="event."+owner,.compact_event=true};
                if (event.level) {
                    row.percent=true;
                    row.amount=*event.level;
                    row.label=std::to_string(*event.level)+"%";
                    row.dycon_icon=static_cast<int>(dycon::Glyph::plug);
                } else {
                    row.label=event.text.empty()?event.title+" · "+event.body:event.text;
                }
                row.facet_event=sandbox_osd::start(facet_events,owner,event);
                put(std::move(row));
            });
        if (changed) arm();
        return changed;
    }

    void reload_events() {
        auto owners=ExternalAddons::event_osd();
        auto updated=sandbox_osd::discover(owners);
        for(const auto& [uuid,view]:updated)owners.insert(uuid);
        events.sync(owners,plugin_bar::read_payload);
        bool changed=false;
        for(auto& row:entries) if(row.facet_event) {
            const auto view=updated.find(std::string_view(row.id).substr(6));
            const auto old=facet_events.find(std::string_view(row.id).substr(6));
            if(view==updated.end()||old==facet_events.end()||!view->second->failure.empty()||
               !CenterPlugins::same_sandbox(view->second,old->second)) {
                row.facet_event.reset();
                changed=true;
            }
        }
        facet_events=std::move(updated);
        if (std::erase_if(entries,[&](const Entry& e){
                return e.id.starts_with("event.") && !events.owns(std::string_view(e.id).substr(6));
            }) || changed) {
            arm();
            wake_ui(update_fd);
        }
    }

    void set_quiet(bool value) {
        if (quiet==value) return;
        // Consume any last snapshot of the muted interval before unmuting.
        if (quiet) refresh_events();
        quiet=value;
        if (quiet && std::erase_if(entries,[](const Entry& e){return e.id.starts_with("event.");})) arm();
    }

    void tick_addons(bool force) {
        const auto now=Clock::now();
        if (force || now-addon_scan>=1s) {
            addon_scan=now;
            reload_events();
            auto new_feeds=ExternalAddons::osd();
            auto old=std::move(demos);demos.clear();
            for (auto& feed:new_feeds) {
                auto i=std::find_if(old.begin(),old.end(),[&](const Demo& d){return d.data==feed;});
                if (i!=old.end()) demos.push_back(std::move(*i));
                else demos.push_back({std::move(feed)});
            }
            if (force) {
                const auto disabled=[&](const std::string& id) {
                    return id.starts_with("addon.") && std::ranges::none_of(demos,[&](const Demo& d){return d.data.id==id;});
                };
                std::erase_if(entries,[&](const Entry& e){return disabled(e.id);});
                std::lock_guard lock(mutex);
                std::erase_if(pending,[&](const Input& e){return disabled(e.id);});
                arm();
            }
        }
        bool queued=false;
        for (auto& d:demos) {
            if (d.next>now) continue;
            d.next=now+std::chrono::seconds(d.data.interval);
            const auto& sample=d.data.samples[d.sample++%d.data.samples.size()];
            {
                std::lock_guard lock(mutex);
                if (pending.size()>=128) pending.erase(pending.begin());
                pending.push_back({d.data.id,d.data.type,"",sample});
            }
            queued=true;
        }
        bool rendered=false;
        for(auto& row:entries)
            if(row.facet_event&&row.expires>now&&row.facet_event->tick()) rendered=true;
        if (queued||rendered) wake_ui(update_fd);
    }

    State(int fd, const std::string& scripts, fs::path config) : update_fd(fd), plugins_path(std::move(config)) {
        const auto script = fs::path(scripts) / "brightness.sh";
        if (!scripts.empty() && fs::is_regular_file(script))
            brightness_stream = listen("brightness", "percent", "", shell_word(script.string()) + " stream 10");
    }

    ~State() {
        stop();
        if (timer >= 0) close(timer);
    }

    void stop_plugins() {
        for (auto& worker : plugins) worker.request_stop();
        plugins.clear();
    }

    void stop() {
        brightness_stream.request_stop();
        stop_plugins();
        if (brightness_stream.joinable()) brightness_stream.join();
    }

    std::jthread listen(std::string id, std::string type, std::string icon, const std::string& command) {
        return spawn_stream(command, [this, id = std::move(id), type = std::move(type), icon = std::move(icon)]
            (const std::string& line) {
            auto data = Json::parse(line, nullptr, false);
            if (!data.is_object()) return;
            {
                std::lock_guard lock(mutex);
                if (pending.size() >= 128) pending.erase(pending.begin());
                pending.push_back({id, type, icon, std::move(data)});
            }
            wake_ui(update_fd);
        });
    }

    void arm() const {
        if (timer < 0) return;
        auto next = Clock::time_point::max();
        const auto now = Clock::now();
        for (const auto& entry : entries)
            if (entry.expires > now) next = std::min(next, entry.expires);
        itimerspec spec{};
        if (next != Clock::time_point::max()) {
            const auto delay = std::max(1ns, std::chrono::duration_cast<std::chrono::nanoseconds>(next - now));
            const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(delay);
            spec.it_value = {seconds.count(), (delay - seconds).count()};
        }
        timerfd_settime(timer, 0, &spec, nullptr);
    }

    void put(Entry item) {
        if (item.id=="volume" || item.id=="brightness")
            std::erase_if(entries,[](const Entry& e){return e.compact_event;});
        auto life = 1500ms;
        if (item.compact_event) life=2500ms;
        else if (!item.body.empty()) life=3600ms;
        else if (!item.percent) {
            vw::Scene scratch;
            const auto [width, height] = vw::add_text(scratch, item.label, theme.fontFamily,
                theme.fs("label"), vw::weight::regular, {});
            if (width > 210) life = 3600ms + std::chrono::milliseconds(static_cast<int>((width - 210) * 25));
        }
        item.expires = Clock::now() + life;
        item.animation_id = "jes.osd." + item.id + "." + item.output;
        auto it = std::ranges::find_if(entries, [&](const Entry& entry) {
            return entry.id == item.id && entry.output == item.output;
        });
        if (it == entries.end()) entries.push_back(std::move(item));
        else *it = std::move(item);
    }

    bool percent(std::string id, std::string output, std::string icon, std::string amount) {
        int numeric = 0;
        const bool muted = amount == "muted";
        if (!muted) {
            const auto [end, error] = std::from_chars(amount.data(), amount.data() + amount.size(), numeric);
            if (error != std::errc{} || end != amount.data() + amount.size()) return false;
            amount += '%';
        } else {
            amount = "Mute";
        }
        const int glyph=id=="volume"?static_cast<int>((muted?dycon::Glyph::volume_mute:dycon::volume_glyph(numeric))):-1;
        Entry entry{std::move(id),std::move(output),std::move(icon),std::move(amount),{},true,
            std::clamp(numeric,0,100)};
        entry.dycon_icon=glyph;
        put(std::move(entry));
        return true;
    }
};

Osd::Osd(int fd, std::string scripts, fs::path plugins, bool quiet)
    : state_(std::make_unique<State>(fd, scripts, std::move(plugins))) {
    state_->quiet=quiet;
    reload_plugins();
}
Osd::~Osd() = default;
void Osd::stop() { state_->stop(); }

void Osd::reload_plugins(bool force) { state_->tick_addons(force); }
bool Osd::refresh_events() { return state_->refresh_events(); }
void Osd::set_quiet(bool quiet) { state_->set_quiet(quiet); }

bool Osd::consume(const VarsData* vars) {
    auto& state = *state_;
    bool changed = false;
    if (vars) {
        const auto volume = vars->volume_level();
        if (!volume.empty() && state.volume != volume) {
            state.volume = volume;
            changed |= state.percent("volume", {}, {}, volume);
        }
        if (vars->bat.is_object()) {
            const auto device = value(vars->bat, "name", "null");
            if ((state.got_device || device != "null") && state.device != device) {
                state.put({"device", {}, {}, device == "null" ? "device was disconnected" : "+ " + device});
                changed = true;
            }
            state.device = device;
            state.got_device = true;
        }
    }
    std::vector<Input> pending;
    {
        std::lock_guard lock(state.mutex);
        pending.swap(state.pending);
    }
    for (auto& input : pending) {
        const auto& data = input.data;
        if (input.type == "text") {
            const auto message = value(data, "text", value(data, "message"));
            if (message.empty()) continue;
            state.put({input.id, {}, {}, message});
            changed = true;
            continue;
        }
        auto amount = value(data, "vol", value(data, "bright", value(data, "value")));
        auto monitor = value(data, "monitor");
        if (input.id == "brightness") {
            if (monitor.empty() || amount.empty()) continue;
            auto [it, first] = state.brightness.try_emplace(monitor, amount);
            if (first || it->second == amount) continue;
            it->second = amount;
        }
        changed |= state.percent(input.id, std::move(monitor), value(data, "sign", input.icon), std::move(amount));
    }
    if (changed) state.arm();
    return changed;
}

int Osd::deadline_fd() const { return state_->timer; }

bool Osd::expire() {
    std::uint64_t count;
    if (read(state_->timer, &count, sizeof(count)) != sizeof(count)) return false;
    state_->arm();
    return true;
}

void Osd::draw(vw::Ui& ui, const vw::Output& output, float bottom_inset) {
    auto& entries = state_->entries;
    if (entries.empty()) return;
    const auto now = Clock::now();
    const float width = std::clamp(static_cast<float>(output.width), 64.f, 220.f);
    const float gap = std::max(0.f, theme.wtw);
    const float progress = std::max(4.f, width - 65);
    const float bottom = gap + (theme.barOnTop ? 0.f : theme.panelHeight()) + bottom_inset;
    const auto duration = .20 * theme.animations;
    std::vector<std::pair<vw::Widget, float>> widgets;
    float height = 0;
    std::ranges::stable_sort(entries, [](const Entry& a, const Entry& b) {
        const auto rank = [](const Entry& e) { return e.id == "device" ? 0 : e.id == "volume" ? 1 : e.id == "brightness" ? 2 : 3; };
        return rank(a) < rank(b);
    });
    for (auto& entry : entries) {
        const bool panel_backlight = entry.id == "brightness" &&
            (entry.output.starts_with("intel_") || entry.output.starts_with("amdgpu_") ||
             entry.output.starts_with("acpi_") || entry.output.starts_with("apple"));
        const bool internal_output = output.name.starts_with("eDP") ||
            output.name.starts_with("LVDS") || output.name.starts_with("DSI");
        if (!entry.output.empty() && entry.output != output.name && !(panel_backlight && internal_output)) continue;
        const auto key = entry.animation_id + "." + output.name;
        const bool active = entry.expires > now;
        const float full_height=entry.body.empty()?16.f:36.f;
        float row_height = vw::animate(key + ".height", active ? full_height : 0., {.duration = duration, .initial = 0.});
        // Keep the layer mapped from the first frame of the entry tween.
        if (active) row_height = std::max(.05f, row_height);
        if (row_height <= .01f) continue;
        const float row_gap = widgets.empty() ? 0.f : gap * row_height / full_height;
        if (bottom + height + row_gap + row_height > output.height) break;
        const float amount = entry.percent ? vw::animate(key + ".fill", (progress - 4) * entry.amount / 100.f,
            {.duration = duration, .easing = vw::Easing::out_cubic}) : 0.f;
        auto art=entry.facet_event?entry.facet_event->draw():std::nullopt;
        auto item = vw::Widget{};
        if(art) {
            item=views::OsdBackdrop(ui,width,row_height,full_height);
            auto ink=std::move(*art);
            sandbox_osd::ink(ui,ink,width,row_height);
            item.end=ui.scene().rectangles.size();
        } else item=views::OsdRow(ui,entry,width,row_height,full_height,amount,progress);
        height += row_gap;
        widgets.emplace_back(item, height);
        height += row_height;
    }
    std::erase_if(entries, [&](const Entry& entry) {
        return entry.expires + std::chrono::duration<double>(duration + .1) <= now;
    });
    if (height <= 0) return;
    for (const auto& [widget, y] : widgets) ui.move(widget, 0, y);
    const auto margin = static_cast<std::int32_t>(std::ceil(bottom));
    ui.surface({.width = width, .height = std::ceil(height), .anchor = vw::anchor::bottom,
        .layer = vw::Layer::overlay, .margin = {0, 0, margin, 0}, .exclusive_zone = -1,
        .surface_namespace = "osd-popups", .output = output.name,
        .input_regions = std::vector<std::array<std::int32_t, 4>>{}});
}
}
