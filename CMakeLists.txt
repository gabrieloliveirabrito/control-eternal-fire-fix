
cmake_minimum_required(VERSION 3.20)

project(EternalFireFix LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(MODULE_NAME "Eternal Fire Fix")

set(CONTROL_PLUGIN_SDK_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ControlPluginSDK"
)

add_subdirectory(
    "${CONTROL_PLUGIN_SDK_DIR}"
    "${CMAKE_CURRENT_BINARY_DIR}/ControlPluginSDK"
)

file(GLOB_RECURSE PLUGIN_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_library(EternalFireFix SHARED
    ${PLUGIN_SOURCES}
)

target_include_directories(EternalFireFix PRIVATE
    "${CONTROL_PLUGIN_SDK_DIR}/src"
)

target_compile_definitions(EternalFireFix PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    "ORIGINAL_MODULE_NAME=\"${MODULE_NAME}\""
)

target_compile_options(EternalFireFix PRIVATE
    -O2
    -Wall
    -Wextra
)

target_link_options(EternalFireFix PRIVATE
    -static
    -static-libgcc
    -static-libstdc++
)

target_link_libraries(EternalFireFix PRIVATE
    ControlPluginSDK
)

set_target_properties(EternalFireFix PROPERTIES
    PREFIX ""
    SUFFIX ".dll"
)
