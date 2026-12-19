#pragma once
#include "jes_lib/card_selection.hpp"

#include <vw/vw.hpp>
#include "CoreAura/edge_appearance.hpp"
#include "jes_lib/spectralium_tengine.hpp"
#include "wallpaper/wall_catalog.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <unordered_map>
#include <filesystem>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace JES {

struct WallEntry {
    std::string name, path, preview, kind;
    bool selected = false;
    std::string catalog_category;
    bool catalog_review = false;
};

struct WallpaperViewport {
    float offset = 0, maximum = 0, thumb_height = 0, thumb_y = 0;
    std::vector<std::size_t> indices;
};

struct PickerPreview {
    vw::Bitmap bitmap;
    float opacity = 0;
    bool ready = false;
};

struct SpatialWallpaperLayout {
    unsigned width=0, height=0;
    float bar=0, inset=0, supporting_w=0, supporting_h=0;
    bool top=true;
    bool operator==(const SpatialWallpaperLayout&) const = default;
};
struct WallAppearance {
    std::vector<uint8_t> btime_view; // center-cover sample for the primary output
    int btime_output_w=0, btime_output_h=0;
    std::vector<aura::EdgeInks> coreaura_inks;
    float lightness = -1.f;
    std::optional<::spectralium::Seed> native_seed;
    bool native_vibrant = false;
    ::spectralium::tones::Pair native_pair;
    ::spectralium::tones::DarkField native_dark_field;
    std::optional<::spectralium::dual::Fit> native_duo_fit;
    ::spectralium::Seed native_second;
    std::string native_source;
    bool native_video=false;
    // Spatial palettes in Dark/Light order; a manual selection bypasses spatial voting.
    std::optional<std::array<::spectralium::Roles,2>> spatial_auto;
    std::string scene_class;
    std::string zone_vote;
    std::optional<vw::Color> bright, dim, primary, primary_container;
    std::optional<vw::Color> on_surface, on_surface_variant, on_primary, on_primary_container, secondary;
};
struct Wallpaper {
    Wallpaper();
    ~Wallpaper();
    bool open = false;
    bool enabled = true;
    std::string tab = "image", query, scheme = "scheme-tonal-spot";
    std::string mode = "image", selected, shader, error;
    std::string theme_mode, default_theme_mode = "dark";
    std::optional<std::string> configured_style, configured_mode;
    std::optional<std::vector<std::string>> configured_images, configured_videos, configured_shaders;
    struct EngineConfig {
        std::optional<std::string> catalog_file, catalog_root, catalog_public_file, video_catalog_file;
        std::optional<int> video_fps;
        std::optional<bool> video_vaapi;
        bool complete() const { return catalog_file && catalog_root && catalog_public_file && video_catalog_file && video_fps && video_vaapi; }
        bool operator==(const EngineConfig&) const = default;
    };
    std::optional<EngineConfig> configured_engine;
    bool cycle_accent_choice(int direction=1);
    bool has_accent_choice() const;
    std::string accent_choice_label() const;
    int accent_choice_for(const WallAppearance& value) const;
    std::shared_ptr<const WallAppearance> appearance() const { return appearance_.load(); }
    std::string theme_preference() const;
    std::string theme_label() const;
    bool effective_light() const;
    std::optional<bool> startup_auto_light;
    bool cycle_theme(int direction=1);
    void refresh_appearance();
    std::vector<std::vector<WallEntry>> rows;

