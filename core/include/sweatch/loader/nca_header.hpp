#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace sweatch::loader {
enum class NcaError : std::uint8_t {
    None, HeaderTooSmall, BadMagic, InvalidContentType, InvalidDistributionType,
    InvalidContentSize, InvalidSectionRange, SectionBeforeHeader, InvalidFsHeaderVersion, InvalidFsType, InvalidHashType,
    InvalidEncryptionType, InvalidMetadataHashType, AllocationFailure
};
struct NcaSection {
    std::uint32_t media_start{};
    std::uint32_t media_end{};
    std::uint64_t offset{};
    std::uint64_t size{};
    bool present{};
    std::uint16_t fs_version{};
    std::uint8_t fs_type{};
    std::uint8_t hash_type{};
    std::uint8_t encryption_type{};
    std::uint8_t metadata_hash_type{};
    std::array<std::byte,8> section_ctr{};
};
struct NcaHeaderView {
    std::array<char,4> magic{};
    std::uint8_t distribution_type{};
    std::uint8_t content_type{};
    std::uint8_t key_generation_old{};
    std::uint8_t key_area_key_index{};
    std::uint64_t content_size{};
    std::uint64_t program_id{};
    std::uint32_t content_index{};
    std::uint32_t sdk_addon_version{};
    std::uint8_t key_generation{};
    std::array<std::byte,16> rights_id{};
    std::array<NcaSection,4> sections{};
};
// Parses a DECRYPTED 0xC00-byte NCA header. Raw NSP NCAs have an encrypted
// header and must not be passed here before user-authorized decryption.
struct NcaParseResult {
    NcaError error{NcaError::None};
    explicit operator bool() const noexcept { return error == NcaError::None; }
};
NcaParseResult parse_nca_header(std::span<const std::byte> decrypted_header,
                                std::uint64_t nca_file_size,
                                NcaHeaderView& output) noexcept;
const char* to_string(NcaError error) noexcept;
}
