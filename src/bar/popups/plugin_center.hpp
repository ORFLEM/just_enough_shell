#pragma once
#include "bar/popups/center_plugins.hpp"
#include <vw/host.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace JES {
struct PluginCenter {
    static constexpr int cols = CenterPlugins::cols, rows = CenterPlugins::rows;
    struct Frame {
        int width, height, lane, begin, end, bar_offset;
        float y;
        bool interactive;
    };
    static Frame geometry(int sw, int sh, int bar, int gap, bool top, float t, bool open) {
        const int width=std::max(1,std::min(sw-gap,700));
        // The popup reserves one wtw at the output edge and another between it and the bar.
        const int bar_offset=bar+gap;
        const int height=std::max(1,std::min(sh-bar_offset-gap,500));
        const int lane=height+gap;
        t=std::clamp(t,0.f,1.f);
        const float y=top?std::lerp(-float(height),float(gap),t):std::lerp(float(lane),0.f,t);
        const int begin=std::max(0,static_cast<int>(std::floor(y)));
        const int end=std::min(lane,static_cast<int>(std::ceil(y+height)));
        return {width,height,lane,begin,end,bar_offset,y,open && end>begin};
    }

    using Tile = CenterPlugins::Tile;
    bool open = false;
    int page = 0;
    double wheel = 0;
    std::string cpu = "—", memory = "—", uptime = "—", copied;
    std::vector<std::vector<Tile>> pages;
    std::uint64_t last_total = 0, last_idle = 0;
    std::chrono::steady_clock::time_point sampled{}, copy_at{}, scanned{};
    CenterPlugins plugins;

    void init() {
        plugins.root = plugin_config.root();
    }
    static std::vector<std::vector<Tile>> pack(std::vector<Tile> entries) {
        std::vector<std::vector<Tile>> output;
        std::array<std::array<bool, cols>, rows> occupied{};
        const auto place = [&](Tile& tile) {
            for (int y=0; y<=rows-tile.h; ++y) for (int x=0; x<=cols-tile.w; ++x) {
                bool fits = true;
                for (int dy=0; dy<tile.h; ++dy) for (int dx=0; dx<tile.w; ++dx)
                    fits &= !occupied[y+dy][x+dx];
                if (!fits) continue;
                for (int dy=0; dy<tile.h; ++dy) for (int dx=0; dx<tile.w; ++dx)
                    occupied[y+dy][x+dx] = true;
                tile.x=x; tile.y=y;
                return true;
            }
            return false;
        };
        for (auto& tile : entries) {
            tile.w=std::clamp(tile.w, 1, cols); tile.h=std::clamp(tile.h, 1, rows);
            if (output.empty()) output.emplace_back();
            if (!place(tile)) { occupied = {}; output.emplace_back(); (void)place(tile); }
            output.back().push_back(std::move(tile));
        }
        return output;
    }

    std::vector<std::shared_ptr<mvp::Session>> visible_sandboxes() const {
        std::vector<std::shared_ptr<mvp::Session>> result;
        if(open&&!pages.empty())
            for(const auto& tile:pages[page]) if(tile.isolated) result.push_back(tile.isolated);
        return result;
    }
    void cancel_hidden(const std::vector<std::shared_ptr<mvp::Session>>& previous) const {
        if(previous.empty())return;
        const auto now=visible_sandboxes();
        for(const auto& session:previous)
            if(std::ranges::find(now,session)==now.end()) session->canceled->store(true);
    }

    void reload(bool force=false) {
        const auto now=std::chrono::steady_clock::now();
        if (!force && now-scanned<std::chrono::seconds(1)) return;
        scanned=now;
        const auto previous=visible_sandboxes();
        pages=pack(plugins.scan());
        page=std::clamp(page,0,std::max(0,int(pages.size())-1));
        cancel_hidden(previous);
    }
    void set_visible(bool visible) {
        if (open == visible) return;
        const auto previous=visible_sandboxes();
        open = visible;
        if (open) { wheel=0; reload(true); sample(true); }
        else cancel_hidden(previous);
    }
    bool tick() {
        if(!open || pages.empty())return false;
        bool changed=false;
        for(const auto& tile:pages[page])
            if(tile.isolated) changed=tile.isolated->tick()||changed;
        return changed;
    }
    void scroll(double delta) {
        if (!std::isfinite(delta) || pages.size()<2) return;
        wheel += std::clamp(delta, -120., 120.);
        if (std::abs(wheel) < 20.) return;
        turn(wheel > 0 ? 1 : -1); wheel = 0.;
    }
    void select_page(int n) {
        const auto next=std::clamp(n,0,std::max(0,int(pages.size())-1));
        if(page==next)return;
        const auto previous=visible_sandboxes();
        page=next;
        cancel_hidden(previous);
    }
    void turn(int n) { select_page(page+n); }

