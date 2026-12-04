#include "sweatch/loader/nro_image.hpp"
#include <array>
#include <limits>
#include <utility>
namespace sweatch::loader {
namespace {
constexpr std::size_t kHeaderSize=0x80U;
constexpr std::size_t kMagicOffset=0x10U;
constexpr std::size_t kFileSizeOffset=0x18U;
constexpr std::size_t kTextOffset=0x20U;
constexpr std::size_t kRoOffset=0x28U;
constexpr std::size_t kDataOffset=0x30U;
constexpr std::size_t kBssOffset=0x38U;
constexpr std::uint32_t kSegmentAlignment=0x1000U;
std::uint32_t u32(std::span<const std::byte> b,std::size_t o) noexcept {
 return std::uint32_t(std::to_integer<std::uint8_t>(b[o])) |
 (std::uint32_t(std::to_integer<std::uint8_t>(b[o+1U]))<<8U) |
 (std::uint32_t(std::to_integer<std::uint8_t>(b[o+2U]))<<16U) |
 (std::uint32_t(std::to_integer<std::uint8_t>(b[o+3U]))<<24U);
}
bool range_ok(std::uint32_t offset,std::uint32_t size,std::uint32_t total) noexcept {
 return offset<=total && size<=total-offset;
}
}
NroParseResult parse_nro(std::span<const std::byte> file,NroImageView& out) noexcept {
 out={};
 if(file.size()<kHeaderSize)return {NroError::TooSmall};
 constexpr std::array<char,4> magic{'N','R','O','0'};
 for(std::size_t i=0;i<magic.size();++i)
  if(std::to_integer<unsigned char>(file[kMagicOffset+i])!=static_cast<unsigned char>(magic[i]))return {NroError::BadMagic};
 const auto declared=u32(file,kFileSizeOffset);
 if(declared<kHeaderSize||declared>file.size())return {NroError::BadDeclaredSize};
 const auto text_off=u32(file,kTextOffset),text_size=u32(file,kTextOffset+4U);
 const auto ro_off=u32(file,kRoOffset),ro_size=u32(file,kRoOffset+4U);
 const auto data_off=u32(file,kDataOffset),data_size=u32(file,kDataOffset+4U);
 if(text_size==0U)return {NroError::MissingText};
 const std::array<std::pair<std::uint32_t,std::uint32_t>,3> segments{{{text_off,text_size},{ro_off,ro_size},{data_off,data_size}}};
 for(const auto& [offset,size]:segments){
  if(size==0U)continue;
  if(offset<kHeaderSize||(offset%kSegmentAlignment)!=0U)return {NroError::BadSegmentAlignment};
  if(!range_ok(offset,size,declared))return {NroError::SegmentOutOfBounds};
 }
 for(std::size_t i=0;i<segments.size();++i)for(std::size_t j=i+1U;j<segments.size();++j){
  const auto [a,as]=segments[i];const auto [b,bs]=segments[j];
  if(as==0U||bs==0U)continue;
  if(a<b+bs&&b<a+as)return {NroError::SegmentOverlap};
 }
 auto make=[&](std::uint32_t offset,std::uint32_t size){
  return NroSegment{offset,size,size?file.subspan(offset,size):std::span<const std::byte>{}};
 };
 out.file_size=declared;out.text=make(text_off,text_size);out.ro=make(ro_off,ro_size);out.data=make(data_off,data_size);out.bss_size=u32(file,kBssOffset);
 return {};
}
const char* to_string(NroError e) noexcept {
 switch(e){case NroError::None:return "none";case NroError::TooSmall:return "header too small";case NroError::BadMagic:return "missing NRO0 magic";case NroError::BadDeclaredSize:return "invalid declared file size";case NroError::BadSegmentAlignment:return "invalid segment alignment";case NroError::SegmentOutOfBounds:return "segment outside declared file";case NroError::SegmentOverlap:return "overlapping segments";case NroError::MissingText:return "empty text segment";}
 return "unknown NRO error";
}
}
