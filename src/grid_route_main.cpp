#include "unit_motion.hpp"
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>

static bool number(std::string_view s,int &n) {
    const auto r=std::from_chars(s.data(),s.data()+s.size(),n);
    return r.ec==std::errc{} && r.ptr==s.data()+s.size();
}
int main(int argc,char **argv) {
    using namespace deche2;
    namespace fs=std::filesystem;
    const bool replay=argc>1 && std::string_view(argv[1])=="--replay";
    Tile a{},b{}; int budget=262144;
    struct Command { std::string_view op; Tile goal{}; unsigned elapsed=0; };
    std::vector<Command> orders;
    if (replay) {
        if (argc<6 || argc>4096 || !number(argv[3],a.x) || !number(argv[4],a.y)) return 2;
        for (int i=5;i<argc;) {
            Command c{argv[i++]};
            if (c.op=="move") {
                if (argc-i<2 || !number(argv[i],c.goal.x) || !number(argv[i+1],c.goal.y)) return 2;
                i+=2;
            } else if (c.op=="tick") {
                int n;
                if (i==argc || !number(argv[i++],n) || n<0) return 2;
                c.elapsed=static_cast<unsigned>(n);
            } else if (c.op!="stop") return 2;
            orders.push_back(c);
        }
    } else if ((argc!=6 && argc!=7) || !number(argv[2],a.x) || !number(argv[3],a.y) ||
        !number(argv[4],b.x) || !number(argv[5],b.y) || (argc==7 && !number(argv[6],budget)) ||
        budget<0 || budget>262144) {
        std::cerr<<"Usage: deche2-route terrain.d2g start-x start-y goal-x goal-y [max-visited]\n"
                 <<"   or: deche2-route --replay terrain.d2g start-x start-y {move x y|tick n|stop}...\n";
        return 2;
    }
    const auto path=fs::u8path(argv[replay?2:1]);
    std::error_code e;
    if (!fs::is_regular_file(fs::symlink_status(path,e)) || e) return 2;
    std::ifstream f(path,std::ios::binary);
    std::array<unsigned char,8> h{};
    if (!f.read(reinterpret_cast<char *>(h.data()),8) ||
        h[0]!='D' || h[1]!='2' || h[2]!='G' || h[3]!='1') return 2;
    const unsigned w=h[4]+256u*h[5],height=h[6]+256u*h[7];
    if (!w || !height || w>512 || height>512) return 2;
    std::vector<std::uint8_t> mask(std::size_t(w)*height);
    if (!f.read(reinterpret_cast<char *>(mask.data()),mask.size()) ||
        f.peek()!=std::char_traits<char>::eof() ||
        std::any_of(mask.begin(),mask.end(),[](auto v){return v>1;})) return 2;
    if (replay) {
        if (shortest_route(w,height,mask,a,a,1).status!=RouteStatus::found) return 1;
        UnitMotion unit(a);
        for (const auto &c:orders) {
            bool accepted=true;
            if (c.op=="move")
                accepted=unit.move_to(w,height,mask,c.goal,unsigned(budget))==RouteStatus::found;
            else if (c.op=="stop") unit.stop();
            else unit.tick(c.elapsed);
            const auto state=unit.state();
            std::cout<<c.op<<','<<accepted<<','<<state.fixed.x<<','<<state.fixed.y<<','<<state.walking<<'\n';
        }
        return 0;
    }
    const auto r=shortest_route(w,height,mask,a,b,unsigned(budget));
    if (r.status!=RouteStatus::found) {
        if (r.status==RouteStatus::budget_exhausted) {std::cerr<<"visit budget exhausted\n";return 3;}
        std::cerr<<"no traversable route\n";
        return 1;
    }
    for (auto p:r.tiles) std::cout<<p.x<<','<<p.y<<'\n';
}
