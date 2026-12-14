#include "CoreAura/perimeter.hpp"
#include "wallpaper/wallpaper.hpp"
#include "jes_lib/spectralium_rc2.hpp"
#include "wallpaper/media_roots.hpp"
#include "wallpaper/video_theme.hpp"
#include "jes_lib/ui_state.hpp"
#include "jes_shader.hpp"
#include "jes_shader_manager.hpp"
#include "jes_components.hpp"
#include <cmath>
#include <toml++/toml.hpp>
#include <nlohmann/json.hpp>
#include <array>
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <iostream>
#include <poll.h>
#include <spawn.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/eventfd.h>
#include <unistd.h>

extern char** environ;

namespace JES {
namespace {
namespace fs = std::filesystem;
using Args = std::vector<std::string>;

fs::path home(const char* rel) {
    const char* dir = std::getenv("HOME");
    return dir && *dir ? fs::path(dir) / rel : fs::path{};
}
std::string expand(std::string path) {
    if (path.starts_with("~/")) return home(path.c_str() + 2).string();
    return path;
}
std::string lower(std::string value) {
    for (auto& ch : value) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return value;
}
bool file(const fs::path& path) {
    std::error_code error;
    return fs::is_regular_file(path, error);
}
bool extension(const fs::path& path, std::string_view kind) {
    const auto ext = lower(path.extension().string());
    if (kind == "image") return ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".webp";
    return wall_catalog::video_file(path);
}

// Same UTF-8 code point hash as the old Go picker.
std::string thumbnail(std::string_view path) {
    std::uint32_t hash = 5381;
    for (std::size_t i = 0; i < path.size();) {
        auto ch = static_cast<unsigned char>(path[i++]);
        unsigned code = ch, count = 0;
        if ((ch & 0xE0) == 0xC0) { code = ch & 31; count = 1; }
        else if ((ch & 0xF0) == 0xE0) { code = ch & 15; count = 2; }
        else if ((ch & 0xF8) == 0xF0) { code = ch & 7; count = 3; }
        while (count-- && i < path.size()) code = (code << 6) | (static_cast<unsigned char>(path[i++]) & 63);
        hash = hash * 33 + code;
    }
    char name[24];
    std::snprintf(name, sizeof(name), "thumb_%08x.jpg", unsigned(hash));
    return name;
}

class Child {
public:
    explicit Child(Args args, bool capture = false) {
        int fds[2]{-1,-1};
        if (capture && pipe2(fds, O_CLOEXEC) < 0) return;
        std::vector<char*> argv;
        for (auto& arg : args) argv.push_back(arg.data());
        argv.push_back(nullptr);
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
        if (capture) posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
        sigset_t empty;
        sigemptyset(&empty);
        posix_spawnattr_t attributes;
        posix_spawnattr_init(&attributes);
        posix_spawnattr_setsigmask(&attributes, &empty);
        posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGMASK);
        if (posix_spawnp(&pid_, argv[0], &actions, &attributes, argv.data(), environ)) pid_ = -1;
        posix_spawnattr_destroy(&attributes);
        posix_spawn_file_actions_destroy(&actions);
        if (capture) { close(fds[1]); fd = fds[0]; }
    }
    ~Child() {
        if (fd >= 0) close(fd);
        if (pid_ > 0) {
            kill(pid_, SIGKILL);
            while (waitpid(pid_, nullptr, 0) < 0 && errno == EINTR) {}
        }
    }
    Child(const Child&) = delete;
    Child& operator=(const Child&) = delete;
    bool wait(std::stop_token stop) {
        while (!stop.stop_requested() && pid_ > 0) {
            int status;
            const auto pid = waitpid(pid_, &status, WNOHANG);
            if (pid == pid_) {
                pid_ = -1;
                return WIFEXITED(status) && WEXITSTATUS(status) == 0;
            }
            if (pid < 0 && errno != EINTR) { pid_ = -1; return false; }
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        return false;
    }
    ssize_t read_some(void* buffer, std::size_t bytes, std::stop_token stop) const {
        if (pid_ <= 0 || fd < 0) return 0;
        while (!stop.stop_requested()) {
            pollfd ready{fd, POLLIN, 0};
            const int result = poll(&ready, 1, 50);
            if (result > 0) return read(fd, buffer, bytes);
            if (result < 0 && errno != EINTR) break;
        }
        return 0;
    }
    int fd = -1;
private:
    pid_t pid_ = -1;
};

bool run(Args args, std::stop_token stop) {
    if (stop.stop_requested()) return false;
    return Child(std::move(args)).wait(stop);
}

void replace_file(const fs::path& src, const fs::path& dst) {
    std::error_code error;
    fs::rename(src, dst, error);
    if (error) fs::remove(src, error);
}

bool still_frame(const std::string& path, const fs::path& output, bool preview,
                 std::stop_token stop, bool picker_job = false) {
    const auto pending = output.string() + (picker_job ? ".jes-picker-tmp.jpg" : ".jes-tmp.jpg");
    Args args{"ffmpeg", "-nostdin", "-v", "error", "-y", "-i", path, "-map", "0:v:0", "-frames:v", "1"};
    if (preview) args.insert(args.end(), {"-vf", picker_job ? "scale=320:320:force_original_aspect_ratio=decrease" : "scale=320:-1", "-threads", "1"});
    args.insert(args.end(), {"-q:v", preview ? "4" : "2", pending});
    const bool ready = run(std::move(args), stop);
    if (ready && !stop.stop_requested()) replace_file(pending, output);
    else { std::error_code error; fs::remove(pending, error); }
    return ready && file(output);
}
SpatialWallpaperLayout active_wallpaper_layout() {
    auto output = vw::current_output();
    for (const auto& candidate:vw::outputs()) if (candidate.x==0 && candidate.y==0) {output=candidate;break;}
    if (!output.width || !output.height) return {};
    const auto gap=theme.spacing, pad=theme.margins, font=theme.fontSize;
    // Stable reference footprint of About System, not popup animation coordinates.
    const float h=std::ceil(1.5f*font + 2*gap + 3 + 12*(font+gap) + 2*pad + 4);
    return {output.width,output.height,theme.panelHeight(),std::max(0.f,theme.wtw),
        std::min(float(output.width),1100.f),std::min(float(output.height)/2,h),theme.barOnTop};
}
// Copy output geometry on the UI thread; the worker never queries the compositor.
std::vector<aura::OutputLayout> coreaura_layouts() {
    std::vector<aura::OutputLayout> list;
    for (const auto& o : vw::outputs()) {
        if (list.size()==8) break;
        if (o.name.empty() || o.width<80 || o.height<80) continue;
        list.push_back({o.name,o.width,o.height,std::clamp(theme.mainRad+4.f,2.f,.3f*std::min(o.width,o.height))});
    }
    std::ranges::sort(list,{},&aura::OutputLayout::name);
    return list;
}
std::vector<aura::EdgeInks> coreaura_inks(
    const fs::path& sample, const std::vector<aura::OutputLayout>& outputs, std::stop_token stop) {
    using namespace perimeter;
    constexpr int side=640;
    if (outputs.empty() || !file(sample) || stop.stop_requested()) return {};
    // Exactly one bounded transient RGB surface, reused for all output crops; never published/retained.
    // Probe the decoded sample dimensions from the single PPM frame, not from metadata/filename.
    Child pixels({"ffmpeg","-nostdin","-v","error","-i",sample.string(),"-map","0:v:0",
        "-vf","scale=640:640:force_original_aspect_ratio=decrease:flags=area",
        "-frames:v","1","-pix_fmt","rgb24","-threads:v","1","-c:v","ppm","-f","image2pipe","-"},true);
    std::vector<std::uint8_t> rgb(side*side*3+128);
    size_t read=0;
    while (read<rgb.size()) {
        const auto n=pixels.read_some(rgb.data()+read,rgb.size()-read,stop);
        if(n<=0) break;
        read+=static_cast<size_t>(n);
    }
    if (!pixels.wait(stop) || stop.stop_requested() || read<12 || read==rgb.size()) return {};
    const auto* start=reinterpret_cast<const char*>(rgb.data());
    const std::string_view header(start,std::min(read,size_t(128)));
    if (!header.starts_with("P6\n")) return {};
    const auto line=header.find('\n',3);
    if (line==std::string_view::npos || header.substr(line+1,4)!="255\n") return {};
    std::istringstream dims(std::string(header.substr(3,line-3)));
    Raster raster;
    if (!(dims>>raster.w>>raster.h) || raster.w<1 || raster.h<1 || raster.w>side || raster.h>side) return {};
    const size_t offset=line+5;
    if (read!=offset+size_t(raster.w)*raster.h*3) return {};
    raster.luma.reserve(size_t(raster.w)*raster.h);
    for (size_t n=offset;n<read;n+=3) raster.luma.push_back(lum({rgb[n],rgb[n+1],rgb[n+2]}));
    std::vector<aura::EdgeInks> colors;
    using K=perimeter::Kind;
    for (const auto& o : outputs) {
        if(stop.stop_requested()) return {};
        const float w=o.width,h=o.height,r=o.radius,m=aura::inset;
        auto& next=colors.emplace_back();
        next.layout=o;
        auto ink=[&](const std::vector<XY>& p,K kind,unsigned fallback) {
            return stop.stop_requested()?fallback:choose(raster,w,h,p,kind,fallback).color;
        };
        auto perimeter=rounded_ring(w,h,m,r);
        next.battery_ring=ink(perimeter,K::Health,aura::red);
        next.charge_ring=ink(perimeter,K::Charge,aura::green);
        next.error_outer=ink(perimeter,K::Error,aura::error);
        next.error_inner=ink(rounded_ring(w,h,m+8,std::max(0.f,r-8)),K::Error,aura::error);
        next.charged=ink(bottom_right(w,h,m,r,aura::corner_span(w,h,r)),K::Charge,aura::green);
        next.saver=ink(trace({horizontal(h,true,m,w*.4f,w*.2f)}),K::Saver,aura::orange);
        const float band=(h-2*m)*2/3, base=(h-band)/2;
        for (const unsigned mask : {1u,2u,4u,5u,6u,9u,13u}) {
            unsigned count=0, order=0;
            for (unsigned i=0;i<4;i++) if (mask & (1u<<i)) ++count;
            const auto length=(band-aura::gap*(count-1))/count;
            for (unsigned i=0;i<4;i++) if (mask & (1u<<i)) {
                const auto top=base+order++*(length+aura::gap);
                for (unsigned right=0;right<2;right++)
                    next.side[mask][i][right]=ink(trace({vertical(w,right,m,top,length)}),
                        i==2?K::Health:K::Load,i==2?aura::red:aura::load);
            }
        }
    }
    return colors;
}
WallAppearance analyze_native(const fs::path& sample, bool vibrant, bool static_image, std::stop_token stop,
                              SpatialWallpaperLayout layout={}, bool video_image=false) {
    WallAppearance result;
    result.native_vibrant = vibrant;
    if(static_image) result.native_source=sample.string();
    result.native_seed = ::spectralium::Seed{}; // neutral fallback for shaders or a missing frame
    if (!file(sample) || stop.stop_requested()) return result;
    auto read_pixels=[&](std::span<uint8_t> rgb,int side,const std::string& prefix=""){
        const auto d=std::to_string(side);
        Child pixels({"ffmpeg","-nostdin","-v","error","-i",sample.string(),"-map","0:v:0",
                      "-vf",prefix+"scale="+d+":"+d+":flags=area","-frames:v","1","-pix_fmt","rgb24",
                      "-threads:v","1","-f","rawvideo","-"},true);
        size_t read=0;
        while(read<rgb.size()){
            const auto n=pixels.read_some(rgb.data()+read,rgb.size()-read,stop);
            if(n<=0) break;
            read+=static_cast<size_t>(n);
        }
        return read==rgb.size() && pixels.wait(stop) && !stop.stop_requested();
    };
    std::array<uint8_t,96*96*3> rgb{};
    if(!read_pixels(rgb,96)) return result;
    double luma=0.;
    for(size_t i=0;i<rgb.size();i+=3)
        luma+=.2126*rgb[i]+.7152*rgb[i+1]+.0722*rgb[i+2];
    result.lightness=static_cast<float>(luma/(255.*96*96));
    namespace sp=::spectralium;
    const auto render_rc3 = [&](std::span<const uint8_t> view,const sp::rc2::Sample& c) {
        const double w=layout.width,h=layout.height;
        const double bar=std::clamp(double(layout.bar)/h,0.,.20),inset=std::clamp(layout.inset/h,0.,.08);
        const double jh=std::clamp(layout.supporting_h/h,0.,.45);
        const std::array zones{
            sp::v09::Zone{{0,layout.top?0.:1.-bar,1,bar},sp::v09::Tier::permanent},
            sp::v09::Zone{{std::clamp(layout.inset/w,0.,.08),1.-(layout.top?0.:bar)-jh-inset,
                          std::clamp(layout.supporting_w/w,0.,1.),jh},sp::v09::Tier::supporting}
        };
        sp::rc2::SpatialVote vote;
        const auto dark=sp::rc2::render(view,c,false,vibrant,0,zones,&vote);
        const auto light=sp::rc2::render(view,c,true,vibrant,0,zones);
        result.rc2_vote=vote.tier;
        result.rc2_auto=std::array{dark,light};
    };
    const auto keep_btime_view = [&](const auto& visible) {
        result.btime_view.assign(visible.begin(),visible.end());
        result.btime_output_w=layout.width;
        result.btime_output_h=layout.height;
    };
    if (video_image) {
        const auto evaluated=video_theme::inspect(rgb,video_theme::aspect(layout.width,layout.height),read_pixels);
        if(evaluated.visible_ready) keep_btime_view(evaluated.visible);
        result.native_seed=evaluated.seed;
        result.rc2_flag=evaluated.flag();
        if (evaluated.has_special() && !stop.stop_requested()) render_rc3(evaluated.visible,evaluated.special);
        return result;
    }
    result.native_seed=::spectralium::analyze(rgb);
    if(static_image && !result.native_seed->sparse_accent){
        result.native_pair=::spectralium::v07::examine(rgb);
        if(result.native_pair.split)
            result.native_dark_field=::spectralium::v07::dark_field(rgb,result.native_pair);
    }
    // Fit once in the static wallpaper worker, not again per profile on the UI thread.
    if(static_image && !stop.stop_requested() && !result.native_seed->sparse_accent &&
       (!result.native_pair.split || result.native_pair.balanced)){
        result.native_duo_fit=::spectralium::candidate::fit_balanced(rgb);
    }
    const bool unresolved=result.native_seed->chroma==0. && ::spectralium::needs_fine_subject(rgb);
    if(!stop.stop_requested() && (unresolved || (static_image && result.native_seed->sparse_accent))){
        constexpr int fine_size=384;
        std::vector<uint8_t> fine(fine_size*fine_size*3);
        if(read_pixels(fine,fine_size)){
            if(unresolved){
                const auto seed=::spectralium::fine_subject(fine,fine_size);
                if(seed.sparse_accent) result.native_seed=seed;
            }
            if(static_image && result.native_seed->sparse_accent)
                result.native_second=::spectralium::v07::alternate_spot(fine,*result.native_seed);
        }
    }
    if (static_image && layout.width && layout.height && !stop.stop_requested()) {
        // Match center-cover in the renderer before normalization to 96×96.
        const auto aspect=std::to_string(layout.width)+"/"+std::to_string(layout.height);
        const std::string visible="crop=w='min(iw,ih*("+aspect+"))':h='min(ih,iw/("+aspect+"))':exact=1,";
        std::array<uint8_t,96*96*3> view{};
        if (read_pixels(view,96,visible)) {
            keep_btime_view(view);
            std::vector<uint8_t> fine;
            const auto view_seed=::spectralium::analyze(view);
            if (view_seed.sparse_accent || (view_seed.chroma==0 && ::spectralium::needs_fine_subject(view))) {
                fine.resize(384*384*3);
                if (!read_pixels(fine,384,visible)) fine.clear();
            }
            namespace sp=::spectralium;
            const auto c=sp::rc2::inspect(view,fine);
            result.rc2_flag=sp::rc2::flag(c.kind);
            if (!stop.stop_requested() && !result.native_seed->sparse_accent &&
                (c.kind==sp::rc2::Kind::duo || c.kind==sp::rc2::Kind::muted_duo || c.kind==sp::rc2::Kind::foggy_mono)) {
                render_rc3(view,c);
            } else if(result.native_seed->sparse_accent) result.rc2_flag="mono_accent";
        }
    }
    return result;
}
WallAppearance analyze_wallpaper(const fs::path& sample, const fs::path& config,
                                 const std::string& scheme, std::stop_token stop) {
    WallAppearance result;
    Child pixels({"ffmpeg", "-nostdin", "-v", "error", "-i", sample.string(),
                  "-vf", "scale=32:18", "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"}, true);
    std::array<unsigned char, 32 * 18 * 3> buffer{};
    std::size_t offset = 0;
    while (offset < buffer.size()) {
        const auto n = pixels.read_some(buffer.data() + offset, buffer.size() - offset, stop);
        if (n <= 0) break;
        offset += static_cast<std::size_t>(n);
    }
    if (offset == buffer.size() && pixels.wait(stop)) {
        float total = 0;
        for (std::size_t i = 0; i < buffer.size(); i += 3)
            total += .2126f * buffer[i] + .7152f * buffer[i + 1] + .0722f * buffer[i + 2];
        result.lightness = total / (255.f * 32 * 18);
    }
    if (stop.stop_requested()) return result;
    Args args{"matugen", "image", sample.string(), "--dry-run", "-m", "light", "-t",
              scheme, "--source-color-index", "0", "-j", "hex"};
    if (file(config)) args.insert(args.end(), {"-c", config.string()});
    Child process(std::move(args), true);
    std::string output;
    char chunk[4096];
    for (;;) {
        const auto n = process.read_some(chunk, sizeof(chunk), stop);
        if (n <= 0) break;
        if (output.size() + n > 1024 * 1024) return result;
        output.append(chunk, n);
    }
    if (!process.wait(stop)) return result;
    const auto json = nlohmann::json::parse(output, nullptr, false);
    const auto read = [&](const char* role) -> std::optional<vw::Color> {
        try {
            const auto v = json.at("colors").at(role).at("light").at("color").get<std::string>();
            if (v.size() == 7 && v[0] == '#' && v.find_first_not_of("0123456789abcdefABCDEF", 1) == v.npos)
                return Theme::from_hex(v);
        } catch (const nlohmann::json::exception&) {}
        return {};
    };
    result.bright = read("surface_bright");
    result.dim = read("surface_dim");
    result.primary = read("primary");
    result.primary_container = read("primary_container");
    result.on_surface = read("on_surface");
    result.on_surface_variant = read("on_surface_variant");
    result.on_primary = read("on_primary");
    result.on_primary_container = read("on_primary_container");
    result.secondary = read("secondary");
    return result;
}

void draw_video(vw::Ui& ui, const vw::Bitmap& bitmap, float width, float height) {
    // Use the raster directly. Older vw builds invalidate a bitmap-fit cache
    // iterator when a new frame is inserted. The GPU can scale the same frame
    // to each output without going through that cache.
    const float scale = std::max(width / bitmap.width, height / bitmap.height);
    auto& scene = ui.scene();
    vw::Rectangle carrier{
        .x = (width - bitmap.width * scale) * 0.5f,
        .y = (height - bitmap.height * scale) * 0.5f,
        .width = bitmap.width * scale, .height = bitmap.height * scale,
        .color = {1, 1, 1, 1}, .clip = {0, 0, width, height},
        .visible = false
    };
    const auto index = scene.rectangles.size();
    scene.add(carrier);
    scene.rasters.push_back({.carrier = index, .width = bitmap.width, .height = bitmap.height,
                             .rgba = bitmap.rgba, .use_tint = false});
}

}

Wallpaper::Wallpaper()
    : settings_(home(".config/JES/wallpaper.toml")), cache_(home(".cache/JES/walls")),
      previews_(home(".cache/JES/wall_prevs")), matugen_(home(".local/JES/matugen/config.toml")) {
    picker_fd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (const auto path=UiState::location(); !path.empty())
        theme_index_file_=path.parent_path()/"wallpaper-themes.json";
}
Wallpaper::~Wallpaper() { stop(); if (picker_fd_ >= 0) ::close(picker_fd_); }

void Wallpaper::set_shader_path(fs::path path) { bundled_ = std::move(path); load(); }
void Wallpaper::close() {
    open = false;
    cards_.clear(); parameter.clear(); grid_focus_=false;
    clear_video_preview();
    theme_menu_ = false;
    query.clear();
    applied_query_.clear();
    vw::reset_text_field("jes.wallpaper.search");
    picker_release_ = Clock::now() + std::chrono::milliseconds(400) +
        std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(.25 * std::max(0.f, float(theme.animations))));
    std::lock_guard lock(picker_mutex_);
    picker_closed_ = true;
    job_stop_.request_stop();
}
void Wallpaper::toggle() {
    if (open) { close(); return; }
    open = true;
    picker_release_ = {};
    { std::lock_guard lock(picker_mutex_); picker_closed_ = false; }
    picker_cv_.notify_one();
    reset_scroll();
    load();
    reload_catalog();
    list();
}
void Wallpaper::select_tab(const std::string& value) {
    if (value != "image" && value != "video" && (value != "shader" || lock_picker_)) return;
    if (tab != value) {
        cards_.clear();
        clear_video_preview();
        reset_scroll();
        reset_picker();
        theme_menu_ = false;
    }
    tab = value;
    list();
}
void Wallpaper::reset_scroll() {
    scroll_target_ = 0;
    scroll_dragging_ = false;
    scroll_reset_ = true;
    last_picker_offset_ = 0;
    picker_forward_ = true;
}

