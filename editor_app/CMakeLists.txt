# MetroLayoutEditor — Native 60 FPS Xbox 360 editor built with open-source xenosworks/xsdk.
# Configure with:
#   cmake -S editor_app -B build/editor -G Ninja -DCMAKE_TOOLCHAIN_FILE=<xsdk>/cmake/xsdk.cmake
cmake_minimum_required(VERSION 3.25)
project(MetroLayoutEditor C CXX)

add_executable(MetroLayoutEditor
    src/main.cpp
    src/gfx.cpp
    src/layout_model.cpp
)

set_target_properties(MetroLayoutEditor PROPERTIES
    C_STANDARD 17
    C_EXTENSIONS ON
    CXX_STANDARD 17
    CXX_EXTENSIONS ON
)

target_compile_options(MetroLayoutEditor PRIVATE
    -O2
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-unused-function
)

target_include_directories(MetroLayoutEditor PRIVATE src)

xsdk_add_shaders(MetroLayoutEditor src/ui.vert src/ui.frag)
xsdk_add_xex(MetroLayoutEditor TITLE_ID 0x4D333630 NAME "Metro360 Layout Editor" VERSION 1.0.0.0)
