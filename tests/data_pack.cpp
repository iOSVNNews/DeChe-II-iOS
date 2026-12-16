#include "data_pack.hpp"
#include <fstream>
#include <iostream>
using namespace deche2;
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    std::ifstream file(argv[1],std::ios::binary);
    if(!file)return 2;
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)),{});
    auto p=decode_trial_data_pack(bytes.data(),bytes.size());
    if(!p)return 1;
    std::cout<<p->grid.width<<" "<<p->grid.height<<" "<<p->idle.size()<<" "<<p->walk.size()<<"\n";
    return p->idle.size()==60&&p->walk.size()==60?0:1;
}
