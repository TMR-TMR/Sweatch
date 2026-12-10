#include "sweatch/soc/virtual_soc.hpp"
namespace sweatch::soc {
bool VirtualSoc::initialize() {
    if (initialized_) return true;
    if (!memory_.map({kRamBase, kRamSize, true, true, true})) return false;
    cpu_.pc = kRamBase;
    initialized_ = true;
    return true;
}
std::size_t VirtualSoc::execute(std::size_t instruction_budget) {
    if (!initialized_ || cpu_.halted) return 0;
    const auto count = interpreter_.run(cpu_, memory_, instruction_budget);
    clock_.advance(static_cast<std::uint64_t>(count));
    return count;
}
}
