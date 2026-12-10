#pragma once
#include <cstdint>
#include <atomic>

namespace sweatch::runtime {
class VirtualClock {
public:
    std::uint64_t now() const noexcept { return ticks_.load(std::memory_order_relaxed); }
    void advance(std::uint64_t ticks) noexcept { ticks_.fetch_add(ticks, std::memory_order_relaxed); }
    void reset(std::uint64_t value = 0) noexcept { ticks_.store(value, std::memory_order_relaxed); }
private:
    std::atomic<std::uint64_t> ticks_{0};
};
}
