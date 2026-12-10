#pragma once
#include "sweatch/loader/nca_header_crypto.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace sweatch::loader {
enum class NcaSectionCryptoError : std::uint8_t {
    None, OutputTooSmall, InvalidSectionOffset, CounterOverflow,
    InvalidCipher, CipherFailure
};
struct NcaSectionCryptoResult {
    NcaSectionCryptoError error{NcaSectionCryptoError::None};
    explicit operator bool() const noexcept { return error==NcaSectionCryptoError::None; }
};
// Decrypts a byte range from a standard AES-CTR NCA section. section_file_offset
// is the absolute section start within the NCA; offset_in_section is the byte
// position of this range within that section. The FS header's 8-byte section CTR
// is encoded in reverse order in the high half of the counter.
NcaSectionCryptoResult decrypt_nca_section_ctr(
    std::span<const std::byte> encrypted,
    std::span<std::byte> plaintext,
    std::span<const std::byte,16> content_key,
    std::span<const std::byte,8> section_ctr,
    std::uint64_t section_file_offset,
    std::uint64_t offset_in_section,
    Aes128BlockOperation aes, void* aes_context) noexcept;
const char* to_string(NcaSectionCryptoError error) noexcept;
}