    void sample(bool force = false) {
        const auto now = std::chrono::steady_clock::now();
        if (!open || (!force && now-sampled < std::chrono::seconds(1))) return;
        sampled=now;
        {
            std::ifstream f("/proc/stat");
            std::string cpu_name, line;
            if (std::getline(f,line)) {
                std::istringstream s(line);
                std::array<std::uint64_t,8> ticks{};
                s >> cpu_name;
                for (auto& tick : ticks) s >> tick;
                if (cpu_name=="cpu" && s) {
                    std::uint64_t total=0;
                    for (auto tick : ticks) total+=tick;
                    const auto idle=ticks[3]+ticks[4];
                    if (last_total && total>last_total && idle>=last_idle && idle-last_idle<=total-last_total)
                        cpu=std::to_string((total-last_total-(idle-last_idle))*100/(total-last_total))+"%";
                    last_total=total; last_idle=idle;
                }
            }
        }
        {
            std::ifstream f("/proc/meminfo");
            std::string line, key;
            std::uint64_t val=0, total=0, avail=0;
            while (std::getline(f,line) && (!total || !avail)) {
                std::istringstream s(line);
                if (!(s>>key>>val)) continue;
                if (key=="MemTotal:") total=val;
                if (key=="MemAvailable:") avail=val;
            }
            if (total && avail<=total) {
                constexpr double GiB=1024.*1024.;
                std::array<char,64> buf{};
                std::snprintf(buf.data(),buf.size(),"%.1f / %.1f GiB",double(total-avail)/GiB,double(total)/GiB);
                memory=buf.data();
            }
        }
        {
            std::ifstream f("/proc/uptime");
            double sec=0;
            if ((f>>sec) && std::isfinite(sec) && sec>=0 && sec<1e10) {
                const auto n=static_cast<std::uint64_t>(sec)/60;
                uptime=std::to_string(n/60)+" ч "+std::to_string(n%60)+" мин";
            }
        }
    }

    static std::string hex(const vw::Color& c) {
        const auto ch = [](float x) { return static_cast<unsigned>(std::lround(255*std::clamp(x,0.f,1.f))); };
        std::array<char,8> text{};
        std::snprintf(text.data(),text.size(),"#%02X%02X%02X",ch(c[0]),ch(c[1]),ch(c[2]));
        return text.data();
    }

    static constexpr std::array palette_roles{"bg1","bg2","background3","backgroundAlt1","backgroundAlt2","font","fontDark","accent","accent2"};
    static constexpr std::array palette_labels{"bg1","bg2","bg3","alt1","alt2","font","fdark","acc","acc2"};
    void data(const Tile& t) {
        facet::Value::List palette;
        for (std::size_t n=0;n<palette_roles.size();++n)
            palette.emplace_back(facet::Value::Object{{"role",palette_roles[n]},{"name",palette_labels[n]},
                {"hex",hex(theme.color(palette_roles[n]))},{"column",n%3},{"row",n/3}});
        const auto notice=std::chrono::steady_clock::now()-copy_at<std::chrono::seconds(2)?copied:"";
        auto& p=*t.plugin;
        p.set("system",facet::Value::Object{{"cpu",cpu},{"memory",memory},{"uptime",uptime}})
         .set("palette",std::move(palette)).set("copied",notice)
         .set("openTab",[this,permitted=t.jwindow,owner=t.owner](facet::Arguments args) {
            if (permitted && plugins.in_click && open && plugins.navigate && args.size()==1 && args[0].is_text()) {
                auto view=args[0].text();
                if (view=="about" || view=="lock" || view=="addon:"+owner ||
                    (view.starts_with("addon:"+owner+"/") &&
                        CenterPlugins::token(std::string_view(view).substr(owner.size()+7),40))) plugins.navigate(view);
            }
            return facet::Value{};
         }).set("copyColor",[this,permitted=t.clipboard](facet::Arguments args) {
            if (permitted && plugins.in_click && open && args.size()==1 && args[0].is_text()) {
                const auto& role=args[0].text();
                if (std::find(palette_roles.begin(),palette_roles.end(),role)!=palette_roles.end()) {
                    copied=hex(theme.color(role));
                    if (plugins.copy) plugins.copy(copied); else vw::set_clipboard(copied);
                    copy_at=std::chrono::steady_clock::now();
                }
            }
            return facet::Value{};
         });
    }