WallpaperViewport Wallpaper::viewport(float height, float stride, float row_gap) {
    WallpaperViewport result;
    card_view_height_=height; card_stride_=stride; card_gap_=row_gap;
    if (height <= 0 || stride <= 0) return result;
    const float content = rows.empty() ? 0.f : rows.size() * stride - row_gap;
    result.maximum = std::max(0.f, content - height);
    scroll_target_ = std::clamp(scroll_target_, 0.f, result.maximum);
    const double duration = scroll_reset_ || scroll_dragging_ ? 0. : .19 * theme.animations;
    result.offset = std::clamp(static_cast<float>(vw::animate("jes.wallpaper.scroll", scroll_target_,
        {.duration = duration, .easing = vw::Easing::out_cubic})), 0.f, result.maximum);
    scroll_reset_ = false;

    const auto first = static_cast<std::size_t>(result.offset / stride);
    const auto end = std::min(rows.size(), static_cast<std::size_t>(std::ceil((result.offset + height) / stride)));
    for (auto index = first; index < end; ++index) result.indices.push_back(index);
    if (result.maximum > 0) {
        result.thumb_height = std::min(height, std::max(24.f, height * height / content));
        result.thumb_y = (height - result.thumb_height) * result.offset / result.maximum;
    }
    return result;
}

