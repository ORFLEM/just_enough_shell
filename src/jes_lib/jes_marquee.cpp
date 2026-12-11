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
    float last_width = -1.0f;
    std::chrono::steady_clock::time_point start_tp{};
    std::chrono::steady_clock::time_point last_seen{};
    bool has_start = false;
};

std::unordered_map<std::string, MarqueeTextState> marquee_states;

float ease_in_out_sine(float t) {
    return -(std::cos(3.14159265f * t) - 1.0f) * 0.5f;
}

} // namespace

vw::Widget MarqueeText(vw::Ui& ui, const MarqueeTextProps& props) {
    const float font_size = JES::theme.fs(props.role);
    const float box_h     = (props.height > 0.0f) ? props.height : (font_size + 4.0f);
    const float r         = (props.radius > 0.0f) ? props.radius : 0.0f;

    const vw::Placement final_place = resolve_place(props.place, props.depth, false);

    vw::Color col = text_color(props.color);


    const std::string key = props.mid.empty() ? props.text + ":" + std::to_string(props.width) : props.mid;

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
    const float dest_x   = (diff < 0.0f) ? diff : origin_x;

    float offset_x = origin_x;

    if (diff < 0.0f && text_w > 0.0f) {
        vw::request_animation_continuation();

        const auto now_tp = std::chrono::steady_clock::now();
        auto& st = marquee_states[key];
        st.last_seen = now_tp;

        if (!st.has_start || st.last_text != props.text ||
            std::abs(st.last_width - props.width) > 0.5f) {
            st.last_text  = props.text;
            st.last_width = props.width;
            st.start_tp   = now_tp;
            st.has_start  = true;
        }

        const double elapsed_sec = std::chrono::duration<double>(now_tp - st.start_tp).count();
        const double pause_sec   = std::max(0.0, static_cast<double>(props.pause_ms) / 1000.0);
        const double leg_sec     = std::max(0.1, static_cast<double>(text_w * props.ms_per_px) / 1000.0);
        const double cycle_sec   = pause_sec + leg_sec * 2.0;
        const double elapsed     = std::fmod(std::max(0.0, elapsed_sec), cycle_sec);

        if (elapsed < pause_sec) {
            offset_x = origin_x;
        } else if (elapsed < pause_sec + leg_sec) {
            const float p = static_cast<float>((elapsed - pause_sec) / leg_sec);
            const float e = ease_in_out_sine(p);
            offset_x = origin_x + (dest_x - origin_x) * e;
        } else {
            const float p = static_cast<float>((elapsed - pause_sec - leg_sec) / leg_sec);
            const float e = ease_in_out_sine(p);
            offset_x = dest_x + (origin_x - dest_x) * e;
        }
    }

    // Один сдвиг: и горизонтальный маркиз, и вертикальное центрирование.
    ui.move(txt, offset_x, dy);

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
