#pragma once
#include "dycon/geometry.hpp"
#include "dycon/animation_options.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <functional>
#include <span>
#include <memory>
#include <unordered_map>
#include <vw/vw.hpp>
#include <vw/facet.hpp>
#include "jes_theme.hpp"

namespace JES::spectralium {

    struct ButtonHover;
    float button_hover_amount(const std::string& id);

    struct ButtonFrame {
        using States = std::unordered_map<std::string, std::shared_ptr<ButtonHover>>;
        explicit ButtonFrame(States& states);
        ~ButtonFrame();
        ButtonFrame(const ButtonFrame&) = delete;
        ButtonFrame& operator=(const ButtonFrame&) = delete;

        std::shared_ptr<ButtonHover> use(std::string key);

    private:
        States& states_;
        States previous_;
        ButtonFrame* parent_;
    };

    vw::Color text_color(const std::string& role);
    float textWidth(const std::string& text, bool icon_font);

    float rad(float depth);
    float mar(float depth);

    inline float resolve_radius(float radius, float depth, int default_depth) {
        if (radius >= 0.0f) return radius;
        return JES::theme.rad(depth, default_depth);
    }

    // Разрешает place: если x или y заданы явно — берём их,
    // иначе подставляем дефолтный сдвиг из depth (включая .2).
    // Если depth < 0 (не задан) и явного place нет — оставляем 0 (не трогаем авто-раскладку Row/Column).
    inline vw::Placement resolve_place(const vw::Placement& explicit_place, float depth, bool auto_from_depth = true) {
        vw::Placement out = explicit_place;
        if (!auto_from_depth || depth < 0.0f) {
            return out;
        }
        const float offset = JES::theme.depth_offset(depth, 0);
        if (!out.x.has_value()) out.x = offset;
        if (!out.y.has_value()) out.y = offset;
        return out;
    }

    inline bool is_sub_depth(float depth, int default_depth = 1) {
        return JES::theme.parse_depth(depth, default_depth).is_sub;
    }

    inline float margins()   { return JES::theme.margins;    }
    inline float spacing()   { return JES::theme.spacing;    }
    inline float wtw()       { return JES::theme.wtw;        }
    inline float barHeight() { return JES::theme.panelHeight();  }
    inline float fontSize()  { return JES::theme.fontSize;   }
    inline float mainRad()   { return JES::theme.mainRad;    }
    inline float animations(){ return JES::theme.animations; }
    inline float powerTileReveal(float progress,int tile) {
        constexpr float tile_time=.134f, step=.014f, total=tile_time+2*step;
        const float local=std::clamp((progress*total-std::abs(tile-2)*step)/tile_time,0.f,1.f);
        return 1.f-((1.f-local)*(1.f-local)*(1.f-local));
    }
    inline float keyboardIconKind(){ return static_cast<float>(dycon::Glyph::keyboard); }
    inline float clockLeading(){ return 4.f; }
    inline float clockIconGap(){ return 3.f; }
    inline float clockTrailing(){ return 6.f; }
    inline float barExtent(const std::string& slot,float target) {
        if(!std::isfinite(target)) target=0.f;
        target=std::max(0.f,target);
        if(JES::theme.animations<=0.f) return target;
        return std::max(0.f,float(vw::animate("jes.extent."+std::string(vw::current_output().name)+"."+slot,target,
            {.duration=JES::theme.geometry_moving?0.:.18*JES::theme.animations,.easing=vw::Easing::in_out_cubic})));
    }
    inline float barJwindowIconKind(){ return static_cast<float>(dycon::Glyph::jwindow); }
    inline float barWallpaperIconKind(){ return static_cast<float>(dycon::Glyph::wallpaper); }
    inline float barAvatarIconKind(){ return static_cast<float>(dycon::Glyph::user); }
    inline bool  lightMode() { return JES::theme.light_mode; }
    inline bool  barOnTop()  { return JES::theme.barOnTop;    }
    inline float animate(const std::string& key, float target, float duration_seconds) {
        return vw::animate(key, target, {.duration = duration_seconds});
    }
    inline float subInset()  { return JES::theme.subInset;   }


