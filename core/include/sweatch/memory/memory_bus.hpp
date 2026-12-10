#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include <optional>
#include <string>

namespace sweatch::memory {
struct RegionInfo {
    std::uint64_t base{};
    std::size_t size{};
    bool readable{true};
    bool writable{true};
    bool executable{false};
};

class MemoryBus {
public:
    bool map(const RegionInfo& region);
    bool unmap(std::uint64_t base);
    bool read(std::uint64_t address, void* output, std::size_t size) const;
    bool write(std::uint64_t address, const void* input, std::size_t size);
    bool read_u32(std::uint64_t address, std::uint32_t& value) const;
    bool write_u32(std::uint64_t address, std::uint32_t value);
    std::size_t mapped_bytes() const noexcept;
private:
    struct Region { RegionInfo info; std::vector<std::byte> bytes; };
    Region* find(std::uint64_t address, std::size_t size);
    const Region* find(std::uint64_t address, std::size_t size) const;
    std::vector<Region> regions_;
};
}
