#pragma once
#include "sweatch/loader/key_store.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace sweatch::loader {

struct NcaHeaderKey {
    std::array<std::byte, 32> bytes{};
    NcaHeaderKey() = default;
    NcaHeaderKey(const NcaHeaderKey&) = delete;
    NcaHeaderKey& operator=(const NcaHeaderKey&) = delete;
    NcaHeaderKey(NcaHeaderKey&&) = delete;
    NcaHeaderKey& operator=(NcaHeaderKey&&) = delete;
    ~NcaHeaderKey() noexcept;
    void clear() noexcept;
};

enum class NcaCryptoError : std::uint8_t {
    None, MissingHeaderKey, InvalidHeaderKeyLength, InputTooSmall,
    OutputTooSmall, InvalidCipher, CipherFailure, InvalidMagic,
    UnsupportedNcaVersion
};

struct NcaCryptoResult {
    NcaCryptoError error{NcaCryptoError::None};
    explicit operator bool() const noexcept { return error == NcaCryptoError::None; }
};

// The Switch header key is 32 bytes: two AES-128 keys used by XTS.
NcaCryptoError load_nca_header_key(const KeyStore& keys, NcaHeaderKey& output) noexcept;

// Platform supplies one AES-128 ECB block operation. No key bytes are logged or retained
// by this interface. encrypt=true performs AES encryption; false performs decryption.
using Aes128BlockOperation = bool (*)(
    void* context,
    std::span<const std::byte, 16> key,
    std::span<const std::byte, 16> input,
    std::span<std::byte, 16> output,
    bool encrypt) noexcept;

// Decrypts the encrypted 0xC00-byte NCA header area. Supports NCA2 and NCA3 layouts.
// The platform AES block provider is deliberately injected; this core does not ship
// a home-grown AES implementation.
NcaCryptoResult decrypt_nca_header(
    std::span<const std::byte> encrypted,
    const NcaHeaderKey& key,
    Aes128BlockOperation aes,
    void* aes_context,
    std::span<std::byte> plaintext) noexcept;

const char* to_string(NcaCryptoError error) noexcept;

}
