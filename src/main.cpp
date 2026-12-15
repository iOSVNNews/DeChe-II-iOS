#include "dat_probe.hpp"
#include <iostream>

int main(int argc, char **argv) {
    using deche2::Status;
    using deche2::Edition;
    if (argc != 2) {
        std::cerr << "Usage: deche2-probe <local extracted or installed game directory>\n";
        return 64;
    }
    const auto p = deche2::inspect(std::filesystem::u8path(argv[1]));
    switch (p.status) {
        case Status::not_found: std::cerr << "no_supported_dat\n"; return 2;
        case Status::ambiguous: std::cerr << "mixed_editions_select_one_directory\n"; return 3;
        case Status::invalid_dat: std::cerr << "invalid_or_oversized_dat\n"; return 4;
        case Status::access_error: std::cerr << "unreadable_or_outside_selected_directory\n"; return 5;
        case Status::dat_verified: break;
    }
    const char *edition = p.edition == Edition::definitive ? "definitive" : p.edition == Edition::hd ? "hd" : "conquerors";
    std::cout << "edition=" << edition << "\ndat_schema=" << p.dat_schema
              << "\nrelative_dat=" << p.relative_dat.generic_string()
              << "\ncompressed_bytes=" << p.compressed_size
              << "\ndecoded_bytes=" << p.decoded_size << "\n";
    return 0;
}
