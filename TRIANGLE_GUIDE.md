# Vulkan 三角形渲染指南

本文档记录从零开始用 Vulkan 画一个三角形的完整步骤。

---

## 总览：五个阶段

```
┌─────────────────────────────────────────────────────────────────┐
│                        第一阶段：基础设施                         │
│  1.窗口 → 2.Instance → 3.Surface → 4.物理设备 → 5.逻辑设备+队列   │
└─────────────────────────────────────────────────────────────────┘
                                 ↓
┌─────────────────────────────────────────────────────────────────┐
│                        第二阶段：交换链                           │
│           6.Swapchain → 7.Swapchain Images → 8.ImageViews       │
└─────────────────────────────────────────────────────────────────┘
                                 ↓
┌─────────────────────────────────────────────────────────────────┐
│                        第三阶段：渲染管线                         │
│  9.RenderPass → 10.着色器 → 11.PipelineLayout → 12.Pipeline     │
│                         → 13.Framebuffers                        │
└─────────────────────────────────────────────────────────────────┘
                                 ↓
┌─────────────────────────────────────────────────────────────────┐
│                       第四阶段：命令与同步                        │
│        14.CommandPool → 15.CommandBuffers → 16.同步对象          │
└─────────────────────────────────────────────────────────────────┘
                                 ↓
┌─────────────────────────────────────────────────────────────────┐
│                        第五阶段：渲染循环                         │
│                  17. 每帧：获取→录制→提交→呈现                    │
└─────────────────────────────────────────────────────────────────┘
```

---

## 数据流向图

```
┌─────────────┐
│   GLFW 窗口  │
└──────┬──────┘
       │ VkSurfaceKHR
       ▼
┌─────────────┐     ┌──────────────┐
│  Swapchain  │────▶│ Image Views  │
└──────┬──────┘     └──────┬───────┘
       │                   │
       ▼                   ▼
┌─────────────┐     ┌──────────────┐
│ Framebuffer │◀────│ Render Pass  │
└──────┬──────┘     └──────────────┘
       │
       ▼
┌─────────────────────────────────┐
│       Graphics Pipeline         │
│  (着色器 + 顶点输入 + 光栅化...)  │
└──────┬──────────────────────────┘
       │
       ▼
┌─────────────┐     ┌──────────────┐
│ Command Buf │────▶│   GPU 队列   │────▶ 屏幕显示
└─────────────┘     └──────────────┘
```

---

## 第一阶段：基础设施 ✅

### 步骤 1：创建窗口
使用 GLFW 创建一个窗口。注意要告诉 GLFW 不要创建 OpenGL 上下文。

```cpp
glfwInit();
glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);  // 不用 OpenGL
glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);    // 暂不处理窗口缩放
GLFWwindow* window = glfwCreateWindow(800, 600, "Vulkan Triangle", nullptr, nullptr);
```

### 步骤 2：创建 VkInstance
Vulkan 实例是应用程序与 Vulkan 库之间的连接。

关键点：
- 在 macOS 上需要启用 `VK_KHR_portability_enumeration` 扩展
- 需要启用 GLFW 要求的表面扩展

```cpp
// 获取 GLFW 需要的扩展
uint32_t glfwExtCount = 0;
const char** glfwExts = glfwGetRequiredInstanceExtensions(&glfwExtCount);

// macOS 需要额外的 portability 扩展
// 创建 VkInstance 时设置 VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR
```

### 步骤 3：创建 VkSurfaceKHR
Surface 是 Vulkan 与窗口系统之间的抽象层。GLFW 提供了跨平台的创建函数。

```cpp
VkSurfaceKHR surface;
glfwCreateWindowSurface(instance, window, nullptr, &surface);
```

### 步骤 4：选择物理设备
枚举所有 GPU，选择一个支持我们需要功能的设备。

需要检查：
- 支持图形操作的队列族 (Graphics Queue Family)
- 支持呈现到我们 Surface 的队列族 (Present Queue Family)
- 支持 Swapchain 扩展

```cpp
// 遍历所有物理设备
// 对每个设备检查队列族是否满足需求
// 选择第一个合适的设备
```

### 步骤 5：创建逻辑设备 + 队列
逻辑设备是我们与 GPU 交互的接口。同时获取队列句柄用于提交命令。

关键点：
- 需要指定要创建的队列（图形队列、呈现队列）
- 需要启用设备扩展（`VK_KHR_swapchain`，macOS 还需要 `VK_KHR_portability_subset`）

