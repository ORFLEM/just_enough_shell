#pragma once
#include <charconv>
#include <span>
#include <vw/vw.hpp>
#include <string>
#include <algorithm>
#include <cstdlib>
#include <cmath>

namespace JES {

struct DepthInfo {
    int   base    = 1;     // Целая ступень (0, 1, 2, 3...)
    bool  is_sub  = false; // Флаг модификатора .2 (0.2, 1.2, 2.2...)
    float raw     = 1.0f;
};

struct Theme {

    static vw::Color from_hex(const std::string& hex) {
        std::string s = hex;
        if (!s.empty() && s.front() == '#') s.erase(0, 1);
        unsigned long value = std::strtoul(s.c_str(), nullptr, 16);
        return vw::rgb(static_cast<int>(value));
    }

    // ── Цвета ─────────────────────────────────────────────
    vw::Color bg1       = vw::rgb(0x2a2a2a);
    vw::Color bg2       = vw::rgb(0x1c1c1c); // backgroundAlt1
    bool light_mode = false;
    float light_strength = 0.f;
    float vivid_launcher_hover = 0.f;
    vw::Color selection = vw::rgb(0xd5e5e7);
    vw::Color selectionInk = vw::rgb(0x30363c);
    vw::Color accent2   = vw::rgb(0x667d8c);
    vw::Color accent    = vw::rgb(0xa7cbe7);
    vw::Color font      = vw::rgb(0xffffff);
    vw::Color fontDark  = vw::rgb(0x000000);
    vw::Color dangerBg  = vw::rgb(0xc0392b);
    vw::Color dangerText= vw::rgb(0xffffff);

    vw::Color base05 = vw::rgb(0x64645a);
    vw::Color base10 = vw::rgb(0xd0bf8f);
    vw::Color base09 = vw::rgb(0xcc9393);
    vw::Color base12 = vw::rgb(0x5f7f5f);
    vw::Color base15 = vw::rgb(0xdca3a3);

    // ── Скаляры (зеркало ThGl) ────────────────────────────
    float mainRad     = 10.0f;
    float fontSize    = 17.0f;
    float margins     = 3.0f;
    float spacing     = 3.0f;
    float barHeight   = 30.0f;
    float wtw         = 6.0f;
    float animations  = 1.0f;
    float subInset    = 2.0f; // Базовый инсет/сдвиг для .2 (hover-оверлеи и эффект контура)
    bool  barOnTop    = true;
    bool geometry_moving = false;

    std::string fontFamily = "Mononoki Nerd Font Propo";
    std::string iconFamily = "Mononoki Nerd Font Propo";
    std::string dateFormat = "dd.MM.yyyy";

// ── Парсинг depth (поддержка 0, 1, 2... и 0.2, 1.2, 2.2...) ──
DepthInfo parse_depth(float depth, int default_depth = 1) const {
    if (depth < 0.0f) {
        depth = static_cast<float>(default_depth);
    }

    int base = static_cast<int>(std::floor(depth + 1e-4f));
    float frac = depth - static_cast<float>(base);

    bool is_sub = (frac >= 0.15f && frac <= 0.25f);

    return {
        .base = base,
        .is_sub = is_sub,
        .raw = depth
    };
}

// ── Геометрия ─────────────────────────────────────────
float rad(int depth) const {
    return std::max(
        0.0f,
        mainRad - margins * static_cast<float>(depth)
    );
}

float rad(float depth, int default_depth = 1) const {
    auto info = parse_depth(depth, default_depth);

    float result = mainRad - margins * static_cast<float>(info.base);

    if (info.is_sub) {
        result -= subInset;
    }

    return std::max(0.0f, result);
}

float mar(int depth) const {
    return margins * static_cast<float>(depth);
}

float mar(float depth, int default_depth = 1) const {
    auto info = parse_depth(depth, default_depth);

    float result = margins * static_cast<float>(info.base);

    if (info.is_sub) {
        result += subInset;
    }

    return result;
}

// ── Сдвиг для place, вычисляемый из depth ──────────────
// x   -> margins * x (если x > 0)
// x.2 -> дополнительный subInset
float depth_offset(float depth, int default_depth = 0) const {
    auto info = parse_depth(depth, default_depth);

    if (info.is_sub) {
        return subInset;
    }

    return (info.base > 0) ? margins : 0.0f;
}
    // ── Типографика (аналог thgl.fs) ──────────────────────
    float fs(const std::string& role) const {
        if (role == "title")   return fontSize + 4;
        if (role == "heading") return fontSize + 1;
        if (role == "body")    return fontSize;
        if (role == "label")   return fontSize - 2;
        if (role == "caption") return fontSize - 4;
        return fontSize - 1;
    }

