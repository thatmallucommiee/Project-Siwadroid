cmake_minimum_required(VERSION 3.22.1)
project(siwadroid_native LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(game-activity REQUIRED CONFIG)
find_package(Python3 COMPONENTS Interpreter REQUIRED)
find_program(GLSLC glslc REQUIRED)
find_program(CARGO cargo REQUIRED)

if(NOT ANDROID_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "SiwaDroid Oodle decoder currently supports arm64-v8a only")
endif()

set(RUST_TARGET aarch64-linux-android)
set(RUST_TARGET_DIR ${CMAKE_CURRENT_BINARY_DIR}/rust-target)
set(RUST_OODLE_LIB ${RUST_TARGET_DIR}/${RUST_TARGET}/release/libsiwadroid_oodle_decoder.a)
set(RUST_LINKER ${CMAKE_ANDROID_NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android29-clang)
add_custom_command(
    OUTPUT ${RUST_OODLE_LIB}
    COMMAND ${CMAKE_COMMAND} -E env
        CARGO_TARGET_DIR=${RUST_TARGET_DIR}
        CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER=${RUST_LINKER}
        cargo build --manifest-path ${CMAKE_CURRENT_SOURCE_DIR}/oodle_decoder/Cargo.toml
            --target ${RUST_TARGET} --release
    DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/oodle_decoder/Cargo.toml
        ${CMAKE_CURRENT_SOURCE_DIR}/oodle_decoder/src/lib.rs
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/oodle_decoder
    VERBATIM
)
add_custom_target(siwadroid_oodle_build DEPENDS ${RUST_OODLE_LIB})
add_library(siwadroid_oodle STATIC IMPORTED GLOBAL)
set_target_properties(siwadroid_oodle PROPERTIES IMPORTED_LOCATION ${RUST_OODLE_LIB})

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
    assets/origins_forge_v28_index.cpp
    platform/android/forge_archive_bridge.cpp
    assets/havok_tagfile.cpp
    assets/origins_v2_container.cpp
    assets/origins_v2_decode.cpp
    assets/origins_decoded_bundle.cpp
    platform/android/android_main.cpp
    renderer/vulkan/vulkan_renderer.cpp
    renderer/vulkan/siwamesh_loader.cpp
)

add_dependencies(siwadroid_native siwadroid_shaders siwadroid_oodle_build)
target_include_directories(siwadroid_native PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${GENERATED_DIR})
target_compile_options(siwadroid_native PRIVATE
    -Wall -Wextra -Wpedantic -Werror -Wno-missing-field-initializers
    -fvisibility=default
)

# Keep JNI definitions visible in the ELF dynamic symbol table. Android Gradle
# may add a native-library export map, so declare the application entry points
# explicitly instead of relying on the compiler's default export policy.
set_target_properties(siwadroid_native PROPERTIES
    CXX_VISIBILITY_PRESET default
    VISIBILITY_INLINES_HIDDEN OFF
)
target_link_options(siwadroid_native PRIVATE
    "LINKER:--export-dynamic-symbol=Java_com_siwadroid_nativeapp_MainActivity_nativeBeginForgeScan"
    "LINKER:--export-dynamic-symbol=Java_com_siwadroid_nativeapp_MainActivity_nativeAddForgeArchive"
    "LINKER:--export-dynamic-symbol=Java_com_siwadroid_nativeapp_MainActivity_nativeGetIndexedArchiveCount"
    "LINKER:--export-dynamic-symbol=Java_com_siwadroid_nativeapp_MainActivity_nativeProbeOriginsResource"
    "LINKER:--export-dynamic-symbol=Java_com_siwadroid_nativeapp_MainActivity_nativeGetDecodedOriginsChunkCount"
    "LINKER:--export-dynamic-symbol=Java_com_siwadroid_nativeapp_MainActivity_nativeExportDecodedOrigins"
)

# GameActivity's JNI entry points live in the Prefab static archive. The native
# app does not reference initializeNativeCode from C++, so the linker can omit
# that object and leave GameActivity's Java native method unresolved at runtime.
# Keep the JNI entry point reachable in the final shared library.
set(CMAKE_SHARED_LINKER_FLAGS
    "${CMAKE_SHARED_LINKER_FLAGS} -u Java_com_google_androidgamesdk_GameActivity_initializeNativeCode -u Java_com_siwadroid_nativeapp_MainActivity_nativeBeginForgeScan -u Java_com_siwadroid_nativeapp_MainActivity_nativeAddForgeArchive -u Java_com_siwadroid_nativeapp_MainActivity_nativeGetIndexedArchiveCount -u Java_com_siwadroid_nativeapp_MainActivity_nativeProbeOriginsResource -u Java_com_siwadroid_nativeapp_MainActivity_nativeGetDecodedOriginsChunkCount -u Java_com_siwadroid_nativeapp_MainActivity_nativeExportDecodedOrigins"
)

find_library(android-lib android REQUIRED)
find_library(log-lib log REQUIRED)
find_library(vulkan-lib vulkan REQUIRED)

target_link_libraries(siwadroid_native PRIVATE
    game-activity::game-activity_static
    ${android-lib}
    ${log-lib}
    ${vulkan-lib}
    siwadroid_oodle
    dl
    m
)
