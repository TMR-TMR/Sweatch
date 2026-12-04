#include "sweatch/cpu/interpreter.hpp"
#include "sweatch/memory/memory_bus.hpp"
#include "sweatch/runtime/runtime.hpp"
#include "sweatch/runtime/virtual_clock.hpp"
#include "sweatch/soc/virtual_soc.hpp"
#include <cstdint>
#include <iostream>
#include <string>
namespace { int failures=0; void check(bool ok,const std::string& n){std::cout<<(ok?"[PASS] ":"[FAIL] ")<<n<<'\n';if(!ok)++failures;}
void test_cpu(){using namespace sweatch;memory::MemoryBus m;check(m.map({0x80000000,4096,true,true,true}),"CPU memory map");
const std::uint32_t p[]={0xD2824680U,0xF2AACF00U,0xF9000420U,0xF9400422U,0xD4400000U};for(std::size_t n=0;n<5;++n)m.write_u32(0x80000000+n*4,p[n]);
cpu::CpuState s;s.pc=0x80000000;s.x[1]=0x80000100;cpu::Interpreter cpu;check(cpu.run(s,m,8)==4,"MOVZ/MOVK/STR/LDR execute");check(s.x[0]==0x56781234ULL&&s.x[2]==s.x[0],"64-bit load/store roundtrip");
memory::MemoryBus b;b.map({0x90000000,256,true,true,true});const std::uint32_t q[]={0xB4000080U,0xD2800023U,0x14000002U,0xD2800043U,0xD4400000U};for(std::size_t n=0;n<5;++n)b.write_u32(0x90000000+n*4,q[n]);cpu::CpuState t;t.pc=0x90000000;check(cpu.run(t,b,8)==1&&t.halted&&t.x[3]==0,"CBZ takes expected branch");
}
void test_base(){using namespace sweatch;memory::MemoryBus m;check(m.map({0x1000,64,true,true,true}),"memory map");check(!m.map({0x1020,64,true,true,true}),"overlap rejected");m.write_u32(0x1004,0x12345678U);std::uint32_t v{};check(m.read_u32(0x1004,v)&&v==0x12345678U,"memory roundtrip");memory::MemoryBus c;c.map({0xA000,128,true,true,true});const std::uint32_t p[]={0xD2800540U,0x91002001U,0xD4400000U};for(std::size_t n=0;n<3;++n)c.write_u32(0xA000+n*4,p[n]);cpu::CpuState s;s.pc=0xA000;cpu::Interpreter i;check(i.run(s,c,8)==2&&s.x[0]==42&&s.x[1]==50&&s.halted,"baseline MOVZ/ADD/HLT");runtime::Runtime r;check(r.initialize()&&r.start()&&r.pause()&&r.resume(),"runtime lifecycle");r.stop();runtime::VirtualClock clock;clock.advance(10);check(clock.now()==10,"virtual clock");soc::VirtualSoc soc;check(soc.initialize()&&soc.memory().mapped_bytes()==soc::VirtualSoc::kRamSize,"virtual SoC RAM");}}
int main(){test_base();test_cpu();std::cout<<"Failures: "<<failures<<'\n';return failures?1:0;}
