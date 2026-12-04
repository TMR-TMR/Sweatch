#include "sweatch/loader/nca_header.hpp"
#include <limits>

namespace sweatch::loader {
namespace {
constexpr std::size_t kHeaderSize = 0xC00U;
constexpr std::size_t kMainHeaderEnd = 0x400U;
constexpr std::uint64_t kMediaUnit = 0x200U;
std::uint32_t u32(std::span<const std::byte> b, std::size_t o) noexcept {
    return std::uint32_t(std::to_integer<std::uint8_t>(b[o])) |
        (std::uint32_t(std::to_integer<std::uint8_t>(b[o+1U])) << 8U) |
        (std::uint32_t(std::to_integer<std::uint8_t>(b[o+2U])) << 16U) |
        (std::uint32_t(std::to_integer<std::uint8_t>(b[o+3U])) << 24U);
}
std::uint64_t u64(std::span<const std::byte> b, std::size_t o) noexcept {
    return std::uint64_t(u32(b,o)) | (std::uint64_t(u32(b,o+4U)) << 32U);
}
}
NcaParseResult parse_nca_header(std::span<const std::byte> bytes,
                                std::uint64_t file_size,
                                NcaHeaderView& out) noexcept {
    out = {};
    if (bytes.size() < kHeaderSize) return {NcaError::HeaderTooSmall};
    constexpr char versions[] = {'0','1','2','3'};
    if (std::to_integer<char>(bytes[0x200]) != 'N' ||
        std::to_integer<char>(bytes[0x201]) != 'C' ||
        std::to_integer<char>(bytes[0x202]) != 'A')
        return {NcaError::BadMagic};
    const char version = std::to_integer<char>(bytes[0x203]);
    bool known = false;
    for (const char v : versions) if (version == v) known = true;
    if (!known) return {NcaError::BadMagic};

    const auto distribution = std::to_integer<std::uint8_t>(bytes[0x204]);
    const auto content_type = std::to_integer<std::uint8_t>(bytes[0x205]);
    if (distribution > 1U) return {NcaError::InvalidDistributionType};
    if (content_type > 5U) return {NcaError::InvalidContentType};
    const auto content_size = u64(bytes,0x208U);
    if (content_size < kHeaderSize || content_size > file_size)
        return {NcaError::InvalidContentSize};

    NcaHeaderView parsed{};
    parsed.magic = {'N','C','A',version};
    parsed.distribution_type = distribution;
    parsed.content_type = content_type;
    parsed.key_generation_old = std::to_integer<std::uint8_t>(bytes[0x206]);
    parsed.key_area_key_index = std::to_integer<std::uint8_t>(bytes[0x207]);
    parsed.content_size = content_size;
    parsed.program_id = u64(bytes,0x210U);
    parsed.content_index = u32(bytes,0x218U);
    parsed.sdk_addon_version = u32(bytes,0x21CU);
    parsed.key_generation = std::to_integer<std::uint8_t>(bytes[0x220]);
    for (std::size_t i=0;i<parsed.rights_id.size();++i)
        parsed.rights_id[i] = bytes[0x230U+i];

    for (std::size_t i=0;i<parsed.sections.size();++i) {
        const auto base = 0x240U + i*0x10U;
        const auto start = u32(bytes,base);
        const auto end = u32(bytes,base+4U);
        if (start == 0U && end == 0U) continue;
        if (start == 0U || end <= start) return {NcaError::InvalidSectionRange};
        const std::uint64_t offset = std::uint64_t(start)*kMediaUnit;
        const std::uint64_t finish = std::uint64_t(end)*kMediaUnit;
        if (offset < kHeaderSize) return {NcaError::SectionBeforeHeader};
        if (finish > content_size || finish > file_size || finish < offset)
            return {NcaError::InvalidSectionRange};
        parsed.sections[i] = {start,end,offset,finish-offset,true};
    }
    out = parsed;
    return {};
}
const char* to_string(NcaError e) noexcept {
    switch (e) {
    case NcaError::None: return "none";
    case NcaError::HeaderTooSmall: return "decrypted NCA header is smaller than 0xC00";
    case NcaError::BadMagic: return "invalid NCA0-NCA3 magic";
    case NcaError::InvalidContentType: return "invalid NCA content type";
    case NcaError::InvalidDistributionType: return "invalid NCA distribution type";
    case NcaError::InvalidContentSize: return "NCA content size is inconsistent";
    case NcaError::InvalidSectionRange: return "invalid NCA section media range";
    case NcaError::SectionBeforeHeader: return "NCA section overlaps its header";
    case NcaError::AllocationFailure: return "allocation failure";
    }
    return "unknown NCA error";
}
}
