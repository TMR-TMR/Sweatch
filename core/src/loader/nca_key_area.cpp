#include "sweatch/loader/nca_key_area.hpp"
#include <algorithm>
#include <array>
#include <string_view>

namespace sweatch::loader {
namespace {
void wipe(std::span<std::byte> bytes) noexcept {
    volatile std::byte* p=bytes.data();
    for(std::size_t i=0;i<bytes.size();++i) p[i]=std::byte{0};
}
bool has_rights_id(const NcaHeaderView& header) noexcept {
    for(const auto b:header.rights_id) if(b!=std::byte{0}) return true;
    return false;
}
}
NcaContentKeyArea::~NcaContentKeyArea() noexcept { clear(); }
void NcaContentKeyArea::clear() noexcept { wipe(keys); }

NcaKeyAreaError decrypt_nca_key_area(
    const KeyStore& store, const NcaHeaderView& header,
    std::span<const std::byte,0x40> encrypted,
    Aes128BlockOperation aes, void* context,
    NcaContentKeyArea& output) noexcept {
    output.clear();
    if(has_rights_id(header)) return NcaKeyAreaError::ExternalTitleKeyRequired;
    if(header.key_area_key_index>2U) return NcaKeyAreaError::InvalidKeyAreaIndex;
    if(header.key_generation_old>2U || header.key_generation==0xFFU ||
       header.key_generation>0x18U) return NcaKeyAreaError::InvalidKeyGeneration;
    if(aes==nullptr) return NcaKeyAreaError::InvalidCipher;

    const std::uint8_t generation=std::max(header.key_generation_old,header.key_generation);
    const std::uint8_t revision=generation==0U ? 0U : static_cast<std::uint8_t>(generation-1U);
    constexpr std::array<std::string_view,3> prefixes{
        "nca_key_area_key_application_",
        "nca_key_area_key_ocean_",
        "nca_key_area_key_system_"};
    constexpr char hex[]="0123456789abcdef";
    std::array<char,40> name{};
    const auto prefix=prefixes[header.key_area_key_index];
    std::copy(prefix.begin(),prefix.end(),name.begin());
    name[prefix.size()]=hex[(revision>>4U)&0xFU];
    name[prefix.size()+1U]=hex[revision&0xFU];
    const auto* key_entry=find_key(store,std::string_view(name.data(),prefix.size()+2U));
    if(key_entry==nullptr) return NcaKeyAreaError::MissingKeyAreaKey;
    if(key_entry->value_size!=16U) return NcaKeyAreaError::InvalidKeyAreaKeyLength;

    const auto key=std::span<const std::byte,16>(key_entry->value.data(),16U);
    std::array<std::byte,16> block{};
    for(std::size_t offset=0;offset<0x40U;offset+=16U) {
        const auto input=std::span<const std::byte,16>(encrypted.data()+offset,16U);
        if(!aes(context,key,input,block,false)) {
            wipe(block);
            output.clear();
            return NcaKeyAreaError::CipherFailure;
        }
        std::copy(block.begin(),block.end(),output.keys.begin()+static_cast<std::ptrdiff_t>(offset));
    }
    wipe(block);
    return NcaKeyAreaError::None;
}

const char* to_string(NcaKeyAreaError error) noexcept {
    switch(error) {
    case NcaKeyAreaError::None: return "none";
    case NcaKeyAreaError::ExternalTitleKeyRequired: return "NCA uses a Rights ID and requires its title key";
    case NcaKeyAreaError::InvalidKeyAreaIndex: return "invalid NCA key-area key index";
    case NcaKeyAreaError::InvalidKeyGeneration: return "invalid NCA key generation";
    case NcaKeyAreaError::MissingKeyAreaKey: return "required NCA key-area key is missing";
    case NcaKeyAreaError::InvalidKeyAreaKeyLength: return "NCA key-area key must be 16 bytes";
    case NcaKeyAreaError::InvalidCipher: return "AES-128 block provider is not available";
    case NcaKeyAreaError::CipherFailure: return "AES-128 key-area decryption failed";
    }
    return "unknown NCA key-area error";
}
}
