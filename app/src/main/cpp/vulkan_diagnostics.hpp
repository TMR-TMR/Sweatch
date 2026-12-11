#pragma once
#include <string>

namespace sweatch::platform {
// Reports device limits, memory heaps, selected format support and a bounded
// host-visible transfer/fill benchmark. It does not claim shader throughput.
[[nodiscard]] std::string run_vulkan_diagnostics();
}
