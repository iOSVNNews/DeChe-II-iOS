#include "sld_decode.hpp"
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace fs=std::filesystem;
int main(int argc, char **argv) {
    if ((argc==5 && std::string_view(argv[1])=="--clip-check") ||
        (argc==4 && std::string_view(argv[1])=="--sample-check")) {
        const auto path=fs::u8path(argv[argc-1]);
        std::optional<std::vector<deche2::SldFrame>> clip;
        if (argc==5) {
            unsigned range[2]{};
            for (unsigned i=0;i<2;++i) {
                const std::string_view token(argv[2+i]);
                const auto n=std::from_chars(token.data(),token.data()+token.size(),range[i]);
                if (n.ec!=std::errc{} || n.ptr!=token.data()+token.size()) return 2;
            }
            clip=deche2::decode_sld_clip(path,range[0],range[1],true);
        } else {
            std::vector<unsigned> indices;
            const std::string_view list(argv[2]);
            std::size_t first=0;
            for (;;) {
                const auto comma=list.find(',',first);
                const auto item=list.substr(first,comma==list.npos ? list.npos : comma-first);
                if (item.empty() || indices.size()==64) return 2;
                unsigned n;
                const auto parsed=std::from_chars(item.data(),item.data()+item.size(),n);
                if (parsed.ec!=std::errc{} || parsed.ptr!=item.data()+item.size()) return 2;
                indices.push_back(n);
                if (comma==list.npos) break;
                first=comma+1;
            }
            clip=deche2::decode_sld_samples(path,indices,true);
        }
        if (!clip) return 1;
        for (const auto &frame:*clip) {
            std::uint64_t hash=14695981039346656037ull;
            for (const auto &p:frame.pixels) for (auto c:p) {hash^=c;hash*=1099511628211ull;}
            std::cout<<frame.width<<','<<frame.height<<','<<frame.anchor_x<<','<<frame.anchor_y<<','<<hash<<'\n';
        }
        return std::cout ? 0:1;
    }
    const bool print_frames = argc == 3 && std::string_view(argv[1]) == "--frames";
    int preview=-1;
    bool preview_arg=false;
    const bool with_team=argc==5 && std::string_view(argv[1])=="--pam-team";
    const bool with_shadow=with_team || (argc==4 && std::string_view(argv[1])=="--pam-shadow");
    deche2::SldPalette palette{};
    if (with_team || (argc==4 && (with_shadow || std::string_view(argv[1])=="--pam"))) {
        const std::string_view index(argv[2]);
        const auto result=std::from_chars(index.data(),index.data()+index.size(),preview);
        preview_arg=result.ec==std::errc{} && result.ptr==index.data()+index.size() && preview>=0;
    }
    if (argc != 2 && !print_frames && !preview_arg) {
        std::cerr << "Usage: deche2-sld [--frames | --pam frame-index | --pam-shadow frame-index] file.sld\n       deche2-sld --pam-team frame-index palette.rgb file.sld\n       deche2-sld --clip-check first count file.sld\n";
        return 2;
    }
    if (with_team) {
        auto path=fs::u8path(argv[3]);
        std::error_code ec;
        if (!fs::is_regular_file(fs::symlink_status(path,ec)) || ec || fs::file_size(path,ec)!=palette.size() || ec) {
            std::cerr << "Expected a regular 768-byte RGB palette\n";
            return 1;
        }
        std::ifstream in(path,std::ios::binary);
        if (!in.read(reinterpret_cast<char *>(palette.data()),palette.size()) ||
            in.peek()!=std::char_traits<char>::eof()) return 1;
    }
    const auto path=fs::u8path(argv[argc-1]);
    if (preview<0) {
        if (deche2::inspect_sld(path,std::cout,print_frames)) return 0;
    } else if (const auto frame=deche2::decode_sld_frame(path,preview,with_shadow,with_team ? &palette : nullptr)) {
#ifdef _WIN32
        if (_setmode(_fileno(stdout), _O_BINARY)==-1) return 1;
#endif
        std::cout << "P7\nWIDTH " << frame->width << "\nHEIGHT " << frame->height
                  << "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
        static_assert(sizeof(deche2::SldPixel)==4);
        std::cout.write(reinterpret_cast<const char *>(frame->pixels.data()),frame->pixels.size()*4);
        return std::cout ? 0:1;
    }
    std::cerr << "Unsupported or malformed SLD frame or layer\n";
    return 1;
}
