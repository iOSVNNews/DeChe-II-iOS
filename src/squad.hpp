#pragma once
#include "animation_clock.hpp"
#include "iso_controls.hpp"
#include "terrain_grid.hpp"

namespace deche2 {
inline bool same_tile(Tile a,Tile b) { return a.x==b.x && a.y==b.y; }

struct SquadUnit {
    UnitMotion movement;
    AnimationClock animation;
    bool selected=false;
};

enum class GroupOrderStatus { outside, blocked, nothing_selected, accepted, partial, unreachable };
struct GroupOrder { GroupOrderStatus status; unsigned accepted; };

class Squad {
public:
    static constexpr unsigned max_units=8;
    static std::optional<Squad> create(const TerrainGrid &terrain,unsigned desired) {
        const auto spawn=center_spawn(terrain);
        if (!spawn || !desired) return std::nullopt;
        Squad result;
        std::vector<Tile> connected{*spawn};
        const auto limit=std::min(desired,max_units);
        for (std::size_t i=0;i<connected.size() && connected.size()<limit;++i) {
            const auto p=connected[i];
            for (const auto d:neighbors) {
                const Tile q{p.x+d.x,p.y+d.y};
                if (passable(terrain,q) && !contains(connected,q)) connected.push_back(q);
                if (connected.size()==limit) break;
            }
        }
        for (auto p:connected) result.units_.push_back({UnitMotion(p),{},false});
        result.units_.front().selected=true;
        return result;
    }
    const std::vector<SquadUnit> &units() const { return units_; }
    unsigned count_selected() const {
        return static_cast<unsigned>(std::count_if(units_.begin(),units_.end(),[](const auto &u){return u.selected;}));
    }
    bool select(std::size_t index,bool toggle) {
        if (index>=units_.size()) return false;
        if (!toggle) for (auto &u:units_) u.selected=false;
        units_[index].selected=!toggle || !units_[index].selected;
        return true;
    }
    void select_all() { for (auto &u:units_) u.selected=true; }
    bool walking() const {
        return std::any_of(units_.begin(),units_.end(),[](const auto &u){return u.movement.state().walking;});
    }
    void advance(unsigned ticks) { for (auto &u:units_) u.movement.tick(ticks); }
    void animate(double dt) { for (auto &u:units_) u.animation.advance(dt,u.movement.state().walking); }
    void reset_animation() { for (auto &u:units_) u.animation=AnimationClock{}; }
    void halt_selected() { for (auto &u:units_) if(u.selected) u.movement.stop(); }

    GroupOrder issue(const TerrainGrid &terrain,Tile goal) {
        if (!inside(terrain,goal)) return {GroupOrderStatus::outside,0};
        if (!passable(terrain,goal)) return {GroupOrderStatus::blocked,0};
        const auto selected=count_selected();
        if (!selected) return {GroupOrderStatus::nothing_selected,0};
        std::vector<Tile> taken;
        for (const auto &u:units_) taken.push_back(u.movement.target());
        unsigned accepted=0;
        for (auto &u:units_) {
            if (!u.selected) continue;
            // Keep the previous destination reserved until a new route succeeds.
            const auto previous=u.movement.target();
            const auto it=std::find_if(taken.begin(),taken.end(),[&](Tile p){return same_tile(p,previous);});
            if (it!=taken.end()) taken.erase(it);
            const auto slot=formation_slot(terrain,goal,taken);
            // Try one route per member. A disconnected member keeps its old order.
            const bool success=slot && u.movement.move_to(terrain.width,terrain.height,terrain.mask,*slot,32768)==RouteStatus::found;
            taken.push_back(u.movement.target());
            if (success) ++accepted;
        }
        return {accepted==selected ? GroupOrderStatus::accepted :
                accepted ? GroupOrderStatus::partial : GroupOrderStatus::unreachable,accepted};
    }
private:
    static constexpr std::array<Tile,4> neighbors{{{1,0},{0,1},{-1,0},{0,-1}}};
    static bool inside(const TerrainGrid &g,Tile p) {
        return g.width && g.height && g.width<=512 && g.height<=512 && g.mask.size()==std::size_t(g.width)*g.height &&
               p.x>=0 && p.y>=0 && unsigned(p.x)<g.width && unsigned(p.y)<g.height;
    }
    static bool passable(const TerrainGrid &g,Tile p) {
        return inside(g,p) && g.mask[std::size_t(p.y)*g.width+std::size_t(p.x)]!=0;
    }
    static bool contains(const std::vector<Tile> &v,Tile p) {
        return std::any_of(v.begin(),v.end(),[&](Tile q){return same_tile(q,p);});
    }
    static std::optional<Tile> formation_slot(const TerrainGrid &terrain,Tile goal,
                                              const std::vector<Tile> &taken) {
        for (int r=0;r<=3;++r) for (int y=-r;y<=r;++y) for (int x=-r;x<=r;++x) {
            if (std::abs(x)+std::abs(y)!=r) continue;
            const Tile p{goal.x+x,goal.y+y};
            if (passable(terrain,p) && !contains(taken,p)) return p;
        }
        return std::nullopt;
    }
    std::vector<SquadUnit> units_;
};

inline std::optional<Point> unit_screen_point(const IsoCamera &cam,const SquadUnit &u) {
    auto p=u.movement.state().fixed;
    return cam.project(double(p.x)/UnitMotion::ticks_per_tile+.5,double(p.y)/UnitMotion::ticks_per_tile+.5);
}
inline bool recenter_squad(IsoCamera &cam,const Squad &s,Point viewport) {
    if (!cam.valid() || !std::isfinite(viewport.x) || !std::isfinite(viewport.y) ||
        viewport.x<=0 || viewport.y<=0 || s.units().empty()) return false;
    const auto &units=s.units();
    auto it=std::find_if(units.begin(),units.end(),[](const auto &u){return u.selected;});
    if(it==units.end()) it=units.begin();
    const auto p=unit_screen_point(cam,*it);
    if(!p)return false;
    const double x=cam.origin.x+(viewport.x/2-p->x),y=cam.origin.y+(viewport.y/2-p->y);
    if(!std::isfinite(x)||!std::isfinite(y))return false;
    cam.origin={x,y};
    return true;
}
inline std::optional<std::size_t> unit_at(const Squad &squad,const IsoCamera &cam,Point touch) {
    if (!cam.valid() || !std::isfinite(touch.x) || !std::isfinite(touch.y)) return std::nullopt;
    const double radius=std::clamp(15*std::sqrt(cam.zoom),12.,28.);
    double best=radius*radius;
    std::optional<std::size_t> index;
    for (std::size_t i=0;i<squad.units().size();++i) {
        const auto at=unit_screen_point(cam,squad.units()[i]);
        if (!at) continue;
        const double dx=at->x-touch.x,dy=at->y-touch.y-7*std::sqrt(cam.zoom);
        const auto distance=dx*dx+dy*dy;
        if (distance<best) { best=distance;index=i; }
    }
    return index;
}
}