    void toggle();
    void close();
    void select_tab(const std::string& value);
    void search(const std::string& value);
    void open_lock_picker(std::string path, std::string kind);
    void close_lock_picker();
    void toggle_catalog();
    void select_collection(bool anime);
    bool remembers_anime() const { return lock_picker_ ? desktop_anime_scope_ : anime_scope_; }
    void restore_collection(bool anime) { (lock_picker_ ? desktop_anime_scope_ : anime_scope_) = anime; }
    bool theme_menu() const { return theme_menu_; }
    int theme_cursor() const { return theme_cursor_; }
    bool handle_theme_key(const vw::KeyEvent& key);
    bool card_chosen(std::size_t row, std::size_t column) const;
    bool card_click(std::size_t row, std::size_t column);
    void move_card(int dx, int dy);
    std::optional<WallEntry> chosen_card() const;
    bool take_grid_focus() { const bool result=grid_focus_; grid_focus_=false; return result; }
    std::string parameter;
    void prepare_parameters(bool scan_visible);
    void cycle_parameter(int delta);
    void cycle_media(int delta);
    void clear_video_preview();
    void sync_video_preview(const WallpaperViewport&,float width,float height);
    void cancel_theme_menu();
    bool library_ready() const { return !lock_picker_ && (tab=="image" ? catalog_.ready : tab=="video" && catalog_.video_guarded); }
    bool anime_mode() const { return tab=="video" ? library_ready() && video_anime_scope_ : tab=="image" && catalog_.ready && anime_scope_; }
    bool theme_search() const { return tab!="shader" && theme_query_; }
    void select_theme(std::string value);
    void scan_themes();
    bool can_scan_themes() const { return !lock_picker_ && (tab=="image" ? !images_.empty() : tab=="video" && !videos_.empty()); }
    bool theme_index_ready() const { return (tab=="image" ? !catalog_.themes.empty() : tab=="video" && !catalog_.video_themes.empty()); }
    std::string search_hint() const;
    bool index_loading() const { return index_loading_; }
    bool consume_picker_updates();
    bool no_media_entries() const { return tab!="shader" && entries_.empty(); }
    std::string scan_label() const;
    std::string scan_status() const;
    bool catalog_mode() const { return tab=="image" && catalog_.ready && prefer_catalog_; }
    bool catalog_ready() const { return catalog_.ready; }
    bool catalog_configured() const { return !catalog_file_.empty() || !catalog_public_file_.empty(); }
    bool catalog_fallback_ready() const { return loaded_catalog_visibility_ || !known_public_.empty(); }
    WallpaperViewport viewport(float height, float stride, float row_gap);
    void prepare_picker(const WallpaperViewport&, float width, float height);
    PickerPreview picker_image(const std::string& path);
    int picker_update_fd() const { return picker_fd_; }
    void scroll(double delta, float maximum);
    void begin_scroll_drag(float offset);
    void begin_track_drag(double pointer_y, float thumb_y, float thumb_height, float track_length, float maximum, float offset);
    void drag_scroll(double dy, float maximum, float travel);
    void end_scroll_drag();
    bool scroll_thumb_pressed() const { return scroll_dragging_; }
    void apply(WallEntry entry);
    void choose_scheme(const std::string& value);
    void cache_previews();
    void refresh();
    bool poll();
    void stop();
    void draw(vw::Ui& ui, const vw::Output& output);

private:
    std::filesystem::path settings_, state_path_, cache_, previews_;
    std::filesystem::file_time_type config_time_{};
    int accent_choice_ = 0;
    std::string accent_choice_wall_;
    std::vector<std::string> images_, videos_, shaders_;
    std::vector<WallEntry> entries_;
    wall_catalog::Catalog catalog_;
    std::filesystem::path catalog_file_, catalog_root_, catalog_public_file_, theme_index_file_, video_catalog_file_;
    wall_catalog::PublicPaths known_public_;
    bool loaded_catalog_visibility_ = false;
    bool prefer_catalog_ = true, anime_scope_ = false, video_anime_scope_ = false, theme_query_ = false;
    bool lock_picker_ = false, desktop_anime_scope_ = false, desktop_prefer_catalog_ = true;
    std::string desktop_picker_tab_, lock_picker_path_, lock_picker_kind_;
    bool theme_menu_ = false;
    int theme_cursor_ = 0;
    std::string applied_query_;
    void filter_entries();
    std::jthread theme_worker_;
    std::atomic_int theme_result_{0};
    int theme_status_ = 0;
    struct IndexJob {
        std::uint64_t id;
        std::vector<std::string> roots, opposite;
        std::string kind;
        std::filesystem::path catalog, root, public_file, theme_index, video_catalog;
    };
    struct IndexResult {
        std::uint64_t id;
        wall_catalog::Catalog catalog;
        wall_catalog::PublicPaths known_public;
        std::vector<WallEntry> entries;
        bool failed=false;
    };
    std::mutex index_mutex_;
    std::condition_variable_any index_cv_;
    std::optional<IndexJob> index_job_;
    std::optional<IndexResult> index_result_;
    std::jthread index_worker_;
    std::stop_source index_cancel_;
    std::uint64_t index_id_=0;
    bool index_loading_=false;
    void index_loop(std::stop_token);
    void cancel_index();
    void request_index();
    std::string video_path_;
    float scroll_target_ = 0, scroll_drag_origin_ = 0;
    bool scroll_dragging_ = false, scroll_reset_ = true;
    void reset_scroll();
    CardSelection cards_;
    std::vector<std::string_view> parameter_options_;
    bool grid_focus_ = false;
    float card_view_height_ = 0.f, card_stride_ = 0.f, card_gap_ = 0.f;
    std::size_t card_columns() const { return tab=="shader" ? 1 : 3; }
    std::size_t card_count() const { return rows.empty()?0:(rows.size()-1)*card_columns()+rows.back().size(); }
    std::mutex hover_mutex_;
    std::condition_variable_any hover_cv_;
    std::stop_source hover_cancel_;
    struct VideoPreviewTarget {
        std::string path;
        unsigned width=0,height=0;
        bool operator==(const VideoPreviewTarget&) const = default;
    };
    VideoPreviewTarget hover_target_;
    vw::Bitmap hover_frame_;
    std::uint64_t hover_generation_ = 0;
    std::jthread hover_worker_;
    void set_video_preview(VideoPreviewTarget target);
    void hover_loop(std::stop_token);
    using Clock = std::chrono::steady_clock;
    struct PreviewJob {
        std::string path, thumbnail;
        int w = 0, h = 0;
        bool operator==(const PreviewJob&) const = default;
    };
    struct PreviewResult { vw::Bitmap bitmap; Clock::time_point ready; };
    int picker_fd_ = -1;
    std::mutex picker_mutex_;
    std::condition_variable_any picker_cv_;
    std::vector<PreviewJob> wanted_;
    std::unordered_map<std::string, PreviewResult> ready_;
    std::optional<PreviewJob> working_;
    std::stop_source job_stop_;
    std::jthread picker_worker_;
    std::uint64_t picker_serial_ = 0;
    Clock::time_point picker_release_{};
    bool picker_closed_ = true;
    float last_picker_offset_ = 0;
    bool picker_forward_ = true;
    void picker_loop(std::stop_token);
    void reset_picker();
    void release_picker();
    struct BackdropJob {
        std::filesystem::path path;
        std::filesystem::file_time_type stamp;
        unsigned w = 0, h = 0;
        bool operator==(const BackdropJob&) const = default;
    };
    struct BackdropSlot { BackdropJob job; std::optional<vw::Bitmap> bitmap; };
    std::mutex backdrop_mutex_;
    std::condition_variable_any backdrop_cv_;
    std::vector<BackdropSlot> backdrops_;
    std::jthread backdrop_worker_;
    std::filesystem::path backdrop_path_;
    std::filesystem::file_time_type backdrop_stamp_{};
    std::uint64_t backdrop_generation_ = 0;
    vw::Bitmap backdrop(const std::filesystem::path&, unsigned width, unsigned height);
    void clear_backdrops();
    void backdrop_loop(std::stop_token);

