#pragma once
#include "dycon/geometry.hpp"
#include <chrono>

namespace JES::dycon {

// One clock for all instances of a weather glyph, independent of surface and size.
inline bool weather_loop(Visual& v, bool enabled, double seconds) {
    v.drift=0.f;
    v.rain_phase=0.f;
    v.rain_strength=0.f;
    v.snow_phase=-1.f;
    if (!enabled || !(loops(v.to) || (v.mix<1.f && loops(v.from)))) return false;
    v.rain_strength=1.f;
    v.rain_phase=static_cast<float>(std::fmod(seconds,1.18)/1.18);
    v.snow_phase=static_cast<float>(std::fmod(seconds,2.50)/2.50);
    return true;
}

class WeatherTransition {
public:
    using Clock=std::chrono::steady_clock;
    Visual sample(Glyph target, bool transitions, Clock::time_point now) {
        if (!initialized_ || !transitions) {
            initialized_=true;
            from_=to_=target;
            changed_=now;
        } else if (target!=to_) {
            if (now-changed_>std::chrono::milliseconds(170)) from_=to_;
            to_=target;
            changed_=now;
        }
        const float linear=std::clamp(std::chrono::duration<float>(now-changed_).count()/.36f,0.f,1.f);
        const bool sun_cloud=(from_==Glyph::sun && (to_==Glyph::partly || to_==Glyph::cloud))
                          || (to_==Glyph::sun && (from_==Glyph::partly || from_==Glyph::cloud));
        return {.from=from_,.to=to_,.mix=from_==to_?1.f:sun_cloud?linear:linear*linear*(3.f-2.f*linear)};
    }
private:
    bool initialized_=false;
    Glyph from_=Glyph::unknown,to_=Glyph::unknown;
    Clock::time_point changed_{};
};
} // namespace JES::dycon
