#include "sweatch/loader/pfs0_archive.hpp"
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>
using namespace sweatch::loader;
namespace {
void put32(std::vector<std::byte>& b, std::size_t o, std::uint32_t v) {
    for (unsigned i=0;i<4;++i) b[o+i]=std::byte((v>>(i*8U))&0xFFU);
}
void put64(std::vector<std::byte>& b, std::size_t o, std::uint64_t v) {
    for (unsigned i=0;i<8;++i) b[o+i]=std::byte((v>>(i*8U))&0xFFU);
}
std::vector<std::byte> fixture() {
    // One PFS0 entry named "test.nca", payload "DATA".
    std::vector<std::byte> b(0x10+0x18+9+4);
    b[0]=std::byte{'P'}; b[1]=std::byte{'F'}; b[2]=std::byte{'S'}; b[3]=std::byte{'0'};
    put32(b,4,1); put32(b,8,9);
    put64(b,0x10,0); put64(b,0x18,4); put32(b,0x20,0);
    const char name[]="test.nca";
    for(unsigned i=0;i<sizeof(name);++i)b[0x28+i]=std::byte(name[i]);
    b[0x31]=std::byte{'D'};b[0x32]=std::byte{'A'};b[0x33]=std::byte{'T'};b[0x34]=std::byte{'A'};
    return b;
}
}
int main() {
    auto bytes=fixture(); Pfs0ArchiveView view{};
    assert(parse_pfs0(bytes,view)); assert(view.entries.size()==1);
    assert(view.entries[0].name=="test.nca"); assert(view.entries[0].size==4);
    assert(view.entries[0].bytes.size()==4); assert(std::to_integer<char>(view.entries[0].bytes[0])=='D');
    auto bad=bytes; bad[0]=std::byte{'X'}; assert(parse_pfs0(bad,view).error==Pfs0Error::BadMagic);
    bad=bytes; put32(bad,4,0xFFFFFFFFU); assert(parse_pfs0(bad,view).error==Pfs0Error::TooManyEntries);
    bad=bytes; put32(bad,0x20,0xFFFFU); assert(parse_pfs0(bad,view).error==Pfs0Error::InvalidNameOffset);
    bad=bytes; put64(bad,0x10,0xFFFFFFFFFFFFFFF0ULL); assert(parse_pfs0(bad,view).error==Pfs0Error::InvalidFileRange);
    std::array<std::byte,4> short_file{}; assert(parse_pfs0(short_file,view).error==Pfs0Error::TooSmall);
}
