#include "grid_route.hpp"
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
    Tile a{},b{}; int budget=262144;
    if ((argc!=6 && argc!=7) || !number(argv[2],a.x) || !number(argv[3],a.y) ||
        !number(argv[4],b.x) || !number(argv[5],b.y) || (argc==7 && !number(argv[6],budget)) ||
        budget<0 || budget>262144) {
        std::cerr<<"Usage: deche2-route terrain.d2g start-x start-y goal-x goal-y [max-visited]\n";
        return 2;
    }
    const auto path=fs::u8path(argv[1]);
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
    const auto r=shortest_route(w,height,mask,a,b,unsigned(budget));
    if (r.status!=RouteStatus::found) {
        if (r.status==RouteStatus::budget_exhausted) {std::cerr<<"visit budget exhausted\n";return 3;}
        std::cerr<<"no traversable route\n";
        return 1;
    }
    for (auto p:r.tiles) std::cout<<p.x<<','<<p.y<<'\n';
}
