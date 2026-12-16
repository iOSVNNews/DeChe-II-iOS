#pragma once
#include "economy_trial.hpp"

namespace deche2 {
enum class TrialSide { player, rival };
enum class TrialResult { playing, victory, defeat, draw };

struct TrialUnitSpec {
    Tile tile;
    TrialSide side;
    unsigned hp=24, strike=6;
};

// Deliberately small deterministic skirmish for QA. No balance or campaign
// parity, saves, multi-tile collisions, fog, ranged attacks or online state.
class SkirmishTrial {
public:
    static constexpr unsigned troop_cost=50, train_time=55, strike_delay=24, max_units=12;
    enum class Train { accepted, insufficient, busy, at_limit, barracks_needed, barracks_building, ended };
    enum class Build { accepted, invalid_site, occupied, builder_needed, already_placed, insufficient, ended };
    static constexpr unsigned barracks_cost=175,barracks_time=144;
    struct Barracks { Tile northwest; unsigned remaining; };
    struct Fighter {
        UnitMotion motion;
        TrialSide side;
        unsigned hp,max_hp,strike,cooldown=0;
        std::optional<std::size_t> target;
        std::optional<Tile> last_enemy_tile;
    };

    static std::optional<SkirmishTrial> create(EconomyTrial economy,
                                             const std::vector<TrialUnitSpec> &spec,
                                             unsigned ai_start) {
        if(spec.size()<2 || spec.size()>max_units)return std::nullopt;
        SkirmishTrial out(std::move(economy),ai_start);
        for(const auto &u:spec) {
            if(!u.hp || u.hp>1000 || !u.strike || u.strike>100 ||
               !out.passable(u.tile) || out.occupied(u.tile))return std::nullopt;
            out.units_.push_back({UnitMotion(u.tile),u.side,u.hp,u.hp,u.strike,0,std::nullopt,std::nullopt});
        }
        if(!out.living(TrialSide::player)||!out.living(TrialSide::rival))return std::nullopt;
        return out;
    }

    static SkirmishTrial demo() {
        return *create(EconomyTrial::demo(),
          {{{2,4},TrialSide::player,36,8},{{8,5},TrialSide::rival,20,4},
           {{9,5},TrialSide::rival,20,4}},440);
    }

    const EconomyTrial &economy()const{return economy_;}
    const std::vector<Fighter> &fighters()const{return units_;}
    TrialResult result()const{return result_;}
    unsigned elapsed()const{return elapsed_;}
    bool training()const{return queued_;}
    bool blocked_spawn()const{return queued_&&!remaining_;}
    unsigned living(TrialSide side)const {
        return unsigned(std::count_if(units_.begin(),units_.end(),[&](const auto &u){return u.hp && u.side==side;}));
    }

    unsigned wood()const{return wood_;}
    const std::optional<Barracks> &barracks()const{return barracks_;}

    bool gather(){
        return result_==TrialResult::playing && !(barracks_&&barracks_->remaining) &&
               economy_.order_gather()==EconomyTrial::Order::accepted;
    }

    Build place_barracks(Tile site) {
        if(result_!=TrialResult::playing)return Build::ended;
        if(barracks_)return Build::already_placed;
        if(wood_<barracks_cost)return Build::insufficient;
        if(site.x<0 || site.y<0 || unsigned(site.x)>=grid().width-1 || unsigned(site.y)>=grid().height-1)
            return Build::invalid_site;
        const std::array<Tile,4> footprint{{site,{site.x+1,site.y},{site.x,site.y+1},{site.x+1,site.y+1}}};
        for(auto tile:footprint){
            if(!passable(tile))return Build::invalid_site;
            for(const auto &u:units_)if(u.hp&&u.motion.reserves(tile))return Build::occupied;
        }
        const auto worker=economy_.worker();
        if(worker.walking || economy_.state().work!=EconomyTrial::Work::idle ||
           !std::any_of(footprint.begin(),footprint.end(),[&](Tile t){return dist(t,worker.last_tile)==1;}))
            return Build::builder_needed;
        if(!economy_.reserve_footprint(footprint))return Build::occupied;
        wood_-=barracks_cost;
        barracks_=Barracks{site,barracks_time};
        return Build::accepted;
    }

