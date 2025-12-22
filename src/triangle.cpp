/**
 * Vulkan 三角形渲染 - 第一阶段：基础设施 (步骤 1-5)
 *
 * 步骤 1: 创建 GLFW 窗口
 * 步骤 2: 创建 VkInstance
 * 步骤 3: 创建 VkSurfaceKHR
 * 步骤 4: 选择物理设备
 * 步骤 5: 创建逻辑设备 + 队列
 */

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// ============================================================================
// 常量
// ============================================================================

constexpr int WINDOW_WIDTH = 800;
constexpr int WINDOW_HEIGHT = 600;
constexpr const char* WINDOW_TITLE = "Vulkan Triangle";

// ============================================================================
// 辅助函数
// ============================================================================

static void fail(const char* message, VkResult result = VK_SUCCESS) {
    if (result != VK_SUCCESS) {
        std::fprintf(stderr, "FATAL: %s (VkResult=%d)\n", message, result);
    } else {
        std::fprintf(stderr, "FATAL: %s\n", message);
    }
    std::exit(EXIT_FAILURE);
}

// ============================================================================
// 步骤 1: 创建 GLFW 窗口
// ============================================================================

GLFWwindow* createWindow() {
    // 初始化 GLFW
    if (!glfwInit()) {
        fail("Failed to initialize GLFW");
    }

    // 告诉 GLFW 不要创建 OpenGL 上下文（我们用 Vulkan）
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    // 暂时禁用窗口缩放（处理 swapchain 重建比较复杂，后面再加）
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    // 创建窗口
    GLFWwindow* window = glfwCreateWindow(
        WINDOW_WIDTH, WINDOW_HEIGHT, WINDOW_TITLE, nullptr, nullptr);

    if (!window) {
        glfwTerminate();
        fail("Failed to create GLFW window");
    }

    std::printf("[步骤1] ✓ GLFW 窗口创建成功 (%dx%d)\n", WINDOW_WIDTH, WINDOW_HEIGHT);
    return window;
}

// ============================================================================
// 步骤 2: 创建 VkInstance
// ============================================================================

VkInstance createInstance() {
    // 应用信息
    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "Vulkan Triangle";
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.pEngineName = "No Engine";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.apiVersion = VK_API_VERSION_1_2;

    // 获取 GLFW 需要的扩展
    uint32_t glfwExtCount = 0;
    const char** glfwExts = glfwGetRequiredInstanceExtensions(&glfwExtCount);
    if (!glfwExts) {
        fail("Failed to get GLFW required extensions (Vulkan not supported?)");
    }

    // 收集所有需要的扩展
    std::vector<const char*> extensions(glfwExts, glfwExts + glfwExtCount);

    // 检查是否需要 portability enumeration (macOS)
    uint32_t availableExtCount = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &availableExtCount, nullptr);
    std::vector<VkExtensionProperties> availableExts(availableExtCount);
    vkEnumerateInstanceExtensionProperties(nullptr, &availableExtCount, availableExts.data());

    bool hasPortabilityEnumeration = false;
    for (const auto& ext : availableExts) {
        if (std::strcmp(ext.extensionName, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) == 0) {
            hasPortabilityEnumeration = true;
            extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
            break;
        }
    }

    // 打印启用的扩展
    std::printf("[步骤2] 启用的实例扩展:\n");
    for (const char* ext : extensions) {
        std::printf("        - %s\n", ext);
    }

    // 创建实例
    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;
    createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.data();
    createInfo.enabledLayerCount = 0;

    // macOS 需要设置 portability bit
    if (hasPortabilityEnumeration) {
        createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
    }

    VkInstance instance;
    VkResult result = vkCreateInstance(&createInfo, nullptr, &instance);
    if (result != VK_SUCCESS) {
        fail("Failed to create VkInstance", result);
    }

    std::printf("[步骤2] ✓ VkInstance 创建成功\n");
    return instance;
}

// ============================================================================
// 步骤 3: 创建 VkSurfaceKHR
// ============================================================================

