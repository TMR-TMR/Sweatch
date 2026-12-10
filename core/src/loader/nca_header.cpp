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

    // The corresponding 0x200-byte FS header is part of the decrypted 0xC00 area.
    for (std::size_t i=0;i<parsed.sections.size();++i) {
        auto& section=parsed.sections[i];
        if (!section.present) continue;
        const auto fs_base=kMainHeaderEnd+i*0x200U;
        const auto fs_version=static_cast<std::uint16_t>(
            std::to_integer<std::uint8_t>(bytes[fs_base]) |
            (std::uint16_t(std::to_integer<std::uint8_t>(bytes[fs_base+1U]))<<8U));
        const auto fs_type=std::to_integer<std::uint8_t>(bytes[fs_base+2U]);
        const auto hash_type=std::to_integer<std::uint8_t>(bytes[fs_base+3U]);
        const auto encryption_type=std::to_integer<std::uint8_t>(bytes[fs_base+4U]);
        const auto metadata_hash_type=std::to_integer<std::uint8_t>(bytes[fs_base+5U]);
        if (fs_version!=2U) return {NcaError::InvalidFsHeaderVersion};
        if (fs_type>1U) return {NcaError::InvalidFsType};
        if (hash_type>6U) return {NcaError::InvalidHashType};
        if (encryption_type>6U) return {NcaError::InvalidEncryptionType};
        if (metadata_hash_type>1U) return {NcaError::InvalidMetadataHashType};
        section.fs_version=fs_version;
        section.fs_type=fs_type;
        section.hash_type=hash_type;
        section.encryption_type=encryption_type;
        section.metadata_hash_type=metadata_hash_type;
        for(std::size_t ctr_byte=0;ctr_byte<section.section_ctr.size();++ctr_byte)
            section.section_ctr[ctr_byte]=bytes[fs_base+0x140U+ctr_byte];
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
    case NcaError::InvalidFsHeaderVersion: return "unsupported NCA FS header version";
    case NcaError::InvalidFsType: return "invalid NCA filesystem type";
    case NcaError::InvalidHashType: return "invalid NCA filesystem hash type";
    case NcaError::InvalidEncryptionType: return "invalid NCA filesystem encryption type";
    case NcaError::InvalidMetadataHashType: return "invalid NCA metadata hash type";
    case NcaError::AllocationFailure: return "allocation failure";
    }
    return "unknown NCA error";
}
}
