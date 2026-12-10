#pragma once
#include <array>
#include <cstdint>

namespace sweatch::cpu {
struct CpuState {
    std::array<std::uint64_t, 31> x{};
    std::uint64_t sp{0};
    std::uint64_t pc{0};
    std::uint32_t nzcv{0};
    bool halted{false};
};

enum class StepResult { Executed, Halted, UnsupportedInstruction, MemoryFault };
}
