# Vulkan 学习 Q&A

学习过程中遇到的问题和解答。

---

## Q1: `VK_KHR_portability_enumeration` 是用来干嘛的？

### 背景
- Vulkan 规范要求驱动必须 100% 符合标准
- 但 MoltenVK 是把 Vulkan 翻译成 Metal，Metal 不支持 Vulkan 的所有特性
- 所以 MoltenVK 是一个 **"Portability Subset"**（可移植子集），不是完整实现

### 问题
Vulkan 1.3 之前，这类不完整实现也会被 `vkEnumeratePhysicalDevices` 列出来，应用可能会选中它然后崩溃（因为某些功能不支持）。

### 解决方案
Vulkan 1.3+ 规定：
- **默认不列出** portability subset 设备
- 只有当应用 **明确启用** `VK_KHR_portability_enumeration` 扩展 **并且** 设置 `VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR` 标志时，才列出这些设备

```cpp
// 我们的代码这样做：
if (hasPortabilityEnumeration) {
    extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
    createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
}
```

**简单说：在 macOS 上不加这个，`vkEnumeratePhysicalDevices` 会返回 0 个设备。**

---

## Q2: 一个应用可以有多个 VkInstance 吗？

**可以，但通常没必要。**

### 技术上
- 每个 `VkInstance` 是完全独立的 Vulkan 上下文
- 不同 Instance 之间的资源（设备、内存、命令缓冲等）**不能共享**
- 你可以创建任意多个

### 实际使用
| 场景 | 是否需要多 Instance |
|------|---------------------|
| 普通游戏/应用 | ❌ 1 个就够 |
| 多 GPU 渲染 | ❌ 1 个 Instance 可以访问所有 GPU |
| 插件系统（隔离崩溃） | ✅ 可能有用 |
| 测试/调试工具 | ✅ 可能需要 |

### 典型架构
```
Application
    └── 1 个 VkInstance
            ├── Physical Device 0 (GPU 0)
            │       └── Logical Device
            └── Physical Device 1 (GPU 1)
                    └── Logical Device
```

---

## Q3: Vulkan 结构体字段的命名前缀是什么含义？

例如 `sType`、`pApplicationInfo`、`ppEnabledExtensionNames` 中的 `s`、`p`、`pp`。

### 答案：匈牙利命名法（Hungarian Notation）

Vulkan 使用匈牙利命名法，前缀表示变量类型：

| 前缀 | 含义 | 例子 |
|------|------|------|
| `s` | **s**tructure type（结构体类型标识） | `sType` |
| `p` | **p**ointer（指针） | `pApplicationInfo`（指向 AppInfo 的指针） |
| `pp` | **p**ointer to **p**ointer（指针的指针） | `ppEnabledExtensionNames`（字符串数组，即 `const char**`） |
| `pfn` | **p**ointer to **f**u**n**ction（函数指针） | `pfnCallback` |
| `vk` | Vulkan API 函数/类型前缀 | `vkCreateInstance` |
| `Vk` | Vulkan 结构体/枚举前缀 | `VkInstance` |
| `VK_` | Vulkan 常量/枚举值前缀 | `VK_SUCCESS` |

### 具体例子

```cpp
VkInstanceCreateInfo createInfo{};
createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;  // s = structure type
createInfo.pApplicationInfo = &appInfo;                      // p = pointer
createInfo.ppEnabledExtensionNames = extensions.data();      // pp = pointer to pointer (char**)
createInfo.enabledExtensionCount = ...;                      // 无前缀 = 普通值
```

### 为什么 `sType` 存在？

每个 Vulkan 结构体的第一个字段都是 `sType`，用途：

1. **运行时类型检查** — 驱动可以验证你传的结构体类型对不对
2. **版本兼容** — 新版本可以通过 `pNext` 链扩展，`sType` 帮助驱动识别扩展结构
3. **调试** — 错误时容易定位是哪个结构体出了问题

