#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
namespace sweatch::loader {
enum class NroError : std::uint8_t { None, TooSmall, BadMagic, BadDeclaredSize, BadSegmentAlignment, SegmentOutOfBounds, SegmentOverlap, MissingText };
struct NroSegment { std::uint32_t offset{}; std::uint32_t size{}; std::span<const std::byte> bytes{}; };
struct NroImageView {
 std::uint32_t file_size{};
 NroSegment text{}, ro{}, data{};
 std::uint32_t bss_size{};
};
struct NroParseResult {
 NroError error{NroError::None};
 explicit operator bool() const noexcept { return error==NroError::None; }
};
// Parses the documented NRO0 header and exposes bounded file-backed segments.
// This does not relocate, map, or execute the image and is not an NSO/NSP loader.
NroParseResult parse_nro(std::span<const std::byte> file, NroImageView& output) noexcept;
const char* to_string(NroError error) noexcept;
}