    float panelHeight() const {
        return std::max(barHeight, std::ceil(fontSize * 1.18f) + 2.0f * margins + 2.0f);
    }

    // Динамический доступ к цветам по имени (для props)
    vw::Color color(const std::string& name) const {
        if (name.size()==7 && name.front()=='#') {
            unsigned hex=0;
            const auto last=name.data()+name.size();
            const auto [end,error]=std::from_chars(name.data()+1,last,hex,16);
            if (end==last && error==std::errc{}) return vw::rgb(hex);
        }
        if (name == "lockBlack") return vw::rgb(0x000000);
        if (name == "lockWhite") return vw::rgb(0xf0f0f3);
        if (name == "lockQuiet") return vw::rgb(0xa6a6af);
        if (name == "lockTile")  return vw::rgb(0x30313a);
        if (name == "bg1")        return bg1;
        if (name == "bg2" || name == "backgroundAlt1" || name == "backgroundAlt2") return bg2;
        if (name == "background1" || name == "background2" || name == "background3") return bg1;
        if (name == "base05") return base05;
        if (name == "base09") return base09;
        if (name == "base12") return base12;
        if (name == "base15") return base15;
        if (name == "selection") return selection;
        if (name == "selectionInk") return selectionInk;
        if (name == "accent2")    return accent2;
        if (name == "accent")     return accent;
        if (name == "font")       return font;
        if (name == "fontDark")   return fontDark;
        if (name == "dangerBg")   return dangerBg;
        if (name == "dangerText") return dangerText;
        return font;
    }
};

inline vw::Color mix(const vw::Color& a, const vw::Color& b, float t) {
    return {a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t,
            a[2] + (b[2] - a[2]) * t, a[3] + (b[3] - a[3]) * t};
}

// Matugen/base16 still extracts the wallpaper accent; Spectralium assigns its own light tones.
inline void apply_light_palette(Theme& t) {
    const auto seed = t.accent;
    t.light_mode = true;
    t.light_strength = 1.f;
    t.bg1 = mix(vw::rgb(0xffffff), seed, 0.075f);
    t.bg2 = mix(vw::rgb(0xd6d6d6), seed, 0.10f);
    t.font = mix(vw::rgb(0x1a1b20), seed, 0.04f);
    t.accent = mix(vw::rgb(0x252630), seed, 0.18f);
    t.accent2 = mix(vw::rgb(0x30313a), seed, 0.18f);
    t.fontDark = vw::rgb(0xffffff); // on-accent, regardless of appearance
    t.selection = mix(t.bg1, seed, .34f);
    t.selectionInk = t.font;
    t.dangerBg = vw::rgb(0xa32a25);
    t.base05 = vw::rgb(0x454651);
    t.base09 = vw::rgb(0x623319);
    t.base10 = vw::rgb(0x503b14);
    t.base12 = vw::rgb(0xc9dfce); // holiday fill, with normal dark text
    t.base15 = vw::rgb(0x5c3046);
}

// Tune HSL by keeping perceived hierarchy in the two surfaces and tinting
// the inner one toward the same hue as the dynamic selection.
struct Hsl { float h, l, s; };
inline Hsl to_hsl(vw::Color c) {
    const auto [low, high] = std::minmax({c[0], c[1], c[2]});
    const float d = high - low, l = (high + low) * .5f;
    if (d < 1e-5f) return {0.f, l, 0.f};
    float h = high == c[0] ? (c[1] - c[2]) / d
            : high == c[1] ? 2.f + (c[2] - c[0]) / d : 4.f + (c[0] - c[1]) / d;
    if (h < 0.f) h += 6.f;
    return {h, l, d / (1.f - std::abs(2.f * l - 1.f))};
}
inline vw::Color from_hsl(Hsl c) {
    const float chroma = (1.f - std::abs(2.f * c.l - 1.f)) * c.s;
    const float secondary = chroma * (1.f - std::abs(std::fmod(c.h, 2.f) - 1.f));
    const float m = c.l - chroma * .5f;
    const vw::Color rgb = c.h < 1 ? vw::Color{chroma, secondary, 0, 1}
                        : c.h < 2 ? vw::Color{secondary, chroma, 0, 1}
                        : c.h < 3 ? vw::Color{0, chroma, secondary, 1}
                        : c.h < 4 ? vw::Color{0, secondary, chroma, 1}
                        : c.h < 5 ? vw::Color{secondary, 0, chroma, 1}
                                  : vw::Color{chroma, 0, secondary, 1};
    return {rgb[0] + m, rgb[1] + m, rgb[2] + m, 1.f};
}
inline void apply_c5(Theme& t, vw::Color bright, vw::Color dim,
                     vw::Color primary, vw::Color primary_container) {
    auto field = to_hsl(bright);
    field.l *= .975f;
    field.s = std::min(.11f, field.s);
    t.bg1 = from_hsl(field);
    t.selection = mix(primary_container, primary, .17f);
    const auto tint = to_hsl(t.selection);
    const float dim_l = to_hsl(dim).l * .94f;
    const float c3_l = std::lerp(dim_l, field.l, .28f);
    const auto c3 = from_hsl({tint.h, c3_l, tint.s > .03f ? .14f : 0.f});
    const auto c4 = from_hsl({tint.h, .90f, tint.s > .03f ? .50f : 0.f});
    t.bg2 = mix(c3, c4, .50f);
    t.accent = primary; // small foreground accents, not large selected fills
}
inline float relative_luminance(const vw::Color& c) {
    const auto linear = [](float x) {
        return x <= .04045f ? x / 12.92f : std::pow((x + .055f) / 1.055f, 2.4f);
    };
    return .2126f * linear(c[0]) + .7152f * linear(c[1]) + .0722f * linear(c[2]);
}
inline float color_contrast(const vw::Color& a, const vw::Color& b) {
    const auto lo = std::min(relative_luminance(a), relative_luminance(b));
    const auto hi = std::max(relative_luminance(a), relative_luminance(b));
    return (hi + .05f) / (lo + .05f);
}
inline vw::Color light_surface_ink(vw::Color ink, const Theme& theme) {
    // Preserve the wallpaper hue if a translucent light surface needs
    // extra contrast; move only the ink toward black.
    constexpr auto dark = vw::rgb(0);
    const auto bg = relative_luminance(theme.bg1) < relative_luminance(theme.bg2) ? theme.bg1 : theme.bg2;
    const auto over_dark = mix(dark, bg, .94f);
    const float limit = (relative_luminance(over_dark) + .05f) / 4.5f - .05f;
    if (relative_luminance(ink) <= limit) return ink;
    float low = 0.f, high = 1.f;
    for (int i = 0; i < 10; ++i) {
        const float mid = (low + high) * .5f;
        if (relative_luminance(mix(dark, ink, mid)) <= limit) low = mid;
        else high = mid;
    }
    return mix(dark, ink, low);
}
inline vw::Color accent_ink(vw::Color candidate, const vw::Color& base) {
    if (color_contrast(candidate, base) >= 4.5f) return candidate;
    constexpr auto white = vw::rgb(0xffffff), black = vw::rgb(0);
    return color_contrast(white, base) > color_contrast(black, base) ? white : black;
}
inline vw::Color light_hover_fill(const Theme& theme, const vw::Color& base,
                                  float opacity = .94f, float amount = .31f) {
    constexpr auto dark = vw::rgb(0);
    const float minimum = (relative_luminance(theme.font) + .05f) * 4.5f - .05f;
    auto fill = mix(base, theme.accent, amount);
    // Keep dark labels legible even if the remaining transparency falls on black.
    while (amount > .08f && relative_luminance(mix(dark, fill, opacity)) < minimum) {
        amount -= .02f;
        fill = mix(base, theme.accent, amount);
    }
    fill[3] = opacity;
    return fill;
}
inline vw::Color light_launcher_hover(const Theme& theme, bool selected) {
    // The small accent is deliberately dark in Light. Tint hover with the
    // selected fill instead of letting that dark accent muddy a pale row.
    const auto legacy = light_hover_fill(theme, selected ? theme.selection : theme.bg2);
    if (theme.vivid_launcher_hover <= 0.f) return legacy;
    const auto base = selected ? theme.selection : theme.bg2;
    const auto ink = selected ? theme.selectionInk : theme.font;
    const auto tint = selected ? theme.accent : theme.selection;
    float amount = selected ? .12f : .52f;
    auto fill = mix(base, tint, amount);
    constexpr auto dark = vw::rgb(0);
    while (amount > .02f && color_contrast(ink, mix(dark, fill, .97f)) < 4.65f) {
        amount -= .02f;
        fill = mix(base, tint, amount);
    }
    fill[3] = .97f;
    auto result = mix(legacy, fill, theme.vivid_launcher_hover);
    if (color_contrast(ink, mix(dark, result, result[3])) < 4.5f) return fill;
    return result;
}
inline vw::Color light_transport_hover(const Theme& theme) {
    auto fill = mix(theme.accent, vw::rgb(0), .46f);
    fill[3] = .97f;
    return fill;
}
inline constexpr auto palette_roles = {
    &Theme::bg1, &Theme::bg2, &Theme::accent, &Theme::accent2,
    &Theme::font, &Theme::fontDark, &Theme::selection, &Theme::selectionInk, &Theme::dangerBg, &Theme::dangerText,
    &Theme::base05, &Theme::base09, &Theme::base10, &Theme::base12, &Theme::base15
};

inline void copy_palette(Theme& to, const Theme& from) {
    for (auto role : palette_roles) to.*role = from.*role;
    to.light_mode = from.light_mode;
    to.light_strength = from.light_strength;
    to.vivid_launcher_hover = from.vivid_launcher_hover;
}

inline float surface_opacity(const Theme& theme, float opacity) {
    return opacity > 0 ? std::lerp(opacity, std::max(opacity, .94f), theme.light_strength) : opacity;
}

inline vw::Color softer_light_ink(vw::Color ink, const Theme& theme, bool secondary) {
    // Mute the contrast a little without replacing Matugen's hue or flattening the two text roles.
    auto softened = mix(ink, theme.bg2, secondary ? .10f : .22f);
    if (!secondary) {
        // Add only the wallpaper accent's chroma, not its brightness or alpha.
        const auto& accent = theme.accent;
        const float neutral = .2126f * accent[0] + .7152f * accent[1] + .0722f * accent[2];
        for (int i = 0; i < 3; ++i)
            softened[i] = std::clamp(softened[i] + std::clamp((accent[i] - neutral) * .17f, -.05f, .05f), 0.f, 1.f);
    }
    return light_surface_ink(softened, theme);
}

inline Theme theme;

} // namespace JES
