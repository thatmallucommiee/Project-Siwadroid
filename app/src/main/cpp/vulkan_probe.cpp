#include <jni.h>
#include <vulkan/vulkan.h>
#include <sstream>
#include <string>
#include <vector>

extern "C" JNIEXPORT jstring JNICALL
Java_com_siwadroid_MainActivity_nativeVulkanReport(JNIEnv* env, jclass) {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "SiwaDroid Diagnostics";
    app.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo = &app;
    VkInstance instance = VK_NULL_HANDLE;
    VkResult result = vkCreateInstance(&ci, nullptr, &instance);
    if (result != VK_SUCCESS) {
        std::string msg = "Vulkan instance creation failed (VkResult " + std::to_string(result) + ")";
        return env->NewStringUTF(msg.c_str());
    }

    uint32_t count = 0;
    result = vkEnumeratePhysicalDevices(instance, &count, nullptr);
    if (result != VK_SUCCESS || count == 0) {
        vkDestroyInstance(instance, nullptr);
        return env->NewStringUTF("No Vulkan physical devices exposed by the Android driver.");
    }

    std::vector<VkPhysicalDevice> devices(count);
    vkEnumeratePhysicalDevices(instance, &count, devices.data());
    std::ostringstream out;
    out << "Vulkan physical devices: " << count;
    for (uint32_t i = 0; i < count; ++i) {
        VkPhysicalDeviceProperties p{};
        vkGetPhysicalDeviceProperties(devices[i], &p);
        out << "\n\nDevice " << (i + 1) << ": " << p.deviceName;
        out << "\nVendor ID: 0x" << std::hex << p.vendorID;
        out << "\nDevice ID: 0x" << p.deviceID << std::dec;
        out << "\nAPI: " << VK_VERSION_MAJOR(p.apiVersion) << "."
            << VK_VERSION_MINOR(p.apiVersion) << "." << VK_VERSION_PATCH(p.apiVersion);
        out << "\nDriver version: " << p.driverVersion;
        out << "\nDevice type: ";
        switch (p.deviceType) {
            case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: out << "Integrated GPU"; break;
            case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: out << "Discrete GPU"; break;
            case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: out << "Virtual GPU"; break;
            case VK_PHYSICAL_DEVICE_TYPE_CPU: out << "CPU"; break;
            default: out << "Other"; break;
        }
        uint32_t qCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &qCount, nullptr);
        std::vector<VkQueueFamilyProperties> queues(qCount);
        vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &qCount, queues.data());
        bool graphics = false;
        for (const auto& q : queues) if (q.queueFlags & VK_QUEUE_GRAPHICS_BIT) graphics = true;
        out << "\nGraphics queue: " << (graphics ? "available" : "not found");
    }
    vkDestroyInstance(instance, nullptr);
    const std::string report = out.str();
    return env->NewStringUTF(report.c_str());
}
