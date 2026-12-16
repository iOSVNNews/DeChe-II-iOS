#pragma once
#include "skirmish_trial.hpp"

namespace deche2 {
// The D2G1 file carries traversability only. The test places synthetic
// actors on connected land; it does not read towns or armies from a campaign.
inline std::optional<SkirmishTrial> skirmish_on_mask(TerrainGrid g) {
    if(g.width<7||g.height<7||g.width>512||g.height>512||g.mask.size()!=std::size_t(g.width)*g.height||
       std::any_of(g.mask.begin(),g.mask.end(),[](auto v){return v>1;}))return std::nullopt;
    const auto inside=[&](Tile p){return p.x>=0&&p.y>=0&&unsigned(p.x)<g.width&&unsigned(p.y)<g.height;};
    const auto id=[&](Tile p){return std::size_t(p.y)*g.width+std::size_t(p.x);};
    const auto open=[&](Tile p){return inside(p)&&g.mask[id(p)]!=0;};
    const auto eq=[](Tile a,Tile b){return a.x==b.x&&a.y==b.y;};
    const auto dist=[](Tile a,Tile b){return std::abs(a.x-b.x)+std::abs(a.y-b.y);};
    constexpr std::array<Tile,4> directions{{{1,0},{0,1},{-1,0},{0,-1}}};
    const auto near=[&](Tile target,const std::vector<int> &d){
        return std::any_of(directions.begin(),directions.end(),[&](Tile o){
            const Tile p{target.x+o.x,target.y+o.y};
            return inside(p)&&d[id(p)]>=0;
        });
    };

    // Rank connected land first. O(area) so a narrow island near the midpoint
    // does not hide a viable mainland elsewhere.
    const auto total=g.mask.size();
    std::vector<int> component(total,-1);
    std::vector<std::size_t> sizes;
    std::vector<Tile> q;
    q.reserve(total);
    for(unsigned y=0;y<g.height;++y)for(unsigned x=0;x<g.width;++x){
        const Tile p{int(x),int(y)};
        if(!open(p)||component[id(p)]>=0)continue;
        const int label=int(sizes.size());q.clear();
        q.push_back(p);component[id(p)]=label;
        for(std::size_t i=0;i<q.size();++i)for(const auto d:directions){
            const Tile n{q[i].x+d.x,q[i].y+d.y};
            if(open(n)&&component[id(n)]<0){component[id(n)]=label;q.push_back(n);}
        }
        sizes.push_back(q.size());
    }
    const Tile center{int(g.width/2),int(g.height/2)};
    struct Setup {Tile town,worker,bush,guard;std::size_t land;int offset;};
    std::vector<Setup> setups;
    setups.reserve(25);
    const auto better=[](const Setup &a,const Setup &b){
        return a.land>b.land || (a.land==b.land&&a.offset<b.offset);
    };
    for(unsigned y=1;y+1<g.height;++y)for(unsigned x=1;x+1<g.width;++x){
        const Tile h{int(x),int(y)};
        if(!open(h))continue;
        const auto count=sizes[std::size_t(component[id(h)])];
        if(count<20)continue;
        const int offset=dist(h,center);
        if(setups.size()==24 && !better({h,h,h,h,count,offset},setups.back()))continue;
        for(auto hdir:directions){
            const Tile right{-hdir.y,hdir.x};
            const auto shift=[&](int along,int across){
                return Tile{h.x+along*hdir.x+across*right.x,h.y+along*hdir.y+across*right.y};
            };
            const auto worker=shift(1,0),bush=shift(3,1),guard=shift(0,-1);
            // Include a reachable adjoining construction site in the trial area.
            const std::array<Tile,8> required{{worker,bush,guard,shift(2,0),shift(1,1),shift(2,1),shift(1,2),shift(2,2)}};
            if(!std::all_of(required.begin(),required.end(),[&](Tile p){
                return open(p)&&component[id(p)]==component[id(h)];
            }))continue;
            const Setup s{h,worker,bush,guard,count,offset};
            const auto at=std::find_if(setups.begin(),setups.end(),[&](const Setup &old){return better(s,old);});
            setups.insert(at,s);if(setups.size()>24)setups.pop_back();
            break;
        }
    }

    std::vector<int> distance(total,-1),work_distance(total,-1);
    for(const auto &s:setups) {
        const auto traversable=[&](Tile p){return open(p)&&!eq(p,s.town)&&!eq(p,s.bush);};
        const auto bfs=[&](Tile start,std::vector<int> &d){
            std::fill(d.begin(),d.end(),-1);q.clear();q.push_back(start);d[id(start)]=0;
            for(std::size_t i=0;i<q.size();++i){
                const auto p=q[i];const int steps=d[id(p)];
                if(steps==20)continue;
                for(auto o:directions){
                    const Tile t{p.x+o.x,p.y+o.y};
                    if(traversable(t)&&d[id(t)]<0){d[id(t)]=steps+1;q.push_back(t);}
                }
            }
        };
        bfs(s.worker,work_distance);
        if(!near(s.bush,work_distance)||!near(s.town,work_distance))continue;
        bfs(s.guard,distance);
        std::optional<Tile> first,second;
        for(auto p:q)if(distance[id(p)]==12){first=p;break;}
        if(!first)continue;
        for(auto p:q)if(distance[id(p)]>=10&&distance[id(p)]<=17&&dist(p,*first)>=3){second=p;break;}
        if(!second)continue;
        auto e=EconomyTrial::create(std::move(g),s.worker,s.bush,s.town,45,23);
        if(!e)return std::nullopt;
        return SkirmishTrial::create(std::move(*e),{{s.guard,TrialSide::player,36,8},
                                                    {*first,TrialSide::rival,20,4},
                                                    {*second,TrialSide::rival,20,4}},440);
    }
    return std::nullopt;
}
}