    Train train() {
        if(result_!=TrialResult::playing)return Train::ended;
        if(queued_)return Train::busy;
        if(!barracks_)return Train::barracks_needed;
        if(barracks_->remaining)return Train::barracks_building;
        if(units_.size()>=max_units)return Train::at_limit;
        if(!economy_.spend_food(troop_cost))return Train::insufficient;
        queued_=true;remaining_=train_time;
        return Train::accepted;
    }

    bool move(std::size_t actor,Tile goal) {
        if(!owned(actor) || !passable(goal) || occupied(goal,actor))return false;
        auto &u=units_[actor];
        if(u.motion.move_to(grid().width,grid().height,grid().mask,goal,budget())!=RouteStatus::found)return false;
        u.target.reset();u.last_enemy_tile.reset();return true;
    }

    bool attack(std::size_t actor,std::size_t enemy) {
        if(!owned(actor)||!alive(enemy)||units_[enemy].side!=TrialSide::rival)return false;
        auto &u=units_[actor];
        const auto destination=units_[enemy].motion.state().last_tile;
        if(!within(u,units_[enemy])&&!set_route_adjacent(actor,destination))return false;
        u.target=enemy;u.last_enemy_tile=destination;return true;
    }

    void tick(unsigned steps=1) {
        while(steps-- && result_==TrialResult::playing)step();
    }

private:
    SkirmishTrial(EconomyTrial e,unsigned start):economy_(std::move(e)),ai_start_(start) {}
    static constexpr std::array<Tile,4> adjacent{{{1,0},{0,1},{-1,0},{0,-1}}};
    static constexpr std::size_t invalid_id=std::numeric_limits<std::size_t>::max();
    static bool eq(Tile a,Tile b){return a.x==b.x&&a.y==b.y;}
    static unsigned dist(Tile a,Tile b){return unsigned(std::abs(a.x-b.x)+std::abs(a.y-b.y));}
    const TerrainGrid &grid()const{return economy_.terrain();}
    std::size_t budget()const{return grid().mask.size();}
    bool passable(Tile t)const{
        const auto &g=grid();
        return t.x>=0&&t.y>=0&&unsigned(t.x)<g.width&&unsigned(t.y)<g.height&&g.mask[std::size_t(t.y)*g.width+std::size_t(t.x)];
    }
    bool alive(std::size_t actor)const{return actor<units_.size()&&units_[actor].hp>0;}
    bool owned(std::size_t actor)const{return result_==TrialResult::playing&&alive(actor)&&units_[actor].side==TrialSide::player;}
    bool occupied(Tile t,std::size_t self=invalid_id)const{
        const auto w=economy_.worker();
        if(eq(w.last_tile,t)||eq(w.next_tile,t))return true;
        for(std::size_t j=0;j<units_.size();++j)if(j!=self&&alive(j)){
            const auto s=units_[j].motion.state();
            if(eq(s.last_tile,t)||eq(s.next_tile,t)||eq(units_[j].motion.target(),t))return true;
        }
        return false;
    }

    // The two centres must share a row/column (or be on the same tile);
    // never apply diagonal proximity damage through a blocked corner.
    static bool within(const Fighter &a,const Fighter &b){
        const auto p=a.motion.state().fixed,q=b.motion.state().fixed;
        const auto dx=std::int64_t(std::abs(p.x-q.x)),dy=std::int64_t(std::abs(p.y-q.y));
        return (dx==0||dy==0)&&dx+dy<=UnitMotion::ticks_per_tile;
    }