VkSurfaceKHR createSurface(VkInstance instance, GLFWwindow* window) {
    VkSurfaceKHR surface;

    // GLFW 提供跨平台的 surface 创建函数
    VkResult result = glfwCreateWindowSurface(instance, window, nullptr, &surface);
    if (result != VK_SUCCESS) {
        fail("Failed to create window surface", result);
    }

    std::printf("[步骤3] ✓ VkSurfaceKHR 创建成功\n");
    return surface;
}

// ============================================================================
// 步骤 4: 选择物理设备
// ============================================================================

// 队列族索引结构
struct QueueFamilyIndices {
    int graphicsFamily = -1;  // 支持图形操作的队列族
    int presentFamily = -1;   // 支持呈现的队列族

    bool isComplete() const {
        return graphicsFamily >= 0 && presentFamily >= 0;
    }
};

// 查找设备的队列族
QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface) {
    QueueFamilyIndices indices;

    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);

    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

    for (uint32_t i = 0; i < queueFamilyCount; i++) {
        // 检查是否支持图形操作
        if (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            indices.graphicsFamily = static_cast<int>(i);
        }

        // 检查是否支持呈现到我们的 surface
        VkBool32 presentSupport = false;
        vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);
        if (presentSupport) {
            indices.presentFamily = static_cast<int>(i);
        }

        // 找到所有需要的队列族就可以停止了
        if (indices.isComplete()) {
            break;
        }
    }

    return indices;
}

// 检查设备是否支持必需的扩展
bool checkDeviceExtensionSupport(VkPhysicalDevice device) {
    // 我们需要 swapchain 扩展
    const std::vector<const char*> requiredExtensions = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME
    };

    uint32_t extensionCount;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, availableExtensions.data());

    for (const char* required : requiredExtensions) {
        bool found = false;
        for (const auto& available : availableExtensions) {
            if (std::strcmp(required, available.extensionName) == 0) {
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    }

    return true;
}

// 检查设备是否适合我们的需求
bool isDeviceSuitable(VkPhysicalDevice device, VkSurfaceKHR surface) {
    // 1. 检查队列族
    QueueFamilyIndices indices = findQueueFamilies(device, surface);
    if (!indices.isComplete()) {
        return false;
    }

    // 2. 检查设备扩展支持
    if (!checkDeviceExtensionSupport(device)) {
        return false;
    }

    // 3. 检查 swapchain 支持（至少要有一种格式和呈现模式）
    uint32_t formatCount;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, nullptr);

    uint32_t presentModeCount;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, nullptr);

    if (formatCount == 0 || presentModeCount == 0) {
        return false;
    }

    return true;
}

VkPhysicalDevice pickPhysicalDevice(VkInstance instance, VkSurfaceKHR surface) {
    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);

    if (deviceCount == 0) {
        fail("No GPUs with Vulkan support found");
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

    std::printf("[步骤4] 找到 %u 个物理设备:\n", deviceCount);

    VkPhysicalDevice selectedDevice = VK_NULL_HANDLE;

    for (const auto& device : devices) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(device, &props);

        bool suitable = isDeviceSuitable(device, surface);

        std::printf("        - %s [%s]\n",
            props.deviceName,
            suitable ? "✓ 合适" : "✗ 不合适");

        if (suitable && selectedDevice == VK_NULL_HANDLE) {
            selectedDevice = device;
        }
    }

    if (selectedDevice == VK_NULL_HANDLE) {
        fail("No suitable GPU found");
    }

    // 打印选中设备的详细信息
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(selectedDevice, &props);

    QueueFamilyIndices indices = findQueueFamilies(selectedDevice, surface);

    std::printf("[步骤4] ✓ 选择设备: %s\n", props.deviceName);
    std::printf("        图形队列族: %d\n", indices.graphicsFamily);
    std::printf("        呈现队列族: %d\n", indices.presentFamily);

    return selectedDevice;
}

// ============================================================================
// 步骤 5: 创建逻辑设备 + 队列
// ============================================================================

// 需要启用的设备扩展
const std::vector<const char*> deviceExtensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME,
#ifdef __APPLE__
    "VK_KHR_portability_subset",  // macOS MoltenVK 需要
#endif
};

struct DeviceQueues {
    VkDevice device;
    VkQueue graphicsQueue;
    VkQueue presentQueue;
};

