#pragma once

#include "terrain_grid.hpp"
#include "unit_motion.hpp"
#include <limits>

namespace deche2 {

// The offline economy QA track intentionally uses synthetic food, rates and sites.
// It exercises the order/credit lifecycle without claiming DE balance or file parity.
class EconomyTrial {
public:
    enum class Work { idle, to_food, gathering, to_store, blocked };
    enum class Order { accepted, no_food, no_route, already_working };
    enum class Train { accepted, insufficient_food, already_queued, at_limit };
    static constexpr unsigned carry_limit=5, gather_ticks=7, train_ticks=48,
                              villager_cost=50, population_limit=8;
    struct State {
        unsigned food, bush_left, carried, villagers, training_remaining;
        bool training, spawn_blocked;
        Work work;
    };

    static std::optional<EconomyTrial> create(TerrainGrid g,Tile worker,Tile bush,Tile town,
                                                unsigned starting_food,unsigned bush_food) {
        if (!valid(g) || !passable(g,worker)||!passable(g,bush)||!passable(g,town) ||
            same(worker,bush)||same(worker,town)||same(bush,town) ||
            bush_food>std::numeric_limits<unsigned>::max()-starting_food) return std::nullopt;
        g.mask[index(g,bush)]=g.mask[index(g,town)]=0;
        return EconomyTrial(std::move(g),worker,bush,town,starting_food,bush_food);
    }

    static EconomyTrial demo() {
        TerrainGrid g{11,8,std::vector<std::uint8_t>(88,1)};
        // Force a short detour between the food and town on the demo board.
        for (int y=1;y<=5;++y) if (y!=4) g.mask[std::size_t(y)*g.width+5]=0;
        return *create(std::move(g),{3,5},{8,3},{2,5},45,23);
    }

    const TerrainGrid &terrain() const { return grid_; }
    Tile bush() const { return bush_; }
    Tile town() const { return town_; }
    UnitState worker() const { return worker_.state(); }
    const std::vector<UnitMotion> &recruits() const { return recruits_; }

    State state() const {
        return {food_,bush_left_,carried_,unsigned(recruits_.size()+1),training_remaining_,
                training_,training_ && !training_remaining_,work_};
    }
    bool active() const {
        return worker_.state().walking || work_==Work::to_food || work_==Work::gathering ||
            work_==Work::to_store || (training_ && training_remaining_!=0) ||
            std::any_of(recruits_.begin(),recruits_.end(),[](const auto &r){return r.state().walking;});
    }

    Order order_gather() {
        if (work_==Work::to_food || work_==Work::to_store || work_==Work::gathering)
            return Order::already_working;
        // Cached cargo is returned first rather than discarded when reissuing orders.
        if(carried_ && (carried_==carry_limit || !bush_left_))
            return route_site(town_,Work::to_store) ? Order::accepted : Order::no_route;
        if(!bush_left_) return Order::no_food;
        return route_site(bush_,Work::to_food) ? Order::accepted : Order::no_route;
    }

    void stop_work() {
        worker_.stop();
        work_=Work::idle;
        gather_progress_=0;
        // A blocked queued recruit may use a tile freed by the next active movement.
    }

    bool spend_food(unsigned quantity) {
        if (!quantity || food_<quantity) return false;
        food_-=quantity;
        return true;
    }

    // Commit construction blocking only after all four cells are legal. The
    // caller checks military orders too; civilian routes are owned here.
    bool reserve_footprint(const std::array<Tile,4> &cells) {
        for(std::size_t i=0;i<cells.size();++i) {
            const auto tile=cells[i];
            if(!passable(grid_,tile) || worker_.reserves(tile) ||
               std::any_of(recruits_.begin(),recruits_.end(),[&](const auto &m){return m.reserves(tile);}))
                return false;
            for(std::size_t j=0;j<i;++j) if(same(cells[j],tile))return false;
        }
        for(auto tile:cells)grid_.mask[index(grid_,tile)]=0;
        return true;
    }

    Train order_train() {
        if(training_) return Train::already_queued;
        if(recruits_.size()+1>=population_limit) return Train::at_limit;
        if(!spend_food(villager_cost)) return Train::insufficient_food;
        training_=true;
        training_remaining_=train_ticks;
        return Train::accepted;
    }

    bool move_recruit(std::size_t index,Tile to) {
        if(index>=recruits_.size() || occupied_by_other(to,&recruits_[index])) return false;
        return recruits_[index].move_to(grid_.width,grid_.height,grid_.mask,to,route_budget())==RouteStatus::found;
    }