bool Wallpaper::card_chosen(std::size_t row, std::size_t column) const {
    return cards_.index==row*card_columns()+column;
}

std::optional<WallEntry> Wallpaper::chosen_card() const {
    if (!cards_.index) return {};
    const auto row=*cards_.index/card_columns(), col=*cards_.index%card_columns();
    if (row>=rows.size() || col>=rows[row].size()) return {};
    return rows[row][col];
}

bool Wallpaper::card_click(std::size_t row, std::size_t column) {
    if (row>=rows.size() || column>=rows[row].size()) return false;
    grid_focus_=true;
    return cards_.click(row*card_columns()+column,card_count());
}

void Wallpaper::move_card(int dx, int dy) {
    cards_.move(dx,dy,card_columns(),card_count());
    if (!cards_.index || card_stride_<=0) return;
    const float top=(*cards_.index/card_columns())*card_stride_;
    const float bottom=top+card_stride_-card_gap_;
    if (top<scroll_target_) scroll_target_=top;
    else if (bottom>scroll_target_+card_view_height_) scroll_target_=bottom-card_view_height_;
}

void Wallpaper::prepare_parameters(bool scan_visible) {
    parameter_options_={"media"};
    if (!lock_picker_) {
        parameter_options_.insert(parameter_options_.end(),{"engine","style","theme"});
        if (has_accent_choice()) parameter_options_.push_back("hue");
        if (tab=="image" && catalog_ready()) parameter_options_.push_back("catalog");
        if (library_ready()) parameter_options_.push_back("collection");
        if (scan_visible) parameter_options_.push_back("scan");
    }
    if (std::ranges::find(parameter_options_,parameter)==parameter_options_.end()) parameter.clear();
}

void Wallpaper::cycle_parameter(int delta) {
    if (parameter_options_.empty()) return;
    const auto it=std::ranges::find(parameter_options_,parameter);
    const int count=static_cast<int>(parameter_options_.size());
    const int index=it==parameter_options_.end() ? (delta<0?count-1:0) :
        (static_cast<int>(it-parameter_options_.begin())+delta+count)%count;
    parameter=parameter_options_[index];
}

void Wallpaper::cycle_media(int delta) {
    constexpr std::array tabs{"image","video","shader"};
    const int count=lock_picker_?2:3;
    const int index=tab=="video"?1:tab=="shader"&&!lock_picker_?2:0;
    select_tab(tabs[(index+delta+count)%count]);
}

void Wallpaper::clear_video_preview() { set_video_preview({}); }

void Wallpaper::sync_video_preview(const WallpaperViewport& view,float width,float height) {
    VideoPreviewTarget target;
    if (open && tab=="video" && !theme_menu_ && width>0 && height>0) {
        const auto wanted=chosen_card().value_or(WallEntry{}).path;
        if (!wanted.empty()) for (const auto i : view.indices) {
            if (i>=rows.size()) continue;
            for (const auto& entry : rows[i])
                if (entry.kind=="video" && entry.path==wanted) {
                    const float scale=std::min(1.f,384.f/std::max(width,height));
                    const auto even=[](float v) { return std::max(2u,2u*static_cast<unsigned>(std::lround(v*.5f))); };
                    target={wanted,even(width*scale),even(height*scale)};
                }
        }
    }
    set_video_preview(std::move(target));
}

void Wallpaper::set_video_preview(VideoPreviewTarget target) {
    {
        std::lock_guard lock(hover_mutex_);
        if (target==hover_target_) return;
        hover_cancel_.request_stop();
        hover_cancel_=std::stop_source{};
        hover_target_=std::move(target);
        hover_frame_={};
        ++hover_generation_;
        if (!hover_target_.path.empty() && !hover_worker_.joinable())
            hover_worker_=std::jthread([this](std::stop_token stop){hover_loop(stop);});
    }
    hover_cv_.notify_all();
}

void Wallpaper::hover_loop(std::stop_token stop) {
    std::uint64_t seen=0;
    while (!stop.stop_requested()) {
        VideoPreviewTarget target;
        std::stop_token cancel;
        {
            std::unique_lock lock(hover_mutex_);
            if (!hover_cv_.wait(lock,stop,[&]{return seen!=hover_generation_;})) return;
            seen=hover_generation_;
            if (hover_target_.path.empty()) continue;
            if (hover_cv_.wait_for(lock,stop,std::chrono::seconds(3),[&]{return seen!=hover_generation_;})) continue;
            if (stop.stop_requested()) return;
            target=hover_target_; cancel=hover_cancel_.get_token();
        }
        const auto width=target.width,height=target.height;
        const auto size=std::to_string(width)+":"+std::to_string(height);
        const auto filter="fps=12,scale="+size+
            ":force_original_aspect_ratio=increase:force_divisible_by=2:reset_sar=1:flags=area,crop="+size;
        // Real-time input and a low frame rate keep card previews inexpensive.
        Child decoder({"ffmpeg","-nostdin","-v","error","-re","-stream_loop","-1","-threads","1",
                       "-i",target.path,"-map","0:v:0","-an","-sn","-filter_threads","1","-vf",filter,
                       "-threads","1","-pix_fmt","rgba","-f","rawvideo","pipe:1"},true);
        while (!stop.stop_requested() && !cancel.stop_requested()) {
            auto pixels=std::make_shared<std::vector<std::uint32_t>>(width*height);
            auto* next=reinterpret_cast<char*>(pixels->data());
            std::size_t left=pixels->size()*sizeof(std::uint32_t);
            while (left) {
                const auto n=decoder.read_some(next,left,cancel);
                if (n<=0) break;
                left-=n; next+=n;
            }
            if (left) break;
            {
                std::lock_guard lock(hover_mutex_);
                if (seen!=hover_generation_) break;
                hover_frame_={width,height,std::move(pixels)};
            }
            const std::uint64_t one=1;
            if (picker_fd_>=0) (void)::write(picker_fd_,&one,sizeof(one));
        }
    }
}

void Wallpaper::reset_picker() {
    std::lock_guard lock(picker_mutex_);
    wanted_.clear();
    ready_.clear();
    job_stop_.request_stop();
}

