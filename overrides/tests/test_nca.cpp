#include "sweatch/loader/nca_header.hpp"
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>
using namespace sweatch::loader;
namespace {
void put32(std::vector<std::byte>& b,std::size_t o,std::uint32_t v) {
    for(unsigned i=0;i<4;++i)b[o+i]=std::byte((v>>(i*8U))&0xFFU);
}
void put64(std::vector<std::byte>& b,std::size_t o,std::uint64_t v) {
    put32(b,o,static_cast<std::uint32_t>(v));
    put32(b,o+4U,static_cast<std::uint32_t>(v>>32U));
}
std::vector<std::byte> fixture() {
    std::vector<std::byte> b(0xC00);
    b[0x200]=std::byte{'N'};b[0x201]=std::byte{'C'};
    b[0x202]=std::byte{'A'};b[0x203]=std::byte{'3'};
    b[0x204]=std::byte{0};b[0x205]=std::byte{0};
    put64(b,0x208,0x2000);put64(b,0x210,0x0100000000010000ULL);
    put32(b,0x218,7);b[0x220]=std::byte{0x10};
    put32(b,0x240,6);put32(b,0x244,16);
    return b;
}
}
int main() {
    auto b=fixture();NcaHeaderView v{};
    assert(parse_nca_header(b,0x2000,v));
    assert(v.content_type==0&&v.program_id==0x0100000000010000ULL);
    assert(v.content_index==7&&v.sections[0].present);
    assert(v.sections[0].offset==0xC00&&v.sections[0].size==0x1400);
    auto bad=b;bad[0x203]=std::byte{'9'};
    assert(parse_nca_header(bad,0x2000,v).error==NcaError::BadMagic);
    bad=b;bad[0x205]=std::byte{6};
    assert(parse_nca_header(bad,0x2000,v).error==NcaError::InvalidContentType);
    bad=b;put32(bad,0x240,5);put32(bad,0x244,16);
    assert(parse_nca_header(bad,0x2000,v).error==NcaError::SectionBeforeHeader);
    bad=b;put32(bad,0x240,6);put32(bad,0x244,5);
    assert(parse_nca_header(bad,0x2000,v).error==NcaError::InvalidSectionRange);
    assert(parse_nca_header(std::span<const std::byte>(b).first(0xBFF),0x2000,v).error==NcaError::HeaderTooSmall);
    assert(parse_nca_header(b,0x1000,v).error==NcaError::InvalidContentSize);
}
