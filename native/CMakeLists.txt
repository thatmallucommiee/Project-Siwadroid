cmake_minimum_required(VERSION 3.22.1)
project(siwadroid_native LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(siwadroid_engine STATIC
    core/engine_host.cpp
)
target_include_directories(siwadroid_engine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_options(siwadroid_engine PRIVATE
    -Wall -Wextra -Wpedantic -Werror
)

if(ANDROID)
    find_library(android-lib android REQUIRED)
    find_library(log-lib log REQUIRED)
    find_library(vulkan-lib vulkan REQUIRED)

    add_library(siwadroid_native SHARED
        platform/android/jni_bridge.cpp
    )
    target_include_directories(siwadroid_native PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(siwadroid_native PRIVATE
        siwadroid_engine
        ${android-lib}
        ${log-lib}
        ${vulkan-lib}
    )
    target_compile_options(siwadroid_native PRIVATE
        -Wall -Wextra -Wpedantic -Werror
    )
endif()
