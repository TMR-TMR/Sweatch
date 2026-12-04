#include "sweatch/loader/nso_image.hpp"
#include <array>
#include <cstdint>
#include <limits>
#include <utility>

namespace sweatch::loader {
namespace {
constexpr std::size_t kHeaderSize = 0x100U;
constexpr std::size_t kFlagsOffset = 0x0CU;
constexpr std::uint32_t kCompressedText = 1U << 0U;
constexpr std::uint32_t kCompressedRo = 1U << 1U;
constexpr std::uint32_t kCompressedData = 1U << 2U;
std::uint32_t u32(std::span<const std::byte> b, std::size_t o) noexcept {
    return std::uint32_t(std::to_integer<std::uint8_t>(b[o])) |
        (std::uint32_t(std::to_integer<std::uint8_t>(b[o + 1U])) << 8U) |
        (std::uint32_t(std::to_integer<std::uint8_t>(b[o + 2U])) << 16U) |
        (std::uint32_t(std::to_integer<std::uint8_t>(b[o + 3U])) << 24U);
}
bool range_ok(std::uint32_t offset, std::uint32_t size, std::size_t total) noexcept {
    return offset <= total && size <= total - offset;
}
}
NsoParseResult parse_nso(std::span<const std::byte> file, NsoImageView& out) noexcept {
    out = {};
    if (file.size() < kHeaderSize) return {NsoError::TooSmall};
    constexpr std::array<char,4> magic{'N','S','O','0'};
    for (std::size_t i=0;i<magic.size();++i)
        if (std::to_integer<unsigned char>(file[i]) != static_cast<unsigned char>(magic[i]))
            return {NsoError::BadMagic};
    out.flags = u32(file, kFlagsOffset);
    out.bss_size = u32(file, 0x3CU);
    const std::array<std::size_t,3> header_offsets{0x10U,0x20U,0x30U};
    const std::array<std::size_t,3> compressed_size_offsets{0x90U,0x94U,0x98U};
    const std::array<std::uint32_t,3> compressed_bits{kCompressedText,kCompressedRo,kCompressedData};
    std::array<NsoSegment,3> segments{};
    for (std::size_t i=0;i<segments.size();++i) {
        const auto h=header_offsets[i];
        auto& s=segments[i];
        s.file_offset=u32(file,h);
        s.memory_offset=u32(file,h+4U);
        s.decompressed_size=u32(file,h+8U);
        s.compressed=(out.flags & compressed_bits[i]) != 0U;
        const auto header_stored=u32(file,compressed_size_offsets[i]);
        s.stored_size=s.compressed ? header_stored : s.decompressed_size;
        if (s.decompressed_size==0U) {
            if (i==0U) return {NsoError::EmptyText};
            if (s.stored_size!=0U) return {NsoError::InvalidSegment};
            continue;
        }
        if (s.stored_size==0U || s.file_offset < kHeaderSize) return {NsoError::InvalidSegment};
        if (!range_ok(s.file_offset,s.stored_size,file.size()))
            return {NsoError::FileRangeOutOfBounds};
        const auto memory_end=std::uint64_t(s.memory_offset)+s.decompressed_size;
        if (memory_end>std::numeric_limits<std::uint32_t>::max())
            return {NsoError::MemoryRangeOverflow};
        s.stored_bytes=file.subspan(s.file_offset,s.stored_size);
    }
    for (std::size_t i=0;i<segments.size();++i) for (std::size_t j=i+1U;j<segments.size();++j) {
        const auto& a=segments[i]; const auto& b=segments[j];
        if (a.decompressed_size==0U || b.decompressed_size==0U) continue;
        const auto a_mem_end=std::uint64_t(a.memory_offset)+a.decompressed_size;
        const auto b_mem_end=std::uint64_t(b.memory_offset)+b.decompressed_size;
        if (a.memory_offset<b_mem_end && b.memory_offset<a_mem_end)
            return {NsoError::SegmentOverlap};
        const auto a_file_end=std::uint64_t(a.file_offset)+a.stored_size;
        const auto b_file_end=std::uint64_t(b.file_offset)+b.stored_size;
        if (a.file_offset<b_file_end && b.file_offset<a_file_end)
            return {NsoError::SegmentOverlap};
    }
    const auto data_end=std::uint64_t(segments[2].memory_offset)+segments[2].decompressed_size;
    if (std::uint64_t(out.bss_size) > std::numeric_limits<std::uint32_t>::max()-data_end)
        return {NsoError::MemoryRangeOverflow};
    out.text=segments[0]; out.ro=segments[1]; out.data=segments[2];
    return {};
}
const char* to_string(NsoError e) noexcept {
    switch(e) {
    case NsoError::None: return "none";
    case NsoError::TooSmall: return "NSO0 header too small";
    case NsoError::BadMagic: return "missing NSO0 magic";
    case NsoError::InvalidSegment: return "invalid NSO section sizes";
    case NsoError::FileRangeOutOfBounds: return "NSO section outside file";
    case NsoError::MemoryRangeOverflow: return "NSO virtual memory range overflow";
    case NsoError::SegmentOverlap: return "overlapping NSO sections";
    case NsoError::EmptyText: return "empty NSO text section";
    }
    return "unknown NSO error";
}
}
