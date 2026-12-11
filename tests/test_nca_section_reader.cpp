#include "sweatch/loader/nca_section_reader.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace sweatch::loader;

namespace {
struct MemoryIo {
    std::vector<std::byte> file;
    std::vector<std::byte> output;
    bool fail_read{};
    bool fail_write{};
    std::uint64_t section_offset{};
};
bool xor_aes(void*, std::span<const std::byte,16> key,
             std::span<const std::byte,16> input,
             std::span<std::byte,16> output, bool) noexcept {
    for (std::size_t i=0;i<16U;++i) output[i]=input[i]^key[i];
    return true;
}
bool read_memory(void* opaque, std::uint64_t offset, std::span<std::byte> out) noexcept {
    auto& io=*static_cast<MemoryIo*>(opaque);
    if(io.fail_read || offset>io.file.size() || out.size()>io.file.size()-static_cast<std::size_t>(offset)) return false;
    std::copy_n(io.file.begin()+static_cast<std::ptrdiff_t>(offset),out.size(),out.begin());
    return true;
}
bool write_memory(void* opaque, std::uint64_t offset, std::span<const std::byte> in) noexcept {
    auto& io=*static_cast<MemoryIo*>(opaque);
    if(io.fail_write || offset>io.output.size() || in.size()>io.output.size()-static_cast<std::size_t>(offset)) return false;
    std::copy(in.begin(),in.end(),io.output.begin()+static_cast<std::ptrdiff_t>(offset));
    return true;
}
}

int main() {
    constexpr std::uint64_t section_offset=0x1000U;
    constexpr std::size_t section_size=70000U;
    std::array<std::byte,16> key{};
    std::array<std::byte,8> ctr{};
    for(std::size_t i=0;i<key.size();++i) key[i]=std::byte(i*7U+3U);
    for(std::size_t i=0;i<ctr.size();++i) ctr[i]=std::byte(i+0x20U);

    MemoryIo io{};
    io.file.resize(section_offset+section_size);
    io.output.resize(section_size);
    std::vector<std::byte> expected(section_size);
    for(std::size_t i=0;i<section_size;++i) expected[i]=std::byte((i*31U+9U)&0xFFU);

    // Build an encrypted fixture with the same reversible provider, then verify
    // the streaming path recovers the original bytes across multiple chunks.
    std::vector<std::byte> encrypted(section_size);
    assert(decrypt_nca_section_ctr(expected,encrypted,key,ctr,section_offset,0,
        xor_aes,nullptr));
    for(std::size_t i=0;i<section_size;++i) io.file[section_offset+i]=encrypted[i];
    auto result=stream_decrypt_nca_section_ctr(section_offset,section_size,0,
        section_size,key,ctr,xor_aes,nullptr,read_memory,&io,write_memory,&io);
    assert(result && result.bytes_processed==section_size);
    assert(io.output==expected);

    io.fail_read=true;
    result=stream_decrypt_nca_section_ctr(section_offset,section_size,0,100,
        key,ctr,xor_aes,nullptr,read_memory,&io,write_memory,&io);
    assert(result.error==NcaSectionReadError::SourceReadFailure && result.bytes_processed==0);
    io.fail_read=false; io.fail_write=true;
    result=stream_decrypt_nca_section_ctr(section_offset,section_size,0,100,
        key,ctr,xor_aes,nullptr,read_memory,&io,write_memory,&io);
    assert(result.error==NcaSectionReadError::SinkWriteFailure && result.bytes_processed==0);
    io.fail_write=false;
    result=stream_decrypt_nca_section_ctr(section_offset,section_size,section_size,1,
        key,ctr,xor_aes,nullptr,read_memory,&io,write_memory,&io);
    assert(result.error==NcaSectionReadError::InvalidRange);
    result=stream_decrypt_nca_section_ctr(section_offset,section_size,0,0,
        key,ctr,nullptr,nullptr,read_memory,&io,write_memory,&io);
    assert(result.error==NcaSectionReadError::InvalidCallback);
}
