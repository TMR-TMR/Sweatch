#include "sweatch/loader/nca_header_crypto.hpp"
#include <algorithm>

namespace sweatch::loader {
namespace {
constexpr std::size_t kHeaderAreaSize = 0xC00U;
constexpr std::size_t kSectorSize = 0x200U;
constexpr std::size_t kBlockSize = 16U;
constexpr std::size_t kSectorCount = kHeaderAreaSize / kSectorSize;

void wipe(std::span<std::byte> bytes) noexcept {
    volatile std::byte* p = bytes.data();
    for (std::size_t i = 0; i < bytes.size(); ++i) p[i] = std::byte{0};
}

void multiply_alpha(std::array<std::byte, 16>& tweak) noexcept {
    unsigned carry = 0;
    for (auto& value : tweak) {
        const auto current = std::to_integer<unsigned>(value);
        const auto next_carry = (current >> 7U) & 1U;
        value = std::byte(((current << 1U) & 0xFFU) | carry);
        carry = next_carry;
    }
    if (carry != 0U) tweak[0] ^= std::byte{0x87};
}

bool transform_sector(std::span<const std::byte, kSectorSize> input,
                      std::span<std::byte, kSectorSize> output,
                      std::span<const std::byte, 16> data_key,
                      std::span<const std::byte, 16> tweak_key,
                      std::uint64_t sector_number,
                      Aes128BlockOperation aes, void* context) noexcept {
    std::array<std::byte, 16> iv{};
    // Switch NCA uses a big-endian sector number in the low 64 bits of the tweak input.
    for (std::size_t i = 0; i < 8U; ++i) {
        iv[8U + i] = std::byte((sector_number >> ((7U - i) * 8U)) & 0xFFU);
    }
    std::array<std::byte, 16> tweak{};
    if (!aes(context, tweak_key, iv, tweak, true)) {
        wipe(iv);
        wipe(tweak);
        return false;
    }

    std::array<std::byte, 16> mixed{};
    std::array<std::byte, 16> block{};
    for (std::size_t offset = 0; offset < kSectorSize; offset += kBlockSize) {
        for (std::size_t i = 0; i < kBlockSize; ++i)
            mixed[i] = input[offset + i] ^ tweak[i];
        if (!aes(context, data_key, mixed, block, false)) {
            wipe(mixed);
            wipe(block);
            wipe(tweak);
            return false;
        }
        for (std::size_t i = 0; i < kBlockSize; ++i)
            output[offset + i] = block[i] ^ tweak[i];
        multiply_alpha(tweak);
    }
    wipe(mixed);
    wipe(block);
    wipe(tweak);
    wipe(iv);
    return true;
}
}

NcaHeaderKey::~NcaHeaderKey() noexcept { clear(); }

void NcaHeaderKey::clear() noexcept {
    volatile std::byte* p = bytes.data();
    for (std::size_t i = 0; i < bytes.size(); ++i) p[i] = std::byte{0};
}

NcaCryptoError load_nca_header_key(const KeyStore& keys, NcaHeaderKey& output) noexcept {
    output.clear();
    const auto* entry = find_key(keys, "nca_header_key");
    if (entry == nullptr) return NcaCryptoError::MissingHeaderKey;
    if (entry->value_size != output.bytes.size()) return NcaCryptoError::InvalidHeaderKeyLength;
    std::copy_n(entry->value.begin(), output.bytes.size(), output.bytes.begin());
    return NcaCryptoError::None;
}

NcaCryptoResult decrypt_nca_header(std::span<const std::byte> encrypted,
                                   const NcaHeaderKey& key,
                                   Aes128BlockOperation aes, void* context,
                                   std::span<std::byte> plaintext) noexcept {
    if (encrypted.size() < kHeaderAreaSize) return {NcaCryptoError::InputTooSmall};
    if (plaintext.size() < kHeaderAreaSize) return {NcaCryptoError::OutputTooSmall};
    if (aes == nullptr) return {NcaCryptoError::InvalidCipher};

    const auto data_key = std::span<const std::byte, 16>(key.bytes.data(), 16U);
    const auto tweak_key = std::span<const std::byte, 16>(key.bytes.data() + 16U, 16U);

    for (std::size_t sector = 0; sector < kSectorCount; ++sector) {
        const auto in = std::span<const std::byte, kSectorSize>(
            encrypted.data() + sector * kSectorSize, kSectorSize);
        auto out = std::span<std::byte, kSectorSize>(
            plaintext.data() + sector * kSectorSize, kSectorSize);
        if (!transform_sector(in, out, data_key, tweak_key,
                              static_cast<std::uint64_t>(sector), aes, context)) {
            wipe(plaintext.first(kHeaderAreaSize));
            return {NcaCryptoError::CipherFailure};
        }
    }

    const auto is_magic = [&plaintext](char version) noexcept {
        return plaintext[0x200] == std::byte{'N'} &&
               plaintext[0x201] == std::byte{'C'} &&
               plaintext[0x202] == std::byte{'A'} &&
               plaintext[0x203] == std::byte{static_cast<unsigned char>(version)};
    };
    if (is_magic('3')) return {};
    if (is_magic('2')) {
        // NCA2 section headers each use sector index zero rather than their physical index.
        for (std::size_t sector = 2U; sector < kSectorCount; ++sector) {
            const auto in = std::span<const std::byte, kSectorSize>(
                encrypted.data() + sector * kSectorSize, kSectorSize);
            auto out = std::span<std::byte, kSectorSize>(
                plaintext.data() + sector * kSectorSize, kSectorSize);
            if (!transform_sector(in, out, data_key, tweak_key, 0U, aes, context)) {
                wipe(plaintext.first(kHeaderAreaSize));
                return {NcaCryptoError::CipherFailure};
            }
        }
        return {};
    }
    const bool nca_prefix = plaintext[0x200] == std::byte{'N'} &&
                            plaintext[0x201] == std::byte{'C'} &&
                            plaintext[0x202] == std::byte{'A'};
    wipe(plaintext.first(kHeaderAreaSize));
    return {nca_prefix ? NcaCryptoError::UnsupportedNcaVersion : NcaCryptoError::InvalidMagic};
}

const char* to_string(NcaCryptoError error) noexcept {
    switch (error) {
    case NcaCryptoError::None: return "none";
    case NcaCryptoError::MissingHeaderKey: return "nca_header_key is missing";
    case NcaCryptoError::InvalidHeaderKeyLength: return "nca_header_key must be 32 bytes";
    case NcaCryptoError::InputTooSmall: return "encrypted NCA header area is smaller than 0xC00";
    case NcaCryptoError::OutputTooSmall: return "NCA plaintext output buffer is smaller than 0xC00";
    case NcaCryptoError::InvalidCipher: return "AES-128 block provider is not available";
    case NcaCryptoError::CipherFailure: return "AES-128 block operation failed";
    case NcaCryptoError::InvalidMagic: return "decrypted NCA header has invalid magic";
    case NcaCryptoError::UnsupportedNcaVersion: return "decrypted NCA version is not supported for header decryption";
    }
    return "unknown NCA cryptography error";
}
}