```cpp
// 配置队列创建信息
VkDeviceQueueCreateInfo queueCreateInfo{};
queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
queueCreateInfo.queueFamilyIndex = graphicsFamily;
queueCreateInfo.queueCount = 1;
float priority = 1.0f;
queueCreateInfo.pQueuePriorities = &priority;

// 创建逻辑设备
VkDeviceCreateInfo createInfo{};
createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
createInfo.pQueueCreateInfos = &queueCreateInfo;
createInfo.queueCreateInfoCount = 1;
createInfo.ppEnabledExtensionNames = deviceExtensions.data();
createInfo.enabledExtensionCount = deviceExtensions.size();

vkCreateDevice(physicalDevice, &createInfo, nullptr, &device);

// 获取队列句柄
vkGetDeviceQueue(device, graphicsFamily, 0, &graphicsQueue);
```

---

## 第二阶段：交换链 ✅

### 步骤 6：创建 Swapchain
交换链管理用于显示的图像缓冲区。需要选择：
- 表面格式（像素格式 + 色彩空间）
- 呈现模式（VSync / 三缓冲等）
- 分辨率
- 图像数量（推荐 minImageCount + 1）

```cpp
// 选择最佳格式
VkSurfaceFormatKHR format = chooseSwapSurfaceFormat(formats);  // B8G8R8A8_SRGB
VkPresentModeKHR mode = chooseSwapPresentMode(modes);          // MAILBOX 或 FIFO
VkExtent2D extent = chooseSwapExtent(capabilities, window);    // 窗口分辨率

// 创建交换链
VkSwapchainCreateInfoKHR createInfo{};
createInfo.surface = surface;
createInfo.minImageCount = imageCount;
createInfo.imageFormat = format.format;
createInfo.imageExtent = extent;
createInfo.presentMode = mode;
// ...
vkCreateSwapchainKHR(device, &createInfo, nullptr, &swapchain);
```

### 步骤 7：获取 Swapchain Images
从交换链获取图像句柄（由驱动管理，不需要我们创建/销毁）。

```cpp
uint32_t imageCount;
vkGetSwapchainImagesKHR(device, swapchain, &imageCount, nullptr);
std::vector<VkImage> images(imageCount);
vkGetSwapchainImagesKHR(device, swapchain, &imageCount, images.data());
```

### 步骤 8：创建 ImageViews
为每个 swapchain image 创建 ImageView，让着色器可以访问它们。

```cpp
VkImageViewCreateInfo createInfo{};
createInfo.image = swapchainImage;
createInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
createInfo.format = swapchainImageFormat;
createInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
createInfo.subresourceRange.levelCount = 1;
createInfo.subresourceRange.layerCount = 1;
vkCreateImageView(device, &createInfo, nullptr, &imageView);
```

---

## 第三阶段：渲染管线 ⏳ (当前进度)

### 步骤 9：创建 Render Pass ✅
Render Pass 定义渲染操作的结构：附件、子通道、依赖。

```cpp
// 颜色附件描述
VkAttachmentDescription colorAttachment{};
colorAttachment.format = swapchainFormat;
colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;    // 渲染前清空
colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;  // 渲染后保存
colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

// 子通道
VkSubpassDescription subpass{};
subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
subpass.colorAttachmentCount = 1;
subpass.pColorAttachments = &colorAttachmentRef;

vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass);
```

### 步骤 10：加载着色器 ✅
读取 SPIR-V 文件并创建 VkShaderModule。

```cpp
// 读取 SPIR-V 文件
std::vector<char> code = readFile("shaders/triangle.vert.spv");

// 创建着色器模块
VkShaderModuleCreateInfo createInfo{};
createInfo.codeSize = code.size();
createInfo.pCode = reinterpret_cast<const uint32_t*>(code.data());
vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule);
```

### 步骤 11：创建 Pipeline Layout ✅
定义着色器使用的资源布局（我们不需要任何 uniform，所以是空的）。

```cpp
VkPipelineLayoutCreateInfo layoutInfo{};
layoutInfo.setLayoutCount = 0;          // 无 descriptor set
layoutInfo.pushConstantRangeCount = 0;  // 无 push constant
vkCreatePipelineLayout(device, &layoutInfo, nullptr, &pipelineLayout);
```

### 步骤 12：创建 Graphics Pipeline ✅
把所有管线状态组合在一起。这是 Vulkan 中最复杂的步骤！

