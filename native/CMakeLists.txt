cmake_minimum_required(VERSION 3.22.1)
project(siwadroid_native LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(game-activity REQUIRED CONFIG)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(GLSLC glslc REQUIRED)

set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/renderer/vulkan/shaders)
set(GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(VERT_SPV ${GENERATED_DIR}/triangle.vert.spv)
set(FRAG_SPV ${GENERATED_DIR}/triangle.frag.spv)
set(SHADER_HEADER ${GENERATED_DIR}/siwadroid_shaders.h)

add_custom_command(
    OUTPUT ${VERT_SPV}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${GENERATED_DIR}
    COMMAND ${GLSLC} --target-env=vulkan1.1 -O ${SHADER_DIR}/triangle.vert -o ${VERT_SPV}
    DEPENDS ${SHADER_DIR}/triangle.vert
    VERBATIM
)
add_custom_command(
    OUTPUT ${FRAG_SPV}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${GENERATED_DIR}
    COMMAND ${GLSLC} --target-env=vulkan1.1 -O ${SHADER_DIR}/triangle.frag -o ${FRAG_SPV}
    DEPENDS ${SHADER_DIR}/triangle.frag
    VERBATIM
)
add_custom_command(
    OUTPUT ${SHADER_HEADER}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/embed_spirv.py
        --vertex ${VERT_SPV} --fragment ${FRAG_SPV} --output ${SHADER_HEADER}
    DEPENDS ${VERT_SPV} ${FRAG_SPV} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/embed_spirv.py
    VERBATIM
)
add_custom_target(siwadroid_shaders DEPENDS ${SHADER_HEADER})

add_library(siwadroid_native SHARED
    platform/android/android_main.cpp
    assets/forge/forge_v28_index.cpp
    assets/forge/forge_resource_blocks.cpp
    assets/forge/forge_compression_stream.cpp
    assets/forge/forge_jni.cpp
    gameplay/third_person_controller.cpp
    gameplay/touch_controls.cpp
    gameplay/touch_event_adapter.cpp
    renderer/vulkan/vulkan_renderer.cpp
    ${SHADER_HEADER}
)
add_dependencies(siwadroid_native siwadroid_shaders)
target_include_directories(siwadroid_native PRIVATE ${GENERATED_DIR})

target_include_directories(siwadroid_native PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(siwadroid_native PRIVATE -Wall -Wextra -Wpedantic -Werror -Wno-missing-field-initializers)

# GameActivity's JNI entry point is pulled from a static archive. Keep it
# reachable even when the linker performs section/archive dead stripping.
target_link_options(siwadroid_native PRIVATE
    "-Wl,-u,Java_com_google_androidgamesdk_GameActivity_initializeNativeCode"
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
