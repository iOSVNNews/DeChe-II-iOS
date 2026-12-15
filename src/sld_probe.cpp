// SLD container layout reference: SFTtech/openage, doc/media/sld-files.md.
// This indexes frame/layer boundaries. Pixel decompression is not implemented here.
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>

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
bool probe(const fs::path &path, bool print_frames) {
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
            if (length < 4 || !r.skip(((length + 3) & ~3ull) - 4)) return false;
            ++layers;
        }
        if (print_frames) std::cout << "frame=" << i << " id=" << frame_id << " width=" << w
                                    << " height=" << h << " hotspot_x=" << x << " hotspot_y=" << y
                                    << " layer_mask=" << unsigned(flags) << '\n';
    }
    if (r.offset != size) return false;
    std::cout << "version=4 frames=" << frames << " layers=" << layers
              << " max_width=" << max_width << " max_height=" << max_height << '\n';
    return true;
}
}
int main(int argc, char **argv) {
    const bool print_frames = argc == 3 && std::string_view(argv[1]) == "--frames";
    if (argc != 2 && !print_frames) {
        std::cerr << "Usage: deche2-sld [--frames] file.sld\n";
        return 2;
    }
    if (!probe(fs::u8path(argv[argc - 1]), print_frames)) {
        std::cerr << "Unsupported or malformed SLD frame table\n";
        return 1;
    }
    return 0;
}