### pNext 链示例（将来会用到）

```cpp
VkSomeExtensionFeatures extFeatures{};
extFeatures.sType = VK_STRUCTURE_TYPE_SOME_EXTENSION_FEATURES;

VkDeviceCreateInfo deviceInfo{};
deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
deviceInfo.pNext = &extFeatures;  // 链接扩展结构
```

---

## Q4: 为什么 Vulkan 的枚举函数要调用两次？

例如 `vkGetPhysicalDeviceQueueFamilyProperties` 被调用了两次。

### 答案：两次调用模式（Two-Call Idiom）

```cpp
// 第一次调用：获取数量（传 nullptr）
uint32_t count = 0;
vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);

// 根据数量分配内存
std::vector<VkQueueFamilyProperties> items(count);

// 第二次调用：获取实际数据
vkGetPhysicalDeviceQueueFamilyProperties(device, &count, items.data());
```

### 为什么这样设计？

- Vulkan 是 C API，不能返回动态数组
- 调用者需要自己分配内存，但事先不知道要分配多少
- 所以先问"有多少个？"，再说"给我数据"

### 这个模式在 Vulkan 中到处都是

- `vkEnumeratePhysicalDevices` — 枚举 GPU
- `vkEnumerateInstanceExtensionProperties` — 枚举扩展
- `vkGetSwapchainImagesKHR` — 获取交换链图像
- `vkGetPhysicalDeviceSurfaceFormatsKHR` — 获取表面格式
- 等等...

---

## Q5: `graphicsFamily` 和 `presentFamily` 是什么？为什么都是 0？

### 队列族（Queue Family）是什么？

GPU 有多个"队列"可以并行执行任务，这些队列按功能分组成"队列族"：

| 队列族类型 | 功能 |
|-----------|------|
| Graphics | 图形渲染（画三角形、着色器等） |
| Compute | 通用计算（GPGPU） |
| Transfer | 数据传输（复制纹理、缓冲区） |
| Present | 把图像显示到屏幕 |

### 我们需要找到

- `graphicsFamily` — 支持图形操作的队列族索引
- `presentFamily` — 支持呈现到我们窗口的队列族索引

### 为什么都是 0？

在 Apple M1 上，队列族 0 **同时支持**图形和呈现功能，所以两者都是 0。

这是很常见的情况——大多数 GPU 的主队列族都同时支持这两种操作。

```
Apple M1 队列族布局：
┌─────────────────────────────────┐
│ 队列族 0                         │
│ ✓ Graphics                      │
│ ✓ Compute                       │
│ ✓ Transfer                      │
│ ✓ Present (到我们的 surface)     │
└─────────────────────────────────┘
```

在某些 GPU 上（比如有专用传输队列的），这两个值可能不同，那时需要处理跨队列族同步。

---

## 环境问题

### Q: GLFW 报 "Vulkan not supported" 怎么办？

**原因：** GLFW 找不到 Vulkan loader 动态库。

**解决方案：** 在 `~/.zshrc` 中添加：
```bash
export DYLD_LIBRARY_PATH="/opt/homebrew/lib:$DYLD_LIBRARY_PATH"
```

### Q: Vulkan 程序报 `VkResult=-9` (VK_ERROR_INCOMPATIBLE_DRIVER) 怎么办？

**原因：** macOS 上需要启用 portability 扩展（见 Q1）。

**解决方案：**
1. 启用 `VK_KHR_portability_enumeration` 扩展
2. 设置 `createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR`

### Q: `vulkaninfo` 报 "Metal not available" 怎么办？

**原因：** 沙箱环境或缺少 ICD 配置。

**解决方案：** 设置环境变量：
```bash
export VK_ICD_FILENAMES="/opt/homebrew/Cellar/molten-vk/1.4.0/etc/vulkan/icd.d/MoltenVK_icd.json"
```