void Wallpaper::release_picker() {
    if (open || picker_release_ == Clock::time_point{} || Clock::now() < picker_release_) return;
    picker_release_ = {};
    {
        std::lock_guard lock(picker_mutex_);
        const bool audit = std::getenv("JES_TEST_PICKER_STATS") != nullptr;
        std::size_t charge = 0;
        if (audit) for (const auto& [_, result] : ready_) {
            if (result.bitmap.rgba) charge += result.bitmap.rgba->capacity() * sizeof(std::uint32_t);
            if (result.bitmap.rgba16) charge += result.bitmap.rgba16->capacity() * sizeof(std::uint64_t);
        }
        wanted_.clear();
        ready_.clear();
        if (audit) std::cerr << "[picker] released preview pixel bytes=" << charge
                            << " retained items=" << ready_.size() << '\n';
    }
    // Metadata remains independent of previews; drop the two duplicated views.
    std::vector<std::vector<WallEntry>>{}.swap(rows);
    std::vector<WallEntry>{}.swap(entries_);
}

void Wallpaper::prepare_picker(const WallpaperViewport& view, float width, float height) {
    sync_video_preview(view,width,height);
    if (!open) return;
    if (tab == "shader" || view.indices.empty() || width < 1 || height < 1) { reset_picker(); return; }
    if (view.offset > last_picker_offset_ + .5f) picker_forward_ = true;
    if (view.offset < last_picker_offset_ - .5f) picker_forward_ = false;
    last_picker_offset_ = view.offset;
    const int w = std::clamp(int(width), 1, 320), h = std::clamp(int(height), 1, 320);
    std::vector<PreviewJob> next;
    const auto add = [&](std::size_t i) {
        if (i >= rows.size()) return;
        for (const auto& item : rows[i]) {
            if (next.size() >= 48) return;
            next.push_back({item.path, (previews_ / thumbnail(item.path)).string(), w, h});
        }
    };
    for (const auto row : view.indices) add(row);
    const auto first = view.indices.front(), last = view.indices.back();
    if (picker_forward_) {
        for (std::size_t i = 1; i <= 3; ++i) add(last + i);
        if (first) add(first - 1);
    } else {
        for (std::size_t i = 1; i <= 3 && i <= first; ++i) add(first - i);
        add(last + 1);
    }
    {
        std::lock_guard lock(picker_mutex_);
        if (next != wanted_) {
            std::erase_if(ready_, [&](const auto& entry) {
                return std::ranges::none_of(next, [&](const PreviewJob& j) {
                    return j.path == entry.first && std::ranges::find(wanted_, j) != wanted_.end();
                });
            });
            if (working_ && std::ranges::find(next, *working_) == next.end()) job_stop_.request_stop();
            wanted_ = std::move(next);
            picker_cv_.notify_one();
        }
    }
    if (!picker_worker_.joinable())
        picker_worker_ = std::jthread([this](std::stop_token stop) { picker_loop(stop); });
}

PickerPreview Wallpaper::picker_image(const std::string& path) {
    {
        std::lock_guard lock(hover_mutex_);
        if (path==hover_target_.path && !hover_frame_.empty()) return {hover_frame_,1.f,true};
    }
    std::lock_guard lock(picker_mutex_);
    const auto it = ready_.find(path);
    if (it == ready_.end() || it->second.bitmap.empty()) return {};
    const double duration = .14 * std::max(0.f, float(theme.animations));
    const auto age = std::chrono::duration<double>(Clock::now() - it->second.ready).count();
    // One animation key, not one retained animation per wallpaper.
    if (duration > 0 && age < duration)
        vw::animate("jes.wallpaper.preview-pulse", double(picker_serial_), {.duration = duration, .initial = double(picker_serial_ - 1)});
    const float t = duration > 0 ? float(std::clamp(age / duration, 0.0, 1.0)) : 1.f;
    return {it->second.bitmap, t*t*(3-2*t), true};
}

void Wallpaper::picker_loop(std::stop_token stop) {
    while (!stop.stop_requested()) {
        PreviewJob job;
        std::stop_token cancel;
        {
            std::unique_lock lock(picker_mutex_);
            const auto first_pending = [&] {
                return std::ranges::find_if(wanted_, [&](const PreviewJob& j) { return !ready_.contains(j.path); });
            };
            if (!picker_cv_.wait(lock, stop, [&]{ return !picker_closed_ && first_pending() != wanted_.end(); })) break;
            job = *first_pending();
            working_ = job;
            job_stop_ = std::stop_source{};
            cancel = job_stop_.get_token();
        }
        vw::Bitmap bitmap;
        try {
            std::error_code ec;
            if (!file(job.thumbnail)) {
                fs::create_directories(fs::path(job.thumbnail).parent_path(), ec);
                if (!ec) still_frame(job.path, job.thumbnail, true, cancel, true);
            }
            if (!cancel.stop_requested() && fs::file_size(job.thumbnail, ec) <= 2 * 1024 * 1024 && !ec)
                bitmap = vw::load_preview_bitmap(job.thumbnail, job.w, job.h);
        } catch (const std::exception&) {
            // Unreadable/corrupt media retain their labeled placeholder.
        }
        {
            std::lock_guard lock(picker_mutex_);
            working_.reset();
            if (picker_closed_ || cancel.stop_requested() || stop.stop_requested() ||
                std::ranges::find(wanted_, job) == wanted_.end()) continue;
            const bool rendered = !bitmap.empty();
            ready_.insert_or_assign(job.path, PreviewResult{std::move(bitmap), Clock::now()});
            if (rendered && picker_fd_ >= 0) {
                ++picker_serial_;
                const std::uint64_t one = 1;
                (void)write(picker_fd_, &one, sizeof one);
            }
        }
    }
}

void Wallpaper::scroll(double delta, float maximum) {
    scroll_target_ = std::clamp(scroll_target_ + static_cast<float>(delta) * 1.65f, 0.f, maximum);
}

void Wallpaper::begin_scroll_drag(float offset) {
    scroll_drag_origin_ = scroll_target_ = offset;
    scroll_dragging_ = true;
}

void Wallpaper::begin_track_drag(double pointer_y, float thumb_y, float thumb_height, float track_length,
                                 float maximum, float offset) {
    const auto travel=track_length-thumb_height;
    if (travel<=0 || maximum<=0) return;
    if(pointer_y>=thumb_y && pointer_y<=thumb_y+thumb_height)
        begin_scroll_drag(offset);
    else begin_scroll_drag(std::clamp(float(pointer_y)-thumb_height*.5f,0.f,travel)*maximum/travel);
}
void Wallpaper::drag_scroll(double dy, float maximum, float travel) {
    if (scroll_dragging_ && travel > 0)
        scroll_target_ = std::clamp(scroll_drag_origin_ + static_cast<float>(dy) * maximum / travel, 0.f, maximum);
}

void Wallpaper::end_scroll_drag() { scroll_dragging_ = false; }

