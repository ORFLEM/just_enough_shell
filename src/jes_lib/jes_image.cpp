#include "jes_components.hpp"
#include "jes_theme.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace JES::spectralium {

namespace {

std::optional<float> jpeg_ratio(std::ifstream& file) {
  const auto be16 = [&]() {
    const int high = file.get(), low = file.get();
    return high < 0 || low < 0 ? -1 : (high << 8) | low;
  };
  // Frame headers often come after large EXIF or quantization segments.
  // Seek across their payloads instead of reading the image into memory.
  while (file.get() == 0xff) {
    int marker;
    do { marker = file.get(); } while (marker == 0xff);
    if (marker <= 0 || marker == 0xd9 || marker == 0xda) break;
    if (marker == 0x01 || (marker >= 0xd0 && marker <= 0xd7)) continue;
    const int length = be16();
    if (length < 2) break;
    const bool sof = marker >= 0xc0 && marker <= 0xcf &&
                     marker != 0xc4 && marker != 0xc8 && marker != 0xcc;
    if (sof) {
      if (length < 8 || file.get() < 0) break;
      const int height = be16(), width = be16();
      if (width > 0 && height > 0) return static_cast<float>(width) / height;
      break;
    }
    file.seekg(length - 2, std::ios::cur);
  }
  return std::nullopt;
}

} // namespace

float imageRatio(const std::string& path) {
    if (path.empty()) return 1.0f;
    try {
        // The pinned VW image_size probes only the first 64 bytes, then can
        // mistake a JPEG with a later SOF marker for an unmarked TGA.
        std::ifstream file(path, std::ios::binary);
        if (!file) return 1.0f;
        if (file.get() == 0xff && file.get() == 0xd8)
            return jpeg_ratio(file).value_or(1.0f);
        const auto size = vw::image_size(path);
        if (size && size->second > 0.0f) return size->first / size->second;
    } catch (const std::runtime_error&) {
        // Media metadata may point to a deleted or unreadable cover.
    }
    return 1.0f;
}

vw::Widget Image(vw::Ui& ui, const ImageProps& props) {
    const float r = resolve_radius(props.radius, props.depth, 1);
    const bool sub = is_sub_depth(props.depth, 1);
    // Для Image авто-сдвиг включаем только при .2 (контурный инсет),
    // чтобы картинки внутри Row/Button не уезжали без спроса
    const vw::Placement final_place = resolve_place(props.place, props.depth, sub);

    const auto placeholder = [&] {
        return ui.rectangle({
            .width  = props.width,
            .height = props.height,
            .radius = r,
            .color  = {0.0f, 0.0f, 0.0f, 0.0f},
            .place  = final_place
        });
    };
    if (props.path.empty()) return placeholder();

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
    try {
        return ui.image({
            .path   = props.path,
            .width  = props.width,
            .height = props.height,
            .fit    = fit,
            .radius = r,
            .tint   = props.tint_role.empty() ? vw::Color{1,1,1,1} : text_color(props.tint_role),
            .place  = final_place
        });
    } catch (const std::runtime_error&) {
        return placeholder();
    }

}

vw::Widget PickerImage(vw::Ui& ui, const PickerImageProps& props) {
    return ui.image({.bitmap = props.bitmap, .width = props.width, .height = props.height,
                     .radius = props.radius, .tint = {1,1,1,props.opacity},
                     .prepared_bitmap = true, .place = props.place});
}

} // namespace JES::spectralium
