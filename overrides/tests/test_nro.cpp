#include "sweatch/loader/nro_image.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>
namespace {
int failures=0;
void check(bool v,const char* name){std::cout<<(v?"[PASS] ":"[FAIL] ")<<name<<'\n';if(!v)++failures;}
void put32(std::vector<std::byte>& b,std::size_t o,std::uint32_t v){for(unsigned n=0;n<4U;++n)b[o+n]=std::byte((v>>(n*8U))&0xFFU);}
std::vector<std::byte> valid(){
 std::vector<std::byte>b(0x4000U);
 b[0x10]=std::byte{'N'};b[0x11]=std::byte{'R'};b[0x12]=std::byte{'O'};b[0x13]=std::byte{'0'};
 put32(b,0x18,0x4000);put32(b,0x20,0x1000);put32(b,0x24,0x100);put32(b,0x28,0x2000);put32(b,0x2C,0x80);put32(b,0x30,0x3000);put32(b,0x34,0x40);put32(b,0x38,0x200);
 b[0x1000]=std::byte{0xC0};b[0x2000]=std::byte{0xA5};b[0x3000]=std::byte{0x5A};return b;
}
}
int main(){using namespace sweatch::loader;
 auto b=valid();NroImageView image{};auto r=parse_nro(b,image);
 check(bool(r),"valid NRO0 parses");check(image.text.size==0x100&&image.ro.size==0x80&&image.data.size==0x40,"segment sizes decoded");
 check(image.bss_size==0x200&&image.text.bytes[0]==std::byte{0xC0},"BSS and bounded segment view");
 auto bad=b;bad[0x10]=std::byte{'X'};check(parse_nro(bad,image).error==NroError::BadMagic,"bad magic rejected");
 bad=b;put32(bad,0x20,0x3FFF);check(parse_nro(bad,image).error==NroError::BadSegmentAlignment,"unaligned segment rejected");
 bad=b;put32(bad,0x20,0x3000);put32(bad,0x24,0x2000);check(parse_nro(bad,image).error==NroError::SegmentOutOfBounds,"out-of-file segment rejected");
 bad=b;put32(bad,0x28,0x1000);check(parse_nro(bad,image).error==NroError::SegmentOverlap,"overlapping segments rejected");
 bad=b;put32(bad,0x18,0x5000);check(parse_nro(bad,image).error==NroError::BadDeclaredSize,"truncated declared file rejected");
 std::span<const std::byte> short_file(b.data(),0x20);check(parse_nro(short_file,image).error==NroError::TooSmall,"short header rejected");
 std::cout<<"Failures: "<<failures<<'\n';return failures?1:0;
}
