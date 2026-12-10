#include "sweatch/loader/pfs0_archive.hpp"
#include <limits>

namespace sweatch::loader {
namespace {
constexpr std::size_t kHeaderSize = 0x10U;
constexpr std::size_t kEntrySize = 0x18U;
constexpr std::uint32_t kMaxEntries = 65536U;
std::uint32_t u32(std::span<const std::byte> b, std::size_t o) noexcept {
    return std::uint32_t(std::to_integer<std::uint8_t>(b[o])) |
        (std::uint32_t(std::to_integer<std::uint8_t>(b[o + 1U])) << 8U) |
        (std::uint32_t(std::to_integer<std::uint8_t>(b[o + 2U])) << 16U) |
        (std::uint32_t(std::to_integer<std::uint8_t>(b[o + 3U])) << 24U);
}
std::uint64_t u64(std::span<const std::byte> b, std::size_t o) noexcept {
    return std::uint64_t(u32(b, o)) | (std::uint64_t(u32(b, o + 4U)) << 32U);
}
bool add_ok(std::uint64_t a, std::uint64_t b, std::uint64_t& out) noexcept {
    if (b > std::numeric_limits<std::uint64_t>::max() - a) return false;
    out = a + b; return true;
}
}
Pfs0ParseResult parse_pfs0(std::span<const std::byte> file, Pfs0ArchiveView& out) noexcept {
    out = {};
    if (file.size() < kHeaderSize) return {Pfs0Error::TooSmall};
    if (std::to_integer<char>(file[0]) != 'P' || std::to_integer<char>(file[1]) != 'F' ||
        std::to_integer<char>(file[2]) != 'S' || std::to_integer<char>(file[3]) != '0')
        return {Pfs0Error::BadMagic};
    const auto count = u32(file, 4U);
    const auto string_size = u32(file, 8U);
    if (count > kMaxEntries) return {Pfs0Error::TooManyEntries};
    const std::uint64_t entries_bytes = std::uint64_t(count) * kEntrySize;
    std::uint64_t strings_start{}, data_start{};
    if (!add_ok(kHeaderSize, entries_bytes, strings_start) ||
        !add_ok(strings_start, string_size, data_start) || data_start > file.size())
        return {Pfs0Error::TableOutOfBounds};
    const auto strings = file.subspan(static_cast<std::size_t>(strings_start), string_size);
    try {
    out.entries.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto base = kHeaderSize + static_cast<std::size_t>(i) * kEntrySize;
        const auto relative = u64(file, base);
        const auto size = u64(file, base + 8U);
        const auto name_offset = u32(file, base + 16U);
        if (name_offset >= strings.size()) { out = {}; return {Pfs0Error::InvalidNameOffset}; }
        std::size_t end = name_offset;
        while (end < strings.size() && strings[end] != std::byte{0}) ++end;
        if (end == strings.size()) { out = {}; return {Pfs0Error::UnterminatedName}; }
        std::uint64_t absolute{}, finish{};
        if (!add_ok(data_start, relative, absolute) || !add_ok(absolute, size, finish) ||
            finish > file.size()) { out = {}; return {Pfs0Error::InvalidFileRange}; }
        const auto name_bytes = strings.subspan(name_offset, end - name_offset);
        std::string name;
        name.reserve(name_bytes.size());
        for (const auto c : name_bytes) name.push_back(static_cast<char>(std::to_integer<unsigned char>(c)));
        out.entries.push_back({std::move(name), absolute, size,
            file.subspan(static_cast<std::size_t>(absolute), static_cast<std::size_t>(size))});
    }
    out.data_offset = data_start;
    return {};
    } catch (...) {
        out = {};
        return {Pfs0Error::AllocationFailure};
    }
}
const char* to_string(Pfs0Error e) noexcept {
    switch (e) {
    case Pfs0Error::None: return "none";
    case Pfs0Error::TooSmall: return "PFS0 header too small";
    case Pfs0Error::BadMagic: return "missing PFS0 magic";
    case Pfs0Error::TooManyEntries: return "too many PFS0 entries";
    case Pfs0Error::TableOutOfBounds: return "PFS0 tables outside file";
    case Pfs0Error::InvalidNameOffset: return "invalid PFS0 name offset";
    case Pfs0Error::UnterminatedName: return "unterminated PFS0 name";
    case Pfs0Error::InvalidFileRange: return "PFS0 entry outside file";
    case Pfs0Error::AllocationFailure: return "not enough memory for PFS0 directory";
    }
    return "unknown PFS0 error";
}
}
