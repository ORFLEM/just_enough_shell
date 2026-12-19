#include "jes_components.hpp"
#include <vw/text.hpp>
#include <algorithm>
#include <vector>
#include <chrono>

namespace JES::spectralium {

struct ButtonHover {
    using Clock = std::chrono::steady_clock;
    Clock::time_point started = Clock::now();
    float from = 0;
    bool inside = false;

    float progress(Clock::time_point now) const {
        const float duration = 0.2f * JES::theme.animations;
        if (duration <= 0) return 1;
        return std::clamp(std::chrono::duration<float>(now - started).count() / duration, 0.0f, 1.0f);
    }

    float amount(Clock::time_point now) const {
        const float t = progress(now);
        const float eased = t * t * (3.0f - 2.0f * t);
        return std::lerp(from, inside ? 1.0f : 0.0f, eased);
    }

    void update(bool value) {
        if (inside == value) return;
        const auto now = Clock::now();
        from = amount(now);
        started = now;
        inside = value;
    }
};

namespace {
thread_local ButtonFrame* current_frame = nullptr;

struct TextHover {
    float amount;
    vw::Color color;
};
thread_local const TextHover* current_text_hover = nullptr;

struct TextHoverScope {
    explicit TextHoverScope(const TextHover& hover) : previous(current_text_hover) {
        current_text_hover = &hover;
    }
    ~TextHoverScope() { current_text_hover = previous; }
    const TextHover* previous;
};
}

ButtonFrame::ButtonFrame(States& states)
    : states_(states), parent_(current_frame) {
    previous_.swap(states_);
    current_frame = this;
}

ButtonFrame::~ButtonFrame() { current_frame = parent_; }

std::shared_ptr<ButtonHover> ButtonFrame::use(std::string key) {
    if (const auto it = states_.find(key); it != states_.end()) return it->second;
    auto old = previous_.extract(key);
    auto state = old.empty() ? std::make_shared<ButtonHover>() : std::move(old.mapped());
    states_.emplace(std::move(key), state);
    return state;
}

float button_hover_amount(const std::string& id) {
    if (!current_frame || id.empty()) return 0.f;
    // Sample the input surface's existing eased amount. Button owns the
    // animation frame requests and reduced-motion behavior; no second loop.
    const auto state=current_frame->use(id);
    return dycon::transition_duration(1.,JES::theme.animations)>0.
        ? state->amount(ButtonHover::Clock::now()) : state->inside?1.f:0.f;
}

vw::Color text_color(const std::string& role) {
    const auto normal = JES::theme.color(role);
    if (!current_text_hover) return normal;
    return JES::mix(normal, current_text_hover->color, current_text_hover->amount);
}

float textWidth(const std::string& text, bool icon_font) {
    vw::Scene scratch;
    return vw::add_text(scratch, text, icon_font ? theme.iconFamily : theme.fontFamily,
        theme.fs("body"), vw::weight::regular, {}).first;
}

float rad(float depth) { return JES::theme.rad(depth); }
float mar(float depth) { return JES::theme.mar(depth); }

namespace {
    float type_to_alpha(int type, bool is_sub) {
        float base_alpha = 0.65f;
        switch (type) {
            case 1:  base_alpha = 0.85f; break;
            case 2:  base_alpha = 0.65f; break;
            case 0:  return 0.00f;
            default: base_alpha = 0.65f; break;
        }
        // Для .2 (контурные подложки / ховер-наложения) слегка усиливаем контраст слоя
        return is_sub ? std::min(1.0f, base_alpha + 0.10f) : base_alpha;
    }
}

vw::Widget Rectangle(vw::Ui& ui, const RectangleProps& props,
                     const facet::Children& children) {
    const bool sub = is_sub_depth(props.depth, 1);
    // Old Facet callers can still use popup/well, but neither creates gradient strips.
    const std::string role = props.gradient.empty() ? props.color
        : props.gradient == "popup" ? "bg1" : "bg2";
    vw::Color color;
    float alpha;

    if (role == "transparent" || props.type == 0) {
        color = vw::rgb(0x000000);
        alpha = 0.0f;
    } else {
        color = JES::theme.color(role);
        alpha = type_to_alpha(props.type, sub);
    }
    if (props.opacity >= 0.0f) alpha = props.opacity;
    if (role == "bg1" || role == "bg2" || role == "backgroundAlt1")
        alpha = JES::surface_opacity(JES::theme, alpha);
    if (role == "accent" && props.opacity < 0 && alpha > 0)
        alpha = std::lerp(alpha, std::max(alpha, .92f), JES::theme.light_strength);
    color[3] = alpha;

    const float r = resolve_radius(props.radius, props.depth, 1);
    const vw::Placement final_place = resolve_place(props.place, props.depth, true);

    // Если это .2 и размеры не переопределены вручную под контур,
    // при наличии инсета можно сохранить заданные width/height (в facet они часто считаются явно),
    // а place автоматически сдвинет блок на subInset (если x/y не указаны).
    vw::Widget panel = ui.rectangle({
        .width  = props.width,
        .height = props.height,
        .radius = r,
        .color  = color,
        .place  = final_place,
        .input  = {.on_drag_start = props.on_drag_start, .on_drag = props.on_drag, .on_drag_end = props.on_drag_end,
                   .on_scroll = props.on_scroll, .on_scroll_x = props.on_scroll_x,
                   .on_hover = props.on_hover, .hover_key = props.hover_key}
    });

    const float px = final_place.x.value_or(0.0f);
    const float py = final_place.y.value_or(0.0f);
    for (const vw::Widget& child : children(ui)) {
        const float dx = props.center_children ? (props.width - child.width) * 0.5f : 0;
        const float dy = props.center_children ? (props.height - child.height) * 0.5f : 0;
        if (px + dx != 0.0f || py + dy != 0.0f) ui.move(child, px + dx, py + dy);
    }

    panel.end = ui.scene().rectangles.size();
    if(props.group_opacity<1.f)ui.fade(panel,std::clamp(props.group_opacity,0.f,1.f));
    return panel;
}

vw::Widget Rectangle(vw::Ui& ui, const RectangleProps& props) {
    facet::Children empty_children(
        [](vw::Ui&) { return std::vector<vw::Widget>{}; },
        ui
    );
    return Rectangle(ui, props, empty_children);
}

vw::Widget Text(vw::Ui& ui, const TextProps& props,
                std::span<const vw::Widget> /*children*/) {
    vw::Color col = text_color(props.color);


    const vw::Placement final_place = resolve_place(props.place, props.depth, true);

    const auto align = text_alignment(props.align);
    const float wrap_width = props.width > 0 && props.max_width > 0
        ? std::min(props.width, props.max_width) : std::max(props.width, props.max_width);
    auto text = ui.text({
        .text = props.text,
        .font = !props.font.empty() ? props.font : props.icon_font ? JES::theme.iconFamily : JES::theme.fontFamily,
        .size = props.size > 0 ? props.size : JES::theme.fs(props.role),
        .weight = props.bold ? vw::weight::bold : vw::weight::regular,
        .color = col, .max_width = wrap_width, .max_lines = props.max_lines,
        .align = align == "center" ? vw::TextAlign::center :
                 align == "end" ? vw::TextAlign::end : vw::TextAlign::start,
        .ellipsize = props.ellipsize == "none" ? vw::TextEllipsize::none :
            props.ellipsize == "start" ? vw::TextEllipsize::start :
            props.ellipsize == "middle" ? vw::TextEllipsize::middle : vw::TextEllipsize::end,
        .pixel_snap = props.pixel_snap,
        .place = final_place
    });
    const float box = props.width > 0 ? props.width : align != "start" ? wrap_width : 0.f;
    if (box > 0 && align != "start") {
        // Older vw builds align lines inside their bitmap but omit the offset
        // of the bitmap within max_width. Newer builds already apply it.
        static const bool vw_positions_block = [] {
            vw::Scene scratch;
            vw::Ui probe(scratch);
            probe.text({.text = "I", .max_width = 100, .align = vw::TextAlign::end});
            return !scratch.rectangles.empty() && scratch.rectangles.back().x > 50;
        }();
        const float native_box = vw_positions_block ? wrap_width : text.width;
        const float offset = std::max(0.f, box - native_box) * (align == "center" ? .5f : 1.f);
        if (offset > 0) ui.move(text, offset, 0);
    }
    if (box > 0) text.width = box;
    return text;
}

vw::Widget Button(vw::Ui& ui, const ButtonProps& props,
                  const facet::Children& children) {
    const bool sub = is_sub_depth(props.depth, 2);

    vw::Color bg_color, hover_color, text_normal;
    const std::string& v = props.variant;

    // A filled+inverting hover can erase a thin geometry morph halfway
    // through. Power keeps its current foreground with a restrained fill.
    const bool power_morph_hover = v == "power-morph";
    const bool thumbnail_hover = JES::theme.light_mode && v == "preview-hover";
    const bool selected_hover = JES::theme.light_mode && v == "selection-hover";
    const bool launcher_hover = JES::theme.light_mode && (v == "launcher-hover" || v == "launcher-selection-hover");
    const bool active_accent_hover = JES::theme.light_mode && v == "selection-accent-hover";
    const bool bar_media_hover = JES::theme.light_mode && v == "bar-media-hover";
    const bool transport_hover = JES::theme.light_mode && v == "transport-hover";

    if (v == "transparent" || thumbnail_hover || selected_hover || bar_media_hover || active_accent_hover || launcher_hover) {
        bg_color    = {0,0,0,0};
        hover_color = JES::theme.accent;
        text_normal = JES::theme.font;
    } else if (v == "ibasic") {
        bg_color    = JES::theme.selection;
        hover_color = JES::theme.selectionInk;
        text_normal = JES::theme.selectionInk;
    } else if (v == "itransparent" || transport_hover) {
        bg_color    = {0,0,0,0};
        hover_color = JES::theme.fontDark;
        text_normal = JES::theme.fontDark;
    } else {
        bg_color    = JES::theme.bg2;
        hover_color = JES::theme.accent;
        text_normal = JES::theme.font;
    }

    if (props.color.empty()) bg_color[3] *= sub ? 0.75f : 0.65f;
    else bg_color = JES::theme.color(props.color);
    hover_color[3] *= 0.85f;
    if (v == "ibasic")
        bg_color[3] = std::lerp(bg_color[3], std::max(bg_color[3], .92f), JES::theme.light_strength);
    else if (bg_color[3] > 0 && props.color.empty())
        bg_color[3] = JES::surface_opacity(JES::theme, bg_color[3]);
    if (JES::theme.light_mode) {
        if (active_accent_hover) {
            hover_color = JES::theme.accent;
            hover_color[3] = 1.f;
        } else if (transport_hover)
            hover_color = JES::light_transport_hover(JES::theme);
        else if (launcher_hover)
            hover_color = JES::light_launcher_hover(JES::theme, v == "launcher-selection-hover");
        else if (bar_media_hover)
            hover_color = JES::light_hover_fill(JES::theme, JES::theme.bg2, .97f, .43f);
        else if (v == "ibasic" || v == "itransparent")
            hover_color = JES::mix(JES::theme.accent, JES::theme.font, .48f);
        else if (thumbnail_hover)
            hover_color = JES::theme.accent;
        else
            hover_color = JES::light_hover_fill(JES::theme, selected_hover ? JES::theme.selection : JES::theme.bg2);
    }

    const float r = resolve_radius(props.radius, props.depth, 2);
    // Для Button внутри Row авто-сдвиг от depth по умолчанию не навязываем,
    // чтобы не ломать горизонтальную ленту кнопок в баре, если place не задан.
    // Но если задан .2 или явный place — применяем.
    const vw::Placement final_place = resolve_place(props.place, props.depth, sub);

    const auto key = props.id.empty() ? std::to_string(ui.scene().rectangles.size()) : props.id;
    auto hover = current_frame ? current_frame->use(key) : std::make_shared<ButtonHover>();
    const auto now = ButtonHover::Clock::now();
    const float amount = props.hover_style ? hover->amount(now) : 0.0f;
    if (props.hover_style && hover->progress(now) < 1 && std::abs(amount - (hover->inside ? 1.0f : 0.0f)) > 0.001f)
        vw::request_animation_continuation();
    auto bg = ui.rectangle({
        .width  = props.width,
        .height = props.height,
        .radius = r,
        .color  = bg_color,
        .input  = {
            .on_click = [on_click = props.on_click](const vw::ClickEvent&) {
                if (on_click) on_click();
            },
            .on_right_click = [on_right_click = props.on_right_click](const vw::ClickEvent&) {
                if (on_right_click) on_right_click();
            },
            .on_middle_click = [on_middle_click = props.on_middle_click](const vw::ClickEvent&) {
                if (on_middle_click) on_middle_click();
            },
            .on_scroll = props.on_scroll,
            .on_hover = [hover, handler = props.on_hover, styled = props.hover_style](bool inside) {
                if (styled) hover->update(inside);
                if (handler) handler(inside);
            },
            .hover_key = key
        }
    });

    const float inset = std::clamp(JES::theme.subInset, 0.0f,
                                   std::max(0.0f, std::min(props.width, props.height) / 2));
    const float left = props.hover_inset_left < 0.f ? inset : std::min(props.hover_inset_left, props.width * .5f);
    const float right = props.hover_inset_right < 0.f ? inset : std::min(props.hover_inset_right, props.width * .5f);
    auto glow = ui.rectangle({
        .width = props.width - left - right,
        .height = props.height - 2 * inset,
        .radius = std::max(0.0f, r - inset),
        .color = {hover_color[0], hover_color[1], hover_color[2],
                  thumbnail_hover ? 0.f : hover_color[3] * amount * (power_morph_hover ? .22f : 1.f)},
        .border_width = thumbnail_hover && amount > 0.f ? 2.f : 0.f,
        .border_color = {hover_color[0], hover_color[1], hover_color[2], hover_color[3] * amount}
    });
    if (left != right) ui.move(glow, (left - right) * .5f, 0.f);
    const auto foreground = bar_media_hover
        ? JES::accent_ink(JES::theme.fontDark, hover_color)
        : JES::theme.light_mode ? text_normal
        : (v == "ibasic" || v == "itransparent") ? JES::theme.accent : JES::theme.fontDark;
    const auto selected_ink = JES::accent_ink(JES::theme.selectionInk,
        JES::mix(JES::theme.selection, JES::theme.accent, amount));
    const TextHover text_hover{power_morph_hover ? 0.f : active_accent_hover ? 1.f : (JES::theme.light_mode && !bar_media_hover ? 0.f : amount),
        active_accent_hover ? selected_ink : foreground};
    const TextHoverScope text_hover_scope(text_hover);
    std::vector<vw::Widget> items{bg, glow};
    for (const vw::Widget& child : children(ui))
        items.push_back(child);

    if (!props.label.empty()) {
        items.push_back(ui.text({
            .text  = props.label,
            .font  = JES::theme.fontFamily,
            .size  = JES::theme.fs("body"),
            .color = active_accent_hover ? selected_ink : JES::mix(text_normal, foreground, amount)
        }));
    }

    // A tile has no clip of its own: intersecting that clip with the outer
    // workspace mask would apply the group's radius to every individual tile.
    return ui.stack(items, {
        .width = props.width, .height = props.height, .place = final_place,
        .clip = v != "workspace"
    });
}

} // namespace JES::spectralium