    void tick(unsigned count=1) {
        for(unsigned i=0;i<count && active();++i) {
            step_worker();
            for(auto &m:recruits_) m.tick();
            if(training_) {
                if(training_remaining_) --training_remaining_;
                if(!training_remaining_) finish_training();
            }
        }
    }

private:
    static constexpr std::array<Tile,4> offsets{{{1,0},{0,1},{-1,0},{0,-1}}};
    static bool valid(const TerrainGrid &g) {
        return g.width && g.height && g.width<=512 && g.height<=512 &&
               g.mask.size()==std::size_t(g.width)*g.height;
    }
    static bool same(Tile a,Tile b) { return a.x==b.x && a.y==b.y; }
    static std::size_t index(const TerrainGrid &g,Tile t) { return std::size_t(t.y)*g.width+std::size_t(t.x); }
    static bool passable(const TerrainGrid &g,Tile t) {
        return t.x>=0 && t.y>=0 && unsigned(t.x)<g.width && unsigned(t.y)<g.height && g.mask[index(g,t)]!=0;
    }
    static bool neighboring(Tile a,Tile b) {return std::abs(a.x-b.x)+std::abs(a.y-b.y)==1;}
    std::size_t route_budget() const {return grid_.mask.size();}

    EconomyTrial(TerrainGrid g,Tile worker,Tile bush,Tile town,unsigned food,unsigned bush_food):
        grid_(std::move(g)),worker_(worker),bush_(bush),town_(town),food_(food),bush_left_(bush_food) {}

    bool occupied_by_other(Tile t,const UnitMotion *except=nullptr) const {
        const auto covers=[&](const UnitMotion &m) {
            if(&m==except)return false;
            const auto s=m.state();
            return same(s.last_tile,t) || same(s.next_tile,t) || same(m.target(),t);
        };
        return covers(worker_) || std::any_of(recruits_.begin(),recruits_.end(),covers);
    }
    bool route_site(Tile site,Work next) {
        const auto state=worker_.state();
        const bool in_segment=state.fixed.x!=std::int64_t(state.last_tile.x)*UnitMotion::ticks_per_tile ||
                              state.fixed.y!=std::int64_t(state.last_tile.y)*UnitMotion::ticks_per_tile;
        const Tile from=in_segment ? state.next_tile : state.last_tile;
        std::size_t best=std::numeric_limits<std::size_t>::max();
        std::optional<Tile> dest;
        for(auto d:offsets) {
            const Tile t{site.x+d.x,site.y+d.y};
            if(!passable(grid_,t) || occupied_by_other(t,&worker_))continue;
            const auto route=shortest_route(grid_.width,grid_.height,grid_.mask,from,t,route_budget());
            if(route.status==RouteStatus::found && route.tiles.size()<best) {
                best=route.tiles.size();dest=t;
            }
        }
        if(!dest || worker_.move_to(grid_.width,grid_.height,grid_.mask,*dest,route_budget())!=RouteStatus::found) {
            work_=Work::blocked;gather_progress_=0;return false;
        }
        work_=next;gather_progress_=0;return true;
    }

    void step_worker() {
        if(worker_.state().walking) {worker_.tick();return;}
        const auto tile=worker_.state().last_tile;
        if(work_==Work::to_food) {
            if(!neighboring(tile,bush_)) {work_=Work::blocked;return;}
            work_=Work::gathering;return;
        }
        if(work_==Work::gathering) {
            if(!bush_left_ || carried_==carry_limit) {
                if(carried_) route_site(town_,Work::to_store); else work_=Work::idle;
                return;
            }
            if(++gather_progress_==gather_ticks) {++carried_;--bush_left_;gather_progress_=0;}
            return;
        }
        if(work_==Work::to_store) {
            if(!neighboring(tile,town_)) {work_=Work::blocked;return;}
            food_+=carried_;carried_=0;
            if(bush_left_)route_site(bush_,Work::to_food);else work_=Work::idle;
        }
    }

    void finish_training() {
        for(auto d:offsets) {
            const Tile t{town_.x+d.x,town_.y+d.y};
            if(!passable(grid_,t) || occupied_by_other(t))continue;
            recruits_.emplace_back(t);
            training_=false;
            return;
        }
        // Keep the paid job queued at zero. No extra charge and no illegal spawn.
    }

    TerrainGrid grid_;
    UnitMotion worker_;
    Tile bush_,town_;
    std::vector<UnitMotion> recruits_;
    unsigned food_,bush_left_,carried_=0,gather_progress_=0,training_remaining_=0;
    bool training_=false;
    Work work_=Work::idle;
};
}
