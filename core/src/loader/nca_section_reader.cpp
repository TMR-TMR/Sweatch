#include "sweatch/loader/nca_section_reader.hpp"
#include <algorithm>
#include <array>
#include <limits>

namespace sweatch::loader {
namespace {
constexpr std::size_t kChunkSize = 16U * 1024U;
void wipe(std::span<std::byte> bytes) noexcept {
    volatile std::byte* p = bytes.data();
    for (std::size_t i = 0; i < bytes.size(); ++i) p[i] = std::byte{0};
}
}

NcaSectionReadResult stream_decrypt_nca_section_ctr(
    std::uint64_t section_file_offset, std::uint64_t section_size,
    std::uint64_t offset_in_section, std::uint64_t length,
    std::span<const std::byte, 16> content_key,
    std::span<const std::byte, 8> section_ctr,
    Aes128BlockOperation aes, void* aes_context,
    NcaSectionSourceRead source_read, void* source_context,
    NcaSectionPlaintextWrite plaintext_write, void* plaintext_context) noexcept {
    if ((section_file_offset & 0xFU) != 0U ||
        offset_in_section > section_size ||
        length > section_size - offset_in_section ||
        section_file_offset > std::numeric_limits<std::uint64_t>::max() - offset_in_section ||
        section_file_offset + offset_in_section >
            std::numeric_limits<std::uint64_t>::max() - length) {
        return {NcaSectionReadError::InvalidRange, 0, NcaSectionCryptoError::None};
    }
    if (source_read == nullptr || plaintext_write == nullptr || aes == nullptr) {
        return {NcaSectionReadError::InvalidCallback, 0, NcaSectionCryptoError::None};
    }
    if (length == 0U) return {};

    std::array<std::byte, kChunkSize> encrypted{};
    std::array<std::byte, kChunkSize> plaintext{};
    std::uint64_t processed = 0;
    while (processed < length) {
        const auto count64 = std::min<std::uint64_t>(
            static_cast<std::uint64_t>(kChunkSize), length - processed);
        const auto count = static_cast<std::size_t>(count64);
        const auto absolute_offset = section_file_offset + offset_in_section + processed;
        if (!source_read(source_context, absolute_offset,
                         std::span<std::byte>(encrypted).first(count))) {
            wipe(encrypted); wipe(plaintext);
            return {NcaSectionReadError::SourceReadFailure, processed,
                    NcaSectionCryptoError::None};
        }
        const auto crypto = decrypt_nca_section_ctr(
            std::span<const std::byte>(encrypted).first(count),
            std::span<std::byte>(plaintext).first(count),
            content_key, section_ctr, section_file_offset,
            offset_in_section + processed, aes, aes_context);
        if (!crypto) {
            wipe(encrypted); wipe(plaintext);
            return {NcaSectionReadError::CryptoFailure, processed, crypto.error};
        }
        if (!plaintext_write(plaintext_context, offset_in_section + processed,
                             std::span<const std::byte>(plaintext).first(count))) {
            wipe(encrypted); wipe(plaintext);
            return {NcaSectionReadError::SinkWriteFailure, processed,
                    NcaSectionCryptoError::None};
        }
        wipe(std::span<std::byte>(encrypted).first(count));
        wipe(std::span<std::byte>(plaintext).first(count));
        processed += count64;
    }
    return {NcaSectionReadError::None, processed, NcaSectionCryptoError::None};
}

const char* to_string(NcaSectionReadError error) noexcept {
    switch (error) {
    case NcaSectionReadError::None: return "none";
    case NcaSectionReadError::InvalidRange: return "NCA section read range is invalid";
    case NcaSectionReadError::InvalidCallback: return "NCA section stream callback is missing";
    case NcaSectionReadError::SourceReadFailure: return "failed to read encrypted NCA section bytes";
    case NcaSectionReadError::SinkWriteFailure: return "failed to write decrypted NCA section bytes";
    case NcaSectionReadError::CryptoFailure: return "NCA section decryption failed";
    }
    return "unknown NCA section read error";
}
}
