#include "zip_import.hpp"
#include <archive.h>
#include <archive_entry.h>
#include <array>
#include <algorithm>
#include <fstream>
#include <map>
#include <memory>
#include <string_view>

namespace deche2 {
namespace fs = std::filesystem;
namespace {
constexpr std::uint64_t max_zip = 128ull << 30;
constexpr std::uint64_t max_entry = 16ull << 30;
constexpr unsigned max_entries = 120000;

struct Staging {
    fs::path lock;
    bool ours = false;
    ~Staging() {
        if (!ours) return;
        std::error_code ignored;
        fs::remove_all(lock, ignored);
    }
};

bool ascii_name_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == ' ';
}

std::string lower(std::string s) {
    for (char &c : s) if (c >= 'A' && c <= 'Z') c += ('a' - 'A');
    return s;
}

bool portable_name(std::string_view p) {
    if (p.empty() || p == "." || p == ".." || p.size() > 120 ||
        p.front() == ' ' || p.back() == '.' || p.back() == ' ' ||
        !std::all_of(p.begin(), p.end(), ascii_name_char)) return false;
    const auto stem = lower(std::string(p.substr(0, p.find('.'))));
    if (stem == "con" || stem == "nul" || stem == "aux" || stem == "prn" ||
        (stem.size() == 4 && (stem.substr(0, 3) == "com" || stem.substr(0, 3) == "lpt") &&
         stem.back() >= '0' && stem.back() <= '9')) return false;
    return true;
}

bool allowed_path(std::string &s, bool dir, std::map<std::string,std::string> &spellings) {
    if (s.empty() || s.size() > 240) return false;
    if (dir && s.back() == '/') s.pop_back();
    if (s.empty() || s.back() == '/' || (s != "resources" && s.rfind("resources/", 0) != 0)) return false;
    if (!dir && s == "resources") return false;
    unsigned depth = 0;
    for (std::size_t i = 0;;) {
        if (++depth > 12) return false;
        const auto stop = s.find('/', i);
        const auto end = stop == std::string::npos ? s.size() : stop;
        if (!portable_name(std::string_view(s).substr(i, end-i))) return false;
        const auto prefix = s.substr(0, end);
        auto [it, fresh] = spellings.emplace(lower(prefix), prefix);
        if (!fresh && it->second != prefix) return false;
        if (stop == std::string::npos) break;
        i = stop+1;
    }
    if (dir) return true;
    const auto ext = lower(fs::path(s).extension().string());
    return ext != ".exe" && ext != ".dll" && ext != ".so" && ext != ".dylib" &&
           ext != ".bat" && ext != ".cmd" && ext != ".ps1" && ext != ".sh" &&
           ext != ".msi" && ext != ".iso" && ext != ".rar" && ext != ".zip";
}

bool exists_any(const fs::path &p) {
    auto type = fs::symlink_status(p).type();
    return type != fs::file_type::not_found && type != fs::file_type::none;
}
}

InstallReport install_de_zip(const fs::path &zip, const fs::path &destination,
                             std::uint64_t max_unpacked) {
    InstallReport result;
    auto fail = [&](InstallStatus status) { result.status = status; return result; };
    try {
        if (max_unpacked == 0 || max_unpacked > max_zip || lower(zip.extension().string()) != ".zip" ||
            !fs::is_regular_file(fs::symlink_status(zip))) return fail(InstallStatus::invalid_zip);
        if (fs::file_size(zip) > max_zip) return fail(InstallStatus::limit);
        const auto target = fs::absolute(destination);
        const auto label = target.filename().string();
        if (!portable_name(label) || !fs::is_directory(target.parent_path())) return fail(InstallStatus::io_error);
        if (exists_any(target)) return fail(InstallStatus::destination_busy);
        Staging stage{target.parent_path() / ("." + label + ".import")};
        if (!fs::create_directory(stage.lock)) return fail(InstallStatus::destination_busy);
        stage.ours = true;
        fs::permissions(stage.lock, fs::perms::owner_all, fs::perm_options::replace);
        const auto incoming = stage.lock / "incoming";
        fs::create_directory(incoming);
        std::unique_ptr<archive, decltype(&archive_read_free)> ar(archive_read_new(), &archive_read_free);
        if (!ar || archive_read_support_format_zip_seekable(ar.get()) != ARCHIVE_OK) return result;
        const int opened =
#ifdef _WIN32
            archive_read_open_filename_w(ar.get(), zip.c_str(), 65536);
#else
            archive_read_open_filename(ar.get(), zip.c_str(), 65536);
#endif
        if (opened != ARCHIVE_OK) return fail(InstallStatus::invalid_zip);
        unsigned entries = 0;
        std::map<std::string, std::string> spellings;
        std::map<std::string, bool> seen;
        std::array<char, 64 * 1024> buf{};
        for (;;) {
            archive_entry *entry = nullptr;
            const int rc = archive_read_next_header(ar.get(), &entry);
            if (rc == ARCHIVE_EOF) break;
            if (rc != ARCHIVE_OK || !entry) return fail(InstallStatus::invalid_zip);
            if (++entries > max_entries) return fail(InstallStatus::limit);
            const char *name = archive_entry_pathname(entry);
            const auto kind = archive_entry_filetype(entry);
            const bool dir = kind == AE_IFDIR;
            if (!name || (!dir && kind != AE_IFREG) ||
                archive_entry_hardlink(entry) || archive_entry_symlink(entry) ||
                archive_entry_is_encrypted(entry) != 0) return fail(InstallStatus::invalid_zip);
            std::string relative(name);
            if (!allowed_path(relative, dir, spellings) || !seen.emplace(relative, dir).second)
                return fail(InstallStatus::invalid_zip);
            const auto dest = incoming / fs::path(relative);
            const auto length = archive_entry_size(entry);
            if (!archive_entry_size_is_set(entry) || length < 0) return fail(InstallStatus::invalid_zip);
            const auto bytes = static_cast<std::uint64_t>(length);
            if (dir) {
                if (bytes != 0 || archive_read_data(ar.get(), buf.data(), buf.size()) != 0)
                    return fail(InstallStatus::invalid_zip);
                fs::create_directories(dest);
                continue;
            }
            if (bytes > max_entry || bytes > max_unpacked - result.bytes ||
                bytes > fs::space(incoming).available) return fail(InstallStatus::limit);
            fs::create_directories(dest.parent_path());
            if (exists_any(dest)) return fail(InstallStatus::invalid_zip);
            std::ofstream out(dest, std::ios::binary);
            if (!out) return result;
            std::uint64_t written = 0;
            while (true) {
                const auto n = archive_read_data(ar.get(), buf.data(), buf.size());
                if (n < 0 || static_cast<std::uint64_t>(n) > bytes - written) return fail(InstallStatus::invalid_zip);
                if (n == 0) break;
                out.write(buf.data(), n);
                if (!out) return result;
                written += n;
            }
            out.close();
            if (!out) return result;
            if (written != bytes) return fail(InstallStatus::invalid_zip);
            result.bytes += written;
        }
        if (archive_read_close(ar.get()) != ARCHIVE_OK) return fail(InstallStatus::invalid_zip);
        result.dat = inspect(incoming);
        if (result.dat.status != Status::dat_verified || result.dat.edition != Edition::definitive)
            return fail(InstallStatus::invalid_data);
        if (exists_any(target)) return fail(InstallStatus::destination_busy);
        fs::rename(incoming, target);
        return fail(InstallStatus::installed);
    } catch (const fs::filesystem_error &) {
        return fail(InstallStatus::io_error);
    }
}
}