    std::jthread worker_, preview_worker_, video_;
    std::mutex video_mutex_;
    std::condition_variable_any video_cv_;
    std::deque<std::shared_ptr<const vw::Bitmap>> video_queue_;
    std::shared_ptr<const vw::Bitmap> video_frame_;
    Clock::time_point video_due_{};
    std::uint64_t video_presentations_ = 0, video_drops_ = 0, video_stalls_ = 0;
    int video_request_fps_ = 0, video_target_fps_ = 60;
    double video_period_exact_ = 60.;
    bool video_backend_alive_ = false, video_trace_ = false;
    bool video_vaapi_ = true, video_path_vaapi_ = true;
    std::shared_ptr<const vw::Bitmap> video_frame();
    std::atomic<bool> previews_updated_{false};
    std::chrono::steady_clock::time_point next_poll_{};
    SpatialWallpaperLayout palette_layout_{};
    void load();
    void list_shaders();
    void save();
    void update_media(std::string kind, std::string path, bool appearance_only = false);
    std::atomic<std::shared_ptr<const WallAppearance>> appearance_;
    std::vector<aura::OutputLayout> coreaura_layouts_;
    std::atomic_bool appearance_dirty_{false};
    void sync_video();
    std::filesystem::path shader_file(const std::string& name) const;
};
}
