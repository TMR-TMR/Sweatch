#pragma once
#include "sweatch/cpu/cpu_state.hpp"
#include "sweatch/memory/memory_bus.hpp"
#include <cstddef>

namespace sweatch::cpu {
class Interpreter {
public:
    StepResult step(CpuState& state, memory::MemoryBus& memory) const;
    std::size_t run(CpuState& state, memory::MemoryBus& memory, std::size_t max_instructions) const;
};
}
