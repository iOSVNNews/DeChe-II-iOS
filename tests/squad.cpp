#include "squad.hpp"
#include <cstdlib>
#include <iostream>
#include <set>

static void check(bool ok,const char *message) {
    if(!ok) { std::cerr<<message<<'\n'; std::exit(1); }
}
int main() {
    using namespace deche2;
    TerrainGrid terrain{20,20,std::vector<std::uint8_t>(400,1)};
    for (unsigned y=0;y<terrain.height;++y) if (y!=4) terrain.mask[y*20+13]=0;
    auto s=Squad::create(terrain,5);
    check(s && s->units().size()==5 && s->count_selected()==1,"five distinct connected spawns");
    const IsoCamera camera{{152,100},18,9,1};
    const auto p=unit_screen_point(camera,s->units().front());
    check(p && unit_at(*s,camera,{p->x,p->y-7})==0,"tap selects front actor");
    check(!unit_at(*s,camera,{-100000,0}),"outside tap has no actor");
    check(s->select(2,false) && s->count_selected()==1 && s->units()[2].selected,"select one");
    check(s->select(1,true) && s->count_selected()==2,"extend selection");
    check(s->select(1,true) && s->count_selected()==1,"toggle off");
    check(!s->select(20,false) && s->count_selected()==1,"bad index preserves selection");
    s->select_all();
    check(s->issue(terrain,{13,6}).status==GroupOrderStatus::blocked,"blocked tap preserves orders");
    check(s->issue(terrain,{-1,0}).status==GroupOrderStatus::outside,"off-map goal rejected");
    const auto all=s->issue(terrain,{17,8});
    check(all.status==GroupOrderStatus::accepted && all.accepted==5,"group passes through ford");
    std::set<std::pair<int,int>> slots;
    for (const auto &u:s->units()) {
        const auto dest=u.movement.target();
        slots.emplace(dest.x,dest.y);
        check(dest.x>13,"destination on other shore");
    }
    check(slots.size()==5,"each successful unit holds a distinct slot");
    s->advance(4);s->animate(.05);
    // A panned-away map can recover the active mid-tile point, without changing zoom or order.
    auto huge=TerrainGrid{240,240,std::vector<std::uint8_t>(240*240,1)};
    auto squad=Squad::create(huge,5);
    check(squad && squad->select(2,false),"large-map selected unit");
    check(squad->issue(huge,{140,126}).accepted==1,"one active large-map order");
    squad->advance(7);
    const auto old=squad->units()[2].movement.state();
    const auto oldTarget=squad->units()[2].movement.target();
    IsoCamera far{{-19000,12000},18,9,.45};
    check(!recenter_squad(far,*squad,{0,300}),"reject empty viewport");
    check(recenter_squad(far,*squad,{390,640}),"center selected while moving");
    auto centered=unit_screen_point(far,squad->units()[2]);
    check(centered && std::abs(centered->x-195)<1e-7 && std::abs(centered->y-320)<1e-7 &&
          far.zoom==.45 && squad->units()[2].movement.state().fixed.x==old.fixed.x &&
          squad->units()[2].movement.state().fixed.y==old.fixed.y &&
          same_tile(oldTarget,squad->units()[2].movement.target()),"recenter preserves exact mid-tile position, zoom and order");
    check(squad->select(2,true) && recenter_squad(far,*squad,{390,640}),"fallback to a unit with empty selection");
    centered=unit_screen_point(far,squad->units().front());
    check(centered && std::abs(centered->x-195)<1e-7 && std::abs(centered->y-320)<1e-7,"fallback recovers first unit");

    check(s->units().front().animation.walking(),"unit owns its walking state");
    check(s->select(0,false),"reselect single member");
    const auto other=s->units()[1].movement.target();
    s->halt_selected();
    s->advance(4096);s->animate(.05);
    check(!s->walking() && !s->units().front().animation.walking(),"squad settled");
    check(same_tile(s->units()[1].movement.state().last_tile,other),"stop only affects selected");
    s->select(0,true);
    check(s->issue(terrain,{0,0}).status==GroupOrderStatus::nothing_selected,"no selection no order");
    TerrainGrid isolated{3,1,{1,0,1}};
    auto single=Squad::create(isolated,5);
    check(single && single->units().size()==1,"isolated spawn caps count");
    const auto goal=single->units().front().movement.target();
    check(single->issue(isolated,{2,0}).status==GroupOrderStatus::unreachable &&
          same_tile(goal,single->units().front().movement.target()),"disconnected unit keeps last order");
    check(!Squad::create({2,2,{1}},5),"malformed terrain refused");
}
