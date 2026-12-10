#pragma once
#include "sweatch/loader/key_store.hpp"
#include "sweatch/loader/nca_header.hpp"
#include "sweatch/loader/nca_header_crypto.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace sweatch::loader {
struct NcaContentKeyArea {
    std::array<std::byte,0x40> keys{};
    NcaContentKeyArea() = default;
    NcaContentKeyArea(const NcaContentKeyArea&) = delete;
    NcaContentKeyArea& operator=(const NcaContentKeyArea&) = delete;
    ~NcaContentKeyArea() noexcept;
    void clear() noexcept;
};
enum class NcaKeyAreaError : std::uint8_t {
    None, ExternalTitleKeyRequired, InvalidKeyAreaIndex, InvalidKeyGeneration,
    MissingKeyAreaKey, InvalidKeyAreaKeyLength, InvalidCipher, CipherFailure
};
NcaKeyAreaError decrypt_nca_key_area(
    const KeyStore& keys, const NcaHeaderView& header,
    std::span<const std::byte,0x40> encrypted_key_area,
    Aes128BlockOperation aes, void* aes_context,
    NcaContentKeyArea& output) noexcept;
const char* to_string(NcaKeyAreaError error) noexcept;
}
