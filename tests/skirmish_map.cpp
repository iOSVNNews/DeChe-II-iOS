#include "skirmish_map.hpp"
#include "board_viewport.hpp"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<__LINE__<<": "<<#x<<"\n";return 1;}}while(0)
using namespace deche2;
int main(){
    TerrainGrid g{240,180,std::vector<std::uint8_t>(240*180)};
    for(unsigned y=4;y<169;++y)for(unsigned x=3;x<109;++x)
        if(x!=80||y==55)g.mask[y*g.width+x]=1;
    for(unsigned y=88;y<94;++y)for(unsigned x=121;x<127;++x)g.mask[y*g.width+x]=1;
    auto s=skirmish_on_mask(g);
    CHECK(s && s->economy().terrain().width==240 && s->economy().terrain().height==180);
    const auto &terrain=s->economy().terrain();
    CHECK(s->fighters()[0].motion.state().last_tile.x<109);
    for(const auto &foe:s->fighters())CHECK(foe.motion.state().last_tile.x<109);
    unsigned changes=0;
    for(std::size_t i=0;i<g.mask.size();++i)changes+=g.mask[i]!=terrain.mask[i];
    CHECK(changes==2);
    // Run the same build→gather→recruit loop on a large imported terrain.
    CHECK(s->train()==SkirmishTrial::Train::barracks_needed);
    const auto worker=s->economy().worker().last_tile;
    bool placed=false;
    for(int y=worker.y-2;y<=worker.y+1 && !placed;++y)
        for(int x=worker.x-2;x<=worker.x+1 && !placed;++x)
            placed=s->place_barracks({x,y})==SkirmishTrial::Build::accepted;
    CHECK(placed && s->train()==SkirmishTrial::Train::barracks_building);
    s->tick(SkirmishTrial::barracks_time);
    CHECK(s->gather());
    for(int i=0;i<250 && s->economy().state().food<50;++i)s->tick();
    CHECK(s->economy().state().food>=50);
    CHECK(s->train()==SkirmishTrial::Train::accepted);
    s->tick(SkirmishTrial::train_time+20);
    CHECK(s->fighters().size()==4 && !s->training());
    const auto b=s->barracks()->northwest,u=s->fighters().back().motion.state().last_tile;
    const auto dx=std::max({b.x-u.x,u.x-b.x-1,0});
    const auto dy=std::max({b.y-u.y,u.y-b.y-1,0});
    CHECK(dx+dy==1);

    TerrainGrid water{70,50,std::vector<std::uint8_t>(70*50)};
    for(int y=24;y<28;y++)for(int x=32;x<37;x++)water.mask[std::size_t(y)*water.width+x]=1;
    CHECK(!skirmish_on_mask(water));CHECK(!skirmish_on_mask({0,0,{}}));
    g.mask[0]=9;CHECK(!skirmish_on_mask(g));

    BoardViewport v;
    const Point size{350,420};
    v.center({178.5,112.5},terrain);
    auto p=v.project({178.5,112.5},size,terrain);
    CHECK(p.x==175&&p.y==210&&v.cell(size,terrain)>=20);
    auto t=v.tile_at(p,size,terrain);CHECK(t&&t->x==178&&t->y==112);
    v.pan({v.cell(size,terrain)*10,0},size,terrain);
    t=v.tile_at(p,size,terrain);CHECK(t&&t->x==168&&t->y==112);
    v.center({-150,490},terrain);
    CHECK(v.focus.x==0&&v.focus.y==terrain.height&&!v.tile_at(p,size,terrain));
    CHECK(!v.tile_at({351,0},size,terrain));
}
