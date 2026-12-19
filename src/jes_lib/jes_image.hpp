#pragma once
#include <vw/vw.hpp>
#include <string>

namespace JES::spectralium {

float imageRatio(const std::string& path);

struct ImageProps {
    std::string id;
    std::string path;          // Путь к файлу или URL
    float width  = 0.0f;      // 0 = auto (по размеру изображения)
    float height = 0.0f;      // 0 = auto
    float radius = -1.0f;     // -1 = theme.rad(depth)
    float depth  = -1.0f;     // Поддержка 0, 1, 2... и 0.2, 1.2, 2.2...
    std::string fit = "cover";
    std::string tint_role;     // Nonempty paints the image coverage in this role.
    bool media_fallback = false; // Use the media artwork geometry with a themed fallback.
    bool resize_animated = false; // Reuse cached VW mips instead of refitting every draw size.
    vw::Placement place{};
};

vw::Widget Image(vw::Ui& ui, const ImageProps& props);
struct PickerImageProps {
    vw::Bitmap bitmap;
    float width = 0;
    float height = 0;
    float radius = 0;
    float opacity = 1;
    vw::Placement place{};
};
vw::Widget PickerImage(vw::Ui& ui, const PickerImageProps& props);


} // namespace JES::spectralium