void Wallpaper::open_lock_picker(std::string path, std::string kind) {
    if (lock_picker_) return;
    if (open) close();
    desktop_picker_tab_ = tab;
    desktop_anime_scope_ = anime_scope_;
    desktop_prefer_catalog_ = prefer_catalog_;
    lock_picker_ = true;
    lock_picker_path_ = std::move(path);
    lock_picker_kind_ = std::move(kind);
    // Lockscreen selection has a separate transient view; don't carry over a
    // desktop Anime search or update its persisted collection preference.
    anime_scope_ = false;
    prefer_catalog_ = true;
    tab = lock_picker_kind_ == "video" ? "video" : "image";
    reset_picker();
    toggle();
}
void Wallpaper::close_lock_picker() {
    if (!lock_picker_) return;
    close();
    lock_picker_ = false;
    tab = std::move(desktop_picker_tab_);
    anime_scope_ = desktop_anime_scope_;
    prefer_catalog_ = desktop_prefer_catalog_;
    lock_picker_path_.clear();
    lock_picker_kind_.clear();
    theme_query_ = false;
}
void Wallpaper::reload_catalog() {
    auto replacement = wall_catalog::load(catalog_file_, catalog_root_);
    if (replacement.ready) {
        known_public_.clear();
        for(const auto& [path,meta]: replacement.entries) known_public_.insert(path);
        loaded_catalog_visibility_=true;
    } else {
        replacement.private_paths = catalog_.private_paths;
        replacement.anime_entries = std::move(catalog_.anime_entries);
        replacement.themes = wall_catalog::load_themes(theme_index_file_);
        replacement.video_themes = wall_catalog::load_themes(theme_index_file_,true);
        replacement.video_entries = wall_catalog::load_video_entries(theme_index_file_);
        if(!loaded_catalog_visibility_) known_public_=wall_catalog::load_public(catalog_public_file_,catalog_root_);
    }
    if(!video_catalog_file_.empty()) wall_catalog::load_video_catalog(replacement,video_catalog_file_);
    catalog_ = std::move(replacement);
}
void Wallpaper::toggle_catalog() {
    if (tab!="image" || !catalog_.ready) return;
    prefer_catalog_=!prefer_catalog_;
    reset_picker();
    theme_menu_=false;
    reset_scroll();
    filter_entries();
}
void Wallpaper::select_collection(bool anime) {
    if (!library_ready() || anime_mode()==anime) return;
    (tab=="video" ? video_anime_scope_ : anime_scope_)=anime;
    reset_picker();
    reset_scroll();
    // Keep the text field (including caret and selection) and the committed search.
    filter_entries();
}
void Wallpaper::select_theme(std::string value) {
    if (!theme_index_ready() || !wall_catalog::valid_theme(value)) return;
    vw::reset_text_field("jes.wallpaper.search");
    search(value=="mono_accent" ? "/th mono +" : value=="foggy_mono" ? "/th foggy" : "/th " + value);
}
std::string Wallpaper::scan_label() const {
    return theme_status_ == 1 ? "Testing…" : (tab=="image" && catalog_.ready) || theme_index_ready() ? "Test themes" : "Build theme index";
}
std::string Wallpaper::scan_status() const {
    if (theme_status_==1) return "Testing themes in the background…";
    if (theme_status_==2) return "Themes indexed · /th";
    if (theme_status_==3) return "Theme scan failed";
    return "";
}
std::string Wallpaper::search_hint() const {
    if (tab=="shader") return "Search…";
    std::string hint="Search  ·  /d folders";
    if (catalog_mode() || (tab=="video" && (catalog_.video_guarded || !catalog_.video_entries.empty()))) hint+="  ·  /t tags  ·  /a description";
    if (theme_index_ready()) hint+="  ·  /th theme";
    return hint;
}
void Wallpaper::scan_themes() {
    if (!can_scan_themes() || theme_status_==1) return;
    std::error_code ec;
    const auto tool=fs::read_symlink("/proc/self/exe",ec).parent_path()/"jes-theme-index";
    const auto layout=active_wallpaper_layout();
    theme_status_=3;
    if (ec || !file(tool) || !layout.width || !layout.height) return;
    const auto w=std::to_string(layout.width), h=std::to_string(layout.height);
    Args args{tool.string()};
    if (tab=="video") {
        const auto& index = catalog_.ready ? catalog_file_ : theme_index_file_;
        if (index.empty()) return;
        args.insert(args.end(), {"--video-index",index.string(),w,h});
        for (const auto& dir : videos_)
            if (const auto path=wall_media::normalize(dir); !path.empty())
                args.insert(args.end(), {"--video",path.string()});
        for (const auto& dir : images_)
            if (const auto path=wall_media::normalize(dir); !path.empty())
                args.insert(args.end(), {"--exclude",path.string()});
    } else if (catalog_.ready && !catalog_file_.empty() && catalog_root_.is_absolute())
        args.insert(args.end(), {catalog_file_.string(),catalog_root_.string(),w,h});
    else {
        if(theme_index_file_.empty()) return;
        args.insert(args.end(), {"--bootstrap",theme_index_file_.string(),w,h});
        for(const auto& dir:images_) {
            if(const auto path=wall_media::normalize(dir); !path.empty())
                args.insert(args.end(), {"--image",path.string()});
        }
        for(const auto& dir:videos_) {
            if(const auto path=wall_media::normalize(dir); !path.empty())
                args.insert(args.end(), {"--exclude",path.string()});
        }
    }
    theme_status_=1;
    theme_worker_=std::jthread([this, args=std::move(args)](std::stop_token stop) mutable {
        const auto ok=run(std::move(args),stop);
        theme_result_.store(ok ? 2 : 3);
    });
}
void Wallpaper::cancel_theme_menu() {
    if (!theme_menu_) return;
    theme_menu_=false;
    query=applied_query_;
    vw::reset_text_field("jes.wallpaper.search");
}
bool Wallpaper::handle_theme_key(const vw::KeyEvent& key) {
    if (!theme_menu_ || key.ctrl || key.alt || key.super) return false;
    constexpr int n=int(wall_catalog::theme_types.size());
    if (key.name=="Up") theme_cursor_=(theme_cursor_+n-1)%n;
    else if (key.name=="Down") theme_cursor_=(theme_cursor_+1)%n;
    else if (key.name=="Return" || key.name=="KP_Enter") {
        if (!key.repeat) select_theme(std::string(wall_catalog::theme_types[theme_cursor_]));
    } else if (key.name=="Escape") cancel_theme_menu();
    else return false;
    return true;
}
void Wallpaper::search(const std::string& value) {
    auto typed=lower(value);
    const bool controls = theme_index_ready();
    const bool typed_theme = controls && (typed=="/th" || typed.starts_with("/th ") || typed.starts_with("/th\t"));
    if (typed_theme) {
        const auto first=typed.find_first_not_of(" \t",3), last=typed.find_last_not_of(" \t");
        const auto arg=first==typed.npos ? std::string_view{} : std::string_view(typed).substr(first,last-first+1);
        const auto kind = wall_catalog::theme_kind(arg);
        if(kind.empty()) {
            if(!theme_menu_) {
                theme_cursor_=0;
                const auto old=lower(applied_query_);
                if(old.starts_with("/th ")) {
                    const auto active=wall_catalog::theme_kind(std::string_view(old).substr(4));
                    if(const auto it=std::ranges::find(wall_catalog::theme_types,active); it!=wall_catalog::theme_types.end())
                        theme_cursor_=int(it-wall_catalog::theme_types.begin());
                }
            }
            theme_menu_=true;
            query=value;
            return;
        }
    }
    theme_menu_=false;
    query=value;
    // Do not wipe the grid between / → /t → /th.
    if ((controls || (tab=="video" && !catalog_.video_entries.empty())) && (typed=="/" || typed=="/t")) return;
    if (applied_query_!=query) { reset_scroll(); reset_picker(); }
    applied_query_=query;
    filter_entries();
}
void Wallpaper::filter_entries() {
    const auto previous=chosen_card();
    cards_.clear();
    rows.clear();
    auto term = lower(applied_query_);
    const auto command=[&](std::string_view prefix) {
        return term==prefix || (term.starts_with(prefix) && term.size()>prefix.size() &&
               (term[prefix.size()]==' ' || term[prefix.size()]=='\t'));
    };
    const bool by_path = tab!="shader" && command("/d");
    theme_query_=theme_index_ready() && command("/th");
    const bool catalog = catalog_mode();
    const bool video_meta = tab=="video" && (catalog_.video_guarded || !catalog_.video_entries.empty());
    const bool by_tag = (catalog || video_meta) && command("/t"), by_description = (catalog || video_meta) && command("/a");
    if (theme_query_) term.erase(0,3);
    else if (by_path || by_tag || by_description) term.erase(0, 2);
    const auto leading = term.find_first_not_of(" \t");
    term = leading == term.npos ? "" : term.substr(leading);
    if (const auto last=term.find_last_not_of(" \t"); last!=term.npos) term.resize(last+1);
    const auto theme_filter=theme_query_ ? wall_catalog::theme_kind(term) : "";
    const auto needles=wall_catalog::words(term);
    const auto& meta=tab=="video" ? (anime_mode() ? catalog_.video_anime_entries : catalog_.video_entries)
        : anime_mode() ? catalog_.anime_entries : catalog_.entries;
    struct Match { WallEntry entry; int score; };
    std::vector<Match> matches;
    for (const auto& entry : entries_) {
        if (tab=="image") {
            if (anime_mode()) {
                if (catalog_.owner_non_anime.contains(entry.path) ||
                    (!wall_catalog::hidden_path(fs::path(entry.path)) && !catalog_.anime_entries.contains(entry.path))) continue;
            } else if (!wall_catalog::visible(catalog_,known_public_,entry.path,catalog_configured())) continue;
        }
        if(tab=="video" && !wall_catalog::video_visible(catalog_,entry.path,anime_mode())) continue;
        const auto m=meta.find(entry.path);
        const auto& themes=tab=="video" ? catalog_.video_themes : catalog_.themes;
        const auto type=themes.find(entry.path);
        if (theme_query_ && (theme_filter.empty() || type==themes.end() || type->second!=theme_filter)) continue;
        int score=0;
        if (by_tag || by_description) {
            if(m==meta.end() || (score=wall_catalog::score(m->second,needles,by_description))<=0) continue;
        } else if (by_path) {
            if (!wall_catalog::directory_matches(fs::path(entry.path),term)) continue;
        } else if (!theme_query_ && lower(entry.name).find(term) == term.npos) continue;
        auto item=entry;
        if(catalog) {
            item.catalog_category=anime_mode() ? "anime" : m==meta.end() ? "unindexed" : m->second.category;
            item.catalog_review=m==meta.end() || m->second.review;

        }
        if(theme_query_) item.catalog_category=type->second;
        matches.push_back({std::move(item),score});
    }
    if (catalog || by_tag || by_description) std::stable_sort(matches.begin(),matches.end(),[&](const Match& a,const Match& b){
        if (by_tag || by_description) return a.score>b.score;
        const auto key=[](std::string_view k){return k=="review" || k=="unindexed" ? std::string("~")+std::string(k) : std::string(k);};
        return key(a.entry.catalog_category)<key(b.entry.catalog_category);
    });
    for(auto& match : matches) {
        if (rows.empty() || rows.back().size() == (tab == "shader" ? 1u : 3u)) rows.emplace_back();
        rows.back().push_back(std::move(match.entry));
    }
    if (previous) for (std::size_t r=0; r<rows.size(); ++r)
        for (std::size_t c=0; c<rows[r].size(); ++c)
            if (rows[r][c].path==previous->path) cards_.index=r*card_columns()+c;
    vw::set_scroll_offset("jes.wallpaper.list", 0);
}
void Wallpaper::load() {
    if (!file(settings_)) return;
    try {
        const auto config = toml::parse_file(settings_.string());
        auto read_dirs = [&](const char* name) {
            std::vector<std::string> dirs;
            if (const auto* list = config["dirs"][name].as_array()) {
                for (const auto& item : *list)
                    if (auto path = item.value<std::string>()) dirs.push_back(expand(*path));
            }
            return dirs;
        };
        images_ = read_dirs("image_dirs");
        const auto old_file=catalog_file_, old_root=catalog_root_, old_public=catalog_public_file_;
        catalog_file_=expand(config["dirs"]["catalog_file"].value_or(std::string{}));
        catalog_public_file_=expand(config["dirs"]["catalog_public_file"].value_or(std::string{}));
        catalog_root_=wall_media::normalize(expand(config["dirs"]["catalog_root"].value_or(
            images_.empty() ? std::string{} : images_.front())));
        if(old_file!=catalog_file_ || old_root!=catalog_root_ || old_public!=catalog_public_file_){
            catalog_={}; known_public_.clear(); loaded_catalog_visibility_=false;
        }
        video_catalog_file_=expand(config["dirs"]["video_catalog_file"].value_or(std::string{}));
        videos_ = read_dirs("video_dirs");
        video_request_fps_ = std::clamp(config["settings"]["video_fps"].value_or(0),0,60);
        video_vaapi_ = config["settings"]["video_vaapi"].value_or(true);
        shader_dir_ = expand(config["dirs"]["shader_dir"].value_or(std::string{}));
        mode = config["state"]["mode"].value_or(std::string("image"));
        selected = expand(config["state"]["wallpaper"].value_or(std::string{}));
        shader = config["state"]["shader"].value_or(std::string("aurora_drift"));
        scheme = config["state"]["colorscheme"].value_or(std::string("scheme-tonal-spot"));
        if (scheme == "classic") scheme = "scheme-tonal-spot";
        if (scheme == "vibrant") scheme = "scheme-vibrant";
        theme_mode = config["state"]["theme_mode"].value_or(std::string{});
        theme_engine = config["state"]["theme_engine"].value_or(std::string("matugen"));
        if(theme_engine!="spectralium") theme_engine="matugen";
        accent_choice_=std::clamp(config["state"]["accent_choice"].value_or(0),0,2);
        accent_choice_wall_=expand(config["state"]["accent_choice_wallpaper"].value_or(std::string{}));
        std::error_code ec;
        config_time_ = fs::last_write_time(settings_, ec);
    } catch (const std::exception& e) { error = e.what(); }
}
void Wallpaper::save() {
    try {
        std::ifstream input(settings_);
        std::string original((std::istreambuf_iterator<char>(input)), {});
        auto config = toml::parse(original);
        auto* current = config["state"].as_table();
        toml::table state = current ? *current : toml::table{};
        state.insert_or_assign("mode", mode);
        state.insert_or_assign("wallpaper", selected);
        state.insert_or_assign("shader", shader);
        state.insert_or_assign("colorscheme", scheme);
        if (!theme_mode.empty()) state.insert_or_assign("theme_mode", theme_mode);
        state.insert_or_assign("theme_engine",theme_engine);
        if (accent_choice_ && accent_choice_wall_==selected && mode=="image") {
            state.insert_or_assign("accent_choice",accent_choice_);
            state.insert_or_assign("accent_choice_wallpaper",accent_choice_wall_);
        } else {
            state.erase("accent_choice");
            state.erase("accent_choice_wallpaper");
        }
        const auto pending = settings_.string() + ".jes-tmp";
        fs::create_directories(settings_.parent_path());
        {
            std::ofstream out(pending);
            out.exceptions(std::ios::failbit | std::ios::badbit);
            // Preserve the bytes of other sections, including directory comments.
            const auto start = original.starts_with("[state]") ? 0 : original.find("\n[state]");
            if (start == std::string::npos) {
                out << original << "\n[state]\n" << toml::toml_formatter{state} << '\n';
            } else {
                const auto header = start == 0 ? 0 : start + 1;
                const auto end = original.find("\n[", header + 1);
                out << original.substr(0, header) << "[state]\n" << toml::toml_formatter{state} << '\n';
                if (end != std::string::npos) out << original.substr(end + 1);
            }
        }
        fs::rename(pending, settings_);
        config_time_ = fs::last_write_time(settings_);
        error.clear();
    } catch (const std::exception& e) { error = e.what(); }
}

