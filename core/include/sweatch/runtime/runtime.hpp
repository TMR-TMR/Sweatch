#pragma once
#include <atomic>
#include <string>

namespace sweatch::runtime {
enum class RuntimeState { Uninitialized, Initializing, Ready, Running, Paused, Stopping, Stopped, Error };
class Runtime {
public:
    bool initialize();
    bool start();
    bool pause();
    bool resume();
    void stop();
    RuntimeState state() const noexcept { return state_.load(std::memory_order_acquire); }
    const std::string& version() const noexcept;
private:
    std::atomic<RuntimeState> state_{RuntimeState::Uninitialized};
};
}
