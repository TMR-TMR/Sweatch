#include "sweatch/cpu/interpreter.hpp"
#include <cstdint>
#include <limits>
namespace sweatch::cpu {
namespace {
constexpr std::uint32_t NOP=0xD503201FU, HLT_MASK=0xFFE0001FU, HLT_BASE=0xD4400000U;
constexpr std::uint32_t N=1U<<31U,Z=1U<<30U,C=1U<<29U,V=1U<<28U;
std::int64_t sx(std::uint64_t v,unsigned b){const auto s=std::uint64_t{1}<<(b-1U);return static_cast<std::int64_t>((v^s)-s);}
std::uint64_t rr(const CpuState&s,unsigned r,bool w64,bool sp=false){if(r==31U)return sp?s.sp:0U;return w64?s.x[r]:static_cast<std::uint32_t>(s.x[r]);}
void wr(CpuState&s,unsigned r,std::uint64_t v,bool w64,bool sp=false){if(r==31U){if(sp)s.sp=w64?v:static_cast<std::uint32_t>(v);return;}s.x[r]=w64?v:static_cast<std::uint32_t>(v);}
bool cond(std::uint32_t f,unsigned c){bool n=f&N,z=f&Z,carry=f&C,v=f&V;switch(c){case 0:return z;case 1:return !z;case 2:return carry;case 3:return !carry;case 4:return n;case 5:return !n;case 6:return v;case 7:return !v;case 8:return carry&&!z;case 9:return !carry||z;case 10:return n==v;case 11:return n!=v;case 12:return !z&&(n==v);case 13:return z||(n!=v);case 14:return true;default:return false;}}
void flags(CpuState&s,std::uint64_t a,std::uint64_t b,std::uint64_t r,bool w64,bool sub){auto mask=w64?~0ULL:0xFFFFFFFFULL,sign=w64?(1ULL<<63U):(1ULL<<31U);a&=mask;b&=mask;r&=mask;s.nzcv=0;if(r&sign)s.nzcv|=N;if(!r)s.nzcv|=Z;if(sub){if(a>=b)s.nzcv|=C;if(((a^b)&(a^r)&sign)!=0)s.nzcv|=V;}else{if(r<a)s.nzcv|=C;if(((~(a^b))&(a^r)&sign)!=0)s.nzcv|=V;}}
}
StepResult Interpreter::step(CpuState&s,memory::MemoryBus&m)const{
 if(s.halted)return StepResult::Halted;std::uint32_t i{};if(!m.read_u32(s.pc,i))return StepResult::MemoryFault;auto pc=s.pc;s.pc+=4U;
 if(i==NOP)return StepResult::Executed;if((i&HLT_MASK)==HLT_BASE){s.halted=true;return StepResult::Halted;}
 // ADR / ADRP
 if((i&0x1F000000U)==0x10000000U){auto rd=i&31U;auto imm=sx((std::uint64_t((i>>5U)&0x7FFFFU)<<2U)|((i>>29U)&3U),21U);bool page=i&0x80000000U;auto base=page?(pc&~0xFFFULL):pc;wr(s,rd,std::uint64_t(std::int64_t(base)+(page?(imm<<12U):imm)),true);return StepResult::Executed;}
 // MOVN / MOVZ / MOVK
 if((i&0x1F800000U)==0x12800000U){bool w64=i>>31U;auto opc=(i>>29U)&3U,rd=i&31U,hw=(i>>21U)&3U;if((!w64&&hw>1U)||opc==1U)return StepResult::UnsupportedInstruction;unsigned sh=hw*16U;auto imm=std::uint64_t((i>>5U)&0xFFFFU)<<sh;auto mask=w64?~0ULL:0xFFFFFFFFULL;auto value=imm;if(opc==0U)value=(~imm)&mask;if(opc==3U){auto lane=0xFFFFULL<<sh;value=(rr(s,rd,w64)&~lane)|imm;}wr(s,rd,value,w64);return StepResult::Executed;}
 // ADD/SUB immediate, 32/64-bit
 if((i&0x1F000000U)==0x11000000U){bool w64=i>>31U,sub=(i>>30U)&1U,sf=(i>>29U)&1U;auto rd=i&31U,rn=(i>>5U)&31U;auto imm=std::uint64_t((i>>10U)&0xFFFU)<<(((i>>22U)&1U)?12U:0U);auto a=rr(s,rn,w64,true),r=sub?a-imm:a+imm;if(sf){flags(s,a,imm,r,w64,sub);if(rd==31U)return StepResult::Executed;}wr(s,rd,r,w64,!sf);return StepResult::Executed;}
 // B.cond
 if((i&0xFF000010U)==0x54000000U){if(cond(s.nzcv,i&15U))s.pc=std::uint64_t(std::int64_t(pc)+(sx((i>>5U)&0x7FFFFU,19U)<<2U));return StepResult::Executed;}
 // CBZ / CBNZ
 if((i&0x7E000000U)==0x34000000U){bool w64=i>>31U,nz=(i>>24U)&1U;auto v=rr(s,i&31U,w64);if((v!=0U)==nz)s.pc=std::uint64_t(std::int64_t(pc)+(sx((i>>5U)&0x7FFFFU,19U)<<2U));return StepResult::Executed;}
 // Unsigned-offset scalar LDR/STR and sign-extending LDR
 if((i&0x3B000000U)==0x39000000U){auto size=(i>>30U)&3U,opc=(i>>22U)&3U,rt=i&31U,rn=(i>>5U)&31U;unsigned bytes=1U<<size;auto a=rr(s,rn,true,true)+std::uint64_t((i>>10U)&0xFFFU)*bytes;if(opc==0U){auto v=rr(s,rt,size==3U);if(!m.write(a,&v,bytes))return StepResult::MemoryFault;}else if(opc==1U){std::uint64_t v{};if(!m.read(a,&v,bytes))return StepResult::MemoryFault;wr(s,rt,v,size==3U);}else if(opc==2U&&size<3U){std::uint64_t v{};if(!m.read(a,&v,bytes))return StepResult::MemoryFault;wr(s,rt,std::uint64_t(sx(v,bytes*8U)),true);}else return StepResult::UnsupportedInstruction;return StepResult::Executed;}
 // B imm26
 if((i&0x7C000000U)==0x14000000U){s.pc=std::uint64_t(std::int64_t(pc)+(sx(i&0x03FFFFFFU,26U)<<2U));return StepResult::Executed;}
 s.pc=pc;return StepResult::UnsupportedInstruction;
}
std::size_t Interpreter::run(CpuState&s,memory::MemoryBus&m,std::size_t max)const{std::size_t n=0;while(n<max){if(step(s,m)!=StepResult::Executed)break;++n;}return n;}
}