fs::path Wallpaper::shader_file(const std::string& name) const {
    if (name.empty() || fs::path(name).filename() != name || name == "." || name == "..") return {};
    for (const auto& dir : {shader_dir_, bundled_}) {
        if (dir.empty()) continue;
        for (const auto* ext : {".vws", ".frag.comp", ".farg.comp", ".comp"})
            if (auto path = dir / (name + ext); file(path)) return path;
    }
    return {};
}
void Wallpaper::list() {
    entries_.clear();
    if (tab == "shader") {
        auto collect = [&](const fs::path& dir) {
            if (dir.empty()) return;
            std::error_code ec;
            for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
                const auto path = it->path();
                if (!file(path)) continue;
                if (path.extension() != ".vws" && path.extension() != ".comp") continue;
                auto name = path.stem().string();
                if (name.ends_with(".frag") || name.ends_with(".farg")) name.resize(name.size() - 5);
                if (shader_file(name) != path) continue;
                entries_.push_back({name, path.string(), "", "shader", mode == "shader" && shader == name});
            }
        };
        collect(shader_dir_);
        if (shader_dir_ != bundled_) collect(bundled_);
    } else {
        const auto& folders = tab == "image" ? images_ : videos_;
        const auto& excluded = tab == "image" ? videos_ : images_;
        const auto& chosen_kind = lock_picker_ ? lock_picker_kind_ : mode;
        const auto& chosen_path = lock_picker_ ? lock_picker_path_ : selected;
        const auto chosen = chosen_kind == tab ? wall_media::normalize(chosen_path) : fs::path{};
        wall_media::walk(folders, excluded, {}, [&](const fs::path& path) {
            if (!extension(path, tab) || (tab=="video" &&
                !wall_catalog::video_visible(catalog_,path.string(),false) &&
                !wall_catalog::video_visible(catalog_,path.string(),true))) return;
            const auto thumb = previews_ / thumbnail(path.string());
            entries_.push_back({path.filename().string(), path.string(), file(thumb)
                ? thumb.string() : tab == "image" ? path.string() : "", tab, path == chosen});
        });
    }
    std::ranges::sort(entries_, [](const auto& a, const auto& b) {
        const auto an=lower(a.name), bn=lower(b.name);
        if (an != bn) return an < bn;
        return a.path < b.path;
    });
    filter_entries();
}
void Wallpaper::apply(WallEntry entry) {
    if ((entry.kind == "shader" && shader_file(entry.name).empty()) ||
        (entry.kind != "shader" && !file(entry.path))) {
        error = "Wallpaper file is unavailable";
        return;
    }
    const auto previous_mode = mode, previous_wall = selected, previous_shader = shader;
    mode = entry.kind;
    if (mode == "shader") shader = entry.name;
    else selected = entry.path;
    save();
    if (!error.empty()) {
        mode = previous_mode;
        selected = previous_wall;
        shader = previous_shader;
        return;
    }
    update_media(mode, selected);
    sync_video();
    close();
}
int Wallpaper::accent_choice_for(const WallAppearance& value) const {
    return theme_engine=="spectralium" && mode=="image" && value.native_source==selected &&
           accent_choice_wall_==selected ? accent_choice_ : 0;
}
bool Wallpaper::has_accent_choice() const {
    const auto value=appearance();
    return theme_engine=="spectralium" && mode=="image" && value && value->native_source==selected &&
           (value->native_pair.split || value->native_second.sparse_accent);
}
std::string Wallpaper::accent_choice_label() const {
    const auto v=appearance();
    const auto choice=v?accent_choice_for(*v):0;
    return choice==1?"Accent: 1 ↻":choice==2?"Accent: 2 ↻":"Accent: Auto ↻";
}
bool Wallpaper::cycle_accent_choice(int direction) {
    if(!has_accent_choice())return false;
    const auto old_choice=accent_choice_;
    const auto old_wall=accent_choice_wall_;
    accent_choice_=(accent_choice_for(*appearance())+(direction<0?2:1))%3;
    accent_choice_wall_=selected;
    save();
    if(error.empty())return true;
    accent_choice_=old_choice;
    accent_choice_wall_=old_wall;
    return false;
}
void Wallpaper::choose_scheme(const std::string& value) {
    const auto previous = scheme;
    scheme = value == "vibrant" ? "scheme-vibrant" : "scheme-tonal-spot";
    save();
    if (error.empty()) update_media(mode, selected, true, true, true);
    else scheme = previous;
}
std::string Wallpaper::theme_preference() const {
    return theme_mode == "auto" || theme_mode == "light" || theme_mode == "dark"
        ? theme_mode : default_theme_mode;
}
bool Wallpaper::effective_light() const {
    const auto mode_preference = theme_preference();
    if (mode_preference != "auto") return mode_preference == "light";
    const auto value = appearance();
    return mode != "shader" && value && value->lightness >= .58f;
}
std::string Wallpaper::theme_label() const {
    const auto value = theme_preference();
    if (value == "auto") return effective_light() ? "Auto · Light" : "Auto · Dark";
    return value == "light" ? "Light" : "Dark";
}
bool Wallpaper::cycle_theme(int direction) {
    const auto previous = theme_mode;
    const auto value = theme_preference();
    const auto index=value=="auto"?0:value=="light"?1:2;
    theme_mode=std::array{"auto","light","dark"}[(index+(direction<0?2:1))%3];
    save();
    if (error.empty()) return true;
    theme_mode = previous;
    return false;
}
void Wallpaper::cycle_engine() {
    const auto previous=theme_engine;
    theme_engine=previous=="spectralium"?"matugen":"spectralium";
    save();
    if(error.empty()) update_media(mode,selected,true,true);
    else theme_engine=previous;
}
std::string Wallpaper::template_wallpaper() const {
    if(mode=="image" && file(selected))return selected;
    if(mode=="video") {
        const auto info=appearance();
        if(info && info->template_source==selected && file(info->template_image))return info->template_image;
    }
    return {};
}
void Wallpaper::refresh_appearance() { update_media(mode, selected, true); }
void Wallpaper::update_media(std::string kind, std::string path, bool appearance_only,
                             bool refresh_matugen_dark, bool refresh_user_theme) {
    worker_.request_stop();
    if (kind=="image" || kind=="video") rc2_layout_=active_wallpaper_layout();
    coreaura_layouts_ = theme_engine=="spectralium" && (kind=="image" || kind=="video")
        ? coreaura_layouts() : std::vector<aura::OutputLayout>{};
    worker_ = std::jthread([this, aura_outputs=coreaura_layouts_, kind = std::move(kind), path = std::move(path), dir = cache_, layout=rc2_layout_,
                            config = matugen_, palette = scheme, twice = double_matugen,
                            appearance_only, refresh_matugen_dark, refresh_user_theme,
                            native = theme_engine == "spectralium"](std::stop_token stop) {
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (ec) return;
        auto sample = dir / "no-live-bg.jpg";
        bool video_sample=false;
        if (appearance_only) {
            if (kind == "video" && file(path)) {
                sample = dir / "appearance-frame.jpg";
                video_sample=still_frame(path,sample,false,stop);
                if (!video_sample && !native) return;
            } else if (kind == "image" && file(path)) {
                sample = path;
            } else if (!file(sample)) sample = dir / "video-frame.jpg";
        } else if (kind == "video") {
            const auto pending = dir / "live-bg.jes-tmp";
            fs::remove(pending, ec);
            fs::create_symlink(fs::absolute(path, ec), pending, ec);
            if (!ec) replace_file(pending, dir / "live-bg.mp4");
            sample = dir / "video-frame.jpg";
            video_sample=still_frame(path,sample,false,stop);
            if (!video_sample && !native) return;
        } else if (kind == "image") {
            if (!still_frame(path, sample, false, stop) && !native) return;
        } else if (!file(sample)) sample = dir / "video-frame.jpg";
        WallAppearance evaluated;
        if (native) {
            // Use the original static image, matching the offline prototype byte-for-byte.
            const auto native_sample=kind=="image" && file(path)?fs::path(path):
                                     kind=="video" && !video_sample?fs::path{}:sample;
            evaluated=analyze_native(native_sample,palette=="scheme-vibrant",kind=="image"&&file(path),stop,layout,video_sample);
            evaluated.coreaura_inks=coreaura_inks(native_sample,aura_outputs,stop);
            if (video_sample) { evaluated.native_source=path; evaluated.native_video=true; }
            if ((std::getenv("JES_TEST_RC3_AUDIT") || std::getenv("JES_TEST_RC2_AUDIT")) && (kind=="image" || video_sample) && !stop.stop_requested())
                std::cerr << "[rc3] " << fs::path(path).filename() << " output=" << layout.width << "x" << layout.height
                          << " class=" << evaluated.rc2_flag << " zone=" << evaluated.rc2_vote
                          << " applied=" << bool(evaluated.rc2_auto) << '\n';
        } else if (file(sample) && !stop.stop_requested()) {
            evaluated=analyze_wallpaper(sample,config,palette,stop);
        }
        if (stop.stop_requested()) return;
        const bool update_legacy=!native && (!appearance_only || refresh_matugen_dark);
        Args args{"matugen","image",sample.string(),"-m","dark","-t",palette,"--source-color-index","0"};
        if(update_legacy && file(sample) && file(config)){
            auto own=args;
            own.insert(own.end(),{"-c",config.string()});
            run(std::move(own),stop);
        }
        if(stop.stop_requested()) return;
        if(video_sample) {
            evaluated.template_source=path;
            evaluated.template_image=sample.string();
        }
        appearance_.store(std::make_shared<const WallAppearance>(std::move(evaluated)));
        appearance_dirty_=true;
        // The separate, explicitly enabled Matugen pass still themes external applications.
        if(twice && (!appearance_only || refresh_user_theme) && file(sample))
            run(std::move(args),stop);
    });
}
void Wallpaper::cache_previews() {
    preview_worker_.request_stop();
    preview_worker_ = std::jthread([this, images = images_, videos = videos_, dir = previews_](std::stop_token stop) {
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (ec) return;
        auto cache = [&](const auto& folders, const auto& excluded, std::string_view kind) {
            wall_media::walk(folders, excluded, stop, [&](const fs::path& path) {
                if (!extension(path, kind)) return;
                const auto thumb = dir / thumbnail(path.string());
                if (!file(thumb)) still_frame(path.string(), thumb, true, stop);
            });
        };
        cache(images, videos, "image");
        cache(videos, images, "video");
        if (!stop.stop_requested()) previews_updated_ = true;
    });
}