    inline vw::Color theme_color(const std::string& name) {
        return JES::theme.color(name);
    }
    inline vw::Color theme_mix(vw::Color a, vw::Color b, float t) {
        return JES::mix(a, b, t);
    }
    inline vw::Color c_bg1()        { return JES::theme.bg1;       }
    inline vw::Color c_bg2()        { return JES::theme.bg2;       }
    inline vw::Color c_accent()     { return JES::theme.accent;    }
    inline vw::Color c_font()       { return JES::theme.font;      }
    inline vw::Color c_font_dark()  { return JES::theme.fontDark;  }
    inline vw::Color c_danger_bg()  { return JES::theme.dangerBg;  }
    inline vw::Color c_danger_text(){ return JES::theme.dangerText;}

    inline std::string_view text_alignment(std::string_view value) {
        if (value == "left") return "start";
        if (value == "right") return "end";
        return value;
    }

    // ── Rectangle ───────────────────────────────────────────
    struct RectangleProps {
        std::string id;
        std::string color = "bg2";
        std::string gradient;
        float opacity = -1.0f;
        int         type  = 2;
        float width  = 100;
        float height = 100;
        float radius = -1.0f;
        float depth  = -1.0f; // Поддержка 0, 1, 2... и 0.2, 1.2, 2.2...
        vw::Placement place{};
        bool center_children = false;
        std::string hover_key;
        vw::HoverHandler on_hover;
        vw::ScrollHandler on_scroll;
        vw::ScrollHandler on_scroll_x;
        vw::DragHandler on_drag_start;
        vw::DragHandler on_drag;
        vw::DragHandler on_drag_end;
        float group_opacity = 1.f;
    };

    // ── Text ────────────────────────────────────────────────
    struct TextProps {
        std::string id;
        std::string text;
        vw::Placement place{};
        std::string color = "font";
        std::string role  = "body";
        float size = -1.0f;
        bool icon_font = false;
        bool bold = false;
        std::string font;
        float width = 0;
        float max_width = 0;
        int max_lines = 0;
        std::string align = "start";
        std::string ellipsize = "end";
        bool pixel_snap = true;
        float depth = -1.0f;
    };

    struct DyconIconProps {
        float kind = 0.f;
        float previous = -1.f;
        float progress = 1.f;
        std::string hoverButton;
        std::string volumeSlot;
        std::string clockTime;
        std::string toggleSlot;
        std::string menuSlot;
        bool active = false;
        bool currentWeather = false;
        bool animateWeather = true;
        bool showCalendar = false;
        bool transport = false;
        bool powerCharging = false;
        float size = 16.f;
        std::string color = "accent";
        vw::Placement place{};
    };

    vw::Widget DyconIcon(vw::Ui& ui, const DyconIconProps& props);
    inline float barLightningIconKind() { return static_cast<float>(dycon::Glyph::lightning); }

    // ── Button ──────────────────────────────────────────────
    struct ButtonProps {
        std::string id;
        std::string label;
        std::string variant = "basic";
        std::string color;
        vw::Placement place{};
        float radius = -1.0f;
        float depth  = -1.0f;
        float width  = 120.0f;
        float height = 24.0f;
        std::function<void()> on_click = nullptr;
        std::function<void()> on_right_click = nullptr;
        std::function<void()> on_middle_click = nullptr;
        vw::ScrollHandler on_scroll;
        vw::HoverHandler on_hover;
        bool hover_style = true;
        float hover_inset_left = -1.f;
        float hover_inset_right = -1.f;
    };

    vw::Widget Rectangle(vw::Ui& ui, const RectangleProps& props,
                         const facet::Children& children);
    vw::Widget Rectangle(vw::Ui& ui, const RectangleProps& props);

    vw::Widget Text(vw::Ui& ui, const TextProps& props,
                    std::span<const vw::Widget> children = {});

    vw::Widget Button(vw::Ui& ui, const ButtonProps& props,
                      const facet::Children& children);
}

#include "jes_input.hpp"
#include "jes_slider.hpp"
#include "jes_divider.hpp"
#include "jes_spacer.hpp"
#include "jes_layout.hpp"
#include "jes_clip.hpp"
#include "jes_image.hpp"
#include "jes_marquee.hpp"

#include "jes_shader.hpp"
