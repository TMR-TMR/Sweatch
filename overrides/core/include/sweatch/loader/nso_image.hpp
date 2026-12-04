#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

namespace sweatch::loader {
enum class NsoError : std::uint8_t {
    None, TooSmall, BadMagic, InvalidSegment, FileRangeOutOfBounds,
    MemoryRangeOverflow, SegmentOverlap, EmptyText
};
struct NsoSegment {
    std::uint32_t file_offset{};
    std::uint32_t memory_offset{};
    std::uint32_t decompressed_size{};
    std::uint32_t stored_size{};
    bool compressed{};
    std::span<const std::byte> stored_bytes{};
};
struct NsoImageView {
    std::uint32_t flags{};
    NsoSegment text{}, ro{}, data{};
    std::uint32_t bss_size{};
};
struct NsoParseResult {
    NsoError error{NsoError::None};
    explicit operator bool() const noexcept { return error == NsoError::None; }
};
// Validates an NSO0 header and its three file-backed sections.
// Compressed sections are exposed as stored bytes; decompression/relocation/execution are separate stages.
NsoParseResult parse_nso(std::span<const std::byte> file, NsoImageView& output) noexcept;
const char* to_string(NsoError error) noexcept;
}
