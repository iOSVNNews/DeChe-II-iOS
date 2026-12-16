// SLD container layout reference: SFTtech/openage, doc/media/sld-files.md.
// Frame indexing and main-layer BC1 previews with bounded delta replay.
#include <algorithm>
#include <array>
#include "sld_decode.hpp"
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>
#include <vector>

namespace {
namespace fs = std::filesystem;
using Byte = unsigned char;
std::uint32_t u16(const Byte *p) { return p[0] | (std::uint32_t(p[1]) << 8); }
std::uint32_t u32(const Byte *p) { return u16(p) | (u16(p + 2) << 16); }
int i16(const Byte *p) {
    const auto v = u16(p);
    return static_cast<int>(v) - (v >= 32768 ? 65536 : 0);
}
struct Reader {
    std::ifstream in;
    std::uint64_t length;
    std::uint64_t offset = 0;
    const Byte *memory=nullptr;
    bool read(Byte *p, std::size_t n) {
        if (n > length - offset) return false;
        if (memory) { if(n) std::memcpy(p,memory+offset,n); }
        else if (!in.read(reinterpret_cast<char *>(p), n)) return false;
        offset += n;
        return true;
    }
    bool skip(std::uint64_t n) {
        if (n > length - offset || (!memory && !in.seekg(static_cast<std::streamoff>(n), std::ios::cur))) return false;
        offset += n;
        return true;
    }
};
using Pixel = deche2::SldPixel;
Pixel rgb565(std::uint32_t v) {
    const auto r=(v>>11)&31, g=(v>>5)&63, b=v&31;
    return {Byte((r<<3)|(r>>2)), Byte((g<<2)|(g>>4)), Byte((b<<3)|(b>>2)), 255};
}
void decode_bc1(const Byte *block, Pixel *out, unsigned stride) {
    const auto c0=u16(block), c1=u16(block+2);
    std::array<Pixel,4> p{rgb565(c0), rgb565(c1), {}, {}};
    p[2][3]=255;
    if (c0>c1) {
        p[3][3]=255;
        for (unsigned c=0;c<3;++c) {
            p[2][c]=Byte((2u*p[0][c]+p[1][c])/3u);
            p[3][c]=Byte((p[0][c]+2u*p[1][c])/3u);
        }
    } else {
        for (unsigned c=0;c<3;++c) p[2][c]=Byte((unsigned(p[0][c])+p[1][c])/2u);
    }
    auto selectors=u32(block+4);
    for (unsigned y=0;y<4;++y) for(unsigned x=0;x<4;++x) {
        out[y*stride+x]=p[selectors&3]; selectors>>=2;
    }
}
// BC4 stores opacity for the preview's black shadow layer.
void decode_bc4(const Byte *block, Pixel *out, unsigned stride, bool team_mask) {
    const unsigned a=block[0], b=block[1];
    std::array<unsigned,8> alpha{a,b};
    const unsigned steps=a>b ? 7 : 5;
    for (unsigned i=1;i<steps;++i) alpha[i+1]=((steps-i)*a+i*b)/steps;
    if (steps==5) alpha[7]=255;
    std::uint64_t indices=0;
    for (unsigned i=0;i<6;++i) indices|=std::uint64_t(block[i+2])<<(8*i);
    for (unsigned y=0;y<4;++y) for (unsigned x=0;x<4;++x) {
        const auto idx=indices&7;
        const auto value=Byte(alpha[idx]);
        out[y*stride+x]=team_mask ? Pixel{value,0,0,Byte(steps==5 && idx==6 ? 0 : 255)}
                                  : Pixel{0,0,0,value};
        indices>>=3;
    }
}
struct Surface {
    unsigned w=0, h=0, x0=0, y0=0, x1=0, y1=0;
    std::vector<Pixel> rgba;
};
bool render_main(const std::vector<Byte> &b, unsigned w, unsigned h, bool permit_reuse,
                 const Surface &previous, Surface &out, unsigned layer, const Surface *bounds) {
    const bool team=layer==16;
    const unsigned header=team ? 2 : 10;
    if (b.size()<header+2 || !w || !h || w>4096 || h>4096 || (team && !bounds)) return false;
    const bool reuse=permit_reuse && (b[team ? 0 : 8]&0x80);
    if (reuse && previous.rgba.empty()) return false;
    const auto x0=team ? bounds->x0 : u16(&b[0]), y0=team ? bounds->y0 : u16(&b[2]);
    const auto x1=team ? bounds->x1 : u16(&b[4]), y1=team ? bounds->y1 : u16(&b[6]);
    if (x1<x0 || y1<y0 || x1>w || y1>h || ((x1-x0)|(y1-y0))%4) return false;
    const auto cols=(x1-x0)/4, rows=(y1-y0)/4;
    const std::size_t total=std::size_t(cols)*rows;
    const auto commands=u16(&b[header]);
    const auto cmd_start=header+2;
    std::size_t data=cmd_start+2*std::size_t(commands), pos=0;
    if (data>b.size()) return false;
    out.w=w; out.h=h; out.x0=x0; out.y0=y0; out.x1=x1; out.y1=y1;
    out.rgba.assign(std::size_t(w)*h, {});
    for (unsigned i=0;i<commands;++i) {
        const auto skip=b[cmd_start+2*i], count=b[cmd_start+2*i+1];
        if (skip>total-pos) return false;
        if (!reuse) pos+=skip;
        else for (unsigned j=0;j<skip;++j,++pos) {
            const auto x=x0+4*(pos%cols), y=y0+4*(pos/cols);
            // Offsets are in the global sprite canvas; a shifted bounding box
            // must not shift the reused block or pull in pixels outside it.
            if (x < previous.x0 || y < previous.y0 || x+4 > previous.x1 || y+4 > previous.y1)
                continue;
            if (((x-previous.x0)|(y-previous.y0))%4) return false;
            for (unsigned row=0;row<4;++row) {
                const auto from=previous.rgba.begin()+(y+row)*previous.w+x;
                std::copy_n(from,4,out.rgba.begin()+(y+row)*w+x);
            }
        }
        if (count>total-pos || count>(b.size()-data)/8) return false;
        for (unsigned j=0;j<count;++j,++pos,data+=8) {
            const auto x=x0+4*(pos%cols), y=y0+4*(pos/cols);
            auto *dst=&out.rgba[y*w+x];
            if (layer!=1) decode_bc4(&b[data],dst,w,team);
            else decode_bc1(&b[data],dst,w);
        }
    }
    return data==b.size();
}
using Palette=deche2::SldPalette;
bool parse_reader(Reader r, std::ostream *report, bool print_frames,
           const std::vector<unsigned> &wanted,bool with_shadow,const Palette *palette,
           std::vector<deche2::SldFrame> *images,unsigned max_dimension) {
    constexpr std::uint64_t common_header_bytes=12;
    const auto size=r.length;
    if(size<14||size>(1ull<<30))return false;
    std::array<Byte, 16> b{};
    if (!r.read(b.data(), common_header_bytes) || b[0] != 'S' || b[1] != 'L' ||
        b[2] != 'D' || b[3] != 'X' || u16(&b[4]) != 4) return false;
    const auto frames = u16(&b[6]);
    const auto frame_start=u16(&b[10]);
    // A compact v4 header ends at byte 14; full/extended headers start at 16+.
    if ((frame_start!=14 && frame_start<16) || frame_start>size || !frames ||
        frames>(size-frame_start)/12 || !r.skip(frame_start-common_header_bytes)) return false;
    const auto count=wanted.size();
    if (count && (count>64 || wanted.back()>=frames || !images ||
        !std::is_sorted(wanted.begin(),wanted.end()) ||
        std::adjacent_find(wanted.begin(),wanted.end())!=wanted.end())) return false;
    const unsigned end=count ? wanted.back()+1 : 0;
    std::size_t next_sample=0;
    std::uint64_t output_budget=count==1 && max_dimension==4096 ? 16u*1024*1024 : 4u*1024*1024; // RGBA pixels (16 MiB)
    Surface prior, current, prior_shadow, current_shadow, prior_team, current_team;
    std::uint64_t pixel_budget=256000000;
    std::uint32_t layers = 0, max_width = 0, max_height = 0;
    for (std::uint32_t i = 0; i < frames; ++i) {
        if (!r.read(b.data(), 12)) return false;
        const auto w = u16(&b[0]), h = u16(&b[2]);
        const int x = i16(&b[4]), y = i16(&b[6]);
        const bool selected=next_sample<count && wanted[next_sample]==i;
        bool target_rendered=false, target_shadow=false, target_team=false;
        const auto flags = b[8];
        const auto frame_id = u16(&b[10]);
        if (flags & 0xe0) return false;
        if (w > max_width) max_width = w;
        if (h > max_height) max_height = h;
        for (unsigned bit = 1; bit <= 16; bit <<= 1) {
            if (!(flags & bit)) continue;
            if (!r.read(b.data(), 4)) return false;
            const std::uint64_t length = u32(b.data());
            if (length < 4) return false;
            const auto padded=(length+3)&~3ull;
            if (count && i<end && (bit==1 || (bit==2 && with_shadow) || (bit==16 && palette))) {
                const bool shadow=bit==2, team=bit==16;
                auto &previous=team ? prior_team : shadow ? prior_shadow : prior;
                auto &next=team ? current_team : shadow ? current_shadow : current;
                const auto pixels=std::uint64_t(w)*h;
                if (w>max_dimension || h>max_dimension || pixels>pixel_budget) return false;
                pixel_budget-=pixels;
                const auto payload=length-4;
                if (payload>(16ull<<20) || padded-4>r.length-r.offset) return false;
                std::vector<Byte> data(static_cast<std::size_t>(payload));
                if (!r.read(data.data(),data.size()) || !r.skip(padded-length) ||
                    !render_main(data,w,h,frame_id!=0,previous,next,bit,team && (flags&1) ? &prior : nullptr)) return false;
                std::swap(previous,next);
                if (selected) {
                    if (team) target_team=true;
                    else if (shadow) target_shadow=true;
                    else target_rendered=true;
                }
            } else if (!r.skip(padded-4)) return false;
            ++layers;
        }
        if (report && print_frames) *report << "frame=" << i << " id=" << frame_id << " width=" << w
                                    << " height=" << h << " hotspot_x=" << x << " hotspot_y=" << y
                                    << " layer_mask=" << unsigned(flags) << '\n';
        if (selected) {
            if (!target_rendered || prior.rgba.empty() || prior.rgba.size()>output_budget) return false;
            output_budget-=prior.rgba.size();
            // Keep the uncomposited prior for deltas in subsequent frames.
            auto rgba=prior.rgba;
            if (target_team && palette) {
                for (std::size_t j=0;j<rgba.size();++j) {
                    const auto &mask=prior_team.rgba[j];
                    auto &p=rgba[j];
                    if (!mask[3] || !p[3]) continue;
                    for (unsigned c=0;c<3;++c) p[c]=(*palette)[3*mask[0]+c];
                }
            }
            if (target_shadow && prior_shadow.w==prior.w && prior_shadow.h==prior.h) {
                for (std::size_t j=0;j<rgba.size();++j) {
                    auto &p=rgba[j];
                    const unsigned a=p[3], b=prior_shadow.rgba[j][3], behind=(255-a)*b;
                    const unsigned total=255*a+behind;
                    if (!total) continue;
                    for (unsigned c=0;c<3;++c) p[c]=Byte((255*a*p[c]+total/2)/total);
                    p[3]=Byte((total+127)/255);
                }
            }
            images->push_back({prior.w,prior.h,x,y,std::move(rgba)});
            ++next_sample;
        }
    }
    if (r.offset != size) return false;
    if (count) return images->size()==count;
    if (report) *report << "version=4 frames=" << frames << " layers=" << layers
              << " max_width=" << max_width << " max_height=" << max_height << '\n';
    return !report || bool(*report);
}
bool parse(const fs::path &path,std::ostream *report,bool print_frames,
           const std::vector<unsigned> &wanted,bool with_shadow,const Palette *palette,
           std::vector<deche2::SldFrame> *images,unsigned max_dimension) {
    std::error_code ec;
    if (!fs::is_regular_file(fs::symlink_status(path,ec))||ec)return false;
    const auto size=fs::file_size(path,ec);
    if(ec)return false;
    return parse_reader(Reader{std::ifstream(path,std::ios::binary),size},report,
        print_frames,wanted,with_shadow,palette,images,max_dimension);
}
}

