
cmake_minimum_required(VERSION 3.20)

project(EternalFireFix LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(EternalFireFix SHARED
    ${PLUGIN_SOURCES}
    ${SDK_SOURCES}
)

target_compile_definitions(EternalFireFix PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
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

set_target_properties(EternalFireFix PROPERTIES
    PREFIX ""
    SUFFIX ".dll"
)

target_include_directories(EternalFireFix PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ControlPluginSDK/src"
)

file(GLOB_RECURSE PLUGIN_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

file(GLOB_RECURSE SDK_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/external/ControlPluginSDK/src/SDK/*.cpp"
)

target_sources(EternalFireFix PRIVATE
    ${SDK_SOURCES}
)
