// SLD container layout reference: SFTtech/openage, doc/media/sld-files.md.
// Frame indexing and an independent, main-layer BC1 preview.
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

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
    bool read(Byte *p, std::size_t n) {
        if (n > length - offset || !in.read(reinterpret_cast<char *>(p), n)) return false;
        offset += n;
        return true;
    }
    bool skip(std::uint64_t n) {
        if (n > length - offset || !in.seekg(static_cast<std::streamoff>(n), std::ios::cur)) return false;
        offset += n;
        return true;
    }
};
using Pixel = std::array<Byte, 4>;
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
bool render_main(const std::vector<Byte> &b, unsigned w, unsigned h, std::vector<Pixel> &canvas) {
    // An independent frame has no dependency on a prior canvas.
    if (b.size()<12 || !w || !h || w>4096 || h>4096 || (b[8]&0x80)) return false;
    const auto x0=u16(&b[0]), y0=u16(&b[2]), x1=u16(&b[4]), y1=u16(&b[6]);
    if (x1<x0 || y1<y0 || x1>w || y1>h || ((x1-x0)|(y1-y0))%4) return false;
    const auto cols=(x1-x0)/4, rows=(y1-y0)/4;
    const std::size_t total=std::size_t(cols)*rows;
    const auto commands=u16(&b[10]);
    std::size_t data=12+2*std::size_t(commands), pos=0;
    if (data>b.size()) return false;
    canvas.assign(std::size_t(w)*h, {});
    for (unsigned i=0;i<commands;++i) {
        const auto skip=b[12+2*i], count=b[13+2*i];
        if (skip>total-pos) return false;
        pos+=skip;
        if (count>total-pos || count>(b.size()-data)/8) return false;
        for (unsigned j=0;j<count;++j,++pos,data+=8) {
            const auto x=x0+4*(pos%cols), y=y0+4*(pos/cols);
            decode_bc1(&b[data], &canvas[y*w+x], w);
        }
    }
    return data==b.size();
}
bool probe(const fs::path &path, bool print_frames, int preview) {
    std::error_code ec;
    if (!fs::is_regular_file(fs::symlink_status(path, ec)) || ec) return false;
    const auto size = fs::file_size(path, ec);
    if (ec || size < 16 || size > (1ull << 30)) return false;
    Reader r{std::ifstream(path, std::ios::binary), size};
    std::array<Byte, 16> b{};
    if (!r.read(b.data(), b.size()) || b[0] != 'S' || b[1] != 'L' ||
        b[2] != 'D' || b[3] != 'X' || u16(&b[4]) != 4) return false;
    const auto frames = u16(&b[6]);
    if (!frames || frames > (size - 16) / 12) return false;
    if (preview >= static_cast<int>(frames)) return false;
    std::vector<Pixel> canvas;
    unsigned preview_w=0, preview_h=0;
    std::uint32_t layers = 0, max_width = 0, max_height = 0;
    for (std::uint32_t i = 0; i < frames; ++i) {
        if (!r.read(b.data(), 12)) return false;
        const auto w = u16(&b[0]), h = u16(&b[2]);
        const int x = i16(&b[4]), y = i16(&b[6]);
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
            if (preview==static_cast<int>(i) && bit==1) {
                const auto payload=length-4;
                if (payload>(16ull<<20) || padded-4>r.length-r.offset) return false;
                std::vector<Byte> data(static_cast<std::size_t>(payload));
                if (!r.read(data.data(),data.size()) || !r.skip(padded-length) ||
                    !render_main(data,w,h,canvas)) return false;
                preview_w=w; preview_h=h;
            } else if (!r.skip(padded-4)) return false;
            ++layers;
        }
        if (print_frames) std::cout << "frame=" << i << " id=" << frame_id << " width=" << w
                                    << " height=" << h << " hotspot_x=" << x << " hotspot_y=" << y
                                    << " layer_mask=" << unsigned(flags) << '\n';
    }
    if (r.offset != size) return false;
    if (preview>=0) {
        if (canvas.empty()) return false;
#ifdef _WIN32
        if (_setmode(_fileno(stdout), _O_BINARY) == -1) return false;
#endif
        std::cout << "P7\nWIDTH " << preview_w << "\nHEIGHT " << preview_h
                  << "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
        for (const auto &p:canvas) std::cout.write(reinterpret_cast<const char *>(p.data()),4);
        return bool(std::cout);
    }
    std::cout << "version=4 frames=" << frames << " layers=" << layers
              << " max_width=" << max_width << " max_height=" << max_height << '\n';
    return true;
}
}
int main(int argc, char **argv) {
    const bool print_frames = argc == 3 && std::string_view(argv[1]) == "--frames";
    int preview=-1;
    bool preview_arg=false;
    if (argc==4 && std::string_view(argv[1])=="--pam") {
        const std::string_view index(argv[2]);
        const auto result=std::from_chars(index.data(),index.data()+index.size(),preview);
        preview_arg=result.ec==std::errc{} && result.ptr==index.data()+index.size() && preview>=0;
    }
    if (argc != 2 && !print_frames && !preview_arg) {
        std::cerr << "Usage: deche2-sld [--frames | --pam frame-index] file.sld\n";
        return 2;
    }
    if (!probe(fs::u8path(argv[argc - 1]), print_frames, preview)) {
        std::cerr << "Unsupported or malformed SLD frame or layer\n";
        return 1;
    }
    return 0;
}