namespace deche2 {
bool inspect_sld(const fs::path &path,std::ostream &out,bool print_frames) {
    return parse(path,&out,print_frames,{},false,nullptr,nullptr,4096);
}
std::optional<SldFrame> decode_sld_frame(const fs::path &path,int index,bool shadow,const SldPalette *palette,unsigned max_dimension) {
    std::vector<SldFrame> frames;
    if (index<0 || !parse(path,nullptr,false,{unsigned(index)},shadow,palette,&frames,max_dimension))
        return std::nullopt;
    return std::move(frames.front());
}
std::optional<std::vector<SldFrame>> decode_sld_clip(const fs::path &path,unsigned first,unsigned count,
                                                    bool shadow,unsigned max_dimension) {
    if (!count || count>64 || first>65535 || count>65536-first) return std::nullopt;
    std::vector<unsigned> wanted;
    for (unsigned i=0;i<count;++i) wanted.push_back(first+i);
    return decode_sld_samples(path,wanted,shadow,max_dimension);
}
std::optional<std::vector<SldFrame>> decode_sld_samples(const fs::path &path,const std::vector<unsigned> &indices,
                                                        bool shadow,unsigned max_dimension) {
    std::vector<SldFrame> frames;
    if (indices.empty() || !parse(path,nullptr,false,indices,shadow,nullptr,&frames,max_dimension))
        return std::nullopt;
    return frames;
}
std::optional<std::vector<SldFrame>> decode_sld_samples(const std::uint8_t *data,std::size_t size,
    const std::vector<unsigned> &indices,bool shadow,unsigned max_dimension) {
    std::vector<SldFrame> frames;
    if(!data||indices.empty()||!parse_reader(Reader{std::ifstream{},size,0,data},nullptr,
        false,indices,shadow,nullptr,&frames,max_dimension))return {};
    return frames;
}
}
