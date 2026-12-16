#pragma once
#include "grid_route.hpp"
#include <cstdint>

namespace deche2 {
enum class Facing : unsigned { southwest=0, southeast=1, northeast=2, northwest=3 };

inline Facing facing_between(Tile from,Tile to,Facing fallback) {
    // A positive world x projects right/down; a positive world y left/down.
    if (to.x>from.x) return Facing::southeast;
    if (to.x<from.x) return Facing::northwest;
    if (to.y>from.y) return Facing::southwest;
    if (to.y<from.y) return Facing::northeast;
    return fallback;
}
struct Position { std::int64_t x, y; };
struct UnitState {
    Tile last_tile, next_tile;
    Position fixed;
    bool walking;
    Facing facing;
};

class UnitMotion {
public:
    static constexpr unsigned ticks_per_tile=16;
    explicit UnitMotion(Tile start): last_(start), path_{start} {}

    RouteStatus move_to(unsigned width,unsigned height,const std::vector<std::uint8_t>& terrain,
                        Tile goal,std::size_t max_visited) {
        // A mid-segment retarget finishes that segment before taking a new road.
        const auto from=phase_ ? path_[index_+1] : last_;
        auto r=shortest_route(width,height,terrain,from,goal,max_visited);
        if (r.status!=RouteStatus::found) return r.status;
        if (phase_) r.tiles.insert(r.tiles.begin(),last_);
        path_=std::move(r.tiles);
        index_=0;
        return RouteStatus::found;
    }

    void stop() {
        if (phase_) path_={last_,path_[index_+1]};
        else path_={last_};
        index_=0;
    }

    void tick(std::uint32_t elapsed=1) {
        while (elapsed && walking()) {
            facing_=facing_between(last_,path_[index_+1],facing_);
            const auto remaining=ticks_per_tile-phase_;
            if (elapsed<remaining) {phase_+=elapsed;return;}
            elapsed-=remaining;
            phase_=0;
            last_=path_[++index_];
        }
    }

    Tile target() const {return path_.back();}

    bool reserves(Tile tile) const {
        return std::any_of(path_.begin()+static_cast<std::ptrdiff_t>(index_),path_.end(),
            [=](Tile p){return p.x==tile.x && p.y==tile.y;});
    }

    UnitState state() const {
        const auto next=walking() ? path_[index_+1] : last_;
        const auto p=[](int a,int b,unsigned phase) {
            return std::int64_t(a)*ticks_per_tile+(std::int64_t(b)-a)*phase;
        };
        return {last_,next,{p(last_.x,next.x,phase_),p(last_.y,next.y,phase_)},walking(),facing_between(last_,next,facing_)};
    }

private:
    bool walking() const {return index_+1<path_.size();}
    Tile last_;
    std::vector<Tile> path_;
    std::size_t index_=0;
    unsigned phase_=0;
    Facing facing_=Facing::southwest;
};
}
