#include "vulkan_diagnostics.hpp"

#include <vulkan/vulkan.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace sweatch::platform {
namespace {
std::string mib(std::uint64_t bytes) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(1)
        << (static_cast<double>(bytes) / (1024.0 * 1024.0)) << " MiB";
    return out.str();
}
std::string format_support(VkPhysicalDevice device, VkFormat format,
                           VkFormatFeatureFlags flags) {
    VkFormatProperties p{};
    vkGetPhysicalDeviceFormatProperties(device, format, &p);
    return (p.optimalTilingFeatures & flags) == flags ? "yes" : "no";
}
}

std::string run_vulkan_diagnostics() {
    std::ostringstream out;
    out << "Sweatch Vulkan Diagnostics 0.2\n";
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "Sweatch Diagnostics";
    app.applicationVersion = VK_MAKE_VERSION(0, 7, 0);
    app.pEngineName = "Sweatch";
    app.engineVersion = VK_MAKE_VERSION(0, 7, 0);
    app.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    VkInstance instance = VK_NULL_HANDLE;
    VkResult vr = vkCreateInstance(&ici, nullptr, &instance);
    if (vr != VK_SUCCESS) {
        out << "vkCreateInstance failed: " << static_cast<int>(vr);
        return out.str();
    }
    std::uint32_t count = 0;
    vr = vkEnumeratePhysicalDevices(instance, &count, nullptr);
    if (vr != VK_SUCCESS || count == 0) {
        out << "No Vulkan physical device (VkResult " << static_cast<int>(vr) << ")";
        vkDestroyInstance(instance, nullptr);
        return out.str();
    }
    std::vector<VkPhysicalDevice> devices(count);
    vr = vkEnumeratePhysicalDevices(instance, &count, devices.data());
    if (vr != VK_SUCCESS) {
        out << "Device enumeration failed: " << static_cast<int>(vr);
        vkDestroyInstance(instance, nullptr);
        return out.str();
    }

    for (std::uint32_t d = 0; d < count; ++d) {
        const VkPhysicalDevice physical = devices[d];
        VkPhysicalDeviceProperties props{};
        VkPhysicalDeviceMemoryProperties mem{};
        vkGetPhysicalDeviceProperties(physical, &props);
        vkGetPhysicalDeviceMemoryProperties(physical, &mem);
        out << "\n[" << (d + 1) << "] " << props.deviceName << "\n";
        out << "Max 2D image: " << props.limits.maxImageDimension2D
            << " | Max storage buffer: " << mib(props.limits.maxStorageBufferRange) << "\n";
        out << "Max compute workgroup invocations: "
            << props.limits.maxComputeWorkGroupInvocations << "\n";
        out << "Memory heaps: " << mem.memoryHeapCount << "\n";
        for (std::uint32_t i = 0; i < mem.memoryHeapCount; ++i) {
            out << "  Heap " << i << ": " << mib(mem.memoryHeaps[i].size)
                << ((mem.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) ? " device-local" : "")
                << "\n";
        }
        const auto color = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT;
        const auto sampled = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
        const auto storage = VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT;
        out << "RGBA8 optimal format: sampled="
            << format_support(physical, VK_FORMAT_R8G8B8A8_UNORM, sampled)
            << ", color-attachment=" << format_support(physical, VK_FORMAT_R8G8B8A8_UNORM, color)
            << ", storage-image=" << format_support(physical, VK_FORMAT_R8G8B8A8_UNORM, storage)
            << "\n";

        std::uint32_t qcount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(physical, &qcount, nullptr);
        std::vector<VkQueueFamilyProperties> queues(qcount);
        if (qcount) vkGetPhysicalDeviceQueueFamilyProperties(physical, &qcount, queues.data());
        std::uint32_t transfer_family = UINT32_MAX;
        for (std::uint32_t i = 0; i < qcount; ++i) {
            if (queues[i].queueCount && (queues[i].queueFlags & VK_QUEUE_TRANSFER_BIT)) {
                transfer_family = i;
                if (queues[i].queueFlags & VK_QUEUE_COMPUTE_BIT) break;
            }
        }
        if (transfer_family == UINT32_MAX) {
            out << "Transfer benchmark: unavailable (no transfer queue)\n";
            continue;
        }

        const float priority = 1.0F;
        VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        qci.queueFamilyIndex = transfer_family;
        qci.queueCount = 1;
        qci.pQueuePriorities = &priority;
        VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        dci.queueCreateInfoCount = 1;
        dci.pQueueCreateInfos = &qci;
        VkDevice device = VK_NULL_HANDLE;
        vr = vkCreateDevice(physical, &dci, nullptr, &device);
        if (vr != VK_SUCCESS) {
            out << "Transfer benchmark: logical device creation failed (" << static_cast<int>(vr) << ")\n";
            continue;
        }
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        constexpr VkDeviceSize bytes = 8U * 1024U * 1024U;
        VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        bci.size = bytes;
        bci.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        vr = vkCreateBuffer(device, &bci, nullptr, &buffer);
        VkMemoryRequirements requirements{};
        if (vr == VK_SUCCESS) vkGetBufferMemoryRequirements(device, buffer, &requirements);
        std::uint32_t memory_type = UINT32_MAX;
        if (vr == VK_SUCCESS) {
            for (std::uint32_t i = 0; i < mem.memoryTypeCount; ++i) {
                if ((requirements.memoryTypeBits & (1U << i)) &&
                    (mem.memoryTypes[i].propertyFlags &
                     (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) ==
                     (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) {
                    memory_type = i; break;
                }
            }
        }
        if (vr == VK_SUCCESS && memory_type != UINT32_MAX) {
            VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
            mai.allocationSize = requirements.size;
            mai.memoryTypeIndex = memory_type;
            vr = vkAllocateMemory(device, &mai, nullptr, &memory);
        } else if (vr == VK_SUCCESS) {
            vr = VK_ERROR_FEATURE_NOT_PRESENT;
        }
        if (vr == VK_SUCCESS) vr = vkBindBufferMemory(device, buffer, memory, 0);
        VkCommandPool pool = VK_NULL_HANDLE;
        if (vr == VK_SUCCESS) {
            VkCommandPoolCreateInfo pci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
            pci.queueFamilyIndex = transfer_family;
            pci.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
            vr = vkCreateCommandPool(device, &pci, nullptr, &pool);
        }
        VkCommandBuffer command = VK_NULL_HANDLE;
        if (vr == VK_SUCCESS) {
            VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
            cai.commandPool = pool;
            cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            cai.commandBufferCount = 1;
            vr = vkAllocateCommandBuffers(device, &cai, &command);
        }
        VkFence fence = VK_NULL_HANDLE;
        if (vr == VK_SUCCESS) {
            VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
            vr = vkCreateFence(device, &fci, nullptr, &fence);
        }
        if (vr == VK_SUCCESS) {
            VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
            begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            vr = vkBeginCommandBuffer(command, &begin);
            if (vr == VK_SUCCESS) {
                vkCmdFillBuffer(command, buffer, 0, bytes, 0xA5A5A5A5U);
                vr = vkEndCommandBuffer(command);
            }
            VkQueue queue = VK_NULL_HANDLE;
            vkGetDeviceQueue(device, transfer_family, 0, &queue);
            const auto start = std::chrono::steady_clock::now();
            if (vr == VK_SUCCESS) {
                VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
                submit.commandBufferCount = 1;
                submit.pCommandBuffers = &command;
                vr = vkQueueSubmit(queue, 1, &submit, fence);
            }
            if (vr == VK_SUCCESS) vr = vkWaitForFences(device, 1, &fence, VK_TRUE, 10'000'000'000ULL);
            const auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            if (vr == VK_SUCCESS && elapsed > 0.0) {
                const double rate = (static_cast<double>(bytes) / (1024.0 * 1024.0)) / elapsed;
                out << "GPU transfer fill: " << std::fixed << std::setprecision(2)
                    << rate << " MiB/s (8 MiB host-visible buffer; submit+fence wall time)\n";
            } else {
                out << "GPU transfer fill failed: VkResult " << static_cast<int>(vr) << "\n";
            }
        } else {
            out << "GPU transfer fill unavailable: VkResult " << static_cast<int>(vr) << "\n";
        }
        if (fence) vkDestroyFence(device, fence, nullptr);
        if (pool) vkDestroyCommandPool(device, pool, nullptr);
        if (memory) vkFreeMemory(device, memory, nullptr);
        if (buffer) vkDestroyBuffer(device, buffer, nullptr);
        vkDestroyDevice(device, nullptr);
    }
    vkDestroyInstance(instance, nullptr);
    out << "\nNote: transfer result is a basic end-to-end fill benchmark, not shader compute throughput or dedicated VRAM bandwidth.";
    return out.str();
}
}
