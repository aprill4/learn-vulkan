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

add_executable(vk_enumerate_devices
  src/main.cpp
)
target_link_libraries(vk_enumerate_devices PRIVATE Vulkan::Vulkan)

if(APPLE)
  # Suppress deprecation warnings from macOS SDK headers when using MoltenVK.
  target_compile_definitions(vk_enumerate_devices PRIVATE
    GL_SILENCE_DEPRECATION
  )
endif()

install(TARGETS vk_enumerate_devices RUNTIME DESTINATION bin)


