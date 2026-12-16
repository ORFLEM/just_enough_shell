#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>

namespace JES {

struct GeometryMotion {
    using Clock = std::chrono::steady_clock;
    // wtw, spacing, margins, barHeight
    using Values = std::array<float,4>;
    Values start{}, end{};
    Clock::time_point changed{};
    std::chrono::duration<float> length{};
    bool running=false;

    Values advance(Clock::time_point now) {
        if (!running) return end;
        const auto elapsed=std::chrono::duration<float>(now-changed).count();
        const float u=std::clamp(elapsed/length.count(),0.f,1.f);
        if(u>=1.f){running=false;return end;}
        const float progress=u*u*(3.f-2.f*u);
        Values out{};
        for(std::size_t i=0;i<out.size();++i) out[i]=std::lerp(start[i],end[i],progress);
        return out;
    }

    Values target(Values shown,Values wanted,Clock::time_point now,float seconds) {
        if(seconds<=0.f){running=false;start=end=wanted;return end;}
        if(running) {
            if(end==wanted)return advance(now);
            shown=advance(now);
        }
        start=shown;end=wanted;changed=now;length=std::chrono::duration<float>(seconds);
        running=start!=end;
        return running?start:end;
    }
};
}
