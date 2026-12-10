#include "sweatch/runtime/runtime.hpp"

namespace sweatch::runtime {
bool Runtime::initialize() {
    auto expected = RuntimeState::Uninitialized;
    if (!state_.compare_exchange_strong(expected, RuntimeState::Initializing)) return expected == RuntimeState::Ready;
    state_.store(RuntimeState::Ready, std::memory_order_release); return true;
}
bool Runtime::start() {
    auto expected = RuntimeState::Ready;
    return state_.compare_exchange_strong(expected, RuntimeState::Running, std::memory_order_acq_rel);
}
bool Runtime::pause() {
    auto expected = RuntimeState::Running;
    return state_.compare_exchange_strong(expected, RuntimeState::Paused, std::memory_order_acq_rel);
}
bool Runtime::resume() {
    auto expected = RuntimeState::Paused;
    return state_.compare_exchange_strong(expected, RuntimeState::Running, std::memory_order_acq_rel);
}
void Runtime::stop() {
    const auto current = state_.load(std::memory_order_acquire);
    if (current == RuntimeState::Stopped || current == RuntimeState::Uninitialized) return;
    state_.store(RuntimeState::Stopping, std::memory_order_release);
    state_.store(RuntimeState::Stopped, std::memory_order_release);
}
const std::string& Runtime::version() const noexcept { static const std::string value{"0.4.0"}; return value; }
}
