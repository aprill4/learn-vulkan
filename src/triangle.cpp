/**
 * Vulkan 三角形渲染
 *
 * 第一阶段：基础设施 (步骤 1-5)
 *   步骤 1: 创建 GLFW 窗口
 *   步骤 2: 创建 VkInstance
 *   步骤 3: 创建 VkSurfaceKHR
 *   步骤 4: 选择物理设备
 *   步骤 5: 创建逻辑设备 + 队列
 *
 * 第二阶段：交换链 (步骤 6-8)
 *   步骤 6: 创建 Swapchain
 *   步骤 7: 获取 Swapchain Images
 *   步骤 8: 创建 ImageViews
 *
 * 第三阶段：渲染管线 (步骤 9-13)
 *   步骤 9: 创建 Render Pass
 *   步骤 10: 加载着色器
 *   步骤 11: 创建 Pipeline Layout
 *   步骤 12: 创建 Graphics Pipeline
 *   步骤 13: 创建 Framebuffers
 *
 * 第四阶段：命令与同步 (步骤 14-16)
 *   步骤 14: 创建 Command Pool
 *   步骤 15: 分配 Command Buffers
 *   步骤 16: 创建同步对象
 *
 * 第五阶段：渲染循环 (步骤 17)
 *   步骤 17: 主循环（录制命令、提交、呈现）
 */

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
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
// 步骤 6: 创建 Swapchain
// ============================================================================

// 选择表面格式（像素格式 + 色彩空间）
VkSurfaceFormatKHR chooseSwapSurfaceFormat(
    const std::vector<VkSurfaceFormatKHR>& availableFormats
) {
    // 优先选择 SRGB + 32位色
    for (const auto& format : availableFormats) {
        if (format.format == VK_FORMAT_B8G8R8A8_SRGB &&
            format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            return format;
        }
    }
    // 没有就用第一个
    return availableFormats[0];
}

// 选择呈现模式
VkPresentModeKHR chooseSwapPresentMode(
    const std::vector<VkPresentModeKHR>& availableModes
) {
    // 优先选择 MAILBOX（三缓冲，低延迟无撕裂）
    for (const auto& mode : availableModes) {
        if (mode == VK_PRESENT_MODE_MAILBOX_KHR) {
            return mode;
        }
    }
    // FIFO 是保底选项，所有设备都支持
    return VK_PRESENT_MODE_FIFO_KHR;
}

// 选择交换范围（分辨率）
VkExtent2D chooseSwapExtent(
    const VkSurfaceCapabilitiesKHR& capabilities,
    GLFWwindow* window
) {
    // 如果 currentExtent 不是特殊值，直接用它
    if (capabilities.currentExtent.width != UINT32_MAX) {
        return capabilities.currentExtent;
    }

    // 否则根据窗口大小计算
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);

    VkExtent2D extent = {
        static_cast<uint32_t>(width),
        static_cast<uint32_t>(height)
    };

    // 限制在支持的范围内
    extent.width = std::max(capabilities.minImageExtent.width,
                   std::min(capabilities.maxImageExtent.width, extent.width));
    extent.height = std::max(capabilities.minImageExtent.height,
                    std::min(capabilities.maxImageExtent.height, extent.height));

    return extent;
}

struct SwapchainInfo {
    VkSwapchainKHR swapchain;
    VkFormat imageFormat;
    VkExtent2D extent;
};

