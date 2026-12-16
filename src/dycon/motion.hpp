#pragma once
#include "dycon/geometry.hpp"
#include <chrono>

namespace JES::dycon {
class Motion {
public:
    using Clock=std::chrono::steady_clock;
    struct Frame { Visual visual; bool tick; float snow_phase=0.f; };

    void reset() { initialized_=false; }
    Frame sample(Glyph target, bool visible, bool active, bool animated, Clock::time_point now) {
        if (!visible) { reset(); return {{target,target,1.f,0.f},false}; }
        if (!initialized_ || !animated) {
            initialized_=true;
            from_=to_=target; changed_=now; last_=now;
            phase_=0.f; rain_phase_=0.f; energy_=0.f;
        }
        const float dt=std::clamp(std::chrono::duration<float>(now-last_).count(),0.f,.10f);
        last_=now;
        if (target!=to_) {
            // Rapid changes choose the dominant previous state rather than
            // queueing stale weather from a burst of cache writes.
            if(now-changed_>std::chrono::milliseconds(170)) from_=to_;
            to_=target; changed_=now;
        }
        const bool moving=animated && active && loops(to_);
        const float goal=moving?1.f:0.f;
        energy_+=std::clamp(goal-energy_,-dt*3.4f,dt*3.4f);
        if(energy_>0.f) {
            phase_=std::fmod(phase_+dt*(2*pi/2.5f),2*pi);
            rain_phase_=std::fmod(rain_phase_+dt/1.18f,1.f);
        }
        const float linear=std::clamp(std::chrono::duration<float>(now-changed_).count()/.36f,0.f,1.f);
        const bool lab_pose=(from_==Glyph::sun && (to_==Glyph::partly || to_==Glyph::cloud))
                         || (to_==Glyph::sun && (from_==Glyph::partly || from_==Glyph::cloud));
        const float mix=from_==to_?1.f:lab_pose?linear:linear*linear*(3.f-2.f*linear);
        const float drift=std::sin(phase_)*energy_*energy_*(3.f-2.f*energy_);
        const float strength=energy_*energy_*(3.f-2.f*energy_);
        return {{from_,to_,mix,drift,rain_phase_,strength},animated&&(moving||energy_>0.f||mix<1.f),phase_/(2.f*pi)};
    }
private:
    bool initialized_=false;
    Glyph from_=Glyph::unknown,to_=Glyph::unknown;
    Clock::time_point changed_{},last_{};
    float energy_=0.f,phase_=0.f,rain_phase_=0.f;
};
} // namespace JES::dycon
