cmake_minimum_required(VERSION 3.20)

project(learn_vulkan
  VERSION 0.1.0
  DESCRIPTION "Cross-platform Vulkan starter (macOS MoltenVK, Windows Vulkan SDK)"
  LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Prefer Ninja on CI/Windows when available, but do not force a generator.

# Find Vulkan via the SDK. On macOS this resolves to MoltenVK via the SDK.
find_package(Vulkan REQUIRED)

# Find GLFW for windowing
find_package(glfw3 REQUIRED)

# ------------------------------------------------------------------------------
# 目标 1: vk_enumerate_devices (最小 Vulkan 示例)
# ------------------------------------------------------------------------------
add_executable(vk_enumerate_devices
  src/main.cpp
)
target_link_libraries(vk_enumerate_devices PRIVATE Vulkan::Vulkan)

# ------------------------------------------------------------------------------
# 目标 2: triangle (三角形渲染)
# ------------------------------------------------------------------------------
add_executable(triangle
  src/triangle.cpp
)
target_link_libraries(triangle PRIVATE Vulkan::Vulkan glfw)

if(APPLE)
  # Suppress deprecation warnings from macOS SDK headers when using MoltenVK.
  target_compile_definitions(vk_enumerate_devices PRIVATE
    GL_SILENCE_DEPRECATION
  )
  target_compile_definitions(triangle PRIVATE
    GL_SILENCE_DEPRECATION
  )
endif()

install(TARGETS vk_enumerate_devices triangle RUNTIME DESTINATION bin)