SwapchainInfo createSwapchain(
    VkDevice device,
    VkPhysicalDevice physicalDevice,
    VkSurfaceKHR surface,
    GLFWwindow* window
) {
    // 查询 surface 能力
    VkSurfaceCapabilitiesKHR capabilities;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities);

    // 查询支持的格式
    uint32_t formatCount;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, formats.data());

    // 查询支持的呈现模式
    uint32_t modeCount;
    vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &modeCount, nullptr);
    std::vector<VkPresentModeKHR> presentModes(modeCount);
    vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &modeCount, presentModes.data());

    // 选择最佳配置
    VkSurfaceFormatKHR surfaceFormat = chooseSwapSurfaceFormat(formats);
    VkPresentModeKHR presentMode = chooseSwapPresentMode(presentModes);
    VkExtent2D extent = chooseSwapExtent(capabilities, window);

    // 选择图像数量（推荐 minImageCount + 1，即三缓冲）
    uint32_t imageCount = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0 && imageCount > capabilities.maxImageCount) {
        imageCount = capabilities.maxImageCount;
    }

    // 创建交换链
    VkSwapchainCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    createInfo.surface = surface;
    createInfo.minImageCount = imageCount;
    createInfo.imageFormat = surfaceFormat.format;
    createInfo.imageColorSpace = surfaceFormat.colorSpace;
    createInfo.imageExtent = extent;
    createInfo.imageArrayLayers = 1;  // 非立体显示
    createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

    // 处理队列族共享
    QueueFamilyIndices indices = findQueueFamilies(physicalDevice, surface);
    uint32_t queueFamilyIndices[] = {
        static_cast<uint32_t>(indices.graphicsFamily),
        static_cast<uint32_t>(indices.presentFamily)
    };

    if (indices.graphicsFamily != indices.presentFamily) {
        // 不同队列族：使用并发模式
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        // 相同队列族：使用独占模式（性能更好）
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }

    createInfo.preTransform = capabilities.currentTransform;  // 不旋转
    createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;  // 不透明
    createInfo.presentMode = presentMode;
    createInfo.clipped = VK_TRUE;  // 允许裁剪被遮挡的像素
    createInfo.oldSwapchain = VK_NULL_HANDLE;  // 首次创建

    VkSwapchainKHR swapchain;
    VkResult result = vkCreateSwapchainKHR(device, &createInfo, nullptr, &swapchain);
    if (result != VK_SUCCESS) {
        fail("Failed to create swapchain", result);
    }

    std::printf("[步骤6] ✓ Swapchain 创建成功\n");
    std::printf("        图像数量: %u\n", imageCount);
    std::printf("        格式: %d\n", surfaceFormat.format);
    std::printf("        呈现模式: %d (%s)\n", presentMode,
        presentMode == VK_PRESENT_MODE_MAILBOX_KHR ? "MAILBOX" :
        presentMode == VK_PRESENT_MODE_FIFO_KHR ? "FIFO" : "其他");
    std::printf("        分辨率: %ux%u\n", extent.width, extent.height);

    return {swapchain, surfaceFormat.format, extent};
}

// ============================================================================
// 步骤 7: 获取 Swapchain Images
// ============================================================================

std::vector<VkImage> getSwapchainImages(VkDevice device, VkSwapchainKHR swapchain) {
    uint32_t imageCount;
    vkGetSwapchainImagesKHR(device, swapchain, &imageCount, nullptr);

    std::vector<VkImage> images(imageCount);
    vkGetSwapchainImagesKHR(device, swapchain, &imageCount, images.data());

    std::printf("[步骤7] ✓ 获取 %u 个 Swapchain Images\n", imageCount);

    return images;
}

// ============================================================================
// 步骤 8: 创建 ImageViews
// ============================================================================

std::vector<VkImageView> createImageViews(
    VkDevice device,
    const std::vector<VkImage>& images,
    VkFormat format
) {
    std::vector<VkImageView> imageViews(images.size());

    for (size_t i = 0; i < images.size(); i++) {
        VkImageViewCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        createInfo.image = images[i];
        createInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        createInfo.format = format;

        // 颜色通道映射（保持默认）
        createInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;

        // 图像用途：颜色附件，无 mipmap，单层
        createInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        createInfo.subresourceRange.baseMipLevel = 0;
        createInfo.subresourceRange.levelCount = 1;
        createInfo.subresourceRange.baseArrayLayer = 0;
        createInfo.subresourceRange.layerCount = 1;

        VkResult result = vkCreateImageView(device, &createInfo, nullptr, &imageViews[i]);
        if (result != VK_SUCCESS) {
            fail("Failed to create image view", result);
        }
    }

    std::printf("[步骤8] ✓ 创建 %zu 个 ImageViews\n", imageViews.size());

    return imageViews;
}

// ============================================================================
// 步骤 9: 创建 Render Pass
// ============================================================================

/**
 * Render Pass 定义了渲染操作的"结构"：
 * - 使用哪些附件（颜色、深度等）
 * - 附件在渲染前后的状态
 * - 子通道之间的依赖关系
 *
 * 对于简单的三角形，我们只需要：
 * - 1 个颜色附件（swapchain image）
 * - 1 个子通道（绘制三角形）
 */

