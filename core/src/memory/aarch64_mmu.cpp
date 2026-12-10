#include "sweatch/memory/aarch64_mmu.hpp"
namespace sweatch::memory {
namespace {
constexpr std::uint64_t kPageMask=0xFFFULL, kAddressMask=0x0000FFFFFFFFF000ULL;
constexpr std::uint64_t kValid=1ULL, kTableOrPage=2ULL, kPxN=1ULL<<53U, kUxN=1ULL<<54U;
bool ttbr0_address_39(std::uint64_t va){return (va>>39U)==0ULL;}
}
TranslationResult Aarch64Mmu::translate(std::uint64_t va,MmuAccess access,const Aarch64MmuConfig& cfg)const{
 TranslationResult out{};
 if(cfg.va_bits!=39U||cfg.current_el>2U||(cfg.user&&cfg.current_el!=0U)||(!cfg.user&&cfg.current_el==0U)||!ttbr0_address_39(va)){out.fault=MmuFault::AddressSize;return out;}
 if((cfg.ttbr0&kPageMask)!=0ULL){out.fault=MmuFault::AddressSize;return out;}
 std::uint64_t table=cfg.ttbr0&kAddressMask;
 for(int level=1;level<=3;++level){
  const unsigned shift=12U+static_cast<unsigned>(3-level)*9U;
  const auto index=(va>>shift)&0x1FFULL;
  const auto descriptor_address=table+index*sizeof(std::uint64_t);
  std::uint64_t descriptor{};
  if(!memory_.read(descriptor_address,&descriptor,sizeof(descriptor))){out.fault=MmuFault::PhysicalMemory;out.level=static_cast<std::uint8_t>(level);return out;}
  if((descriptor&kValid)==0ULL){out.fault=MmuFault::Translation;out.level=static_cast<std::uint8_t>(level);return out;}
  const bool table_or_page=(descriptor&kTableOrPage)!=0ULL;
  if(level<3&&table_or_page){table=descriptor&kAddressMask;continue;}
  if(level==3&&!table_or_page){out.fault=MmuFault::Translation;out.level=3;return out;}
  if(cfg.enforce_access_flag&&(descriptor&(1ULL<<10U))==0ULL){out.fault=MmuFault::AccessFlag;out.level=static_cast<std::uint8_t>(level);return out;}
  const auto ap=(descriptor>>6U)&3ULL;
  const bool user_accessible=(ap&1ULL)!=0ULL, read_only=(ap&2ULL)!=0ULL;
  if(cfg.user&&!user_accessible){out.fault=MmuFault::Permission;out.level=static_cast<std::uint8_t>(level);return out;}
  if(access==MmuAccess::Write&&read_only){out.fault=MmuFault::Permission;out.level=static_cast<std::uint8_t>(level);return out;}
  if(access==MmuAccess::Execute){
   const bool xn=cfg.user?((descriptor&kUxN)!=0ULL):((descriptor&kPxN)!=0ULL);
   if(xn){out.fault=MmuFault::Permission;out.level=static_cast<std::uint8_t>(level);return out;}
  }
  const auto offset_mask=(1ULL<<shift)-1ULL;
  out.physical_address=(descriptor&kAddressMask&~offset_mask)|(va&offset_mask);
  out.level=static_cast<std::uint8_t>(level);return out;
 }
 out.fault=MmuFault::Translation;return out;
}
bool Aarch64Mmu::read(std::uint64_t va,void* output,std::size_t size,const Aarch64MmuConfig& cfg,MmuFault* fault)const{
 if(fault)*fault=MmuFault::None;if(size==0U)return true;
 if(output==nullptr){if(fault)*fault=MmuFault::AccessType;return false;}
 auto* dst=static_cast<std::byte*>(output);std::size_t done=0;
 while(done<size){const auto current=va+done;if(current<va){if(fault)*fault=MmuFault::AddressSize;return false;}
  const auto tr=translate(current,MmuAccess::Read,cfg);if(!tr){if(fault)*fault=tr.fault;return false;}
  const auto page_remaining=static_cast<std::size_t>(0x1000ULL-(current&kPageMask));
  const auto count=(size-done<page_remaining)?size-done:page_remaining;
  if(!memory_.read(tr.physical_address,dst+done,count)){if(fault)*fault=MmuFault::PhysicalMemory;return false;}done+=count;
 }return true;
}
bool Aarch64Mmu::write(std::uint64_t va,const void* input,std::size_t size,const Aarch64MmuConfig& cfg,MmuFault* fault)const{
 if(fault)*fault=MmuFault::None;if(size==0U)return true;
 if(input==nullptr){if(fault)*fault=MmuFault::AccessType;return false;}
 const auto* src=static_cast<const std::byte*>(input);std::size_t done=0;
 while(done<size){const auto current=va+done;if(current<va){if(fault)*fault=MmuFault::AddressSize;return false;}
  const auto tr=translate(current,MmuAccess::Write,cfg);if(!tr){if(fault)*fault=tr.fault;return false;}
  const auto page_remaining=static_cast<std::size_t>(0x1000ULL-(current&kPageMask));
  const auto count=(size-done<page_remaining)?size-done:page_remaining;
  if(!memory_.write(tr.physical_address,src+done,count)){if(fault)*fault=MmuFault::PhysicalMemory;return false;}done+=count;
 }return true;
}
}