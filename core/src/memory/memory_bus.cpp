#include "sweatch/memory/memory_bus.hpp"
#include <algorithm>
#include <cstring>
#include <limits>
#include <utility>

namespace sweatch::memory {
MemoryBus::Region* MemoryBus::find(std::uint64_t address, std::size_t size) {
    for (auto& region : regions_) {
        if (address < region.info.base) continue;
        const auto offset64 = address - region.info.base;
        if (offset64 > region.info.size) continue;
        const auto offset = static_cast<std::size_t>(offset64);
        if (size <= region.info.size - offset) return &region;
    }
    return nullptr;
}
const MemoryBus::Region* MemoryBus::find(std::uint64_t address, std::size_t size) const {
    for (const auto& region : regions_) {
        if (address < region.info.base) continue;
        const auto offset64 = address - region.info.base;
        if (offset64 > region.info.size) continue;
        const auto offset = static_cast<std::size_t>(offset64);
        if (size <= region.info.size - offset) return &region;
    }
    return nullptr;
}
bool MemoryBus::map(const RegionInfo& region) {
    if (region.size == 0 || region.base > std::numeric_limits<std::uint64_t>::max() - region.size) return false;
    const auto end = region.base + region.size;
    for (const auto& existing : regions_) {
        const auto existing_end = existing.info.base + existing.info.size;
        if (region.base < existing_end && existing.info.base < end) return false;
    }
    Region item; item.info = region; item.bytes.resize(region.size);
    regions_.push_back(std::move(item));
    return true;
}
bool MemoryBus::unmap(std::uint64_t base) {
    const auto it = std::find_if(regions_.begin(), regions_.end(), [base](const Region& r) { return r.info.base == base; });
    if (it == regions_.end()) return false;
    regions_.erase(it); return true;
}
bool MemoryBus::read(std::uint64_t address, void* output, std::size_t size) const {
    if (size == 0) return true;
    if (output == nullptr) return false;
    const auto* region = find(address, size);
    if (!region || !region->info.readable) return false;
    const auto offset = static_cast<std::size_t>(address - region->info.base);
    std::memcpy(output, region->bytes.data() + offset, size); return true;
}
bool MemoryBus::write(std::uint64_t address, const void* input, std::size_t size) {
    if (size == 0) return true;
    if (input == nullptr) return false;
    auto* region = find(address, size);
    if (!region || !region->info.writable) return false;
    const auto offset = static_cast<std::size_t>(address - region->info.base);
    std::memcpy(region->bytes.data() + offset, input, size); return true;
}
bool MemoryBus::read_u32(std::uint64_t address, std::uint32_t& value) const { return read(address, &value, sizeof(value)); }
bool MemoryBus::write_u32(std::uint64_t address, std::uint32_t value) { return write(address, &value, sizeof(value)); }
std::size_t MemoryBus::mapped_bytes() const noexcept { std::size_t total = 0; for (const auto& r : regions_) total += r.info.size; return total; }
}
