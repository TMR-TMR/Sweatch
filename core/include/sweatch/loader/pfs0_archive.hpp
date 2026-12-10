#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace sweatch::loader {
enum class Pfs0Error : std::uint8_t {
    None, TooSmall, BadMagic, TooManyEntries, TableOutOfBounds,
    InvalidNameOffset, UnterminatedName, InvalidFileRange, AllocationFailure
};
struct Pfs0Entry {
    std::string name;
    std::uint64_t offset{};
    std::uint64_t size{};
    std::span<const std::byte> bytes{};
};
struct Pfs0ArchiveView {
    std::vector<Pfs0Entry> entries;
    std::uint64_t data_offset{};
};
struct Pfs0ParseResult {
    Pfs0Error error{Pfs0Error::None};
    explicit operator bool() const noexcept { return error == Pfs0Error::None; }
};
// Parses the PFS0 container used by NSP packages. Entry offsets are exposed
// as bounded views; NCA decryption, content verification and execution are not performed.
Pfs0ParseResult parse_pfs0(std::span<const std::byte> file, Pfs0ArchiveView& output) noexcept;
const char* to_string(Pfs0Error error) noexcept;
}
