#pragma once
#include "grid_route.hpp"
#include <optional>
#include <cstdlib>

namespace deche2 {
struct TerrainGrid {
    unsigned width,height;
    std::vector<std::uint8_t> mask;
};
inline constexpr std::size_t max_grid_bytes=8+512*512;
inline std::optional<TerrainGrid> parse_terrain_grid(const std::uint8_t *p,std::size_t size) {
    if (!p || size<8 || size>max_grid_bytes || p[0]!='D' || p[1]!='2' || p[2]!='G' || p[3]!='1')
        return std::nullopt;
    const unsigned w=p[4]+256u*p[5],h=p[6]+256u*p[7];
    if (!w || !h || w>512 || h>512 || size!=8+std::size_t(w)*h ||
        std::any_of(p+8,p+size,[](auto v){return v>1;})) return std::nullopt;
    return TerrainGrid{w,h,{p+8,p+size}};
}
inline std::optional<Tile> center_spawn(const TerrainGrid &g) {
    if (!g.width || !g.height || g.width>512 || g.height>512 ||
        g.mask.size()!=std::size_t(g.width)*g.height) return std::nullopt;
    std::optional<Tile> best;
    unsigned best_distance=1025;
    for (unsigned y=0;y<g.height;++y) for (unsigned x=0;x<g.width;++x) {
        if (!g.mask[std::size_t(y)*g.width+x]) continue;
        const auto dx=std::abs(int(x)-int(g.width/2)),dy=std::abs(int(y)-int(g.height/2));
        if (unsigned(dx+dy)<best_distance) {
            best_distance=unsigned(dx+dy);
            best=Tile{int(x),int(y)};
        }
    }
    return best;
}
}
