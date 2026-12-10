#include "sweatch/loader/nso_image.hpp"
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>
using namespace sweatch::loader;
namespace {
void put32(std::vector<std::byte>& b,std::size_t o,std::uint32_t v) {
    for(unsigned i=0;i<4;++i)b[o+i]=std::byte((v>>(i*8U))&0xFFU);
}
std::vector<std::byte> fixture() {
    std::vector<std::byte> b(0x100+0x30);
    b[0]=std::byte{'N'};b[1]=std::byte{'S'};b[2]=std::byte{'O'};b[3]=std::byte{'0'};
    put32(b,0x10,0x100);put32(b,0x14,0);put32(b,0x18,0x10);
    put32(b,0x20,0x110);put32(b,0x24,0x1000);put32(b,0x28,0x10);
    put32(b,0x30,0x120);put32(b,0x34,0x2000);put32(b,0x38,0x10);
    put32(b,0x3C,0x20);
    for(std::size_t i=0x100;i<b.size();++i)b[i]=std::byte{0xA5};
    return b;
}
}
int main() {
    auto bytes=fixture(); NsoImageView view{};
    assert(parse_nso(bytes,view)); assert(view.text.stored_bytes.size()==0x10);
    assert(view.ro.memory_offset==0x1000); assert(view.data.memory_offset==0x2000);
    assert(view.bss_size==0x20); assert(!view.text.compressed);
    auto bad=bytes;bad[0]=std::byte{'X'};assert(parse_nso(bad,view).error==NsoError::BadMagic);
    bad=bytes;put32(bad,0x10,0xFFFFFFF0U);assert(parse_nso(bad,view).error==NsoError::FileRangeOutOfBounds);
    bad=bytes;put32(bad,0x24,0);assert(parse_nso(bad,view).error==NsoError::SegmentOverlap);
    bad=bytes;put32(bad,0x18,0);assert(parse_nso(bad,view).error==NsoError::EmptyText);
    bad=bytes;put32(bad,0x0C,1);put32(bad,0x90,0x08);
    assert(parse_nso(bad,view));assert(view.text.compressed);assert(view.text.stored_bytes.size()==8);
    std::array<std::byte,4> short_file{};assert(parse_nso(short_file,view).error==NsoError::TooSmall);
}
