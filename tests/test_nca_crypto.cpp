#include "sweatch/loader/nca_header_crypto.hpp"
#include "sweatch/loader/nca_key_area.hpp"
#include <array>
#include <cassert>
#include <cstddef>
#include <span>
#include <string_view>

using namespace sweatch::loader;

namespace {
bool xor_block(void*, std::span<const std::byte, 16> key,
               std::span<const std::byte, 16> input,
               std::span<std::byte, 16> output, bool) noexcept {
    for (std::size_t i = 0; i < 16U; ++i) output[i] = input[i] ^ key[i];
    return true;
}

void alpha(std::array<std::byte,16>& tweak) {
    unsigned carry=0;
    for (auto& b:tweak) {
        const auto v=std::to_integer<unsigned>(b);
        const auto c=(v>>7U)&1U;
        b=std::byte(((v<<1U)&0xFFU)|carry);
        carry=c;
    }
    if(carry) tweak[0]^=std::byte{0x87};
}

void encrypt_sector(std::span<const std::byte,512> in,
                    std::span<std::byte,512> out,
                    const NcaHeaderKey& key, std::uint64_t sector) {
    std::array<std::byte,16> iv{}, tweak{}, mixed{}, encrypted{};
    for(std::size_t i=0;i<8U;++i)
        iv[8U+i]=std::byte((sector>>((7U-i)*8U))&0xFFU);
    const auto k1=std::span<const std::byte,16>(key.bytes.data(),16U);
    const auto k2=std::span<const std::byte,16>(key.bytes.data()+16U,16U);
    xor_block(nullptr,k2,iv,tweak,true);
    for(std::size_t off=0;off<512U;off+=16U) {
        for(std::size_t i=0;i<16U;++i) mixed[i]=in[off+i]^tweak[i];
        xor_block(nullptr,k1,mixed,encrypted,true);
        for(std::size_t i=0;i<16U;++i) out[off+i]=encrypted[i]^tweak[i];
        alpha(tweak);
    }
}
}

int main() {
    KeyStore store{};
    KeyFileView production{}, title{};
    production.kind=KeyFileKind::Production;
    title.kind=KeyFileKind::Title;
    KeyEntry entry{};
    entry.name="nca_header_key";
    entry.value_size=32U;
    for(std::size_t i=0;i<32U;++i) entry.value[i]=std::byte(i+1U);
    production.entries.push_back(entry);
    NcaHeaderKey key{};
    assert(load_nca_header_key(store,key)==NcaCryptoError::MissingHeaderKey);
    assert(merge_key_files(production,title,store));
    assert(load_nca_header_key(store,key)==NcaCryptoError::None);

    std::array<std::byte,0xC00> plain{}, encrypted{}, recovered{};
    plain[0x200]=std::byte{'N'};
    plain[0x201]=std::byte{'C'};
    plain[0x202]=std::byte{'A'};
    plain[0x203]=std::byte{'3'};
    for(std::size_t i=0;i<plain.size();++i)
        if(i<0x200U || i>=0x204U) plain[i]=std::byte((i*17U+3U)&0xFFU);
    for(std::size_t s=0;s<6U;++s) {
        const auto in=std::span<const std::byte,512>(plain.data()+s*512U,512U);
        auto out=std::span<std::byte,512>(encrypted.data()+s*512U,512U);
        encrypt_sector(in,out,key,s);
    }
    const auto result=decrypt_nca_header(encrypted,key,xor_block,nullptr,recovered);
    assert(result);
    assert(recovered==plain);

    std::array<std::byte,0xBFF> too_small{};
    assert(decrypt_nca_header(too_small,key,xor_block,nullptr,recovered).error==NcaCryptoError::InputTooSmall);
    assert(decrypt_nca_header(encrypted,key,nullptr,nullptr,recovered).error==NcaCryptoError::InvalidCipher);

    KeyEntry area_key_entry{};
    area_key_entry.name="nca_key_area_key_application_0f";
    area_key_entry.value_size=16U;
    for(std::size_t i=0;i<16U;++i) area_key_entry.value[i]=std::byte(0xA0U+i);
    store.entries.push_back(area_key_entry);
    NcaHeaderView header{};
    header.key_generation_old=2U;
    header.key_generation=0x10U; // max(2, 0x10) - 1 => revision 0x0f
    header.key_area_key_index=0U;
    std::array<std::byte,0x40> key_area_plain{}, key_area_encrypted{};
    for(std::size_t i=0;i<key_area_plain.size();++i)
        key_area_plain[i]=std::byte((i*5U+1U)&0xFFU);
    for(std::size_t off=0;off<key_area_plain.size();off+=16U) {
        const auto in=std::span<const std::byte,16>(key_area_plain.data()+off,16U);
        auto out=std::span<std::byte,16>(key_area_encrypted.data()+off,16U);
        xor_block(nullptr,std::span<const std::byte,16>(area_key_entry.value.data(),16U),in,out,false);
    }
    NcaContentKeyArea content_keys{};
    assert(decrypt_nca_key_area(store,header,key_area_encrypted,xor_block,nullptr,content_keys)==NcaKeyAreaError::None);
    assert(content_keys.keys==key_area_plain);
    auto rights_header=header;
    rights_header.rights_id[0]=std::byte{1};
    assert(decrypt_nca_key_area(store,rights_header,key_area_encrypted,xor_block,nullptr,content_keys)==NcaKeyAreaError::ExternalTitleKeyRequired);
    auto bad_index=header;
    bad_index.key_area_key_index=3U;
    assert(decrypt_nca_key_area(store,bad_index,key_area_encrypted,xor_block,nullptr,content_keys)==NcaKeyAreaError::InvalidKeyAreaIndex);

    clear_key_store(store);
    clear_key_file(production);
    clear_key_file(title);
    key.clear();
    return 0;
}
