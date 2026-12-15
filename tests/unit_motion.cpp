#include "iso_controls.hpp"
#include "animation_clock.hpp"
#include "rattan_directions.hpp"
#include "terrain_grid.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>

static void require(bool condition,const char *what) {
    if (!condition) {std::cerr<<what<<'\n';std::exit(1);}
}
int main() {
    using namespace deche2;
    const auto frames=rattan_samples(false), steps=rattan_samples(true);
    require(frames.size()==60&&frames.front()==120&&frames.back()==896,"idle sample directions");
    require(steps.size()==60&&steps.front()==60&&steps.back()==448,"walk sample directions");
    require(rattan_frame_offset(Facing::northeast)==30&&rattan_frame_offset(Facing::northwest)==45,"face clip offsets");
    require(facing_between({0,0},{1,0},Facing::southwest)==Facing::southeast,"x+ projects SE");
    require(facing_between({0,0},{0,1},Facing::southeast)==Facing::southwest,"y+ projects SW");
    AnimationClock animation;
    animation.advance(.076,false);
    require(animation.frame(8,.05)==1&&!animation.walking(),"idle clip progression");
    animation.advance(.020,true);
    require(animation.frame(8,.03333)==0&&animation.walking(),"move resets clip");
    animation.advance(.1,true);
    require(animation.frame(3,.03333)==0,"walk clip loops");
    animation.advance(.04,true);
    require(animation.frame(3,.03333)==1,"walk frame after loop");
    animation.advance(.04,false);
    require(animation.frame(8,.05)==0&&!animation.walking(),"stop resets idle clip");
    require(animation.frame(0,.05)==0&&animation.frame(8,0)==0,"missing clip safe");
    const std::uint8_t d2g[]={'D','2','G','1',3,0,2,0,1,0,1,1,1,1};
    const auto parsed=parse_terrain_grid(d2g,sizeof(d2g));
    require(parsed && parsed->width==3 && parsed->height==2,"shared D2G payload");
    const auto spawn=center_spawn(*parsed);
    require(spawn && spawn->x==1 && spawn->y==1,"center spawn");
    const auto alternate=center_spawn({3,2,{1,0,0,0,0,1}});
    require(alternate && alternate->x==2 && alternate->y==1,"spawn avoids blocked center");
    require(!center_spawn({1,1,{0}}) && !center_spawn({2,2,{1}}),"reject missing spawn");
    require(!parse_terrain_grid(d2g,sizeof(d2g)-1),"shared loader rejects short read");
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
    require(s.last_tile.y==1&&s.fixed.y==16&&s.next_tile.x==1&&s.facing==Facing::southeast,"finished segment before turn");
    unit.tick(8);unit.stop();s=unit.state();
    require(s.walking&&s.fixed.x==8&&s.next_tile.x==1,"stop preserves occupied segment");
    unit.tick(8);s=unit.state();
    require(!s.walking&&s.fixed.x==16&&s.fixed.y==16&&s.facing==Facing::southeast,"stop retains last facing");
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
    for (const double zoom:{0.5,1.0,2.0}) {
        const IsoCamera camera{{260,-75},16,8,zoom};
        for (int y=0;y<240;++y) for (int x=0;x<240;++x) {
            const auto p=camera.project(x+0.5,y+0.5);
            require(bool(p),"project tile center");
            const auto picked=camera.tile_at(*p,240,240);
            require(picked&&picked->x==x&&picked->y==y,"tile center round trip");
        }
        UnitMotion touch({0,0});
        require(move_on_tap(touch,camera,*camera.project(2.5,0.5),3,2,grid,64)==RouteStatus::found,
                "tap commands detour");
        touch.tick(8);
        require(!move_on_tap(touch,camera,*camera.project(-0.1,0.5),3,2,grid,64),
                "outside tap ignored");
        require(!move_on_tap(touch,camera,*camera.project(3,0.5),3,2,grid,64),
                "right edge outside");
        require(move_on_tap(touch,camera,*camera.project(1.5,0.5),3,2,grid,64)==RouteStatus::blocked_endpoint,
                "blocked tap ignored");
        require(!camera.tile_at({std::numeric_limits<double>::quiet_NaN(),1},3,2),"NaN ignored");
        require(touch.state().fixed.y==8&&touch.state().walking,"invalid tap leaves movement unchanged");
        touch.tick(56);
        require(touch.state().fixed.x==32&&touch.state().fixed.y==0&&!touch.state().walking,"tap destination reached");
    }
    const IsoCamera invalid{{0,0},16,8,0};
    require(!invalid.project(1,1)&&!invalid.tile_at({1,1},3,2),"zero zoom ignored");
}
