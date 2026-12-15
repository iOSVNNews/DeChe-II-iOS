#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <iosfwd>
#include <vector>

namespace deche2 {
bool inspect_sld(const std::filesystem::path &path,std::ostream &out,bool print_frames);
using SldPixel=std::array<std::uint8_t,4>;
using SldPalette=std::array<std::uint8_t,768>;
struct SldFrame {
    unsigned width,height;
    int anchor_x,anchor_y;
    std::vector<SldPixel> pixels;
};
// Decodes the selected frame to straight-alpha RGBA. Returns no frame for
// malformed input, unsupported layers, or a frame without a main surface.
std::optional<SldFrame> decode_sld_frame(const std::filesystem::path &path,int index,
                                         bool shadow,const SldPalette *palette=nullptr,
                                         unsigned max_dimension=4096);
}
