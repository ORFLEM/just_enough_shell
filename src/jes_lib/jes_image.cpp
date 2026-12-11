#include "jes_components.hpp"
#include "jes_theme.hpp"
#include <algorithm>

namespace JES::spectralium {

float imageRatio(const std::string& path) {
    const auto size = vw::image_size(path);

    if (!size || size->second <= 0.0f)
        return 1.0f;

    return size->first / size->second;
}

vw::Widget Image(vw::Ui& ui, const ImageProps& props) {
    const float r = resolve_radius(props.radius, props.depth, 1);
    const bool sub = is_sub_depth(props.depth, 1);
    // Для Image авто-сдвиг включаем только при .2 (контурный инсет),
    // чтобы картинки внутри Row/Button не уезжали без спроса
    const vw::Placement final_place = resolve_place(props.place, props.depth, sub);

    if (props.path.empty()) {
        return ui.rectangle({
            .width  = props.width,
            .height = props.height,
            .radius = r,
            .color  = {0.0f, 0.0f, 0.0f, 0.0f},
            .place  = final_place
        });
    }

    vw::ImageFit fit;
    if (props.fit == "aspect") {
        fit = vw::ImageFit::aspect;
    } else if (props.fit == "cover") {
        fit = vw::ImageFit::cover;
    } else if (props.fit == "contain") {
        fit = vw::ImageFit::contain;
    } else {
        fit = vw::ImageFit::stretch;
    }
    return ui.image({
        .path   = props.path,
        .width  = props.width,
        .height = props.height,
        .fit    = fit,
        .radius = r,
        .tint   = props.tint_role.empty() ? vw::Color{1,1,1,1} : text_color(props.tint_role),
        .place  = final_place
    });

}

vw::Widget PickerImage(vw::Ui& ui, const PickerImageProps& props) {
    return ui.image({.bitmap = props.bitmap, .width = props.width, .height = props.height,
                     .radius = props.radius, .tint = {1,1,1,props.opacity},
                     .prepared_bitmap = true, .place = props.place});
}

} // namespace JES::spectralium
