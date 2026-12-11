#pragma once
#include "sweatch/loader/nca_section_crypto.hpp"
#include <cstddef>
#include <cstdint>
#include <span>

namespace sweatch::loader {

enum class NcaSectionReadError : std::uint8_t {
    None, InvalidRange, InvalidCallback, SourceReadFailure, SinkWriteFailure,
    CryptoFailure
};

struct NcaSectionReadResult {
    NcaSectionReadError error{NcaSectionReadError::None};
    std::uint64_t bytes_processed{};
    NcaSectionCryptoError crypto_error{NcaSectionCryptoError::None};
    explicit operator bool() const noexcept { return error == NcaSectionReadError::None; }
};

using NcaSectionSourceRead = bool (*)(void* context, std::uint64_t absolute_offset,
                                      std::span<std::byte> destination) noexcept;
using NcaSectionPlaintextWrite = bool (*)(void* context, std::uint64_t offset_in_section,
                                          std::span<const std::byte> plaintext) noexcept;

// Reads and decrypts a bounded range in fixed-size chunks. The source callback
// receives absolute NCA file offsets; the sink receives offsets relative to the
// section. No whole-section allocation or persistent plaintext buffer is used.
NcaSectionReadResult stream_decrypt_nca_section_ctr(
    std::uint64_t section_file_offset,
    std::uint64_t section_size,
    std::uint64_t offset_in_section,
    std::uint64_t length,
    std::span<const std::byte, 16> content_key,
    std::span<const std::byte, 8> section_ctr,
    Aes128BlockOperation aes, void* aes_context,
    NcaSectionSourceRead source_read, void* source_context,
    NcaSectionPlaintextWrite plaintext_write, void* plaintext_context) noexcept;

const char* to_string(NcaSectionReadError error) noexcept;
}
