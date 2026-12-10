#include "sweatch/loader/nca_header_crypto.hpp"
#include "sweatch/loader/nca_key_area.hpp"
#include "sweatch/loader/nca_section_crypto.hpp"
#include <openssl/evp.h>
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>

using namespace sweatch::loader;

namespace {
bool aes_ecb(void*, std::span<const std::byte,16> key,
             std::span<const std::byte,16> input,
             std::span<std::byte,16> output, bool encrypt) noexcept {
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return false;
    const EVP_CIPHER* cipher = EVP_aes_128_ecb();
    bool ok = (encrypt ? EVP_EncryptInit_ex(ctx,cipher,nullptr,
                    reinterpret_cast<const unsigned char*>(key.data()),nullptr)
                       : EVP_DecryptInit_ex(ctx,cipher,nullptr,
                    reinterpret_cast<const unsigned char*>(key.data()),nullptr)) == 1;
    ok = ok && EVP_CIPHER_CTX_set_padding(ctx,0) == 1;
    int written=0, final_written=0;
    if (ok) {
        ok = (encrypt ? EVP_EncryptUpdate(ctx,
                    reinterpret_cast<unsigned char*>(output.data()),&written,
                    reinterpret_cast<const unsigned char*>(input.data()),16)
                      : EVP_DecryptUpdate(ctx,
                    reinterpret_cast<unsigned char*>(output.data()),&written,
                    reinterpret_cast<const unsigned char*>(input.data()),16)) == 1;
    }
    if (ok) {
        ok = (encrypt ? EVP_EncryptFinal_ex(ctx,
                    reinterpret_cast<unsigned char*>(output.data())+written,&final_written)
                      : EVP_DecryptFinal_ex(ctx,
                    reinterpret_cast<unsigned char*>(output.data())+written,&final_written)) == 1;
    }
    EVP_CIPHER_CTX_free(ctx);
    return ok && written+final_written==16;
}

bool xts_sector(std::span<const std::byte,512> input,
                std::span<std::byte,512> output,
                std::span<const std::byte,32> key,
                std::uint64_t sector, bool encrypt) {
    std::array<unsigned char,16> iv{};
    for (std::size_t i=0;i<8U;++i)
        iv[8U+i]=static_cast<unsigned char>((sector>>((7U-i)*8U))&0xFFU);
    EVP_CIPHER_CTX* ctx=EVP_CIPHER_CTX_new();
    if(!ctx) return false;
    bool ok=(encrypt ? EVP_EncryptInit_ex(ctx,EVP_aes_128_xts(),nullptr,
                    reinterpret_cast<const unsigned char*>(key.data()),iv.data())
                      : EVP_DecryptInit_ex(ctx,EVP_aes_128_xts(),nullptr,
                    reinterpret_cast<const unsigned char*>(key.data()),iv.data()))==1;
    ok=ok && EVP_CIPHER_CTX_set_padding(ctx,0)==1;
    int written=0, final_written=0;
    if(ok) ok=(encrypt ? EVP_EncryptUpdate(ctx,
                    reinterpret_cast<unsigned char*>(output.data()),&written,
                    reinterpret_cast<const unsigned char*>(input.data()),512)
                      : EVP_DecryptUpdate(ctx,
                    reinterpret_cast<unsigned char*>(output.data()),&written,
                    reinterpret_cast<const unsigned char*>(input.data()),512))==1;
    if(ok) ok=(encrypt ? EVP_EncryptFinal_ex(ctx,
                    reinterpret_cast<unsigned char*>(output.data())+written,&final_written)
                      : EVP_DecryptFinal_ex(ctx,
                    reinterpret_cast<unsigned char*>(output.data())+written,&final_written))==1;
    EVP_CIPHER_CTX_free(ctx);
    return ok && written+final_written==512;
}

void test_key_area() {
    KeyStore store{};
    KeyEntry entry{};
    entry.name="nca_key_area_key_ocean_03";
    entry.value_size=16U;
    for(std::size_t i=0;i<16U;++i) entry.value[i]=std::byte(0x31U+i);
    store.entries.push_back(entry);
    NcaHeaderView header{};
    header.key_area_key_index=1U;
    header.key_generation_old=0U;
    header.key_generation=4U;
    std::array<std::byte,0x40> plain{}, encrypted{};
    for(std::size_t i=0;i<plain.size();++i) plain[i]=std::byte((i*13U+7U)&0xFFU);
    for(std::size_t offset=0;offset<plain.size();offset+=16U) {
        const auto in=std::span<const std::byte,16>(plain.data()+offset,16U);
        auto out=std::span<std::byte,16>(encrypted.data()+offset,16U);
        assert(aes_ecb(nullptr,std::span<const std::byte,16>(entry.value.data(),16U),in,out,true));
    }
    NcaContentKeyArea result{};
    assert(decrypt_nca_key_area(store,header,encrypted,aes_ecb,nullptr,result)==NcaKeyAreaError::None);
    assert(result.keys==plain);
    clear_key_store(store);
}

void test_section_ctr() {
    std::array<std::byte,16> key{};
    std::array<std::byte,8> section_ctr{};
    for(std::size_t i=0;i<key.size();++i) key[i]=std::byte(i*3U+1U);
    for(std::size_t i=0;i<section_ctr.size();++i) section_ctr[i]=std::byte(0x20U+i);
    constexpr std::uint64_t section_offset=0x600U;
    std::array<std::byte,16> iv{};
    for(std::size_t i=0;i<8U;++i) iv[i]=section_ctr[7U-i];
    for(std::size_t i=0;i<8U;++i)
        iv[8U+i]=std::byte(((section_offset>>4U)>>((7U-i)*8U))&0xFFU);

    std::array<std::byte,1024> plain{}, encrypted{}, recovered{};
    for(std::size_t i=0;i<plain.size();++i) plain[i]=std::byte((i*37U+9U)&0xFFU);
    EVP_CIPHER_CTX* ctx=EVP_CIPHER_CTX_new();
    assert(ctx!=nullptr);
    assert(EVP_EncryptInit_ex(ctx,EVP_aes_128_ctr(),nullptr,
        reinterpret_cast<const unsigned char*>(key.data()),
        reinterpret_cast<const unsigned char*>(iv.data()))==1);
    int written=0, final_written=0;
    assert(EVP_EncryptUpdate(ctx,reinterpret_cast<unsigned char*>(encrypted.data()),
        &written,reinterpret_cast<const unsigned char*>(plain.data()),1024)==1);
    assert(EVP_EncryptFinal_ex(ctx,reinterpret_cast<unsigned char*>(encrypted.data())+written,
        &final_written)==1);
    EVP_CIPHER_CTX_free(ctx);
    assert(written+final_written==1024);

    assert(decrypt_nca_section_ctr(encrypted,recovered,key,section_ctr,section_offset,0,
        aes_ecb,nullptr));
    assert(recovered==plain);

    std::array<std::byte,333> partial{};
    assert(decrypt_nca_section_ctr(
        std::span<const std::byte>(encrypted).subspan(137U,333U),partial,key,
        section_ctr,section_offset,137U,aes_ecb,nullptr));
    assert(std::equal(partial.begin(),partial.end(),plain.begin()+137));
    assert(decrypt_nca_section_ctr(encrypted,std::span<std::byte>(recovered).first(10U),
        key,section_ctr,section_offset,0,aes_ecb,nullptr).error==
        NcaSectionCryptoError::OutputTooSmall);
    assert(decrypt_nca_section_ctr(encrypted,recovered,key,section_ctr,section_offset+1U,0,
        aes_ecb,nullptr).error==NcaSectionCryptoError::InvalidSectionOffset);
}

void test_layout(char version, bool nca2) {
    NcaHeaderKey header_key{};
    for(std::size_t i=0;i<header_key.bytes.size();++i)
        header_key.bytes[i]=std::byte((i*7U+11U)&0xFFU);
    std::array<std::byte,0xC00> plain{}, encrypted{}, recovered{};
    for(std::size_t i=0;i<plain.size();++i)
        plain[i]=std::byte((i*29U+17U)&0xFFU);
    plain[0x200]=std::byte{'N'};
    plain[0x201]=std::byte{'C'};
    plain[0x202]=std::byte{'A'};
    plain[0x203]=std::byte{static_cast<unsigned char>(version)};
    for(std::size_t sector=0;sector<6U;++sector) {
        const auto in=std::span<const std::byte,512>(plain.data()+sector*512U,512U);
        auto out=std::span<std::byte,512>(encrypted.data()+sector*512U,512U);
        const std::uint64_t tweak_sector=(nca2 && sector>=2U) ? 0U : sector;
        assert(xts_sector(in,out,header_key.bytes,tweak_sector,true));
    }
    const auto result=decrypt_nca_header(encrypted,header_key,aes_ecb,nullptr,recovered);
    assert(result);
    assert(recovered==plain);
    header_key.clear();
}
}

int main() {
    test_key_area();
    test_section_ctr();
    test_layout('3',false);
    test_layout('2',true);
    return 0;
}