VkRenderPass createRenderPass(VkDevice device, VkFormat swapchainFormat) {
    // ===== 附件描述 =====
    // 描述我们要渲染到的图像
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = swapchainFormat;           // 格式必须匹配 swapchain
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;    // 不使用多重采样
    
    // 渲染前对附件做什么
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;   // 清空为背景色
    // 渲染后对附件做什么
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE; // 保存渲染结果
    
    // 模板缓冲（我们不用）
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    
    // 图像布局转换
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;       // 渲染前：不关心
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;   // 渲染后：准备呈现

    // ===== 子通道 =====
    // 子通道引用附件
    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;  // 引用第 0 个附件（colorAttachment）
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    // 定义子通道
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;  // 图形管线
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorAttachmentRef;

    // ===== 子通道依赖 =====
    // 确保在开始渲染前，swapchain image 已经可用
    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;  // 外部（之前的操作）
    dependency.dstSubpass = 0;                     // 我们的子通道
    
    // 等待颜色附件输出阶段完成
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.srcAccessMask = 0;
    
    // 然后才能写入颜色附件
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    // ===== 创建 Render Pass =====
    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &colorAttachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    VkRenderPass renderPass;
    VkResult result = vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass);
    if (result != VK_SUCCESS) {
        fail("Failed to create render pass", result);
    }

    std::printf("[步骤9] ✓ Render Pass 创建成功\n");
    std::printf("        附件数量: 1 (颜色)\n");
    std::printf("        子通道数量: 1\n");

    return renderPass;
}

// ============================================================================
// 步骤 10: 加载着色器
// ============================================================================

// 读取 SPIR-V 文件
std::vector<char> readFile(const std::string& filename) {
    // 从文件末尾开始读，这样可以获取文件大小
    std::ifstream file(filename, std::ios::ate | std::ios::binary);
    
    if (!file.is_open()) {
        fail(("Failed to open file: " + filename).c_str());
    }
    
    size_t fileSize = static_cast<size_t>(file.tellg());
    std::vector<char> buffer(fileSize);
    
    file.seekg(0);
    file.read(buffer.data(), fileSize);
    file.close();
    
    return buffer;
}

// 创建着色器模块
VkShaderModule createShaderModule(VkDevice device, const std::vector<char>& code) {
    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = code.size();
    createInfo.pCode = reinterpret_cast<const uint32_t*>(code.data());
    
    VkShaderModule shaderModule;
    VkResult result = vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule);
    if (result != VK_SUCCESS) {
        fail("Failed to create shader module", result);
    }
    
    return shaderModule;
}

// ============================================================================
// 步骤 11: 创建 Pipeline Layout
// ============================================================================

VkPipelineLayout createPipelineLayout(VkDevice device) {
    // 我们的着色器不使用任何 uniform 或 push constant
    // 所以 layout 是空的
    VkPipelineLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layoutInfo.setLayoutCount = 0;
    layoutInfo.pSetLayouts = nullptr;
    layoutInfo.pushConstantRangeCount = 0;
    layoutInfo.pPushConstantRanges = nullptr;
    
    VkPipelineLayout pipelineLayout;
    VkResult result = vkCreatePipelineLayout(device, &layoutInfo, nullptr, &pipelineLayout);
    if (result != VK_SUCCESS) {
        fail("Failed to create pipeline layout", result);
    }
    
    std::printf("[步骤11] ✓ Pipeline Layout 创建成功 (空布局)\n");
    
    return pipelineLayout;
}

// ============================================================================
// 步骤 12: 创建 Graphics Pipeline
// ============================================================================