DeviceQueues createLogicalDevice(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface) {
    QueueFamilyIndices indices = findQueueFamilies(physicalDevice, surface);

    // 创建队列的配置
    // 如果 graphicsFamily == presentFamily，只需要创建一个队列
    // 否则需要创建两个
    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
    float queuePriority = 1.0f;  // 队列优先级 (0.0 ~ 1.0)

    // 图形队列
    VkDeviceQueueCreateInfo graphicsQueueInfo{};
    graphicsQueueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    graphicsQueueInfo.queueFamilyIndex = static_cast<uint32_t>(indices.graphicsFamily);
    graphicsQueueInfo.queueCount = 1;
    graphicsQueueInfo.pQueuePriorities = &queuePriority;
    queueCreateInfos.push_back(graphicsQueueInfo);

    // 如果呈现队列族不同，额外创建一个
    if (indices.presentFamily != indices.graphicsFamily) {
        VkDeviceQueueCreateInfo presentQueueInfo{};
        presentQueueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        presentQueueInfo.queueFamilyIndex = static_cast<uint32_t>(indices.presentFamily);
        presentQueueInfo.queueCount = 1;
        presentQueueInfo.pQueuePriorities = &queuePriority;
        queueCreateInfos.push_back(presentQueueInfo);
    }

    // 设备特性（暂时不需要任何特殊特性）
    VkPhysicalDeviceFeatures deviceFeatures{};

    // 创建逻辑设备
    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    createInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
    createInfo.pQueueCreateInfos = queueCreateInfos.data();
    createInfo.pEnabledFeatures = &deviceFeatures;
    createInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size());
    createInfo.ppEnabledExtensionNames = deviceExtensions.data();
    createInfo.enabledLayerCount = 0;  // 设备级别的 layer 已废弃

    VkDevice device;
    VkResult result = vkCreateDevice(physicalDevice, &createInfo, nullptr, &device);
    if (result != VK_SUCCESS) {
        fail("Failed to create logical device", result);
    }

    // 获取队列句柄
    VkQueue graphicsQueue;
    VkQueue presentQueue;
    vkGetDeviceQueue(device, static_cast<uint32_t>(indices.graphicsFamily), 0, &graphicsQueue);
    vkGetDeviceQueue(device, static_cast<uint32_t>(indices.presentFamily), 0, &presentQueue);

    std::printf("[步骤5] ✓ 逻辑设备创建成功\n");
    std::printf("        启用的设备扩展:\n");
    for (const char* ext : deviceExtensions) {
        std::printf("        - %s\n", ext);
    }
    std::printf("        图形队列: %p\n", (void*)graphicsQueue);
    std::printf("        呈现队列: %p (与图形队列%s)\n",
        (void*)presentQueue,
        (graphicsQueue == presentQueue) ? "相同" : "不同");

    return {device, graphicsQueue, presentQueue};
}

// ============================================================================
// 主函数
// ============================================================================

int main() {
    std::printf("=== Vulkan 三角形 - 第一阶段：基础设施 ===\n\n");

    // 步骤 1: 创建窗口
    GLFWwindow* window = createWindow();

    // 步骤 2: 创建 VkInstance
    VkInstance instance = createInstance();

    // 步骤 3: 创建 Surface
    VkSurfaceKHR surface = createSurface(instance, window);

    // 步骤 4: 选择物理设备
    VkPhysicalDevice physicalDevice = pickPhysicalDevice(instance, surface);

    // 步骤 5: 创建逻辑设备 + 队列
    DeviceQueues dq = createLogicalDevice(physicalDevice, surface);

    std::printf("\n=== 第一阶段完成！按任意键或关闭窗口退出 ===\n");

    // 显示窗口，等待关闭
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
    }

    // 清理资源（逆序销毁）
    vkDestroyDevice(dq.device, nullptr);  // 销毁逻辑设备（队列随之销毁）
    vkDestroySurfaceKHR(instance, surface, nullptr);
    vkDestroyInstance(instance, nullptr);
    glfwDestroyWindow(window);
    glfwTerminate();

    std::printf("\n清理完成，程序退出。\n");
    return 0;
}

