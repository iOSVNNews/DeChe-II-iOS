#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <utility>

namespace deche2 {
struct Tile { int x, y; };
enum class RouteStatus { found, invalid_grid, blocked_endpoint, no_path, budget_exhausted };
struct Route { RouteStatus status; std::vector<Tile> tiles; };

// Deterministic 4-way path through a row-major terrain mask. This prototype
// models one tile-wide unit, not collisions, building footprints or combat.
inline Route shortest_route(unsigned width, unsigned height,
                            const std::vector<std::uint8_t> &passable,
                            Tile start, Tile goal, std::size_t budget) {
    if (!width || !height || width>512 || height>512 ||
        passable.size()!=std::size_t(width)*height) return {RouteStatus::invalid_grid,{}};
    const auto inside=[&](Tile a){
        return a.x>=0 && a.y>=0 && unsigned(a.x)<width && unsigned(a.y)<height;
    };
    const auto id=[&](Tile a){return unsigned(a.y)*width+unsigned(a.x);};
    const auto tile=[&](unsigned i){return Tile{int(i%width),int(i/width)};};
    if (!inside(start) || !inside(goal) || !passable[id(start)] || !passable[id(goal)])
        return {RouteStatus::blocked_endpoint,{}};
    constexpr unsigned unseen=0xffffffffu;
    const unsigned source=id(start), finish=id(goal);
    std::vector<unsigned> predecessor(passable.size(),unseen), queue;
    queue.reserve(passable.size());
    queue.push_back(source);
    predecessor[source]=source;
    constexpr std::array<Tile,4> steps{{{1,0},{-1,0},{0,1},{0,-1}}};
    for (std::size_t i=0;i<queue.size();++i) {
        if (i>=budget) return {RouteStatus::budget_exhausted,{}};
        const auto u=queue[i];
        if (u==finish) {
            std::vector<Tile> path;
            for (auto k=finish;;k=predecessor[k]) {
                path.push_back(tile(k));
                if (k==source) break;
            }
            std::reverse(path.begin(),path.end());
            return {RouteStatus::found,std::move(path)};
        }
        const auto p=tile(u);
        for (const auto step:steps) {
            const Tile q{p.x+step.x,p.y+step.y};
            if (!inside(q)) continue;
            const auto v=id(q);
            if (!passable[v] || predecessor[v]!=unseen) continue;
            predecessor[v]=u;
            queue.push_back(v);
        }
    }
    return {RouteStatus::no_path,{}};
}
}
