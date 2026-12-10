#include "vulkan_probe.hpp"

#include <vulkan/vulkan.h>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace sweatch::platform {
namespace {
const char* device_type_name(VkPhysicalDeviceType type) {
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return "Integrated GPU";
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return "Discrete GPU";
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return "Virtual GPU";
    case VK_PHYSICAL_DEVICE_TYPE_CPU: return "CPU / software device";
    default: return "Other / unknown";
    }
}
std::string hex_id(std::uint32_t value) {
    std::ostringstream out;
    out << "0x" << std::hex << std::uppercase << std::setw(4) << std::setfill('0') << value;
    return out.str();
}
std::string version(std::uint32_t value) {
    return std::to_string(VK_VERSION_MAJOR(value)) + "." +
           std::to_string(VK_VERSION_MINOR(value)) + "." +
           std::to_string(VK_VERSION_PATCH(value));
}
}

std::string probe_vulkan() {
    std::ostringstream out;
    out << "Sweatch Vulkan Probe 0.1\n";
    std::uint32_t instance_extension_count = 0;
    VkResult result = vkEnumerateInstanceExtensionProperties(nullptr, &instance_extension_count, nullptr);
    if (result != VK_SUCCESS) {
        out << "Vulkan loader: extension enumeration failed (VkResult "
            << static_cast<int>(result) << ")\n";
    } else {
        out << "Instance extensions: " << instance_extension_count << "\n";
    }

    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "Sweatch";
    app.applicationVersion = VK_MAKE_VERSION(0, 4, 0);
    app.pEngineName = "Sweatch Host Probe";
    app.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    app.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo create{};
    create.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    create.pApplicationInfo = &app;
    VkInstance instance = VK_NULL_HANDLE;
    result = vkCreateInstance(&create, nullptr, &instance);
    if (result != VK_SUCCESS) {
        out << "vkCreateInstance: failed (VkResult " << static_cast<int>(result) << ")\n";
        out << "No GPU acceleration is claimed. Check Android Vulkan driver/loader availability.";
        return out.str();
    }

    std::uint32_t count = 0;
    result = vkEnumeratePhysicalDevices(instance, &count, nullptr);
    if (result != VK_SUCCESS || count == 0) {
        out << "Physical devices: none (VkResult " << static_cast<int>(result) << ")\n";
        vkDestroyInstance(instance, nullptr);
        out << "No hardware acceleration can be confirmed.";
        return out.str();
    }

    std::vector<VkPhysicalDevice> devices(count);
    result = vkEnumeratePhysicalDevices(instance, &count, devices.data());
    if (result != VK_SUCCESS) {
        out << "Physical device enumeration failed (VkResult " << static_cast<int>(result) << ")";
        vkDestroyInstance(instance, nullptr);
        return out.str();
    }

    out << "Physical devices: " << count << "\n";
    for (std::uint32_t index = 0; index < count; ++index) {
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(devices[index], &properties);
        out << "\n[" << (index + 1) << "] " << properties.deviceName << "\n";
        out << "Type: " << device_type_name(properties.deviceType) << "\n";
        out << "Vendor ID: " << hex_id(properties.vendorID)
            << " | Device ID: " << hex_id(properties.deviceID) << "\n";
        out << "Vulkan API: " << version(properties.apiVersion)
            << " | Driver version (raw): " << properties.driverVersion << "\n";
        if (properties.vendorID == 0x5143U) {
            out << "Vendor match: Qualcomm (0x5143); Adreno model is not inferred from vendor ID.\n";
        }
        if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) {
            out << "Rendering class: SOFTWARE/CPU device; not a hardware GPU.\n";
        } else if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ||
                   properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            out << "Rendering class: hardware GPU device reported by Vulkan.\n";
        } else {
            out << "Rendering class: not classified; inspect device/driver details.\n";
        }

        std::uint32_t queue_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(devices[index], &queue_count, nullptr);
        std::vector<VkQueueFamilyProperties> queues(queue_count);
        if (queue_count != 0) vkGetPhysicalDeviceQueueFamilyProperties(devices[index], &queue_count, queues.data());
        bool graphics = false, compute = false, transfer = false;
        for (const auto& queue : queues) {
            if (queue.queueCount == 0) continue;
            graphics = graphics || (queue.queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0;
            compute = compute || (queue.queueFlags & VK_QUEUE_COMPUTE_BIT) != 0;
            transfer = transfer || (queue.queueFlags & VK_QUEUE_TRANSFER_BIT) != 0;
        }
        out << "Queue families: " << queue_count
            << " | graphics: " << (graphics ? "yes" : "no")
            << " | compute: " << (compute ? "yes" : "no")
            << " | transfer: " << (transfer ? "yes" : "no") << "\n";

        std::uint32_t extension_count = 0;
        const VkResult ext_result = vkEnumerateDeviceExtensionProperties(
            devices[index], nullptr, &extension_count, nullptr);
        out << "Device extensions: ";
        if (ext_result == VK_SUCCESS) {
            out << extension_count << "\n";
            std::vector<VkExtensionProperties> extensions(extension_count);
            if (extension_count != 0 && vkEnumerateDeviceExtensionProperties(
                    devices[index], nullptr, &extension_count, extensions.data()) == VK_SUCCESS) {
                const char* relevant[] = {
                    "VK_KHR_swapchain",
                    "VK_KHR_timeline_semaphore",
                    "VK_EXT_descriptor_indexing",
                    "VK_KHR_shader_float16_int8",
                    "VK_EXT_robustness2"
                };
                for (const char* wanted : relevant) {
                    bool found = false;
                    for (const auto& extension : extensions) {
                        if (std::string(extension.extensionName) == wanted) {
                            found = true;
                            break;
                        }
                    }
                    out << "  " << wanted << ": " << (found ? "yes" : "no") << "\n";
                }
            }
        } else {
            out << "unavailable (VkResult " << static_cast<int>(ext_result) << ")\n";
        }
    }

    vkDestroyInstance(instance, nullptr);
    out << "\nProbe completed. This confirms Vulkan enumeration only; it does not benchmark rendering or validate Turnip/Linux passthrough.";
    return out.str();
}
}
