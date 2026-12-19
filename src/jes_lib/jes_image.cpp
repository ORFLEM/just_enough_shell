#include "jes_components.hpp"
#include "jes_theme.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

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

namespace {

// A single square is shared by the popup and both bars. Crop in texture
// coordinates so animated popup sizes do not resample or allocate pixels.
vw::Bitmap cover_slices_bitmap() {
    constexpr unsigned side = 192;
    const auto byte = [](float c) {
        return static_cast<unsigned>(std::lround(255 * std::clamp(c, 0.f, 1.f)));
    };
    const auto pack = [&](vw::Color c) -> std::uint32_t {
        return byte(c[0]) | (byte(c[1]) << 8) | (byte(c[2]) << 16);
    };
    const std::array<std::uint32_t, 3> key{pack(JES::theme.bg2),
        pack(JES::theme.accent), pack(JES::theme.accent2)};
    static std::array<std::uint32_t, 3> last{};
    static vw::Bitmap bitmap;
    if (!bitmap.empty() && key == last) return bitmap;
    auto pixels = std::make_shared<std::vector<std::uint32_t>>(side * side);
    const auto blend = [&](unsigned tone, float mix) {
        std::uint32_t pixel = 0xff000000u;
        for (unsigned shift : {0u, 8u, 16u}) {
            const auto c = std::lerp(float((key[0] >> shift) & 255u),
                                     float((key[tone] >> shift) & 255u), mix);
            pixel |= static_cast<std::uint32_t>(std::lround(c)) << shift;
        }
        return pixel;
    };
    for (unsigned y = 0; y < side; ++y) {
        for (unsigned x = 0; x < side; ++x) {
            const float u = (float(x) + .5f) / side, v = (float(y) + .5f) / side;
            const float t = v - u * .68f;
            unsigned tone = 2;
            float mix = .04f;
            if (t > -.31f && t < -.11f) { tone = 1; mix = .34f; }
            if (t >= .12f && t < .40f) mix = .23f;
            if (t >= .42f && t < .67f) mix = .33f;
            if (std::abs(t + .22f) < .0035f || std::abs(t - .34f) < .0035f)
                { tone = 1; mix = .48f; }
            (*pixels)[y * side + x] = blend(tone, mix);
        }
    }
    last = key;
    bitmap = {.width = side, .height = side, .rgba = std::move(pixels)};
    return bitmap;
}

// VW tint multiplies the source RGB. For symbolic icons use the source's
// coverage alone, so even black strokes take the exact requested theme role.
template <class Pixel>
vw::Pixels icon_coverage(const std::shared_ptr<const std::vector<Pixel>>& source) {
    struct Entry {
        std::weak_ptr<const std::vector<Pixel>> source;
        vw::Pixels coverage;
    };
    static std::vector<Entry> cache;
    for (auto it = cache.begin(); it != cache.end();) {
        auto pixels = it->source.lock();
        if (!pixels) it = cache.erase(it);
        else if (pixels == source) return it->coverage;
        else ++it;
    }
    auto coverage = std::make_shared<std::vector<std::uint32_t>>((source->size() + 3) / 4);
    for (std::size_t i = 0; i < source->size(); ++i) {
        const auto pixel = (*source)[i];
        const auto alpha = static_cast<std::uint32_t>(pixel >> (sizeof(Pixel) * 8 - 8));
        (*coverage)[i / 4] |= alpha << (8 * (i % 4));
    }
    if (cache.size() >= 256) cache.erase(cache.begin());
    cache.push_back({source, coverage});
    return coverage;
}

} // namespace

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
    const auto trace = [&](const char* kind, const vw::Widget& widget) {
        if (!props.media_fallback || !std::getenv("JES_TEST_MEDIA_GEOMETRY")) return;
        const auto& box = ui.scene().rectangles[widget.begin];
        std::cerr << "[jes-cover-geometry] " << kind << ' ' << props.depth << ' '
                  << widget.width << ' ' << widget.height << ' ' << box.x << ' '
                  << box.y << ' ' << box.width << ' ' << box.height << ' ' << box.radius << '\n';
    };
    const auto media_placeholder = [&] {
        if (!props.media_fallback || props.width < 1.f || props.height < 1.f ||
            props.width > 8192.f || props.height > 8192.f) return placeholder();
        auto& rasters = ui.scene().rasters;
        const auto before = rasters.size();
        // File-backed VW artwork truncates its final draw box to whole pixels.
        // Match that box while keeping the same centre crop from the requested size.
        auto widget = ui.image({.bitmap = cover_slices_bitmap(), .width = std::floor(props.width),
            .height = std::floor(props.height), .radius = r, .prepared_bitmap = true, .place = final_place});
        if (rasters.size() > before) {
            const float sx = std::min(1.f, props.width / props.height);
            const float sy = std::min(1.f, props.height / props.width);
            rasters.back().source = {(1.f - sx) * .5f, (1.f - sy) * .5f, sx, sy};
        }
        trace("fallback", widget);
        return widget;
    };
    if (props.path.empty()) return media_placeholder();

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
        auto widget = ui.image({
            .path   = props.path,
            .width  = props.width,
            .height = props.height,
            .fit    = fit,
            .animated = props.resize_animated,
            .radius = r,
            .tint   = props.tint_role.empty() ? vw::Color{1,1,1,1} : text_color(props.tint_role),
            .place  = final_place
        });
        if (!props.tint_role.empty()) {
            auto& raster = ui.scene().rasters.back();
            raster.rgba = raster.rgba16 ? icon_coverage(raster.rgba16) : icon_coverage(raster.rgba);
            raster.rgba16.reset();
            raster.alpha_mask = true;
        }
        trace("art", widget);
        return widget;
    } catch (const std::runtime_error&) {
        return media_placeholder();
    }

}

vw::Widget PickerImage(vw::Ui& ui, const PickerImageProps& props) {
    return ui.image({.bitmap = props.bitmap, .width = props.width, .height = props.height,
                     .radius = props.radius, .tint = {1,1,1,props.opacity},
                     .prepared_bitmap = true, .place = props.place});
}

} // namespace JES::spectralium