VkPipeline createGraphicsPipeline(
    VkDevice device,
    VkRenderPass renderPass,
    VkPipelineLayout pipelineLayout,
    VkExtent2D swapchainExtent
) {
    // ===== 加载着色器 =====
    auto vertCode = readFile("shaders/triangle.vert.spv");
    auto fragCode = readFile("shaders/triangle.frag.spv");
    
    VkShaderModule vertModule = createShaderModule(device, vertCode);
    VkShaderModule fragModule = createShaderModule(device, fragCode);
    
    std::printf("[步骤10] ✓ 着色器加载成功\n");
    std::printf("        顶点着色器: %zu bytes\n", vertCode.size());
    std::printf("        片段着色器: %zu bytes\n", fragCode.size());
    
    // ===== 着色器阶段 =====
    VkPipelineShaderStageCreateInfo vertStageInfo{};
    vertStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertStageInfo.module = vertModule;
    vertStageInfo.pName = "main";  // 入口函数名
    
    VkPipelineShaderStageCreateInfo fragStageInfo{};
    fragStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragStageInfo.module = fragModule;
    fragStageInfo.pName = "main";
    
    VkPipelineShaderStageCreateInfo shaderStages[] = {vertStageInfo, fragStageInfo};
    
    // ===== 顶点输入 =====
    // 我们的顶点数据硬编码在着色器里，所以不需要顶点缓冲区
    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInputInfo.vertexBindingDescriptionCount = 0;
    vertexInputInfo.vertexAttributeDescriptionCount = 0;
    
    // ===== 输入装配 =====
    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;  // 每 3 个顶点一个三角形
    inputAssembly.primitiveRestartEnable = VK_FALSE;
    
    // ===== 视口和裁剪 =====
    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(swapchainExtent.width);
    viewport.height = static_cast<float>(swapchainExtent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    
    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = swapchainExtent;
    
    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;
    
    // ===== 光栅化 =====
    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;  // 填充三角形
    rasterizer.lineWidth = 1.0f;
    rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;    // 背面剔除
    rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE; // 顺时针为正面
    rasterizer.depthBiasEnable = VK_FALSE;
    
    // ===== 多重采样（关闭）=====
    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    
    // ===== 颜色混合 =====
    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask = 
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable = VK_FALSE;  // 不混合，直接覆盖
    
    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;
    
    // ===== 创建管线 =====
    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = shaderStages;
    pipelineInfo.pVertexInputState = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pDepthStencilState = nullptr;  // 不用深度测试
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = nullptr;  // 不用动态状态
    pipelineInfo.layout = pipelineLayout;
    pipelineInfo.renderPass = renderPass;
    pipelineInfo.subpass = 0;  // 使用第 0 个子通道
    
    VkPipeline pipeline;
    VkResult result = vkCreateGraphicsPipelines(
        device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline);
    if (result != VK_SUCCESS) {
        fail("Failed to create graphics pipeline", result);
    }
    
    // 着色器模块可以销毁了（管线已经编译好了）
    vkDestroyShaderModule(device, fragModule, nullptr);
    vkDestroyShaderModule(device, vertModule, nullptr);
    
    std::printf("[步骤12] ✓ Graphics Pipeline 创建成功\n");
    
    return pipeline;
}

// ============================================================================
// 步骤 13: 创建 Framebuffers
// ============================================================================

/**
 * Framebuffer 把 Render Pass 和实际的 ImageView 绑定在一起
 * 
 * 三缓冲需要 3 个 Framebuffer，每个对应一个 swapchain ImageView
 */

std::vector<VkFramebuffer> createFramebuffers(
    VkDevice device,
    VkRenderPass renderPass,
    const std::vector<VkImageView>& imageViews,
    VkExtent2D extent
) {
    std::vector<VkFramebuffer> framebuffers(imageViews.size());
    
    for (size_t i = 0; i < imageViews.size(); i++) {
        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = renderPass;  // 必须匹配 Render Pass
        framebufferInfo.attachmentCount = 1;
        framebufferInfo.pAttachments = &imageViews[i];  // 绑定对应的 ImageView
        framebufferInfo.width = extent.width;
        framebufferInfo.height = extent.height;
        framebufferInfo.layers = 1;  // 单层（非立体渲染）
        
        VkResult result = vkCreateFramebuffer(device, &framebufferInfo, nullptr, &framebuffers[i]);
        if (result != VK_SUCCESS) {
            fail("Failed to create framebuffer", result);
        }
    }
    
    std::printf("[步骤13] ✓ 创建 %zu 个 Framebuffers\n", framebuffers.size());
    
    return framebuffers;
}

// ============================================================================
// 步骤 14: 创建 Command Pool
// ============================================================================

/**
 * Command Pool 是 Command Buffer 的分配器
 * 
 * 每个队列族有自己的 Command Pool，从哪个队列族提交命令，
 * 就从哪个队列族的 Pool 分配 Command Buffer
 */

VkCommandPool createCommandPool(VkDevice device, uint32_t graphicsQueueFamily) {
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;  // 允许重置命令缓冲
    poolInfo.queueFamilyIndex = graphicsQueueFamily;  // 从图形队列族分配
    
    VkCommandPool commandPool;
    VkResult result = vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool);
    if (result != VK_SUCCESS) {
        fail("Failed to create command pool", result);
    }
    
    std::printf("[步骤14] ✓ Command Pool 创建成功\n");
    
    return commandPool;
}

