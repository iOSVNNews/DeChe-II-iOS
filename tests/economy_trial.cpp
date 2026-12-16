#include "active_frame_clock.hpp"
#include "economy_trial.hpp"
#include <cstdlib>
#include <iostream>

using namespace deche2;
#define CHECK(x) do { if(!(x)){std::cerr<<__LINE__<<": "<<#x<<"\n";std::exit(1);} } while(0)

int main() {
    using E=EconomyTrial;
    ActiveFrameClock clock;
    CHECK(clock.sample(1,true).ticks==0);
    CHECK(clock.sample(1.05,true).ticks==2);
    CHECK(clock.sample(5,false).ticks==0);
    CHECK(clock.sample(50,true).ticks==0);
    CHECK(clock.sample(50.05,true).ticks==2);
    CHECK(clock.sample(55,true).ticks==0); // long suspension without callback
    CHECK(clock.sample(55.05,true).ticks==2);
    CHECK(clock.sample(54,true).ticks==0); // clock reset
    auto w=E::demo();
    CHECK(w.order_train()==E::Train::insufficient_food);
    CHECK(w.state().food==45 && !w.state().training);
    CHECK(w.order_gather()==E::Order::accepted);
    CHECK(w.order_gather()==E::Order::already_working);
    unsigned n=0;
    while(w.state().carried!=5 && n++<700) {
        w.tick();CHECK(w.state().food==45);
        CHECK(w.worker().last_tile.x!=5 || w.worker().last_tile.y==0 ||
              w.worker().last_tile.y==4 || w.worker().last_tile.y>=6);
    }
    CHECK(w.state().carried==5 && w.state().bush_left==18);
    while(w.state().food==45 && n++<1400)w.tick();
    CHECK(w.state().food==50 && w.state().carried==0);
    CHECK(w.order_train()==E::Train::accepted);
    CHECK(w.state().food==0 && w.state().villagers==1);
    CHECK(w.order_train()==E::Train::already_queued && w.state().food==0);
    w.tick(E::train_ticks-1);
    CHECK(w.state().villagers==1 && w.state().training_remaining==1);
    w.tick();
    CHECK(w.state().villagers==2 && !w.state().training);
    CHECK(w.recruits().size()==1 && !w.recruits()[0].state().walking);
    w.tick(5000);
    CHECK(w.state().food==18 && w.state().bush_left==0 && w.state().carried==0);
    CHECK(!w.active() && w.order_gather()==E::Order::no_food);
    w.tick(5000);
    CHECK(w.state().food==18);

    // Stop while carrying: retain the cargo, don't deposit remotely or double count.
    w=E::demo();CHECK(w.order_gather()==E::Order::accepted);
    for (n=0;!w.state().carried && n<600;++n)w.tick();
    CHECK(w.state().carried==1);w.stop_work();w.tick(220);
    CHECK(w.state().carried==1 && w.state().food==45 && !w.active());
    CHECK(w.order_gather()==E::Order::accepted); w.tick(5000);
    CHECK(w.state().food==68 && w.state().carried==0);

    auto isolated=E::create({5,5,std::vector<std::uint8_t>{
        1,1,0,1,1, 1,1,0,1,1, 1,1,0,1,1, 1,1,0,1,1, 1,1,0,1,1}}, {0,2},{4,2},{0,0},50,7);
    CHECK(isolated && isolated->order_gather()==E::Order::no_route);
    CHECK(isolated->state().bush_left==7 && isolated->state().food==50);

    // Every spawn is blocked except the first. A second paid unit waits and
    // spawns after the first moves completely clear; it is never charged again.
    TerrainGrid small{7,3,std::vector<std::uint8_t>{
        0,0,0,0,0,0,0, 1,1,1,1,1,1,1, 0,1,1,1,1,1,1}};
    auto queue=E::create(small,{6,2},{6,1},{0,1},160,3);CHECK(queue);
    CHECK(queue->order_train()==E::Train::accepted);
    queue->tick(E::train_ticks);
    CHECK(queue->state().villagers==2 && queue->state().food==110);
    CHECK(queue->order_train()==E::Train::accepted);
    queue->tick(E::train_ticks);
    CHECK(queue->state().villagers==2 && queue->state().spawn_blocked && !queue->active());
    CHECK(queue->state().food==60 && queue->order_train()==E::Train::already_queued);
    CHECK(queue->move_recruit(0,{3,1}));
    queue->tick(100);
    CHECK(queue->state().villagers==3 && !queue->state().training && queue->state().food==60);

    // Maximal quantities cannot wrap the conserved starting-food and reserve sum.
    CHECK(!E::create(small,{6,2},{6,1},{0,1},std::numeric_limits<unsigned>::max(),1));
}
