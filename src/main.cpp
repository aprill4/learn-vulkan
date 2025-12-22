#include <vulkan/vulkan.h>

#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
#include <cstring>

static void fail(const char* message, VkResult result) {
	std::fprintf(stderr, "%s (VkResult=%d)\n", message, result);
	std::fflush(stderr);
	std::exit(EXIT_FAILURE);
}

int main() {
	// Create a minimal Vulkan instance (no extensions required just to enumerate)
	VkApplicationInfo appInfo{};
	appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	appInfo.pApplicationName = "vk_enumerate_devices";
	appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
	appInfo.pEngineName = "none";
	appInfo.engineVersion = VK_MAKE_VERSION(0, 0, 0);
	appInfo.apiVersion = VK_API_VERSION_1_2; // widely supported; MoltenVK maps to Metal

	// Check available instance extensions for portability enumeration (required on macOS/MoltenVK)
	uint32_t extCount = 0;
	vkEnumerateInstanceExtensionProperties(nullptr, &extCount, nullptr);
	std::vector<VkExtensionProperties> availableExts(extCount);
	vkEnumerateInstanceExtensionProperties(nullptr, &extCount, availableExts.data());

	std::vector<const char*> enabledExts;
	bool hasPortabilityEnumeration = false;
	for (const auto& ext : availableExts) {
		if (std::strcmp(ext.extensionName, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) == 0) {
			hasPortabilityEnumeration = true;
			enabledExts.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
			break;
		}
	}

	VkInstanceCreateInfo createInfo{};
	createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	createInfo.pApplicationInfo = &appInfo;
	createInfo.enabledLayerCount = 0;
	createInfo.ppEnabledLayerNames = nullptr;
	createInfo.enabledExtensionCount = static_cast<uint32_t>(enabledExts.size());
	createInfo.ppEnabledExtensionNames = enabledExts.empty() ? nullptr : enabledExts.data();

	// On macOS with MoltenVK, we must set the portability enumeration flag
	if (hasPortabilityEnumeration) {
		createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
	}

	VkInstance instance = VK_NULL_HANDLE;
	{
		const VkResult rc = vkCreateInstance(&createInfo, nullptr, &instance);
		if (rc != VK_SUCCESS) {
			fail("Failed to create VkInstance", rc);
		}
	}

	uint32_t gpuCount = 0;
	{
		const VkResult rc = vkEnumeratePhysicalDevices(instance, &gpuCount, nullptr);
		if (rc != VK_SUCCESS) {
			fail("vkEnumeratePhysicalDevices(count) failed", rc);
		}
	}

	if (gpuCount == 0) {
		std::printf("No Vulkan physical devices found.\n");
		vkDestroyInstance(instance, nullptr);
		return EXIT_SUCCESS;
	}

	std::vector<VkPhysicalDevice> devices(gpuCount);
	{
		const VkResult rc = vkEnumeratePhysicalDevices(instance, &gpuCount, devices.data());
		if (rc != VK_SUCCESS) {
			fail("vkEnumeratePhysicalDevices(list) failed", rc);
		}
	}

	std::printf("Found %u Vulkan physical device(s):\n", gpuCount);
	for (uint32_t i = 0; i < gpuCount; ++i) {
		VkPhysicalDeviceProperties props{};
		vkGetPhysicalDeviceProperties(devices[i], &props);
		std::printf("  [%u] %s (apiVersion %u.%u.%u, driverVersion 0x%08x, vendorID 0x%04x, deviceID 0x%04x, type %u)\n",
		            i,
		            props.deviceName,
		            VK_API_VERSION_MAJOR(props.apiVersion),
		            VK_API_VERSION_MINOR(props.apiVersion),
		            VK_API_VERSION_PATCH(props.apiVersion),
		            props.driverVersion,
		            props.vendorID,
		            props.deviceID,
		            static_cast<unsigned>(props.deviceType));
	}
	std::fflush(stdout);

	vkDestroyInstance(instance, nullptr);
	return EXIT_SUCCESS;
}


