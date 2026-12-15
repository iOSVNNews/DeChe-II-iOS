#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace deche2 {
class AnimationClock {
public:
    // A change from walking to idle (or back) restarts the new pose.
    void advance(double dt,bool walking) {
        if (walking!=walking_) {
            walking_=walking;
            seconds_=0;
            return;
        }
        if (std::isfinite(dt)&&dt>0) seconds_+=std::min(dt,.1);
    }
    bool walking() const {return walking_;}
    std::size_t frame(std::size_t count,double seconds_per_frame) const {
        if (!count || !std::isfinite(seconds_per_frame) || seconds_per_frame<=0) return 0;
        const auto ticks=std::floor(seconds_/seconds_per_frame);
        if (!std::isfinite(ticks)) return 0;
        return static_cast<std::size_t>(std::fmod(ticks,static_cast<double>(count)));
    }
private:
    double seconds_=0;
    bool walking_=false;
};
}
