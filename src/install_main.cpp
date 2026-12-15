#include "zip_import.hpp"
#include <charconv>
#include <iostream>
#include <string_view>

int main(int argc, char **argv) {
    using namespace deche2;
    if (argc != 3 && argc != 4) {
        std::cerr << "Usage: deche2-install <data.zip> <new data directory> [max unpacked bytes]\n";
        return 64;
    }
    std::uint64_t limit = 128ull << 30;
    if (argc == 4) {
        const std::string_view txt(argv[3]);
        const auto out = std::from_chars(txt.data(), txt.data() + txt.size(), limit);
        if (out.ec != std::errc{} || out.ptr != txt.data()+txt.size()) return 64;
    }
    const auto r = install_de_zip(std::filesystem::u8path(argv[1]), std::filesystem::u8path(argv[2]), limit);
    if (r.status == InstallStatus::installed) {
        std::cout << "installed bytes=" << r.bytes << " dat_schema=" << r.dat.dat_schema << "\n";
        return 0;
    }
    const auto code = static_cast<unsigned>(r.status);
    std::cerr << "install_refused code=" << code << "\n";
    return code;
}