// ============================================================================
// 步骤 15: 分配 Command Buffers
// ============================================================================

/**
 * Command Buffer 用于录制渲染命令
 * 
 * 我们为每个 swapchain image 分配一个 Command Buffer
 * （虽然可以复用，但为了简单，每个 image 一个）
 */

std::vector<VkCommandBuffer> allocateCommandBuffers(
    VkDevice device,
    VkCommandPool commandPool,
    uint32_t count
) {
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = commandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;  // 主命令缓冲（可以直接提交）
    allocInfo.commandBufferCount = count;
    
    std::vector<VkCommandBuffer> commandBuffers(count);
    VkResult result = vkAllocateCommandBuffers(device, &allocInfo, commandBuffers.data());
    if (result != VK_SUCCESS) {
        fail("Failed to allocate command buffers", result);
    }
    
    std::printf("[步骤15] ✓ 分配 %u 个 Command Buffers\n", count);
    
    return commandBuffers;
}

// ============================================================================
// 步骤 16: 创建同步对象
// ============================================================================

/**
 * 同步对象用于协调 CPU 和 GPU 之间的工作
 * 
 * Semaphore: GPU 之间的同步（例如：渲染完成 → 可以呈现）
 * Fence: CPU-GPU 同步（例如：等待 GPU 完成，CPU 才能继续）
 */

struct SyncObjects {
    std::vector<VkSemaphore> imageAvailableSemaphores;  // swapchain image 可用
    std::vector<VkSemaphore> renderFinishedSemaphores;  // 渲染完成
    std::vector<VkFence> inFlightFences;                // 等待 GPU 完成
};

SyncObjects createSyncObjects(VkDevice device, uint32_t maxFramesInFlight) {
    SyncObjects sync;
    
    sync.imageAvailableSemaphores.resize(maxFramesInFlight);
    sync.renderFinishedSemaphores.resize(maxFramesInFlight);
    sync.inFlightFences.resize(maxFramesInFlight);
    
    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    
    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;  // 初始状态为已信号（第一次不会阻塞）
    
    for (uint32_t i = 0; i < maxFramesInFlight; i++) {
        VkResult result1 = vkCreateSemaphore(device, &semaphoreInfo, nullptr, 
                                            &sync.imageAvailableSemaphores[i]);
        VkResult result2 = vkCreateSemaphore(device, &semaphoreInfo, nullptr, 
                                            &sync.renderFinishedSemaphores[i]);
        VkResult result3 = vkCreateFence(device, &fenceInfo, nullptr, &sync.inFlightFences[i]);
        
        if (result1 != VK_SUCCESS || result2 != VK_SUCCESS || result3 != VK_SUCCESS) {
            fail("Failed to create synchronization objects");
        }
    }
    
    std::printf("[步骤16] ✓ 创建同步对象\n");
    std::printf("        每帧: 2 个 Semaphore + 1 个 Fence\n");
    std::printf("        最大并发帧数: %u\n", maxFramesInFlight);
    
    return sync;
}

// ============================================================================
// 步骤 17: 渲染循环
// ============================================================================

/**
 * 录制渲染命令到 Command Buffer
 */
void recordCommandBuffer(
    VkCommandBuffer commandBuffer,
    uint32_t imageIndex,
    VkRenderPass renderPass,
    VkFramebuffer framebuffer,
    VkExtent2D extent,
    VkPipeline graphicsPipeline
) {
    // 开始录制
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = 0;
    beginInfo.pInheritanceInfo = nullptr;
    
    VkResult result = vkBeginCommandBuffer(commandBuffer, &beginInfo);
    if (result != VK_SUCCESS) {
        fail("Failed to begin recording command buffer", result);
    }
    
    // 开始 Render Pass
    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = renderPass;
    renderPassInfo.framebuffer = framebuffer;
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = extent;
    
    // 清空颜色（背景色）
    VkClearValue clearColor = {{{0.0f, 0.0f, 0.0f, 1.0f}}};  // 黑色
    renderPassInfo.clearValueCount = 1;
    renderPassInfo.pClearValues = &clearColor;
    
    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
    
    // 绑定 Pipeline
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline);
    
    // 绘制三角形（3 个顶点，1 个实例）
    vkCmdDraw(commandBuffer, 3, 1, 0, 0);
    
    // 结束 Render Pass
    vkCmdEndRenderPass(commandBuffer);
    
    // 结束录制
    result = vkEndCommandBuffer(commandBuffer);
    if (result != VK_SUCCESS) {
        fail("Failed to record command buffer", result);
    }
}