    bool set_route_adjacent(std::size_t actor,Tile enemy) {
        auto &u=units_[actor];const auto s=u.motion.state();
        const bool mid=s.fixed.x!=std::int64_t(s.last_tile.x)*UnitMotion::ticks_per_tile ||
                       s.fixed.y!=std::int64_t(s.last_tile.y)*UnitMotion::ticks_per_tile;
        const Tile start=mid?s.next_tile:s.last_tile;
        std::optional<Tile> best;std::size_t length=std::numeric_limits<std::size_t>::max();
        for(auto d:adjacent){
            const Tile t{enemy.x+d.x,enemy.y+d.y};
            if(!passable(t)||occupied(t,actor))continue;
            const auto probe=shortest_route(grid().width,grid().height,grid().mask,start,t,budget());
            if(probe.status==RouteStatus::found && probe.tiles.size()<length){
                best=t;length=probe.tiles.size();
            }
        }
        return best && u.motion.move_to(grid().width,grid().height,grid().mask,*best,budget())==RouteStatus::found;
    }

    void finish_train(){
        // A barracks occupies 2×2: try its eight cardinal perimeter tiles.
        // Retain the paid order if every exit is blocked; retry on the next tick.
        const auto [x,y]=barracks_->northwest;
        const std::array<Tile,8> exits{{{x,y-1},{x+1,y-1},{x+2,y},{x+2,y+1},
                                        {x+1,y+2},{x,y+2},{x-1,y+1},{x-1,y}}};
        for(const auto t:exits){
            if(!passable(t)||occupied(t))continue;
            units_.push_back({UnitMotion(t),TrialSide::player,30,30,8,0,std::nullopt,std::nullopt});
            queued_=false;return;
        }
    }

    std::optional<std::size_t> nearest_player(const Fighter &unit)const{
        std::optional<std::size_t> best;
        auto best_distance=std::numeric_limits<unsigned>::max();
        for(std::size_t i=0;i<units_.size();++i)if(alive(i)&&units_[i].side==TrialSide::player){
            const unsigned distance=dist(unit.motion.state().last_tile,units_[i].motion.state().last_tile);
            if(distance<best_distance){best=i;best_distance=distance;}
        }
        return best;
    }

    void step(){
        if(elapsed_!=std::numeric_limits<unsigned>::max())++elapsed_;
        economy_.tick();
        if(barracks_&&barracks_->remaining)--barracks_->remaining;
        if(queued_){if(remaining_)--remaining_;if(!remaining_)finish_train();}
        for(auto &u:units_) if(u.hp){u.motion.tick();if(u.cooldown)--u.cooldown;}
        std::array<unsigned,max_units> hit{};
        for(std::size_t i=0;i<units_.size();++i){
            auto &u=units_[i];if(!u.hp)continue;
            const bool ai=u.side==TrialSide::rival;
            if(ai && elapsed_>=ai_start_ && (!u.target || !alive(*u.target))) {
                u.target=nearest_player(u);u.last_enemy_tile.reset();
            }
            if(!u.target)continue;
            if(!alive(*u.target)){
                u.target.reset();u.last_enemy_tile.reset();u.motion.stop();continue;
            }
            const auto &v=units_[*u.target];
            const auto tile=v.motion.state().last_tile;
            if(within(u,v)){
                if(u.motion.state().walking)u.motion.stop();
                if(!u.cooldown){hit[*u.target]+=u.strike;u.cooldown=strike_delay;}
            }else if(!u.last_enemy_tile || (elapsed_%8==0 &&
                     (!eq(*u.last_enemy_tile,tile)||!u.motion.state().walking))){
                set_route_adjacent(i,tile);u.last_enemy_tile=tile;
            }
        }
        // Commit damage simultaneously so actor order cannot decide a mutual hit.
        for(std::size_t i=0;i<units_.size();++i)if(hit[i]){
            auto &u=units_[i];u.hp=hit[i]>=u.hp?0:u.hp-hit[i];
            if(!u.hp){u.target.reset();u.motion.stop();}
        }
        const auto p=living(TrialSide::player),q=living(TrialSide::rival);
        if(!p||!q)result_=!p&&!q ? TrialResult::draw : !p ? TrialResult::defeat : TrialResult::victory;
    }
    EconomyTrial economy_;
    std::vector<Fighter> units_;
    unsigned ai_start_,elapsed_=0,remaining_=0;
    unsigned wood_=barracks_cost;
    std::optional<Barracks> barracks_;
    bool queued_=false;
    TrialResult result_=TrialResult::playing;
};
}
