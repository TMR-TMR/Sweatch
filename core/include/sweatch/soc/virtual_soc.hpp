#pragma once
#include "sweatch/cpu/cpu_state.hpp"
#include "sweatch/cpu/interpreter.hpp"
#include "sweatch/memory/memory_bus.hpp"
#include "sweatch/runtime/virtual_clock.hpp"
#include <cstddef>
#include <cstdint>

namespace sweatch::soc {
class VirtualSoc {
public:
    static constexpr std::uint64_t kRamBase = 0x80000000ULL;
    static constexpr std::size_t kRamSize = 16U * 1024U * 1024U; // P0 test profile, not Switch RAM sizing.
    bool initialize();
    std::size_t execute(std::size_t instruction_budget);
    cpu::CpuState& cpu_state() noexcept { return cpu_; }
    memory::MemoryBus& memory() noexcept { return memory_; }
    const runtime::VirtualClock& clock() const noexcept { return clock_; }
private:
    cpu::CpuState cpu_{};
    memory::MemoryBus memory_{};
    cpu::Interpreter interpreter_{};
    runtime::VirtualClock clock_{};
    bool initialized_{false};
};
}
