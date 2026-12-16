#pragma once
#include "terrain_grid.hpp"
#include "sld_decode.hpp"
#include "rattan_directions.hpp"

namespace deche2 {
// D2P1 is a local movement-QA pack, not a DE installation: fixed header,
// one D2G1 and two SLDX v4 clips from the known Rattan x1 layout.
inline constexpr std::size_t max_pack_clip=8u*1024u*1024u;
inline constexpr std::size_t data_pack_header=16;
inline constexpr std::size_t max_data_pack=data_pack_header+max_grid_bytes+2*max_pack_clip;
struct PackRange { std::size_t offset,size; };
struct TrialDataPack { TerrainGrid grid; PackRange idle,walk; };
inline std::optional<TrialDataPack> parse_trial_data_pack(const std::uint8_t *p,std::size_t size){
    if(!p||size<data_pack_header||size>max_data_pack||p[0]!='D'||p[1]!='2'||p[2]!='P'||p[3]!='1')return {};
    const auto le=[&](std::size_t at){return std::size_t(p[at])+(std::size_t(p[at+1])<<8)+
        (std::size_t(p[at+2])<<16)+(std::size_t(p[at+3])<<24);};
    const auto map=le(4),idle=le(8),walk=le(12);
    if(map<8||map>max_grid_bytes||idle<14||idle>max_pack_clip||walk<14||walk>max_pack_clip||
       data_pack_header+map+idle+walk!=size)return {};
    const auto sld=[&](std::size_t at){return p[at]=='S'&&p[at+1]=='L'&&p[at+2]=='D'&&p[at+3]=='X'&&p[at+4]==4&&p[at+5]==0;};
    const std::size_t a=data_pack_header+map,b=a+idle;
    if(!sld(a)||!sld(b))return {};
    auto grid=parse_terrain_grid(p+data_pack_header,map);
    if(!grid||!center_spawn(*grid))return {};
    return TrialDataPack{std::move(*grid),{a,idle},{b,walk}};
}
struct DecodedTrialPack {
    TerrainGrid grid;
    std::vector<SldFrame> idle,walk;
};
inline std::optional<DecodedTrialPack> decode_trial_data_pack(const std::uint8_t *p,std::size_t size) {
    auto pack=parse_trial_data_pack(p,size);
    if(!pack)return {};
    auto idle=decode_sld_samples(p+pack->idle.offset,pack->idle.size,rattan_samples(false),true);
    if(!idle)return {};
    auto walk=decode_sld_samples(p+pack->walk.offset,pack->walk.size,rattan_samples(true),true);
    if(!walk)return {};
    return DecodedTrialPack{std::move(pack->grid),std::move(*idle),std::move(*walk)};
}

}