void Wallpaper::sync_video() {
    auto path = enabled && mode == "video" ? selected : std::string{};
    if (enabled && mode == "video" && !file(path) && file(cache_ / "live-bg.mp4"))
        path = (cache_ / "live-bg.mp4").string();
    int target = video_request_fps_;
    if (!target) {
        target = 60;
        const auto output = vw::current_output();
        const double hz = double(output.refresh) / 1000.;
        if (hz >= 44 && hz <= 60.2) target = std::clamp(int(std::lround(hz)), 45, 60);
        else if (hz > 60.2) {
            for (int divisor = 2; divisor <= 8; ++divisor) {
                const double value = hz / divisor;
                if (value >= 44.9 && value <= 60.1) { target = int(std::lround(value)); break; }
            }
        }
    }
    if (video_path_ == path && (path.empty() || (video_target_fps_ == target && video_path_vaapi_ == video_vaapi_))) return;
    video_.request_stop();
    if (video_.joinable()) video_.join();
    {
        std::lock_guard lock(video_mutex_);
        video_queue_.clear();
        video_frame_.reset();
        video_due_ = {};
        video_target_fps_ = target;
        video_period_exact_ = target;
        video_backend_alive_ = false;
        video_presentations_ = video_drops_ = video_stalls_ = 0;
        video_trace_ = std::getenv("JES_VIDEO_TIMINGS") != nullptr;
    }
    video_path_ = path;
    video_path_vaapi_ = video_vaapi_;
    if (path.empty() || !file(path)) return;
    {
        std::lock_guard lock(video_mutex_);
        video_backend_alive_ = true;
    }
    video_ = std::jthread([this, path = std::move(path), target, hw = video_vaapi_](std::stop_token stop) {
        const auto decode = [&] {
            Child probe({"ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                         "stream=width,height,avg_frame_rate:stream_side_data=rotation", "-of", "default=nw=1", path}, true);
            char chunk[256];
            std::string dimensions;
            for (ssize_t n; (n = probe.read_some(chunk, sizeof(chunk), stop)) > 0 && dimensions.size() < 2048;)
                dimensions.append(chunk, n);
            if (!probe.wait(stop)) return;
            int width = 0, height = 0, rotation = 0, num = 0, den = 1;
            std::istringstream keys(dimensions);
            for (std::string line; std::getline(keys, line);) {
                if (line.starts_with("width=")) std::sscanf(line.c_str(), "width=%d", &width);
                if (line.starts_with("height=")) std::sscanf(line.c_str(), "height=%d", &height);
                if (line.starts_with("avg_frame_rate=")) std::sscanf(line.c_str(), "avg_frame_rate=%d/%d", &num,&den);
                if (line.starts_with("rotation=")) std::sscanf(line.c_str(), "rotation=%d", &rotation);
            }
            if (width <= 0 || height <= 0 || width > 16384 || height > 16384) return;
            if (rotation % 180 != 0) std::swap(width,height);
            const auto factor = std::min({1., 2560. / width, 1440. / height});
            width = std::max(2, int(width * factor) / 2 * 2);
            height = std::max(2, int(height * factor) / 2 * 2);
            const double source = num > 0 && den > 0 ? double(num)/den : target;
            const auto fps = std::min(double(target), source);
            {
                std::lock_guard lock(video_mutex_);
                video_period_exact_ = fps;
            }
            std::string node;
            std::error_code ec;
            if (hw && rotation % 360 == 0) {
                for (fs::directory_iterator it("/dev/dri",ec), end; !ec && it!=end; it.increment(ec)) {
                    if (it->path().filename().string().starts_with("renderD") && access(it->path().c_str(),R_OK|W_OK)==0) {
                        node = it->path().string();
                        break;
                    }
                }
            }
            const auto w = std::to_string(width), h = std::to_string(height);
            const auto run_decoder = [&](bool use_hw) {
                Args args{"ffmpeg","-nostdin","-v","error","-filter_threads","2","-stream_loop","-1"};
                if (use_hw) args.insert(args.end(), {"-hwaccel","vaapi","-hwaccel_device",node,"-hwaccel_output_format","vaapi"});
                else args.insert(args.end(), {"-threads","4"});
                const auto filter = "fps=" + std::to_string(fps) +
                    (use_hw ? ",scale_vaapi=w="+w+":h="+h+":format=nv12,hwdownload,format=nv12"
                            : ",scale="+w+":"+h+":flags=fast_bilinear");
                args.insert(args.end(), {"-i",path,"-map","0:v:0","-an","-sn","-vf",filter,
                                         "-threads","1","-pix_fmt","rgba","-f","rawvideo","pipe:1"});
                Child ffmpeg(std::move(args), true);
                const auto count = static_cast<std::size_t>(width) * height;
                std::array<std::shared_ptr<std::vector<std::uint32_t>>,6> buffers;
                bool first = true;
                while (!stop.stop_requested()) {
                    {
                        std::unique_lock lock(video_mutex_);
                        if (!video_cv_.wait(lock, stop, [&]{ return video_queue_.size() < 3; })) break;
                    }
                    auto slot = std::ranges::find_if(buffers, [](const auto& ptr){ return !ptr || ptr.use_count() == 1; });
                    if (slot == buffers.end()) { std::this_thread::sleep_for(std::chrono::milliseconds(2)); continue; }
                    if (!*slot) *slot = std::make_shared<std::vector<std::uint32_t>>(count);
                    auto* writing = reinterpret_cast<char*>((*slot)->data());
                    auto remaining = count * sizeof(std::uint32_t);
                    while (remaining > 0) {
                        const auto n = ffmpeg.read_some(writing,remaining,stop);
                        if (n <= 0) return;
                        writing += n; remaining -= n;
                    }
                    if (first) {
                        first = false;
                        std::cerr << "[video] " << (use_hw ? "VAAPI " : "CPU ") << w << "x" << h << " @ " << fps << " fps\n";
                    }
                    std::lock_guard lock(video_mutex_);
                    video_queue_.push_back(std::make_shared<const vw::Bitmap>(vw::Bitmap{
                        static_cast<unsigned>(width),static_cast<unsigned>(height),*slot}));
                }
            };
            // If VAAPI cannot open this codec/driver (or exits midstream), CPU is the fallback.
            if (!node.empty()) run_decoder(true);
            if (!stop.stop_requested()) run_decoder(false);
        };
        try { decode(); } catch (const std::exception& e) { std::cerr << "[video] " << e.what() << '\n'; }
        std::lock_guard lock(video_mutex_);
        video_backend_alive_ = false;
    });
}

std::shared_ptr<const vw::Bitmap> Wallpaper::video_frame() {
    std::lock_guard lock(video_mutex_);
    const auto now = Clock::now();
    if (video_backend_alive_ || !video_queue_.empty()) vw::request_animation_continuation();
    const auto period = std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(1. / std::max(1.,video_period_exact_)));
    // Prefill 3 frames (usually ~60 ms), then advance from a stable clock, not the decoder's bursty arrival times.
    if (video_due_ == Clock::time_point{}) {
        if (video_queue_.size() < 3 && video_backend_alive_) return video_frame_;
        video_due_ = now;
    }
    if (now + std::chrono::microseconds(900) < video_due_) return video_frame_;
    if (video_queue_.empty()) {
        if (video_backend_alive_) {
            ++video_stalls_;
            video_due_ = {};
        }
        return video_frame_;
    }
    // When the compositor was occluded or late, discard stale frames but never replay a burst.
    while (now >= video_due_ + period && video_queue_.size() > 1) {
        video_due_ += period;
        ++video_drops_;
        video_queue_.pop_front();
    }
    if (now >= video_due_ + period) video_due_ = now;
    video_due_ += period;
    video_frame_ = std::move(video_queue_.front());
    video_queue_.pop_front();
    video_cv_.notify_one();
    ++video_presentations_;
    if (video_trace_) std::fprintf(stderr,"[video-frame] %lld %llu %llu %llu\n",
        static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count()),
        static_cast<unsigned long long>(video_presentations_),static_cast<unsigned long long>(video_drops_),
        static_cast<unsigned long long>(video_stalls_));
    return video_frame_;
}
void Wallpaper::refresh() { load(); sync_video(); if (open) { reload_catalog(); list(); } }

