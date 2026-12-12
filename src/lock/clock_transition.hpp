#pragma once

#include <cmath>

namespace JES {
struct LockClockPose {
    float center_x, center_y, size;
};

inline LockClockPose mix_clock_pose(LockClockPose glance, LockClockPose aod, float mix) {
    return {std::lerp(glance.center_x, aod.center_x, mix),
            std::lerp(glance.center_y, aod.center_y, mix),
            std::lerp(glance.size, aod.size, mix)};
}

inline float lock_clock_left(float center, float minutes_width, float seconds_width, float mix) {
    // At rest, center the visible string. During the transition, move
    // hours and minutes continuously as the seconds lose their weight.
    return center - (minutes_width + seconds_width * (1.f - mix)) * .5f;
}
}
