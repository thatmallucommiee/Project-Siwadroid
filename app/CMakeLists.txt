cmake_minimum_required(VERSION 3.22.1)
project(siwadroid_vulkan_probe LANGUAGES CXX)

find_library(log-lib log)
find_library(android-lib android)
find_library(vulkan-lib vulkan)
find_program(GLSLANG_VALIDATOR NAMES glslangValidator REQUIRED)
find_program(SPIRV_VALIDATOR NAMES spirv-val REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(SHADER_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/main/shaders)
set(SHADER_OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(VERTEX_SPV ${SHADER_OUTPUT_DIR}/scene.vert.spv)
set(FRAGMENT_SPV ${SHADER_OUTPUT_DIR}/scene.frag.spv)
set(SHADER_HEADER ${SHADER_OUTPUT_DIR}/scene_shaders.h)

add_custom_command(
    OUTPUT ${SHADER_HEADER}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADER_OUTPUT_DIR}
    COMMAND ${GLSLANG_VALIDATOR} -V --target-env vulkan1.0 -S vert
            -o ${VERTEX_SPV} ${SHADER_SOURCE_DIR}/scene.vert
    COMMAND ${GLSLANG_VALIDATOR} -V --target-env vulkan1.0 -S frag
            -o ${FRAGMENT_SPV} ${SHADER_SOURCE_DIR}/scene.frag
    COMMAND ${SPIRV_VALIDATOR} --target-env vulkan1.0 ${VERTEX_SPV}
    COMMAND ${SPIRV_VALIDATOR} --target-env vulkan1.0 ${FRAGMENT_SPV}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/src/main/cpp/embed_spirv.py
            --vertex ${VERTEX_SPV} --fragment ${FRAGMENT_SPV} --output ${SHADER_HEADER}
    DEPENDS
        ${SHADER_SOURCE_DIR}/scene.vert
        ${SHADER_SOURCE_DIR}/scene.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/src/main/cpp/embed_spirv.py
    COMMENT "Compile and embed SiwaDroid Vulkan scene shaders"
    VERBATIM
)

add_custom_target(siwadroid_shaders DEPENDS ${SHADER_HEADER})

add_library(siwadroid_vulkan SHARED
    src/main/cpp/vulkan_probe.cpp
    src/main/cpp/vulkan_renderer.cpp
    ${SHADER_HEADER}
)
add_dependencies(siwadroid_vulkan siwadroid_shaders)
target_include_directories(siwadroid_vulkan PRIVATE ${SHADER_OUTPUT_DIR})
target_compile_features(siwadroid_vulkan PRIVATE cxx_std_17)
target_link_libraries(siwadroid_vulkan ${vulkan-lib} ${log-lib} ${android-lib})
