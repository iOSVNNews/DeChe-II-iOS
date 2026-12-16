#include "skirmish_trial.hpp"
#include "active_frame_clock.hpp"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)
using namespace deche2;
int main(){
    auto s=*SkirmishTrial::create(EconomyTrial::demo(),
        {{{2,4},TrialSide::player,36,8},{{8,5},TrialSide::rival,20,4},
         {{9,5},TrialSide::rival,20,4}},2000);
    CHECK(!s.move(1,{2,2}) && !s.attack(0,0) && !s.attack(0,21));
    CHECK(s.train()==SkirmishTrial::Train::barracks_needed);
    CHECK(s.place_barracks({3,6})==SkirmishTrial::Build::accepted);
    CHECK(s.train()==SkirmishTrial::Train::barracks_building && s.economy().state().food==45);
    s.tick(SkirmishTrial::barracks_time);
    CHECK(s.train()==SkirmishTrial::Train::insufficient);
    CHECK(s.gather());
    for(int n=0;s.economy().state().food<50 && n<350;++n)s.tick();
    CHECK(s.economy().state().food==50);
    CHECK(s.train()==SkirmishTrial::Train::accepted && s.economy().state().food==0);
    CHECK(s.train()==SkirmishTrial::Train::busy);
    s.tick(SkirmishTrial::train_time-1);CHECK(s.living(TrialSide::player)==1);
    s.tick();CHECK(s.living(TrialSide::player)==2 && !s.training());
    // Cross a wall through its only nearby passage and complete a synthetic win.
    CHECK(s.attack(0,1));
    bool gap=false,enemyHit=false;
    for(int k=0;k<600 && s.fighters()[1].hp;++k){
        s.tick();const auto p=s.fighters()[0].motion.state().last_tile;
        if(p.x==5){CHECK(p.y==4 || p.y==0 || p.y>=6);gap=true;}
        enemyHit|=s.fighters()[1].hp<s.fighters()[1].max_hp;
    }
    CHECK(gap && enemyHit && !s.fighters()[1].hp && s.result()==TrialResult::playing);
    CHECK(s.attack(0,2));
    for(int k=0;k<600 && s.result()==TrialResult::playing;++k)s.tick();
    CHECK(s.result()==TrialResult::victory);
    const auto ended=s.elapsed(),stock=s.economy().state().food;
    s.tick(240);CHECK(s.elapsed()==ended && s.economy().state().food==stock);
    CHECK(!s.gather() && !s.attack(0,2) && s.train()==SkirmishTrial::Train::ended);

    TerrainGrid g{8,5,std::vector<std::uint8_t>(40,1)};
    auto e=EconomyTrial::create(g,{1,1},{2,1},{1,2},40,10);
    CHECK(e);
    auto bot=SkirmishTrial::create(*e,{{{3,3},TrialSide::player,6,1},{{6,3},TrialSide::rival,20,6}},5);
    CHECK(bot);
    bot->tick(4);CHECK(bot->fighters()[1].motion.state().last_tile.x==6);
    bot->tick(300);CHECK(bot->result()==TrialResult::defeat);
    auto draw=SkirmishTrial::create(*e,{{{3,3},TrialSide::player,6,6},{{4,3},TrialSide::rival,6,6}},1);
    CHECK(draw && draw->attack(0,1));
    draw->tick();CHECK(draw->result()==TrialResult::draw);

    // Construction reserves all four cells and charges wood once, not on
    // rejection, and never invalidates an existing route under a soldier.
    auto build=SkirmishTrial::demo();
    CHECK(build.place_barracks({10,7})==SkirmishTrial::Build::invalid_site);
    CHECK(build.place_barracks({6,1})==SkirmishTrial::Build::builder_needed);
    CHECK(build.wood()==175 && !build.barracks());
    CHECK(build.move(0,{4,7}));
    CHECK(build.place_barracks({3,6})==SkirmishTrial::Build::occupied);
    CHECK(build.wood()==175 && !build.barracks());
    build=SkirmishTrial::demo();
    CHECK(build.place_barracks({3,6})==SkirmishTrial::Build::accepted);
    CHECK(build.wood()==0 && build.barracks()->remaining==SkirmishTrial::barracks_time);
    CHECK(!build.gather() && !build.move(0,{4,7}));
    CHECK(build.place_barracks({3,6})==SkirmishTrial::Build::already_placed);
    build.tick(SkirmishTrial::barracks_time-1);
    CHECK(build.barracks()->remaining==1);
    build.tick();
    CHECK(build.barracks()->remaining==0 && build.gather());

    // All eight exits may be occupied. Releasing one must deliver exactly one
    // paid soldier from the building perimeter, not somewhere near town.
    TerrainGrid ring{10,10,std::vector<std::uint8_t>(100,1)};
    auto rich=EconomyTrial::create(ring,{3,2},{8,1},{1,1},100,0);
    CHECK(rich);
    auto queue=SkirmishTrial::create(*rich,
        {{{4,2},TrialSide::player},{{5,3},TrialSide::player},{{5,4},TrialSide::player},
         {{4,5},TrialSide::player},{{3,5},TrialSide::player},{{2,4},TrialSide::player},
         {{2,3},TrialSide::player},{{9,9},TrialSide::rival}},2000);
    CHECK(queue && queue->place_barracks({3,3})==SkirmishTrial::Build::accepted);
    CHECK(queue->train()==SkirmishTrial::Train::barracks_building);
    queue->tick(SkirmishTrial::barracks_time);
    CHECK(queue->train()==SkirmishTrial::Train::accepted);
    queue->tick(SkirmishTrial::train_time+100);
    CHECK(queue->blocked_spawn() && queue->fighters().size()==8);
    CHECK(queue->train()==SkirmishTrial::Train::busy && queue->economy().state().food==50);
    CHECK(queue->move(1,{6,3}));
    queue->tick(UnitMotion::ticks_per_tile+3);
    CHECK(!queue->training() && queue->fighters().size()==9);
    const auto arrived=queue->fighters().back().motion.state().last_tile;
    CHECK(arrived.x==5 && arrived.y==3 && queue->economy().state().food==50);
    queue->tick(100);
    CHECK(queue->fighters().size()==9 && queue->economy().state().food==50);

    // Suspended clock cannot let an unattended test match advance.
    auto paused=SkirmishTrial::demo();
    ActiveFrameClock clock;
    paused.tick(clock.sample(1,true).ticks);
    paused.tick(clock.sample(901,false).ticks);
    paused.tick(clock.sample(930,true).ticks);
    CHECK(paused.elapsed()==0);
    paused.tick(clock.sample(930.05,true).ticks);
    CHECK(paused.elapsed()==2);
}
