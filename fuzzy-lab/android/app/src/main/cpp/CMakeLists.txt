cmake_minimum_required(VERSION 3.22.1)
project(fuzzy_lab LANGUAGES CXX)

add_library(fuzzy_lab SHARED fuzzy_android.cpp)
target_compile_features(fuzzy_lab PRIVATE cxx_std_20)
target_include_directories(fuzzy_lab PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../../../../../core/include
)
target_compile_options(fuzzy_lab PRIVATE -Wall -Wextra -Werror=return-type)

find_library(android-lib android REQUIRED)
find_library(log-lib log REQUIRED)
find_library(vulkan-lib vulkan REQUIRED)
target_link_libraries(fuzzy_lab PRIVATE ${android-lib} ${log-lib} ${vulkan-lib})