    template<class Actions> vw::Widget draw(vw::Ui& ui, Actions& a, float width, float height) {
        namespace S = spectralium;
        const float gap = std::clamp(theme.spacing, 2.f, 8.f);
        const float pad = std::clamp(theme.margins, 4.f, 16.f);
        const float tw = std::max(1.f,(width-2*pad-2*gap)/cols);
        const bool multiple = pages.size()>1;
        const float pager = multiple ? 22.f : 0.f;
        const float font=std::clamp(theme.fontSize,11.f,19.f);
        const float th = std::max(1.f,(height-2*pad-pager-6*gap)/rows);
        const auto frame = S::Rectangle(ui, {.color="transparent", .width=width, .height=height, .radius=0.f,
            .depth=0.f, .on_scroll=[this](const vw::ScrollEvent& e){ scroll(e.delta); }});
        plugins.navigate=[&a](std::string_view view){a.close_panel(); a.toggle_jwindow(std::string(view));};
        if (pages.empty()) S::Text(ui,{.text="No active plugin tiles.",.place={.x=pad,.y=pad+gap},
            .size=font,.width=std::max(1.f,width-2*pad),.max_lines=2});
        else for (const auto& t:pages[page]) {
            const float x=pad+t.x*(tw+gap), y=pad+t.y*(th+gap);
            const float w=t.w*tw+(t.w-1)*gap, h=t.h*th+(t.h-1)*gap;
            try {
                if(t.plugin) data(t);
                vw::Scene scratch; scratch.width=static_cast<int>(std::ceil(w)); scratch.height=static_cast<int>(std::ceil(h));
                vw::Ui tile_ui(scratch);
                const auto widget=CenterPlugins::build(t,tile_ui,w,h,pad,gap,font,
                    [this,shown=page]{return open&&page==shown;});
                CenterPlugins::check(scratch,widget);
                plugins.insert(ui,scratch,x,y,w,h);
            } catch (const std::exception& e) {
                plugins.report(t.key,e.what());
                const auto box=S::Rectangle(ui,{.color="bg2",.opacity=.66f,.width=w,.height=h,.depth=1,.place={.x=x,.y=y}});
                (void)box;
                S::Text(ui,{.text=t.title+": ошибка плитки",.place={.x=x+pad,.y=y+pad},.size=font,
                    .width=std::max(1.f,w-2*pad),.max_lines=2});
            }
        }
        if (multiple) {
            const int count=static_cast<int>(pages.size());
            const float gap=5.f, cell=std::max(1.f,std::min(18.f,(width-2*pad)/std::min(count,18)-gap));
            const int slots=std::min(count,18), first=std::max(0,std::min(page-slots/2,count-slots));
            const float start=(width-slots*(cell+gap)+gap)/2.f;
            const facet::Children empty([](vw::Ui&){return std::vector<vw::Widget>{};},ui);
            for (int i=0;i<slots;++i) {
                const int next=first+i;
                S::Button(ui,{.id="jes.plugin.center.page."+std::to_string(next),
                    .variant=next==page?(theme.light_mode?"selection-accent-hover":"ibasic"):"basic",
                    .color=next==page&&theme.light_mode?"selection":"",.place={.x=start+i*(cell+gap),.y=height-pad-13},
                    .depth=1,.width=cell,.height=12,.on_click=[this,next]{select_page(next);}},empty);
            }
        }
        auto group=frame;
        group.end=ui.scene().rectangles.size();
        return group;
    }
};
}
