#include "jes_marquee.hpp"
#include "jes_components.hpp"
#include "jes_theme.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <unordered_map>

namespace JES::spectralium {

namespace {

struct MarqueeTextState {
    std::string last_text;
    float last_viewport = -1.0f;
    std::chrono::steady_clock::time_point start_tp{};
    std::chrono::steady_clock::time_point last_seen{};
    bool has_start = false;
};

std::unordered_map<std::string, MarqueeTextState> marquee_states;

float ease_in_out_sine(float t) {
    return -(std::cos(3.14159265f * t) - 1.0f) * 0.5f;
}

float scroll_offset(const std::string& key, const MarqueeTextProps& props, float viewport,
                    float distance, float duration_extent) {
    float offset = 0.f;
    if (distance > 0.0f) {
        vw::request_animation_continuation();

        const auto now_tp = std::chrono::steady_clock::now();
        auto& st = marquee_states[key];
        st.last_seen = now_tp;

        if (!st.has_start || st.last_text != props.text ||
            std::abs(st.last_viewport - viewport) > 0.5f) {
            st.last_text  = props.text;
            st.last_viewport = viewport;
            st.start_tp   = now_tp;
            st.has_start  = true;
        }

        const double elapsed_sec = std::chrono::duration<double>(now_tp - st.start_tp).count();
        const double pause_sec   = std::max(0.0, static_cast<double>(props.pause_ms) / 1000.0);
        const double leg_sec     = std::max(0.1, static_cast<double>(duration_extent * props.ms_per_px) / 1000.0);
        const double cycle_sec   = pause_sec + leg_sec * 2.0;
        const double elapsed     = std::fmod(std::max(0.0, elapsed_sec), cycle_sec);

        if (elapsed < pause_sec) {
            offset = 0.f;
        } else if (elapsed < pause_sec + leg_sec) {
            const float p = static_cast<float>((elapsed - pause_sec) / leg_sec);
            const float e = ease_in_out_sine(p);
            offset = -distance * e;
        } else {
            const float p = static_cast<float>((elapsed - pause_sec - leg_sec) / leg_sec);
            const float e = ease_in_out_sine(p);
            offset = -distance * (1.f-e);
        }
    }

    return offset;
}

std::vector<std::string> stacked_glyphs(std::string_view text) {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < text.size();) {
        const auto c = static_cast<unsigned char>(text[i]);
        const std::size_t n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
        if (i + n > text.size()) break;
        if (c >= 32 && c != 127) out.emplace_back(text.substr(i, n));
        i += n;
    }
    return out;
}

} // namespace

vw::Widget MarqueeText(vw::Ui& ui, const MarqueeTextProps& props) {
    const float font_size = props.font_size > 0.f ? props.font_size : JES::theme.fs(props.role);
    const float box_h     = (props.height > 0.0f) ? props.height : (font_size + 4.0f);
    const float r         = (props.radius > 0.0f) ? props.radius : 0.0f;

    const vw::Placement final_place = resolve_place(props.place, props.depth, false);

    vw::Color col = text_color(props.color);


    const std::string key = props.mid.empty() ? (props.vertical ? "v:" : "h:") + props.text + ":" + std::to_string(props.width) : props.mid;

    // Рамка — первой, чтобы frame.begin < индекса текста < frame.end.
    auto frame = ui.rectangle({
        .width  = props.width,
        .height = box_h,
        .radius = r,
        .color  = {0.0f, 0.0f, 0.0f, 0.0f},
        .place  = final_place
    });

    const float px = final_place.x.value_or(0.0f);
    const float py = final_place.y.value_or(0.0f);

    if (props.vertical) {
        const auto glyphs = stacked_glyphs(props.text);
        const float step = props.line_step > 0.f ? props.line_step : font_size * 1.15f;
        const float stack_h = float(glyphs.size()) * step;
        const auto align = text_alignment(props.align);
        const float slack = std::max(0.f, box_h - stack_h);
        const float dy = slack * (align == "start" ? 0.f : align == "end" ? 1.f : .5f) +
            scroll_offset(key, props, box_h, std::max(0.f,stack_h-box_h), std::max(0.f,stack_h-box_h));
        // Draw only the rows that can intersect the viewport.
        const auto first = std::min(glyphs.size(),std::size_t(std::max(0.f,std::floor(-dy/step))));
        const auto end = std::min(glyphs.size(),std::size_t(std::max(0.f,std::ceil((box_h-dy)/step))));
        for (auto i = first; i < end; ++i) {
            if (glyphs[i] == " ") continue;
            const float row = py + dy + float(i) * step;
            auto glyph = ui.text({.text=glyphs[i], .font=theme.fontFamily, .size=font_size,
                                  .color=col, .pixel_snap=false, .place={px,row}});
            ui.move(glyph,(props.width-glyph.width)*.5f,(step-glyph.height)*.5f);
        }
    } else {
        auto txt = ui.text({
            .text  = props.text,
            .font  = JES::theme.fontFamily,
            .size  = font_size,
            .color = col,
            // Плавное движение: текст рисуется в дробной позиции, а не
            // прыгает по целым пикселям (нужен свежий vw).
            .pixel_snap = false,
            .place = { px, py }
        });

        // Фактическая геометрия строки. Для смешанного контента
        // (латиница + CJK + корейский) vw берёт максимум по всем
        // задействованным fallback-шрифтам — text_h будет больше font_size.
        const float text_w = txt.width;
        const float text_h = txt.height;

        // Вертикальное центрирование по РЕАЛЬНОЙ высоте.
        //
        // В оригинале было: py - (box_h - font_size) * 0.5f
        // — компенсация шла за счёт номинального размера, а не реальной
        // высоты, поэтому CJK-строки «уезжали» вниз, а латиница вверх.
        //
        // Знак: если vw кладёт текст ВЕРХОМ в place.y — нужен «+».
        // Если у тебя в vw place.y для text — это базлайн/центр/что-то
        // ещё (ты писал «специфика vw»), оставь «−»: с text_h вместо
        // font_size формула всё равно станет корректной, потому что
        // перестанет зависеть от номинала.
        const float dy = +(box_h - text_h) * 0.5f;

        // Горизонтальный маркиз
        const float diff     = props.width - text_w;
        const auto align = text_alignment(props.align);
        const float origin_x = std::max(0.f, diff) * (align == "start" ? 0.f : align == "end" ? 1.f : .5f);

        ui.move(txt, origin_x + scroll_offset(key, props, props.width, std::max(0.f,-diff), text_w), dy);
    }

    if (marquee_states.size() > 64) {
        const auto now_tp = std::chrono::steady_clock::now();
        std::erase_if(marquee_states, [&](const auto& entry) {
            return now_tp - entry.second.last_seen > std::chrono::seconds(10);
        });
    }

    frame.end = ui.scene().rectangles.size();
    const auto& box = ui.scene().rectangles[frame.begin];
    ui.clip(frame, {
        .x      = box.x,
        .y      = box.y,
        .width  = props.width,
        .height = box_h,
        .radius = r
    });

    return frame;
}

} // namespace JES::spectralium
