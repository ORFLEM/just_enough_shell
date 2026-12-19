#include "CoreAura/overlay.hpp"
#include "CoreAura/journal.hpp"
#include <memory>
#include "CoreAura/resources.hpp"
#include <vw/upower.hpp>
#include "jes_theme.hpp"
#include "utils/utils.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <optional>
#include <string_view>

namespace JES {
namespace {
using Clock = std::chrono::steady_clock;

float flash_alpha(Clock::time_point started, Clock::time_point now, int count, float delay) {
    const auto elapsed = std::chrono::duration<float>(now - started).count() - delay;
    if (elapsed < 0 || elapsed >= count * .3f) return 0.f;
    const auto phase = std::fmod(elapsed, .3f) / .15f;
    const float t = phase <= 1 ? phase : 2 - phase;
    return t * (2 - t);
}

std::string read_line(const std::filesystem::path& path) {
    std::ifstream stream(path); std::string line; std::getline(stream,line); return line;
}
unsigned long long read_num(const std::filesystem::path& path) {
    std::ifstream stream(path); unsigned long long value=0; return stream>>value ? value : 0;
}
constexpr std::array<std::string_view,8> zones{"top-left","top","top-right","right","bottom-right","bottom","bottom-left","left"};
constexpr std::array<std::string_view,8> roles{"accent","accent2","font","base05","base09","base10","base12","base15"};
}
CoreAuraOverlay::CoreAuraOverlay(int update_fd, std::string border_shader)
    : update_fd_(update_fd), border_shader_(std::move(border_shader)) {
    power_worker_=std::jthread([this](std::stop_token stop){power_loop(stop);});
}

CoreAuraOverlay::~CoreAuraOverlay() { stop(); }

void CoreAuraOverlay::stop() {
    power_worker_.request_stop();
    if (power_worker_.joinable()) power_worker_.join();
}

CoreAuraOverlay::Battery CoreAuraOverlay::battery() {
    std::lock_guard lock(mutex_);
    return {power_.percent,power_.charging};
}

void CoreAuraOverlay::test_flash() {
    {
        std::lock_guard lock(mutex_);
        flash_ = Clock::now();
        flashes_ = 3;
    }
    wake_ui(update_fd_);
}



std::vector<CoreAuraOverlay::Glyph> CoreAuraOverlay::plugin_glyphs(const std::string& path) {
    if(path.empty())return {};
    const int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return {};
    struct stat status{};
    std::array<char,4097> data{};
    ssize_t n=0;
    if(fstat(fd,&status)==0 && S_ISREG(status.st_mode) && status.st_size>0 && status.st_size<=4096) {
        while(n<static_cast<ssize_t>(data.size())) {
            const auto part=read(fd,data.data()+n,data.size()-size_t(n));
            if(part<=0) break;
            n+=part;
        }
    }
    close(fd);
    if(n<=0||n>4096)return {};
    const auto json=nlohmann::json::parse(data.data(), data.data()+n, nullptr, false);
    if(!json.is_object())return {};
    const auto list=json.find("glyphs");
    if(list==json.end() || !list->is_array() || list->size()>16)return {};
    auto selector=[](const nlohmann::json& j)->std::optional<std::string>{
        auto it=j.find("output");
        if(it==j.end())return std::string{};
        if(!it->is_string())return std::nullopt;
        const auto& v=it->get_ref<const std::string&>();
        if(v.empty()||v.size()>96)return std::nullopt;
        return v;
    };
    const auto overall=selector(json);
    if(!overall)return {};
    std::vector<Glyph> result;
    for(const auto& item:*list){
        if(!item.is_object())continue;
        auto at=selector(item);
        if(!at||(!overall->empty()&&!at->empty()&&*at!=*overall))continue;
        const auto name=item.find("zone");
        if(name==item.end()||!name->is_string())continue;
        const auto zone=std::ranges::find(zones,name->get_ref<const std::string&>());
        if(zone==zones.end())continue;
        Glyph g{.output=at->empty()?*overall:*at,.zone=static_cast<unsigned>(zone-zones.begin())};
        const auto dimension=[&](const char* key,float& value,float lo,float hi){
            const auto field=item.find(key);
            if(field==item.end())return true;
            if(!field->is_number())return false;
            const auto v=field->get<double>();
            if(!std::isfinite(v)||v<lo)return false;
            value=static_cast<float>(std::min(v,double(hi)));
            return true;
        };
        if(!dimension("length",g.length,8,96)||!dimension("thickness",g.thickness,2,12))continue;
        if(auto color=item.find("color");color!=item.end()){
            if(!color->is_string())continue;
            const auto at=std::ranges::find(roles,color->get_ref<const std::string&>());
            if(at==roles.end())continue;
            g.role=unsigned(at-roles.begin());
        }
        if(auto layer=item.find("layer");layer!=item.end()){
            if(*layer!="top"&&*layer!="overlay")continue;
            g.overlay=*layer=="overlay";
        }
        result.push_back(std::move(g));
    }
    return result;
}
void CoreAuraOverlay::power_loop(std::stop_token stop) {
    namespace fs=std::filesystem;
    aura::ResourceSensors sensors;
    std::unique_ptr<aura::Journal> journal;
    bool cpu_hot=false,gpu_hot=false;
    unsigned cpu_threshold=0,gpu_threshold=0;
    std::condition_variable_any wait;
    std::mutex wait_mutex;
    auto next_resource_poll=Clock::time_point::min();
    int poll_interval=0;
    bool last_cpu=false,last_gpu=false;
    while (!stop.stop_requested()) {
        Power next;
        std::error_code ec;
        std::vector<fs::path> batteries;
        for(fs::directory_iterator it("/sys/class/power_supply",ec),end; !ec&&it!=end; it.increment(ec)) {
            const auto p=it->path();
            if(read_line(p/"type")=="Battery" && read_line(p/"scope")!="Device" && read_line(p/"present")!="0")
                batteries.push_back(p);
        }
        std::ranges::sort(batteries);
        for(const auto& p:batteries) {
            int pct=-1; std::ifstream capacity(p/"capacity");
            if (!(capacity>>pct) || pct<0 || pct>100) continue;
            const auto status=read_line(p/"status"), health=read_line(p/"health");
            next.percent=pct;
            next.charging=status=="Charging";
            next.full=status=="Full" || (pct==100&&next.charging);
            next.bad=!health.empty() && health!="Good" && health!="Unknown";
            auto actual=read_num(p/"energy_full"), design=read_num(p/"energy_full_design");
            if(!actual || !design) {actual=read_num(p/"charge_full");design=read_num(p/"charge_full_design");}
            if(actual && design) next.bad |= (static_cast<long double>(actual)/design)<.60L;
            break;
        }
        // A firmware low-power hint can be active even while the desktop selected
        // Balanced. Only the user's authoritative power profile lights the mark.
        next.saver=vw::upower::profile()=="power-saver";
        CoreAuraOptions options;
        {
            std::lock_guard lock(mutex_);
            options=options_;
        }
        int error_flash=0;
        if (options.enabled && options.errors) {
            if (!journal) journal=std::make_unique<aura::Journal>();
            error_flash=journal->sample(options.kernel_priority_max,options.services,options.dedup_window_sec);
        } else journal.reset();
        // CPU and GPU samples are independent; an unsupported device never appears overloaded.
        static constexpr auto earliest=Clock::time_point::min();
        const auto now=Clock::now();
        if(next_resource_poll==earliest || now>=next_resource_poll ||
           cpu_threshold!=options.cpu_threshold || gpu_threshold!=options.gpu_threshold ||
           poll_interval!=options.resource_poll_interval_sec || last_cpu!=(options.enabled&&options.cpu) ||
           last_gpu!=(options.enabled&&options.gpu)) {
            last_cpu=options.enabled&&options.cpu;
            last_gpu=options.enabled&&options.gpu;
            cpu_hot=last_cpu && aura::overload(sensors.cpu(),options.cpu_threshold,
                cpu_hot&&cpu_threshold==options.cpu_threshold);
            gpu_hot=last_gpu && aura::overload(sensors.gpu(),options.gpu_threshold,
                gpu_hot&&gpu_threshold==options.gpu_threshold);
            cpu_threshold=options.cpu_threshold;
            gpu_threshold=options.gpu_threshold;
            poll_interval=options.resource_poll_interval_sec;
            next_resource_poll=now+std::chrono::seconds(poll_interval);
        }
        auto requests=options.enabled?plugin_glyphs(options.plugin_path):std::vector<Glyph>{};
        bool changed;
        {
            std::lock_guard lock(mutex_);
            changed=next!=power_||cpu_!=cpu_hot||gpu_!=gpu_hot;
            if(error_flash && options_.enabled && options_.errors) {
                flash_=Clock::now();
                flashes_=error_flash;
                changed=true;
            }
            cpu_=cpu_hot;
            gpu_=gpu_hot;
            if (options_.plugin_path==options.plugin_path && requests!=glyphs_) {
                changed=true;
                glyphs_=std::move(requests);
            }
            if (next.full&&!power_.full) charged_=Clock::now();
            power_=next;
        }
        if(changed) wake_ui(update_fd_);
        std::unique_lock lock(wait_mutex);
        wait.wait_for(lock,stop,std::chrono::seconds(1),[]{return false;});
    }
}
auto CoreAuraOverlay::Motion::sample(Clock::time_point now) const
    -> std::pair<std::array<float,4>,std::array<float,4>> {
    auto t=std::clamp(std::chrono::duration<float>(now-start).count()/.34f,0.f,1.f);
    t=t*t*(3.f-2.f*t);
    std::array<float,4> w{},a{};
    for(unsigned i=0;i<4;i++){w[i]=std::lerp(from[i],target[i],t);a[i]=std::lerp(alpha_from[i],alpha_target[i],t);}
    return {w,a};
}
void CoreAuraOverlay::Motion::apply(bool cpu,bool gpu,bool wear,Clock::time_point now) {
    const std::array<float,4> on={float(cpu),float(!cpu&&gpu),float(wear),float(cpu&&gpu)};
    auto w=on;
    const auto n=std::ranges::count(on,1.f);
    if(n)for(auto& x:w)x/=float(n);
    if(on==alpha_target) return;
    auto [old,alpha]=sample(now);
    from=old;alpha_from=alpha;target=w;alpha_target=on;start=now;
}
void CoreAuraOverlay::configure(CoreAuraOptions options) {
    if (!options.enabled || !options.notification) notices_.clear();
    if (!options.plugin_path.empty() && options.plugin_path.front()!='/') options.plugin_path.clear();
    std::lock_guard lock(mutex_);
    if (options_.plugin_path!=options.plugin_path || !options.enabled) glyphs_.clear();
    if (!options.enabled||!options.errors) flashes_=0;
    options_=std::move(options);
}

void CoreAuraOverlay::quiet(bool quiet) {
    quiet_=quiet;
    if(quiet)notices_.clear();
}
void CoreAuraOverlay::notice(const std::string& output,float center_y) {
    if(!options_.enabled || !options_.notification || quiet_ || output.empty() || !std::isfinite(center_y)) return;
    if(notices_.size()>=8 && !notices_.contains(output)) notices_.clear();
    notices_[output]={center_y,Clock::now()};
    wake_ui(update_fd_);
}
void CoreAuraOverlay::draw(vw::Ui& ui,const vw::Output& output,const std::vector<aura::EdgeInks>& inks,bool load_surface) {
    if (!options_.enabled) return;
    using namespace aura;
    const float w=output.width,h=output.height;
    if(w<80||h<80)return;
    Clock::time_point started,charged;
    Power power;
    int count;
    bool cpu,gpu,show_full;
    std::vector<Glyph> glyphs;
    {
        std::lock_guard lock(mutex_);
        started=flash_;charged=charged_;power=power_;count=options_.errors?flashes_:0;
        cpu=options_.cpu&&cpu_;gpu=options_.gpu&&gpu_;glyphs=glyphs_;
        power.bad &= options_.battery_health;
        show_full = power.full && options_.full_charge;
        power.saver &= options_.power_saver;
    }
    const auto now=Clock::now();
    const float radius=std::clamp(theme.mainRad+4.f,2.f,.3f*std::min(w,h));
    const auto ink=std::ranges::find_if(inks,[&](const auto& k){
        return k.layout.name==output.name && k.layout.width==output.width &&
               k.layout.height==output.height && k.layout.radius==radius;
    });
    const auto ink_available=ink!=inks.end();
    const float span=corner_span(w,h,radius);
    float pulse=0, mark_y=0,mark_h=0;
    if(!quiet_)if(auto it=notices_.find(output.name);it!=notices_.end()){
        const auto elapsed=std::chrono::duration<float>(now-it->second.start).count();
        if(elapsed>=.48f)notices_.erase(it);
        else {
            vw::request_animation_continuation();
            pulse=std::clamp(std::min(elapsed/.045f,(.48f-elapsed)/.14f),0.f,1.f);
            const float top=inset+radius+1.f;
            const float floor=h-inset-std::max(radius+1.f,show_full?span+gap:0.f);
            mark_h=std::clamp(floor-top,0.f,96.f);
            mark_y=std::clamp(it->second.center_y-mark_h*.5f,top,std::max(top,floor-mark_h));
        }
    }
    const bool reserved=pulse>.001f&&mark_h>.001f;
    const auto rect=[&](float x,float y,float a,float b,float radius,unsigned color,float alpha){
        if(a<=.001f||b<=.001f||alpha<=.001f)return;
        auto fill=vw::rgb(color);fill[3]=alpha;
        ui.rectangle({.width=a,.height=b,.radius=radius,.color=fill,.place={x,y}});
    };
    const auto vertical=[&](bool right,float y,float len,unsigned color,float alpha){
        rect(right?w-inset-stroke:inset,y,stroke,len,std::min(stroke*.5f,len*.5f),color,alpha);
    };
    const auto edge=[&](bool right,float y,float len,unsigned color,float alpha){
        if(!right||!reserved||y+len<=mark_y-gap||y>=mark_y+mark_h+gap){vertical(right,y,len,color,alpha);return;}
        vertical(right,y,std::min(y+len,mark_y-gap)-y,color,alpha);
        const auto lo=std::max(y,mark_y+mark_h+gap);
        vertical(right,lo,y+len-lo,color,alpha);
    };
    const auto ring=[&](float m,unsigned rgb,float opacity){
        if(opacity<=.001f || border_shader_.empty())return;
        auto c=vw::rgb(rgb);c[3]=opacity;
        const bool notch=reserved&&m<stroke;
        ui.rectangle({.width=w-2*m,.height=h-2*m,.radius=std::max(0.f,radius-(m-inset)),.color=c,
            .shader=border_shader_,.shader_params={0.f,stroke,notch?std::max(0.f,mark_y-gap-m)+1.f:0.f,mark_y+mark_h+gap-m},
            .place={m,m}});
    };
    const auto outer=flash_alpha(started,now,count,0);
    const auto inner=flash_alpha(started,now,count,.25f);
    const bool flashing=count && now-started<std::chrono::milliseconds(count*300+250);
    const float charge_elapsed=std::chrono::duration<float>(now-charged).count();
    const bool charge_flash=show_full&&charge_elapsed<.68f;
    if(!load_surface){
        if(flashing||charge_flash)vw::request_animation_continuation();
        if(options_.red_over_25&&power.percent>25&&!power.full&&outer<=.001f)
            ring(inset,ink_available?ink->battery_ring:red,.89f);
        if(charge_flash)ring(inset,ink_available?ink->charge_ring:green,std::sin(3.14159265f*charge_elapsed/.68f)*(1-outer));
        ring(inset,ink_available?ink->error_outer:error,outer);
        ring(inset+8,ink_available?ink->error_inner:error,inner);
        if(show_full&&!border_shader_.empty()){
            auto color=vw::rgb(ink_available?ink->charged:green);
            color[3]=std::clamp((charge_elapsed-.15f)/.27f,0.f,1.f);
            if(color[3]>.001f)ui.rectangle({.width=span,.height=span,.color=color,.shader=border_shader_,
                .shader_params={1.f,stroke,std::max(1.f,radius-2.f)},.place={w-span-inset,h-span-inset}});
        }
        if(power.saver)rect(w*.4f,h-inset-stroke,w*.2f,stroke,stroke*.5f,ink_available?ink->saver:orange,1.f);
    }
    if(motion_.size()>=8 && !motion_.contains(output.name)) {
        const auto attached=vw::outputs();
        std::erase_if(motion_,[&](const auto& entry){
            return std::ranges::none_of(attached,[&](const auto& out){return out.name==entry.first;});
        });
        if(motion_.size()>=8)return;
    }
    auto& motion=motion_[output.name];
    motion.apply(cpu,gpu,power.bad,now);
    const auto [weight,alpha]=motion.sample(now);
    const bool moving=now-motion.start<std::chrono::milliseconds(340);
    if(moving)vw::request_animation_continuation();
    const float band=(h-2*inset)*2/3, base=(h-band)/2;
    float total=0,room=band;
    std::array<float,4> gaps{};
    unsigned mask=0;
    int prev=-1;
    for(unsigned i=0;i<4;i++){
        if(motion.target[i]>0)mask|=1u<<i;
        if(weight[i]<.001f)continue;
        total+=weight[i];
        if(prev>=0)room-=gaps[i]=gap*std::min(alpha[i],alpha[prev]);
        prev=int(i);
    }
    float y=base;
    if(total>.001f)for(unsigned i=0;i<4;i++){
        if(weight[i]<.001f)continue;
        y+=gaps[i];const auto length=room*weight[i]/total;
        if(load_surface==(i!=2))for(unsigned right=0;right<2;right++){
            auto& color=motion.last_ink[i][right];
            if(motion.target[i]>0||!color){
                const auto picked=ink_available?ink->side[mask][i][right]:0;
                color=picked?picked:i==2?red:load;
            }
            edge(right,y,length,color,alpha[i]);
        }
        y+=length;
    }
    const bool rims=inner>.001f||outer>.001f||charge_flash||(options_.red_over_25&&power.percent>25&&!power.full);
    if(!rims && !glyphs.empty()) {
        const std::array<vw::Color,8> palette{theme.accent,theme.accent2,theme.font,
            theme.base05,theme.base09,theme.base10,theme.base12,theme.base15};
        const auto luminance=[](const vw::Color& c) {
            const auto linear=[](float v){return v<=.04045f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f);};
            return .2126f*linear(c[0])+.7152f*linear(c[1])+.0722f*linear(c[2]);
        };
        const float bg=luminance(theme.bg1);
        const float span_limit=std::min(std::min(w,h)*.23f,std::min(w,h)*.5f-gap);
        std::array<bool,8> seen{};
        const auto clear=[&](bool right,float a,float b) {
            return !right||!reserved||b<=mark_y-gap||a>=mark_y+mark_h+gap;
        };
        for(const auto& g:glyphs) {
            if((!g.output.empty()&&g.output!=output.name)||seen[g.zone])continue;
            seen[g.zone]=true;
            if(g.overlay==load_surface)continue;
            const auto color=palette[g.role];const float fg=luminance(color);
            if((std::max(fg,bg)+.05f)/(std::min(fg,bg)+.05f)<2.f)continue;
            const auto size=[&](float available) {
                const auto a=std::min(g.length,available);
                const auto d=std::min(g.thickness,a*.4f);
                return a>=8.f&&d>=2.f&&a>=2*d?std::pair{a,d}:std::pair{0.f,0.f};
            };
            const auto put=[&](float x,float y,float a,float b,float r) {
                ui.rectangle({.width=a,.height=b,.radius=r,.color=color,.place={x,y}});
            };
            if(g.zone==1 || g.zone==5) {
                const bool bottom=g.zone==5;
                if(bottom&&power.saver)continue;
                const auto [a,d]=size(w-2*(span_limit+gap));
                if(a>0)put((w-a)*.5f,bottom?h-inset-d:inset,a,d,d*.5f);
            } else if (g.zone==3 || g.zone==7) {
                if(total>.001f)continue;
                const bool right=g.zone==3;
                const auto [a,d]=size(h-2*(span_limit+gap));
                if(a>0&&clear(right,(h-a)*.5f,(h+a)*.5f))
                    put(right?w-inset-d:inset,(h-a)*.5f,d,a,d*.5f);
            } else if (!border_shader_.empty()) {
                const bool bottom=g.zone>=4,right=g.zone==2||g.zone==4;
                if(bottom&&right&&show_full)continue;
                float available=span_limit;
                if(total>.001f)available=std::min(available,base-gap);
                if(bottom&&power.saver)available=std::min(available,w*.4f-gap);
                if(right&&reserved)available=std::min(available,bottom?h-inset-(mark_y+mark_h+gap):mark_y-inset-gap);
                const auto [a,d]=size(available-radius);
                if(a<=0)continue;
                const float extent=a+radius;
                const float y=bottom?h-inset-extent:inset;
                if(!clear(right,y,y+extent))continue;
                const float kind=bottom?(right?1.f:2.f):(right?4.f:3.f);
                ui.rectangle({.width=extent,.height=extent,.color=color,.shader=border_shader_,
                    .shader_params={kind,d,std::max(1.f,radius-d*.5f)},.place={right?w-inset-extent:inset,y}});
            }
        }
    }
    if(!load_surface&&reserved)vertical(true,mark_y,mark_h,0xf5f7fc,pulse);
    if(ui.scene().rectangles.empty()){
        const bool animating=load_surface?(moving&&(cpu||gpu)):(flashing||charge_flash||moving||notices_.contains(output.name));
        if(!animating)return;
        ui.rectangle({.width=1,.height=1,.color=vw::rgba(0)});
    }
    ui.surface({.width=0,.height=0,.anchor=vw::anchor::top|vw::anchor::bottom|vw::anchor::left|vw::anchor::right,
        .layer=load_surface?vw::Layer::top:vw::Layer::overlay,.exclusive_zone=-1,
        .surface_namespace=load_surface?"JES-CoreAura-Load":"CoreAura",.output=output.name,
        .input_regions=std::vector<std::array<std::int32_t,4>>{}});
}
}
