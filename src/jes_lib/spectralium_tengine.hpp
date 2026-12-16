#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// Shared palette interface for JES and the wallpaper indexer.
namespace spectralium {
struct Rgb { double r, g, b; };
struct Seed { double hue=0, chroma=0, coverage=0; bool sparse_accent=false; };
using Roles=std::array<Rgb,8>;
inline constexpr std::array keys{"background1","backgroundAlt1","font","fontDark","accent","accent2","selection","selectionInk"};
Seed analyze(std::span<const uint8_t> rgb,size_t width=96);
Seed fine_subject(std::span<const uint8_t> rgb,size_t width);
bool needs_fine_subject(std::span<const uint8_t> rgb);
std::string hex(Rgb rgb);
namespace tones {
struct Group {double h=0,c=0,l=0,coherence=0;size_t n=0,tiles=0;};
struct Pair {Group main,small;double purity=0; bool split=false,balanced=false;};
struct DarkField {double l=0,h=0,c=0;size_t n=0,tiles=0; bool valid=false;};
Pair examine(std::span<const uint8_t> rgb);
DarkField dark_field(std::span<const uint8_t> rgb,Pair pair);
Seed alternate_spot(std::span<const uint8_t> rgb,Seed first);
}
namespace zones {
struct Rect { double x=0,y=0,w=0,h=0; };
enum class Tier { excluded, supporting, permanent };
struct Zone {
    Rect rect;
    Tier tier=Tier::supporting;
    double importance=1.; // 0 excludes; positive values saturate at 2.
};
}
namespace dual {
using tones::Pair;
struct Fit {Pair pair;double strength=0.;std::array<double,2> placement{};};
inline double ratio(size_t a,size_t b){return double(a)/std::max(size_t(1),b);}
Fit fit_balanced(std::span<const uint8_t> rgb);
}
namespace tengine {
inline constexpr std::size_t sample_width=96, sample_bytes=sample_width*sample_width*3;
struct Fog {
    double dark_hue=0,light_hue=0, dark_strength=0,light_strength=0;
    bool valid=false;
};
enum class Kind { mono, mono_accent, foggy_mono, color, duo, muted_duo };
struct Sample {
    Seed primary{}, secondary{};
    tones::Pair pair{};
    tones::DarkField shade{};
    dual::Fit fit{};
    Fog fog{};
    Kind kind=Kind::mono;
};
struct SpatialVote {std::optional<bool> small;std::string_view tier="none";};
std::string_view flag(Kind kind);
Sample inspect(std::span<const uint8_t> rgb,std::span<const uint8_t> fine={});
Roles render(std::span<const uint8_t> rgb,const Sample& sample,bool light,bool vivid,int option,
             std::span<const zones::Zone> zones={},SpatialVote* out=nullptr);
Roles render_choice(Seed primary,Seed secondary,const tones::Pair& pair,const tones::DarkField& shade,
                    const dual::Fit* fit,bool light,bool vivid,int option);
}
}
