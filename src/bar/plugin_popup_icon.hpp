#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <vw/vw.hpp>

namespace JES::plugin_popup_icon {
inline constexpr std::size_t max_side=16;

inline std::optional<vw::Bitmap> parse(const nlohmann::json& data) {
    if (!data.is_object() || data.size()!=3) return std::nullopt;
    const auto side=[&](const char* key)->std::uint32_t {
        const auto v=data.find(key);
        if (v==data.end()) return 0;
        if (v->is_number_unsigned()) {
            const auto dim=v->get<std::uint64_t>();
            return dim>=1 && dim<=max_side?static_cast<std::uint32_t>(dim):0;
        }
        if (!v->is_number_integer()) return 0;
        const auto dim=v->get<std::int64_t>();
        return dim>=1 && dim<=static_cast<std::int64_t>(max_side)?static_cast<std::uint32_t>(dim):0;
    };
    const auto width=side("width"),height=side("height");
    const auto rgba=data.find("rgba");
    if (!width || !height || rgba==data.end() || !rgba->is_string()) return std::nullopt;
    const std::string_view input=rgba->get_ref<const std::string&>();
    const std::size_t bytes=width*height*4;
    if (input.size()!=((bytes+2)/3)*4) return std::nullopt;
    constexpr auto sextet=[](char c)->int {
        if (c>='A' && c<='Z') return c-'A';
        if (c>='a' && c<='z') return c-'a'+26;
        if (c>='0' && c<='9') return c-'0'+52;
        if (c=='+') return 62;
        if (c=='/') return 63;
        return -1;
    };

    // Decode at most 1024 bytes into stack storage before allocating any heap
    // pixels. No file path, codec, decompression or bitmap process is involved.
    std::array<std::uint32_t,max_side*max_side> pixels{};
    const auto add=[&](std::size_t i,int byte) {
        pixels[i/4]|=static_cast<std::uint32_t>(byte)<<((i%4)*8);
    };
    for (std::size_t i=0,out=0;i<input.size();i+=4,out+=3) {
        const int a=sextet(input[i]),b=sextet(input[i+1]);
        if (a<0 || b<0) return std::nullopt;
        add(out,(a<<2)|(b>>4));
        if (out+1==bytes) {
            if ((b&15) || input[i+2]!='=' || input[i+3]!='=') return std::nullopt;
            break;
        }
        const int c=sextet(input[i+2]);
        if (c<0) return std::nullopt;
        add(out+1,((b&15)<<4)|(c>>2));
        if (out+2==bytes) {
            if ((c&3) || input[i+3]!='=') return std::nullopt;
            break;
        }
        const int d=sextet(input[i+3]);
        if (d<0) return std::nullopt;
        add(out+2,((c&3)<<6)|d);
    }
    return vw::Bitmap{.width=width,.height=height,
        .rgba=std::make_shared<const std::vector<std::uint32_t>>(pixels.begin(),pixels.begin()+width*height),
        .rgba16={}};
}

inline bool equal(const std::optional<vw::Bitmap>& a,const std::optional<vw::Bitmap>& b) {
    if (!a || !b) return a.has_value()==b.has_value();
    if (a->width!=b->width || a->height!=b->height || a->rgba16!=b->rgba16) return false;
    return a->rgba==b->rgba || (a->rgba && b->rgba && *a->rgba==*b->rgba);
}

inline vw::Widget paint(vw::Ui& ui,const vw::Bitmap& bitmap,float box,vw::Placement place={}) {
    if (!std::isfinite(box) || box<=0.f || bitmap.width==0 || bitmap.height==0 ||
        bitmap.width>max_side || bitmap.height>max_side || bitmap.rgba16 ||
        !bitmap.rgba || bitmap.rgba->size()!=bitmap.width*bitmap.height) return {};
    box=std::min(box,32.f);
    const auto scale=box/static_cast<float>(std::max(bitmap.width,bitmap.height));
    const auto w=bitmap.width*scale,h=bitmap.height*scale;
    // Leave implicit layout untouched when no explicit placement was requested.
    if (place.x) *place.x+=(box-w)*.5f;
    if (place.y) *place.y+=(box-h)*.5f;
    vw::ImageProps props;
    props.bitmap=bitmap;
    props.width=w;
    props.height=h;
    props.prepared_bitmap=true;
    props.place=place;
    return ui.image(props);
}
} // namespace JES::plugin_popup_icon
