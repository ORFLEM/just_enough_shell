#pragma once

#include "jes_lib/spectralium_tengine.hpp"
#include <numeric>

namespace JES::video_theme {
namespace sp = ::spectralium;
inline std::string aspect(unsigned w, unsigned h) {
    if (!w || !h) return {};
    const auto divisor=std::gcd(w,h);
    return std::to_string(w/divisor)+"/"+std::to_string(h/divisor);
}
inline std::string crop_filter(std::string_view aspect) {
    const std::string ratio(aspect);
    return "crop=w='min(iw,ih*("+ratio+"))':h='min(ih,iw/("+ratio+"))':exact=1,";
}
struct Result {
    sp::Seed seed;
    sp::tengine::Sample special;
    std::array<uint8_t,sp::tengine::sample_bytes> visible{};
    bool visible_ready=false;
    std::string_view flag() const {
        if (special.kind==sp::tengine::Kind::duo || special.kind==sp::tengine::Kind::muted_duo ||
            special.kind==sp::tengine::Kind::foggy_mono) return sp::tengine::flag(special.kind);
        return seed.sparse_accent ? "mono_accent" : seed.chroma==0. ? "mono" : "color";
    }
    bool has_special() const { return flag()=="duo" || flag()=="foggy_mono"; }
};
// Input is the first JPEG sample, not the live decoder. Preserve full-frame
// sparse subject priority and the old Mono/Color roles unless RC3 detects one
// of the two new modes in the frame that is visible after center-cover.
template<class ReadPixels>
Result inspect(std::span<const uint8_t> full, std::string_view aspect, ReadPixels&& pixels) {
    Result out;
    out.seed=sp::analyze(full);
    if (out.seed.chroma==0. && sp::needs_fine_subject(full)) {
        std::vector<uint8_t> fine(384*384*3);
        if (pixels(fine,384,{})) {
            const auto refined=sp::fine_subject(fine,384);
            if (refined.sparse_accent) out.seed=refined;
        }
    }
    if (aspect.empty()) return out;
    const auto crop=crop_filter(aspect);
    if (!pixels(out.visible,96,crop)) return out;
    out.visible_ready=true;
    if (out.seed.sparse_accent) return out;
    const auto visible_seed=sp::analyze(out.visible);
    std::vector<uint8_t> fine;
    if (visible_seed.sparse_accent || (visible_seed.chroma==0. && sp::needs_fine_subject(out.visible))) {
        fine.resize(384*384*3);
        if (!pixels(fine,384,crop)) fine.clear();
    }
    out.special=sp::tengine::inspect(out.visible,fine);
    return out;
}
} // namespace JES::video_theme