bool Wallpaper::poll() {
    release_picker();
    if (!enabled || mode != "image") clear_backdrops();
    const auto now = std::chrono::steady_clock::now();
    if (now < next_poll_) return false;
    next_poll_ = now + std::chrono::milliseconds(450);
    std::error_code ec;
    const auto stamp = fs::last_write_time(settings_, ec);
    const bool config_changed = !ec && stamp != config_time_;
    if (config_changed) {
        const auto previous_mode = mode, previous_wall = selected, previous_scheme = scheme,
            previous_engine = theme_engine;
        refresh();
        if (previous_mode != mode || previous_wall != selected || previous_scheme != scheme || previous_engine != theme_engine)
            update_media(mode,selected,true,true);
    } else {
        sync_video();
        if (theme_engine=="spectralium" && (mode=="image" || mode=="video") && file(selected)) {
            const auto layout=active_wallpaper_layout();
            if ((layout.width && layout != rc2_layout_) || coreaura_layouts()!=coreaura_layouts_) refresh_appearance();
        }
    }
    const auto scan=theme_result_.exchange(0);
    if (scan) {
        theme_status_=scan;
        if (scan==2 && open && !config_changed) { reload_catalog(); filter_entries(); }
    }
    const bool previews_changed = previews_updated_.exchange(false) && open;
    if (previews_changed && !config_changed) list();
    return config_changed || previews_changed || scan || appearance_dirty_.exchange(false);
}

void Wallpaper::stop() {
    hover_worker_.request_stop();
    clear_video_preview();
    if (hover_worker_.joinable()) hover_worker_.join();
    theme_worker_.request_stop();
    if (theme_worker_.joinable()) theme_worker_.join();
    backdrop_worker_.request_stop();
    if (backdrop_worker_.joinable()) backdrop_worker_.join();
    picker_worker_.request_stop();
    reset_picker();
    if (picker_worker_.joinable()) picker_worker_.join();
    worker_.request_stop();
    preview_worker_.request_stop();
    video_.request_stop();
    if (video_.joinable()) video_.join();
    if (worker_.joinable()) worker_.join();
    if (preview_worker_.joinable()) preview_worker_.join();
}

void Wallpaper::clear_backdrops() {
    std::lock_guard lock(backdrop_mutex_);
    if (backdrops_.empty()) return;
    backdrops_.clear();
    backdrop_path_.clear();
    ++backdrop_generation_;
}

vw::Bitmap Wallpaper::backdrop(const fs::path& image, unsigned w, unsigned h) {
    std::error_code ec;
    const auto stamp = fs::last_write_time(image, ec);
    if (ec || w > 8192 || h > 8192 || !w || !h) return {};
    const BackdropJob key{image,stamp,w,h};
    {
        std::lock_guard lock(backdrop_mutex_);
        if (image != backdrop_path_ || stamp != backdrop_stamp_) {
            backdrops_.clear();
            ++backdrop_generation_;
            backdrop_path_ = image;
            backdrop_stamp_ = stamp;
        }
        const auto it = std::ranges::find_if(backdrops_, [&](const auto& slot){ return slot.job == key; });
        if (it != backdrops_.end()) {
            auto out = it->bitmap.value_or(vw::Bitmap{});
            std::rotate(it, it+1, backdrops_.end());
            return out;
        }
        if (backdrops_.size() >= 4) backdrops_.erase(backdrops_.begin());
        backdrops_.push_back({key,std::nullopt});
    }
    if (!backdrop_worker_.joinable())
        backdrop_worker_ = std::jthread([this](std::stop_token stop){ backdrop_loop(stop); });
    backdrop_cv_.notify_one();
    return {};
}

void Wallpaper::backdrop_loop(std::stop_token stop) {
    while (!stop.stop_requested()) {
        BackdropJob job;
        std::uint64_t generation;
        {
            std::unique_lock lock(backdrop_mutex_);
            const auto next = [&] { return std::ranges::find_if(backdrops_, [](const auto& slot){ return !slot.bitmap; }); };
            if (!backdrop_cv_.wait(lock, stop, [&]{ return next() != backdrops_.end(); })) break;
            job = next()->job;
            generation = backdrop_generation_;
        }
        vw::Bitmap raster;
        try { raster = vw::load_backdrop_bitmap(job.path, float(job.w), float(job.h)); }
        catch (const std::exception&) {}
        std::lock_guard lock(backdrop_mutex_);
        const auto it = std::ranges::find_if(backdrops_, [&](const auto& slot){ return slot.job == job; });
        if (stop.stop_requested() || generation != backdrop_generation_ || it == backdrops_.end()) continue;
        it->bitmap = std::move(raster);
        const std::uint64_t one = 1;
        if (picker_fd_ >= 0) (void)write(picker_fd_, &one, sizeof one);
    }
}

void Wallpaper::draw(vw::Ui& ui, const vw::Output& output) {
    if (!enabled) return;
    const float w = output.width, h = output.height;
    if (!w || !h) return;
    const auto native_shader = mode == "shader" ? shader_file(shader) : fs::path{};
    auto binary = native_shader.string();
    std::vector<float> data;
    if (native_shader.extension() == ".comp") {
        const auto artifact = spectralium::ShaderManager::instance().get(binary, false);
        binary = artifact ? artifact->binary : std::string{};
        if (artifact) data = spectralium::shader_theme_data(artifact->schema);
    }
    const bool ready = !binary.empty();
    ui.rectangle({.width = w, .height = h, .color = vw::rgb(0x1b1b1b), .shader = std::move(binary),
        .shader_params = ready ? spectralium::shader_clock() : std::array<float, 4>{}, .shader_data = std::move(data)});
    if (!ready) {
        auto image = mode == "image" ? fs::path(selected) : fs::path{};
        if (!file(image)) image = cache_ / "no-live-bg.jpg";
        if (mode == "video" && file(cache_ / "video-frame.jpg")) image = cache_ / "video-frame.jpg";
        try {
            if (const auto bitmap = mode == "video" ? video_frame() : nullptr) {
                draw_video(ui, *bitmap, w, h);
            } else if (file(image)) {
                const auto ext = image.extension().string();
                const bool jpeg = ext == ".jpg" || ext == ".jpeg" || ext == ".JPG" || ext == ".JPEG";
                const bool fitted_static = mode == "image" &&
                    (std::getenv("JES_TEST_FITTED_WALLPAPER") ||
                     (jpeg && !std::getenv("JES_STATIC_WALLPAPER_STOCK")));
                if (fitted_static) {
                    const auto fitted = backdrop(image, output.width, output.height);
                    if (!fitted.empty())
                        ui.image({.bitmap = fitted, .width = w, .height = h, .prepared_bitmap = true});
                } else {
                    ui.image({.path = image.string(), .width = w, .height = h, .fit = vw::ImageFit::cover});
                }
            }
        } catch (const std::exception&) {
            // A file can be replaced while decoding. Leave the base color until the next frame.
        }
    }
    ui.surface({.width = 0, .height = 0,
        .anchor = vw::anchor::top | vw::anchor::left | vw::anchor::bottom | vw::anchor::right,
        .layer = vw::Layer::background, .exclusive_zone = -1, .surface_namespace = "wallpaper",
        .output = output.name, .input_regions = std::vector<std::array<std::int32_t, 4>>{},
        .refresh_interval = mode == "video" ? .2 : ready || native_shader.empty() ? 1. : .25});
}
}
