# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(Overglint VERSION 1.1.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_C_STANDARD 99)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_definitions(NOMINMAX _CRT_SECURE_NO_WARNINGS)
endif()

set(root "${CMAKE_CURRENT_SOURCE_DIR}/..")
if(EXISTS "${root}/dpf/dgl/src/pugl-upstream/include/pugl/pugl.h")
    set(dpf_SOURCE_DIR "${root}/dpf")
    add_subdirectory("${dpf_SOURCE_DIR}" dpf)
else()
    include(FetchContent)
    FetchContent_Declare(dpf
        GIT_REPOSITORY https://github.com/DISTRHO/DPF.git
        GIT_TAG 95ca137d46fae634b70e5d6f2c62ace6de6e9323
        GIT_SUBMODULES dgl/src/pugl-upstream
        GIT_CONFIG core.autocrlf=false)
    FetchContent_MakeAvailable(dpf)
endif()
file(WRITE "${CMAKE_BINARY_DIR}/dpf-path.txt" "${dpf_SOURCE_DIR}")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(atlas "${CMAKE_CURRENT_BINARY_DIR}/Atlas.hpp")
set(font "${dpf_SOURCE_DIR}/dgl/src/resources/DejaVuSans.ttf")
add_custom_command(OUTPUT "${atlas}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/atlas.py"
        "${root}/modgui/panel.png" "${font}" "${atlas}"
    DEPENDS atlas.py "${root}/modgui/panel.png" "${font}" VERBATIM)
dpf_add_plugin(Overglint TARGETS vst3 au UI_TYPE opengl NO_SHARED_RESOURCES
    FILES_DSP OverglintPlugin.cpp core.c
    FILES_UI OverglintUI.cpp "${atlas}")
target_include_directories(Overglint PUBLIC "." "${root}/include")
target_include_directories(Overglint-ui PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
if(MINGW)
    target_link_options(Overglint-vst3 PRIVATE -static)
endif()
