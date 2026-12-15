#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

namespace deche2 {
enum class Edition { definitive, hd, conquerors };
enum class Status { dat_verified, not_found, ambiguous, invalid_dat, access_error };
struct Probe {
    Status status = Status::not_found;
    Edition edition = Edition::definitive;
    std::filesystem::path relative_dat;
    std::string dat_schema;
    std::uintmax_t compressed_size = 0;
    std::uintmax_t decoded_size = 0;
};
// Reads only one recognized DAT inside the explicitly selected directory.
// dat_verified means the container and header passed checks, not engine compatibility.
Probe inspect(const std::filesystem::path &root);
}
