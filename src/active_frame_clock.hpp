#pragma once
#include <algorithm>
#include <cmath>
#include <optional>

namespace deche2 {
struct FrameAdvance { unsigned ticks=0; double elapsed=0; };
class ActiveFrameClock {
public:
    void reset() { last_.reset();fraction_=0; }
    FrameAdvance sample(double now,bool active) {
        if (!active || !std::isfinite(now)) {reset();return {};}
        if (!last_) {last_=now;return {};}
        const double diff=now-*last_;
        last_=now;
        if (!std::isfinite(diff) || diff<0 || diff>.25) {fraction_=0;return {};}
        const double dt=std::min(diff,.1);
        fraction_+=dt*48;
        const auto ticks=static_cast<unsigned>(fraction_);
        fraction_-=ticks;
        return {ticks,dt};
    }
private:
    std::optional<double> last_;
    double fraction_=0;
};
}
