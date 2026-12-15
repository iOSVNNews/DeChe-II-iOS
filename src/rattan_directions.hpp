#pragma once
#include "unit_motion.hpp"
#include <array>
#include <vector>

namespace deche2 {
// DE format order documented by RTS Museum (aoe2-formats). Restricted to
// the known Rattan x1 layout, where DAT specifies 16 directions.
inline constexpr std::array<unsigned,4> rattan_directions{{2,6,10,14}};
inline constexpr unsigned rattan_samples_per_direction=15;
inline double rattan_frame_seconds(bool walking) { return walking ? 2.0/30.0 : .20; }
inline std::vector<unsigned> rattan_samples(bool walking) {
    const unsigned stride=walking ? 30 : 60;
    const unsigned step=walking ? 2 : 4;
    std::vector<unsigned> frames;
    frames.reserve(rattan_samples_per_direction*rattan_directions.size());
    for (auto face:rattan_directions)
        for (unsigned i=0;i<rattan_samples_per_direction;++i)
            frames.push_back(face*stride+i*step);
    return frames;
}
inline unsigned rattan_frame_offset(Facing face) {
    return static_cast<unsigned>(face)*rattan_samples_per_direction;
}
}
