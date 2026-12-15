#pragma once
#include "dat_probe.hpp"

namespace deche2 {
enum class InstallStatus { installed, invalid_zip, invalid_data, limit, destination_busy, io_error };
struct InstallReport {
    InstallStatus status = InstallStatus::io_error;
    std::uint64_t bytes = 0;
    Probe dat;
};
// Destination is a new version directory in an app-owned data root, never an
// existing installation. The reader accepts data ZIPs, not PC installers.
InstallReport install_de_zip(const std::filesystem::path &zip,
                             const std::filesystem::path &destination,
                             std::uint64_t max_unpacked = 128ull << 30);
}
