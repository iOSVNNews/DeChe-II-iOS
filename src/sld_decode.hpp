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
// One pass through the container; returns a complete clip or nothing.
// Output RGBA is limited to 16 MiB for the entire clip.
std::optional<std::vector<SldFrame>> decode_sld_clip(const std::filesystem::path &path,
     unsigned first,unsigned count,bool shadow,unsigned max_dimension=1024);
// Sorted, distinct source indices; intermediate delta frames are decoded
// but not retained. Uses the same clip budget.
std::optional<std::vector<SldFrame>> decode_sld_samples(const std::filesystem::path &path,
     const std::vector<unsigned> &indices,bool shadow,unsigned max_dimension=1024);
std::optional<std::vector<SldFrame>> decode_sld_samples(const std::uint8_t *data,std::size_t size,
    const std::vector<unsigned> &indices,bool shadow,unsigned max_dimension=1024);

}
