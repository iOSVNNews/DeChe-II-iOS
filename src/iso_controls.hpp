#pragma once
#include "unit_motion.hpp"
#include <cmath>
#include <optional>

namespace deche2 {
struct Point { double x, y; };

// Flat-map prototype. Logical screen points, not device pixels; elevated
// terrain must use its rendered surface for picking instead of this inverse.
struct IsoCamera {
    Point origin;
    double half_width, half_height, zoom;
    bool valid() const {
        const auto w=half_width*zoom, h=half_height*zoom;
        return std::isfinite(origin.x) && std::isfinite(origin.y) &&
               half_width>0 && half_height>0 && zoom>0 &&
               w>0 && h>0 && std::isfinite(w) && std::isfinite(h);
    }
    std::optional<Point> project(double x,double y) const {
        if (!valid()) return std::nullopt;
        const Point p{origin.x+(x-y)*(half_width*zoom),origin.y+(x+y)*(half_height*zoom)};
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) return std::nullopt;
        return p;
    }
    std::optional<Point> unproject(Point p) const {
        if (!valid()) return std::nullopt;
        const auto u=(p.x-origin.x)/(half_width*zoom), v=(p.y-origin.y)/(half_height*zoom);
        const Point world{u/2+v/2,v/2-u/2};
        if (!std::isfinite(world.x) || !std::isfinite(world.y)) return std::nullopt;
        return world;
    }
    std::optional<Tile> tile_at(Point p,unsigned width,unsigned height) const {
        if (!width || !height || width>512 || height>512) return std::nullopt;
        const auto world=unproject(p);
        if (!world) return std::nullopt;
        const auto x=std::floor(world->x), y=std::floor(world->y);
        if (!(x>=0 && y>=0 && x<width && y<height)) return std::nullopt;
        return Tile{int(x),int(y)};
    }
};

inline std::optional<RouteStatus> move_on_tap(UnitMotion &unit,const IsoCamera &camera,
                   Point tap,unsigned width,unsigned height,const std::vector<std::uint8_t> &mask,
                   std::size_t budget) {
    const auto goal=camera.tile_at(tap,width,height);
    if (!goal) return std::nullopt;
    return unit.move_to(width,height,mask,*goal,budget);
}
}
