cmake_minimum_required(VERSION 3.22.1)
project(siwadroid_native LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(game-activity REQUIRED CONFIG)

add_library(siwadroid_native SHARED
    platform/android/android_main.cpp
    renderer/vulkan/vulkan_renderer.cpp
)

target_include_directories(siwadroid_native PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(siwadroid_native PRIVATE -Wall -Wextra -Wpedantic -Werror -Wno-missing-field-initializers)

# GameActivity's JNI entry points live in the Prefab static archive. The native
# app does not reference initializeNativeCode from C++, so the linker can omit
# that object and leave GameActivity's Java native method unresolved at runtime.
# Keep the JNI entry point reachable in the final shared library.
set(CMAKE_SHARED_LINKER_FLAGS
    "${CMAKE_SHARED_LINKER_FLAGS} -u Java_com_google_androidgamesdk_GameActivity_initializeNativeCode"
)

find_library(android-lib android REQUIRED)
find_library(log-lib log REQUIRED)
find_library(vulkan-lib vulkan REQUIRED)

target_link_libraries(siwadroid_native PRIVATE
    game-activity::game-activity_static
    ${android-lib}
    ${log-lib}
    ${vulkan-lib}
)
