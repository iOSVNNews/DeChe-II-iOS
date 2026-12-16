#pragma once
#include "iso_controls.hpp"
#include "terrain_grid.hpp"

namespace deche2 {
struct BoardViewport {
    Point focus{};
    double scale=1;
    static constexpr double nominal_points_per_tile=26;

    void center(Point at,const TerrainGrid &g) {
        if(!std::isfinite(at.x)||!std::isfinite(at.y))return;
        focus={std::clamp(at.x,0.,double(g.width)),std::clamp(at.y,0.,double(g.height))};
    }
    double cell(Point size,const TerrainGrid &g)const {
        if(!g.width||!g.height||!std::isfinite(size.x)||!std::isfinite(size.y)||size.x<=0||size.y<=0||
           !std::isfinite(scale)||scale<=0)return 0;
        return std::min({size.x/11.,size.y/8.,nominal_points_per_tile})*scale;
    }
    void pan(Point pixels,Point size,const TerrainGrid &g){
        const auto p=cell(size,g);if(p>0)center({focus.x-pixels.x/p,focus.y-pixels.y/p},g);
    }
    Point project(Point location,Point size,const TerrainGrid &g)const {
        const auto p=cell(size,g);
        return {size.x/2+(location.x-focus.x)*p,size.y/2+(location.y-focus.y)*p};
    }
    std::optional<Point> unproject(Point pixel,Point size,const TerrainGrid &g)const {
        const auto p=cell(size,g);
        if(p<=0||!std::isfinite(pixel.x)||!std::isfinite(pixel.y))return std::nullopt;
        return Point{focus.x+(pixel.x-size.x/2)/p,focus.y+(pixel.y-size.y/2)/p};
    }
    std::optional<Tile> tile_at(Point pixel,Point size,const TerrainGrid &g)const{
        if(pixel.x<0||pixel.y<0||pixel.x>=size.x||pixel.y>=size.y)return std::nullopt;
        const auto q=unproject(pixel,size,g);
        if(!q||q->x<0||q->y<0||q->x>=g.width||q->y>=g.height)return std::nullopt;
        return Tile{int(q->x),int(q->y)};
    }
};
}
