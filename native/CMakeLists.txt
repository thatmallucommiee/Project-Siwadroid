cmake_minimum_required(VERSION 3.22.1)
project(siwadroid_native LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(game-activity REQUIRED CONFIG)
find_package(Python3 COMPONENTS Interpreter REQUIRED)
find_program(GLSLC glslc REQUIRED)

set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/renderer/vulkan/shaders)
set(GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(VERT_SPV ${GENERATED_DIR}/triangle.vert.spv)
set(FRAG_SPV ${GENERATED_DIR}/triangle.frag.spv)
set(SHADER_HEADER ${GENERATED_DIR}/triangle_shaders.h)

add_custom_command(
    OUTPUT ${VERT_SPV}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${GENERATED_DIR}
    COMMAND ${GLSLC} ${SHADER_DIR}/triangle.vert -o ${VERT_SPV}
    DEPENDS ${SHADER_DIR}/triangle.vert
    VERBATIM
)
add_custom_command(
    OUTPUT ${FRAG_SPV}
    COMMAND ${GLSLC} ${SHADER_DIR}/triangle.frag -o ${FRAG_SPV}
    DEPENDS ${SHADER_DIR}/triangle.frag
    VERBATIM
)
add_custom_command(
    OUTPUT ${SHADER_HEADER}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_spirv.py
            ${SHADER_HEADER} ${VERT_SPV} ${FRAG_SPV}
    DEPENDS ${VERT_SPV} ${FRAG_SPV} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_spirv.py
    VERBATIM
)
add_custom_target(siwadroid_shaders DEPENDS ${SHADER_HEADER})

add_library(siwadroid_native SHARED
    assets/origins_v2_container.cpp
    platform/android/android_main.cpp
    renderer/vulkan/vulkan_renderer.cpp
    renderer/vulkan/siwamesh_loader.cpp
)

add_dependencies(siwadroid_native siwadroid_shaders siwadroid_oodle_build)
target_include_directories(siwadroid_native PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${GENERATED_DIR})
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
