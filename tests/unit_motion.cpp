#include "unit_motion.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>

static void require(bool condition,const char *what) {
    if (!condition) {std::cerr<<what<<'\n';std::exit(1);}
}
int main() {
    using namespace deche2;
    const std::vector<std::uint8_t> grid{1,0,1,1,1,1};
    UnitMotion unit({0,0});
    require(!unit.state().walking,"spawn idle");
    require(unit.move_to(3,2,grid,{2,0},64)==RouteStatus::found,"detour command");
    unit.tick(8);
    auto s=unit.state();
    require(s.walking&&s.fixed.x==0&&s.fixed.y==8,"half-step on valid segment");
    require(unit.move_to(3,2,grid,{1,0},64)==RouteStatus::blocked_endpoint,"reject blocked retarget");
    require(unit.state().walking&&unit.state().fixed.y==8,"failed order leaves motion unchanged");
    require(unit.move_to(3,2,grid,{2,1},64)==RouteStatus::found,"valid mid-tile retarget");
    require(unit.state().fixed.y==8,"retarget does not snap");
    unit.tick(8); s=unit.state();
    require(s.last_tile.y==1&&s.fixed.y==16&&s.next_tile.x==1,"finished segment before turn");
    unit.tick(8);unit.stop();s=unit.state();
    require(s.walking&&s.fixed.x==8&&s.next_tile.x==1,"stop preserves occupied segment");
    unit.tick(8);s=unit.state();
    require(!s.walking&&s.fixed.x==16&&s.fixed.y==16,"stop finishes current tile");
    require(unit.move_to(3,2,grid,{1,1},64)==RouteStatus::found&&!unit.state().walking,"same tile stays idle");
    require(unit.move_to(3,2,grid,{2,0},64)==RouteStatus::found,"second order accepted");
    unit.tick(std::numeric_limits<std::uint32_t>::max());s=unit.state();
    require(!s.walking&&s.fixed.x==32&&s.fixed.y==0,"large tick stops at destination");
    UnitMotion one({0,0}), batch({0,0});
    require(one.move_to(3,2,grid,{2,0},64)==RouteStatus::found,"incremental route");
    require(batch.move_to(3,2,grid,{2,0},64)==RouteStatus::found,"batched route");
    for(unsigned i=0;i<53;++i) one.tick();
    batch.tick(53);
    require(one.state().fixed.x==batch.state().fixed.x&&one.state().fixed.y==batch.state().fixed.y,
            "frame-rate independent step accumulation");
}
