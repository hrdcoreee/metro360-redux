# metro360-redux — DashLaunch system DLL plugin built with open-source xenosworks/xsdk.
# Configure with:
#   cmake -S plugin -B build/plugin -G Ninja -DCMAKE_TOOLCHAIN_FILE=<xsdk>/cmake/xsdk.cmake
cmake_minimum_required(VERSION 3.25)
project(metro360-redux C CXX)

add_library(metro360-redux OBJECT
    src/plugin_crt.c
    src/main.cpp
    src/net_sync.cpp
)

set_target_properties(metro360-redux PROPERTIES
    C_STANDARD 17
    C_EXTENSIONS ON
    CXX_STANDARD 17
    CXX_EXTENSIONS ON
)

target_compile_options(metro360-redux PRIVATE
    -O2
    -Wall
    -Wextra
    -Wno-unused-parameter
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit>
)

target_include_directories(metro360-redux PRIVATE src)

# 0x91440000 sits inside 0x91429000-0x91680000 (verified free on retail kernel 17559).
xsdk_add_plugin(metro360-redux BASE 0x91440000)