```cpp
VkGraphicsPipelineCreateInfo pipelineInfo{};
pipelineInfo.stageCount = 2;                    // 顶点 + 片段
pipelineInfo.pStages = shaderStages;
pipelineInfo.pVertexInputState = &vertexInput;  // 顶点输入
pipelineInfo.pInputAssemblyState = &assembly;   // 三角形列表
pipelineInfo.pViewportState = &viewport;        // 视口
pipelineInfo.pRasterizationState = &rasterizer; // 光栅化
pipelineInfo.pMultisampleState = &multisample;  // 多重采样
pipelineInfo.pColorBlendState = &colorBlend;    // 颜色混合
pipelineInfo.layout = pipelineLayout;
pipelineInfo.renderPass = renderPass;
vkCreateGraphicsPipelines(device, cache, 1, &pipelineInfo, nullptr, &pipeline);
```

### 步骤 13：创建 Framebuffers ✅
Framebuffer 把 Render Pass 和实际的 ImageView 绑定在一起。

三缓冲需要 3 个 Framebuffer，每个对应一个 swapchain ImageView。

```cpp
for (size_t i = 0; i < imageViews.size(); i++) {
    VkFramebufferCreateInfo info{};
    info.renderPass = renderPass;        // 必须匹配 Render Pass
    info.pAttachments = &imageViews[i]; // 绑定对应的 ImageView
    info.width = extent.width;
    info.height = extent.height;
    vkCreateFramebuffer(device, &info, nullptr, &framebuffers[i]);
}
```

---

## 第四阶段：命令与同步 ✅

### 步骤 14：创建 Command Pool ✅
Command Pool 是 Command Buffer 的分配器。

```cpp
VkCommandPoolCreateInfo poolInfo{};
poolInfo.queueFamilyIndex = graphicsQueueFamily;  // 从图形队列族分配
poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool);
```

### 步骤 15：分配 Command Buffers ✅
为每个并发帧分配一个 Command Buffer。

```cpp
VkCommandBufferAllocateInfo allocInfo{};
allocInfo.commandPool = commandPool;
allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
allocInfo.commandBufferCount = maxFramesInFlight;
vkAllocateCommandBuffers(device, &allocInfo, commandBuffers.data());
```

### 步骤 16：创建同步对象 ✅
Semaphore（GPU 间同步）和 Fence（CPU-GPU 同步）。

```cpp
// 每帧需要：
// - imageAvailableSemaphore: swapchain image 可用
// - renderFinishedSemaphore: 渲染完成
// - inFlightFence: 等待 GPU 完成
vkCreateSemaphore(device, &semaphoreInfo, nullptr, &semaphore);
vkCreateFence(device, &fenceInfo, nullptr, &fence);
```

---

## 第五阶段：渲染循环 ✅

### 步骤 17：主循环 ✅
每帧执行：获取 image → 录制命令 → 提交 → 呈现。

```cpp
void drawFrame(...) {
    // 1. 等待上一帧完成
    vkWaitForFences(device, 1, &inFlightFences[currentFrame], ...);
    
    // 2. 获取下一个 swapchain image
    vkAcquireNextImageKHR(device, swapchain, ..., &imageIndex);
    
    // 3. 录制命令
    vkCmdBeginRenderPass(cmd, ...);
    vkCmdBindPipeline(cmd, ...);
    vkCmdDraw(cmd, 3, 1, 0, 0);  // 画三角形
    vkCmdEndRenderPass(cmd);
    
    // 4. 提交到队列
    vkQueueSubmit(graphicsQueue, ...);
    
    // 5. 呈现到屏幕
    vkQueuePresentKHR(presentQueue, ...);
}
```

---

## 进度追踪

- [x] 步骤 1：创建窗口
- [x] 步骤 2：创建 VkInstance
- [x] 步骤 3：创建 VkSurfaceKHR
- [x] 步骤 4：选择物理设备
- [x] 步骤 5：创建逻辑设备 + 队列
- [x] 步骤 6：创建 Swapchain
- [x] 步骤 7：获取 Swapchain Images
- [x] 步骤 8：创建 ImageViews
- [x] 步骤 9：创建 Render Pass
- [x] 步骤 10：加载着色器
- [x] 步骤 11：创建 Pipeline Layout
- [x] 步骤 12：创建 Graphics Pipeline
- [x] 步骤 13：创建 Framebuffers
- [x] 步骤 14：创建 Command Pool
- [x] 步骤 15：分配 Command Buffers
- [x] 步骤 16：创建同步对象
- [x] 步骤 17：渲染循环

---

## 🎉 完成！

所有 17 个步骤已完成，三角形应该已经显示在窗口中了！

