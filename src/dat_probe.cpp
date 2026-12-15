#include "dat_probe.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <system_error>
#include <zlib.h>

namespace deche2 {
namespace fs = std::filesystem;
namespace {
struct Candidate {
    Edition edition;
    const char *path;
};
constexpr Candidate candidates[] = {
    {Edition::definitive, "resources/_common/dat/empires2_x2_p1.dat"},
    {Edition::hd, "resources/_common/dat/empires2_x1_p1.dat"},
    {Edition::conquerors, "Data/empires2_x1_p1.dat"},
};
constexpr std::uintmax_t compressed_limit = 128ull << 20;
constexpr std::uintmax_t decoded_limit = 256ull << 20;

bool inside(const fs::path &root, const fs::path &item) {
    const auto pair = std::mismatch(root.begin(), root.end(), item.begin(), item.end());
    return pair.first == root.end() && pair.second != item.end();
}

struct Inflater {
    z_stream z{};
    bool ready = inflateInit2(&z, -MAX_WBITS) == Z_OK;
    ~Inflater() { if (ready) inflateEnd(&z); }
};

bool numeric(char ch) { return ch >= '0' && ch <= '9'; }

bool validate_dat(std::istream &in, Probe &result) {
    Inflater inflater;
    if (!inflater.ready) return false;
    auto &z = inflater.z;
    std::array<unsigned char, 64*1024> input{}, output{};
    std::array<char, 8> header{};
    std::size_t filled = 0;
    std::uintmax_t compressed_read = 0;
    for (;;) {
        if (!z.avail_in) {
            in.read(reinterpret_cast<char *>(input.data()), input.size());
            if (in.bad() || !in.gcount()) return false;
            compressed_read += static_cast<std::uintmax_t>(in.gcount());
            if (compressed_read > compressed_limit || compressed_read > result.compressed_size) return false;
            z.next_in = input.data();
            z.avail_in = static_cast<uInt>(in.gcount());
        }
        z.next_out = output.data();
        z.avail_out = static_cast<uInt>(output.size());
        const auto before = z.avail_in;
        const int rc = inflate(&z, Z_NO_FLUSH);
        const auto produced = output.size() - z.avail_out;
        if (produced > decoded_limit - result.decoded_size) return false;
        result.decoded_size += produced;
        const auto take = std::min(header.size() - filled, produced);
        std::copy_n(output.begin(), take, header.begin() + filled);
        filled += take;
        if (rc == Z_STREAM_END) {
            // A second member or appended bytes do not belong to the DAT.
            if (z.avail_in || compressed_read != result.compressed_size ||
                in.peek() != std::char_traits<char>::eof() || in.bad()) return false;
            break;
        }
        if (rc != Z_OK || (!produced && before == z.avail_in)) return false;
    }
    if (filled != header.size() || !std::equal(header.begin(), header.begin()+4, "VER ") ||
        !numeric(header[4]) || header[5] != '.' || !numeric(header[6]) ||
        (header[7] != '\0' && header[7] != ' ' && !numeric(header[7]))) return false;
    result.dat_schema.assign(header.data()+4, numeric(header[7]) ? 4 : 3);
    return true;
}
}

Probe inspect(const fs::path &root) {
    Probe result;
    std::error_code ec;
    const auto fixed = fs::canonical(root, ec);
    if (ec || !fs::is_directory(fixed, ec)) {
        result.status = Status::access_error;
        return result;
    }
    const Candidate *found = nullptr;
    for (const auto &candidate : candidates) {
        const fs::path full = fixed / candidate.path;
        const auto st = fs::status(full, ec);
        if (!fs::exists(st)) {
            if (ec && ec != std::errc::no_such_file_or_directory && ec != std::errc::not_a_directory) {
                result.status = Status::access_error;
                return result;
            }
            continue;
        }
        if (found) {
            result.status = Status::ambiguous;
            return result;
        }
        found = &candidate;
    }
    if (!found) return result;
    result.edition = found->edition;
    result.relative_dat = found->path;
    const auto resolved = fs::canonical(fixed / result.relative_dat, ec);
    if (ec || !inside(fixed, resolved) || !fs::is_regular_file(resolved, ec)) {
        result.status = Status::access_error;
        return result;
    }
    result.compressed_size = fs::file_size(resolved, ec);
    if (ec) {
        result.status = Status::access_error;
        return result;
    }
    if (!result.compressed_size || result.compressed_size > compressed_limit) {
        result.status = Status::invalid_dat;
        return result;
    }
    std::ifstream in(resolved, std::ios::binary);
    if (!in) {
        result.status = Status::access_error;
        return result;
    }
    result.status = validate_dat(in, result) ? Status::dat_verified : Status::invalid_dat;
    return result;
}
}