/**
 * 渲染一帧
 */
void drawFrame(
    VkDevice device,
    VkQueue graphicsQueue,
    VkQueue presentQueue,
    VkSwapchainKHR swapchain,
    const std::vector<VkFramebuffer>& framebuffers,
    VkRenderPass renderPass,
    VkExtent2D extent,
    VkPipeline graphicsPipeline,
    const std::vector<VkCommandBuffer>& commandBuffers,
    SyncObjects& syncObjects,
    uint32_t currentFrame
) {
    // 1. 等待上一帧完成（确保不会覆盖 in-flight frame）
    vkWaitForFences(device, 1, &syncObjects.inFlightFences[currentFrame], VK_TRUE, UINT64_MAX);
    
    // 2. 获取下一个可用的 swapchain image
    uint32_t imageIndex;
    VkResult result = vkAcquireNextImageKHR(
        device, swapchain, UINT64_MAX,
        syncObjects.imageAvailableSemaphores[currentFrame],
        VK_NULL_HANDLE, &imageIndex);
    
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        // Swapchain 需要重建（窗口大小改变），暂时忽略
        return;
    } else if (result != VK_SUCCESS) {
        fail("Failed to acquire swapchain image", result);
    }
    
    // 3. 重置 Fence（准备用于这帧）
    vkResetFences(device, 1, &syncObjects.inFlightFences[currentFrame]);
    
    // 4. 重置并录制 Command Buffer
    vkResetCommandBuffer(commandBuffers[currentFrame], 0);
    recordCommandBuffer(
        commandBuffers[currentFrame],
        imageIndex,
        renderPass,
        framebuffers[imageIndex],
        extent,
        graphicsPipeline);
    
    // 5. 提交命令到图形队列
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    
    // 等待 swapchain image 可用
    VkSemaphore waitSemaphores[] = {syncObjects.imageAvailableSemaphores[currentFrame]};
    VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;
    
    // 提交的命令缓冲
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffers[currentFrame];
    
    // 渲染完成后发出信号
    VkSemaphore signalSemaphores[] = {syncObjects.renderFinishedSemaphores[currentFrame]};
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;
    
    result = vkQueueSubmit(graphicsQueue, 1, &submitInfo, syncObjects.inFlightFences[currentFrame]);
    if (result != VK_SUCCESS) {
        fail("Failed to submit draw command buffer", result);
    }
    
    // 6. 呈现到屏幕
    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;  // 等待渲染完成
    
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &swapchain;
    presentInfo.pImageIndices = &imageIndex;
    presentInfo.pResults = nullptr;
    
    result = vkQueuePresentKHR(presentQueue, &presentInfo);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        // Swapchain 需要重建，暂时忽略
    } else if (result != VK_SUCCESS) {
        fail("Failed to present swapchain image", result);
    }
}

// ============================================================================
// 主函数
// ============================================================================

