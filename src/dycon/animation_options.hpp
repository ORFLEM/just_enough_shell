#pragma once

namespace JES::dycon {

struct AnimationOptions {
    bool animated = true;      // Icon effects such as precipitation and spin.
    bool transitions = true;   // Interpolation between icon states.
};

// Only the UI thread reads/writes this, including when config is reloaded.
inline AnimationOptions animation_options;

inline double transition_duration(double base, float global_scale) {
    return animation_options.transitions && global_scale>0.f ? base*global_scale : 0.;
}

} // namespace JES::dycon
