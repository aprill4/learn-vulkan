# Learn Vulkan

跨平台 Vulkan 入门项目，支持 **macOS (MoltenVK)** 和 **Windows (原生 Vulkan SDK)**。

---

## macOS 环境搭建（已完成）

### 1. 安装依赖

```bash
# 安装 MoltenVK 及 Vulkan 工具链、构建工具
brew install molten-vk vulkan-headers vulkan-loader vulkan-tools cmake ninja
```

实际安装的版本：
- molten-vk 1.4.0
- vulkan-headers/loader/tools 1.4.335.0
- cmake 4.2.1
- ninja 1.13.2
- glslang 16.1.0 (作为 vulkan-tools 的依赖自动安装)

### 2. 配置环境变量

将以下内容添加到 `~/.zshrc`：

```bash
# Vulkan / MoltenVK (Homebrew)
export VK_ICD_FILENAMES="/opt/homebrew/Cellar/molten-vk/1.4.0/etc/vulkan/icd.d/MoltenVK_icd.json"
```

然后执行：
```bash
source ~/.zshrc
```

### 3. 验证安装

```bash
vulkaninfo --summary
glslangValidator --version
```

### 4. 构建与运行

```bash
cd /Users/april/pg/learn-vulkan
cmake -S . -B build -G Ninja
cmake --build build --config Release
./build/vk_enumerate_devices
```

预期输出：
```
Found 1 Vulkan physical device(s):
  [0] Apple M1 (apiVersion 1.2.323, driverVersion 0x000028a0, vendorID 0x106b, deviceID 0xf060207, type 1)
```

---

## 遇到的问题与解决方案

### 问题 1：`brew install --cask vulkan-sdk` 失败

**错误信息：**
```
Warning: Cask 'vulkan-sdk' is unavailable: No Cask with this name exists.
```

**原因：** Homebrew 中目前没有 vulkan-sdk cask。

**解决方案：** 使用分开的 formula 安装：
```bash
brew install molten-vk vulkan-headers vulkan-loader vulkan-tools
```

---

### 问题 2：`vulkaninfo` 报错 `VK_ERROR_INCOMPATIBLE_DRIVER`

**错误信息：**
```
ERROR: [MoltenVK] VK_ERROR_INCOMPATIBLE_DRIVER: Vulkan is not supported on this device. MoltenVK requires Metal...
```

**原因：** 
1. 沙箱环境中运行时 Metal 被禁用
2. 或没有设置 `VK_ICD_FILENAMES` 环境变量

**解决方案：**
```bash
export VK_ICD_FILENAMES="/opt/homebrew/Cellar/molten-vk/1.4.0/etc/vulkan/icd.d/MoltenVK_icd.json"
```

---

### 问题 3：自己编写的 Vulkan 程序报 `VkResult=-9`

**错误信息：**
```
Failed to create VkInstance (VkResult=-9)
```

**原因：** macOS 上使用 MoltenVK 需要启用 **Portability Enumeration** 扩展，这是 Vulkan 1.3+ 对非完全兼容实现（如 MoltenVK）的要求。

**解决方案：** 在创建 VkInstance 时：

1. 检查并启用 `VK_KHR_portability_enumeration` 扩展
2. 设置 `VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR` 标志

```cpp
// 检查扩展
std::vector<const char*> enabledExts;
bool hasPortabilityEnumeration = false;
for (const auto& ext : availableExts) {
    if (strcmp(ext.extensionName, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) == 0) {
        hasPortabilityEnumeration = true;
        enabledExts.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
        break;
    }
}

// 创建 Instance 时
createInfo.enabledExtensionCount = static_cast<uint32_t>(enabledExts.size());
createInfo.ppEnabledExtensionNames = enabledExts.data();
if (hasPortabilityEnumeration) {
    createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
}
```

---

## Windows 环境搭建（后续迁移时）

### 1. 安装显卡驱动
确保安装最新的 NVIDIA/AMD/Intel 显卡驱动（需支持 Vulkan）。

### 2. 安装 Vulkan SDK
从 LunarG 官网下载：https://vulkan.lunarg.com/sdk/home

安装时勾选所有组件，安装程序会自动设置环境变量。

### 3. 安装构建工具

```powershell
# 使用 Chocolatey
choco install cmake ninja git -y

# 或使用 winget
winget install Kitware.CMake
winget install Ninja-build.Ninja
```

### 4. 验证安装

```powershell
vulkaninfo --summary
glslangValidator --version
```

### 5. 构建与运行

```powershell
cd C:\path\to\learn-vulkan
cmake -S . -B build -G "Ninja"
cmake --build build --config Release
.\build\vk_enumerate_devices.exe
```

---

## 项目结构

```
learn-vulkan/
├── CMakeLists.txt      # CMake 配置（跨平台）
├── README.md           # 本文档
├── src/
│   └── main.cpp        # 最小 Vulkan 实例 + 设备枚举
└── build/              # 构建输出（git ignored）
```

---

## 下一步

- [ ] 添加 GLFW 窗口支持
- [ ] 创建 Surface 和 Swapchain
- [ ] 实现经典三角形渲染
- [ ] 添加校验层调试输出
