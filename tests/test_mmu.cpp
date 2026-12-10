#include "sweatch/memory/aarch64_mmu.hpp"
#include <cstdint>
#include <iostream>
namespace { int failures=0; void check(bool ok,const char* name){std::cout<<(ok?"[PASS] ":"[FAIL] ")<<name<<'\n';if(!ok)++failures;} }
int main(){
 using namespace sweatch::memory;
 MemoryBus physical;
 check(physical.map({0x40000000ULL,0x10000U,true,true,true}),"MMU physical RAM map");
 const std::uint64_t l1=0x40001003ULL,l2=0x40002003ULL;
 const std::uint64_t l3=0x40003000ULL|(1ULL<<10U)|3ULL;
 const std::uint64_t l3next=0x40004000ULL|(1ULL<<10U)|3ULL;
 const std::uint64_t ro=0x40005000ULL|(1ULL<<10U)|(2ULL<<6U)|(1ULL<<53U)|3ULL;
 physical.write(0x40000000ULL,&l1,8); physical.write(0x40001000ULL,&l2,8);
 physical.write(0x40002020ULL,&l3,8); physical.write(0x40002028ULL,&l3next,8);
 physical.write(0x40002030ULL,&ro,8);
 Aarch64Mmu mmu(physical); Aarch64MmuConfig cfg; cfg.ttbr0=0x40000000ULL;
 auto tr=mmu.translate(0x4123ULL,MmuAccess::Read,cfg);
 check(tr&&tr.physical_address==0x40003123ULL&&tr.level==3U,"three-level TTBR0 translation");
 const std::uint32_t marker=0xA1B2C3D4U; MmuFault fault{};
 check(mmu.write(0x4120ULL,&marker,4,cfg,&fault),"virtual write");
 std::uint32_t got{}; check(mmu.read(0x4120ULL,&got,4,cfg,&fault)&&got==marker,"virtual read/write roundtrip");
 const std::uint32_t across=0x10293847U;
 check(mmu.write(0x4FFEULL,&across,4,cfg,&fault),"cross-page virtual write");
 std::uint32_t across_got{};check(mmu.read(0x4FFEULL,&across_got,4,cfg,&fault)&&across_got==across,"cross-page virtual read");
 check(mmu.translate(0x6123ULL,MmuAccess::Write,cfg).fault==MmuFault::Permission,"read-only mapping denies writes");
 check(mmu.translate(0x6123ULL,MmuAccess::Execute,cfg).fault==MmuFault::Permission,"PXN denies privileged execution");
 auto user=cfg;user.user=true;user.current_el=0;
 check(mmu.translate(0x4123ULL,MmuAccess::Read,user).fault==MmuFault::Permission,"AP denies EL0 access");
 const std::uint64_t no_af=0x40006003ULL;physical.write(0x40002038ULL,&no_af,8);
 check(mmu.translate(0x7123ULL,MmuAccess::Read,cfg).fault==MmuFault::AccessFlag,"AF fault reported");
 check(mmu.translate(0x8000000000ULL,MmuAccess::Read,cfg).fault==MmuFault::AddressSize,"non-TTBR0 VA rejected");
 std::cout<<"Failures: "<<failures<<'\n';return failures?1:0;
}