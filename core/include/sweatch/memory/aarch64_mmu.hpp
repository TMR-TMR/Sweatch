#pragma once
#include "sweatch/memory/memory_bus.hpp"
#include <cstdint>
namespace sweatch::memory {
enum class MmuAccess : std::uint8_t { Read, Write, Execute };
enum class MmuFault : std::uint8_t { None, AddressSize, Translation, AccessFlag, Permission, AccessType, PhysicalMemory };
struct Aarch64MmuConfig {
 std::uint64_t ttbr0{}; std::uint8_t va_bits{39}; std::uint8_t current_el{1};
 bool user{false}; bool enforce_access_flag{true};
};
struct TranslationResult {
 std::uint64_t physical_address{}; MmuFault fault{MmuFault::None}; std::uint8_t level{};
 explicit operator bool() const noexcept { return fault == MmuFault::None; }
};
// Initial stage-1 model: 4 KiB granule, TTBR0 lower 39-bit VA. Not a complete ARMv8 MMU.
class Aarch64Mmu {
public:
 explicit Aarch64Mmu(MemoryBus& physical_memory) : memory_(physical_memory) {}
 TranslationResult translate(std::uint64_t virtual_address, MmuAccess access, const Aarch64MmuConfig& config) const;
 bool read(std::uint64_t virtual_address, void* output, std::size_t size, const Aarch64MmuConfig& config, MmuFault* fault=nullptr) const;
 bool write(std::uint64_t virtual_address, const void* input, std::size_t size, const Aarch64MmuConfig& config, MmuFault* fault=nullptr) const;
private: MemoryBus& memory_;
};
}