int main() {
    std::printf("=== Vulkan 三角形 ===\n\n");

    // ===== 第一阶段：基础设施 =====
    std::printf("--- 第一阶段：基础设施 ---\n");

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

    // ===== 第二阶段：交换链 =====
    std::printf("\n--- 第二阶段：交换链 ---\n");

    // 步骤 6: 创建 Swapchain
    SwapchainInfo swapchainInfo = createSwapchain(dq.device, physicalDevice, surface, window);

    // 步骤 7: 获取 Swapchain Images
    std::vector<VkImage> swapchainImages = getSwapchainImages(dq.device, swapchainInfo.swapchain);

    // 步骤 8: 创建 ImageViews
    std::vector<VkImageView> imageViews = createImageViews(
        dq.device, swapchainImages, swapchainInfo.imageFormat);

    // ===== 第三阶段：渲染管线 =====
    std::printf("\n--- 第三阶段：渲染管线 ---\n");

    // 步骤 9: 创建 Render Pass
    VkRenderPass renderPass = createRenderPass(dq.device, swapchainInfo.imageFormat);

    // 步骤 11: 创建 Pipeline Layout（步骤 10 在 12 内部完成）
    VkPipelineLayout pipelineLayout = createPipelineLayout(dq.device);

    // 步骤 10 & 12: 加载着色器 + 创建 Graphics Pipeline
    VkPipeline graphicsPipeline = createGraphicsPipeline(
        dq.device, renderPass, pipelineLayout, swapchainInfo.extent);

    // 步骤 13: 创建 Framebuffers
    std::vector<VkFramebuffer> framebuffers = createFramebuffers(
        dq.device, renderPass, imageViews, swapchainInfo.extent);

    // ===== 第四阶段：命令与同步 =====
    std::printf("\n--- 第四阶段：命令与同步 ---\n");

    // 获取图形队列族索引（用于创建 Command Pool）
    QueueFamilyIndices indices = findQueueFamilies(physicalDevice, surface);
    uint32_t graphicsQueueFamily = static_cast<uint32_t>(indices.graphicsFamily);

    // 步骤 14: 创建 Command Pool
    VkCommandPool commandPool = createCommandPool(dq.device, graphicsQueueFamily);

    // 步骤 15: 分配 Command Buffers
    const uint32_t maxFramesInFlight = 2;  // 双缓冲（虽然 swapchain 有 3 个，但只并发 2 帧）
    std::vector<VkCommandBuffer> commandBuffers = allocateCommandBuffers(
        dq.device, commandPool, maxFramesInFlight);

    // 步骤 16: 创建同步对象
    SyncObjects syncObjects = createSyncObjects(dq.device, maxFramesInFlight);

    // ===== 第五阶段：渲染循环 =====
    std::printf("\n--- 第五阶段：渲染循环 ---\n");
    std::printf("=== 开始渲染！关闭窗口退出 ===\n\n");

    uint32_t currentFrame = 0;
    uint32_t frameCount = 0;

    // 主循环
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        
        // 步骤 17: 渲染一帧
        drawFrame(
            dq.device,
            dq.graphicsQueue,
            dq.presentQueue,
            swapchainInfo.swapchain,
            framebuffers,
            renderPass,
            swapchainInfo.extent,
            graphicsPipeline,
            commandBuffers,
            syncObjects,
            currentFrame);
        
        // 循环使用 Command Buffers（0, 1, 0, 1, ...）
        currentFrame = (currentFrame + 1) % maxFramesInFlight;
        frameCount++;
        
        // 每 60 帧打印一次（约 1 秒，假设 60 FPS）
        if (frameCount % 60 == 0) {
            std::printf("已渲染 %u 帧\r", frameCount);
            std::fflush(stdout);
        }
    }
    
    // 等待所有命令完成
    vkDeviceWaitIdle(dq.device);
    std::printf("\n\n渲染循环结束。\n");

    // 清理资源（逆序销毁）
    // 同步对象
    for (uint32_t i = 0; i < maxFramesInFlight; i++) {
        vkDestroySemaphore(dq.device, syncObjects.renderFinishedSemaphores[i], nullptr);
        vkDestroySemaphore(dq.device, syncObjects.imageAvailableSemaphores[i], nullptr);
        vkDestroyFence(dq.device, syncObjects.inFlightFences[i], nullptr);
    }
    // Command Pool（销毁时会自动销毁所有 Command Buffers）
    vkDestroyCommandPool(dq.device, commandPool, nullptr);
    // Framebuffers
    for (auto framebuffer : framebuffers) {
        vkDestroyFramebuffer(dq.device, framebuffer, nullptr);
    }
    vkDestroyPipeline(dq.device, graphicsPipeline, nullptr);
    vkDestroyPipelineLayout(dq.device, pipelineLayout, nullptr);
    vkDestroyRenderPass(dq.device, renderPass, nullptr);
    for (auto imageView : imageViews) {
        vkDestroyImageView(dq.device, imageView, nullptr);
    }
    vkDestroySwapchainKHR(dq.device, swapchainInfo.swapchain, nullptr);
    vkDestroyDevice(dq.device, nullptr);
    vkDestroySurfaceKHR(instance, surface, nullptr);
    vkDestroyInstance(instance, nullptr);
    glfwDestroyWindow(window);
    glfwTerminate();

    std::printf("\n清理完成，程序退出。\n");
    return 0;
}

