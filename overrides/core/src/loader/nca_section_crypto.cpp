#include "sweatch/loader/nca_section_crypto.hpp"
#include <algorithm>
#include <limits>

namespace sweatch::loader {
namespace {
void wipe(std::span<std::byte> bytes) noexcept {
    volatile std::byte* p=bytes.data();
    for(std::size_t i=0;i<bytes.size();++i) p[i]=std::byte{0};
}
bool add_counter(std::array<std::byte,16>& counter,std::uint64_t blocks) noexcept {
    for(std::size_t i=0;i<8U;++i) {
        const auto index=15U-i;
        const auto add=static_cast<unsigned>((blocks>>(i*8U))&0xFFU);
        const auto sum=std::to_integer<unsigned>(counter[index])+add;
        counter[index]=std::byte(sum&0xFFU);
        const auto carry=sum>>8U;
        if(carry==0U) {
            blocks >>= (i+1U)*8U;
            if(blocks==0U) return true;
            // Remaining high bytes are added on the next iterations.
        } else {
            blocks=(blocks>>(8U)) + 1U;
        }
    }
    return blocks==0U;
}
void increment_counter(std::array<std::byte,16>& counter) noexcept {
    for(std::size_t i=16U;i>0U;--i) {
        const auto value=std::to_integer<unsigned>(counter[i-1U]);
        counter[i-1U]=std::byte((value+1U)&0xFFU);
        if(value!=0xFFU) break;
    }
}
}
NcaSectionCryptoResult decrypt_nca_section_ctr(
    std::span<const std::byte> encrypted,
    std::span<std::byte> plaintext,
    std::span<const std::byte,16> key,
    std::span<const std::byte,8> section_ctr,
    std::uint64_t section_file_offset,
    std::uint64_t offset_in_section,
    Aes128BlockOperation aes, void* context) noexcept {
    if(plaintext.size()<encrypted.size()) return {NcaSectionCryptoError::OutputTooSmall};
    if((section_file_offset&0xFU)!=0U) return {NcaSectionCryptoError::InvalidSectionOffset};
    if(aes==nullptr) return {NcaSectionCryptoError::InvalidCipher};
    if(encrypted.empty()) return {};

    std::array<std::byte,16> counter{},stream{};
    for(std::size_t i=0;i<8U;++i) counter[i]=section_ctr[7U-i];
    const std::uint64_t initial_block=section_file_offset>>4U;
    for(std::size_t i=0;i<8U;++i)
        counter[8U+i]=std::byte((initial_block>>((7U-i)*8U))&0xFFU);
    const std::uint64_t skip_blocks=offset_in_section/16U;
    if(!add_counter(counter,skip_blocks)) {
        wipe(counter);
        return {NcaSectionCryptoError::CounterOverflow};
    }
    std::size_t skip=static_cast<std::size_t>(offset_in_section&0xFU);
    std::size_t consumed=0;
    while(consumed<encrypted.size()) {
        if(!aes(context,key,counter,stream,true)) {
            wipe(counter); wipe(stream); wipe(plaintext.first(encrypted.size()));
            return {NcaSectionCryptoError::CipherFailure};
        }
        const auto count=std::min<std::size_t>(16U-skip,encrypted.size()-consumed);
        for(std::size_t i=0;i<count;++i)
            plaintext[consumed+i]=encrypted[consumed+i]^stream[skip+i];
        consumed+=count;
        skip=0;
        if(consumed<encrypted.size()) increment_counter(counter);
    }
    wipe(counter); wipe(stream);
    return {};
}
const char* to_string(NcaSectionCryptoError error) noexcept {
    switch(error) {
    case NcaSectionCryptoError::None: return "none";
    case NcaSectionCryptoError::OutputTooSmall: return "NCA section plaintext buffer is too small";
    case NcaSectionCryptoError::InvalidSectionOffset: return "NCA section file offset is not AES-block aligned";
    case NcaSectionCryptoError::CounterOverflow: return "NCA AES-CTR counter overflow";
    case NcaSectionCryptoError::InvalidCipher: return "AES-128 block provider is not available";
    case NcaSectionCryptoError::CipherFailure: return "AES-128 CTR block operation failed";
    }
    return "unknown NCA section cryptography error";
}
}
