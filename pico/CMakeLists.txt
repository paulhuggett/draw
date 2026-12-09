#===- pico/CMakeLists.txt -------------------------------------------------===//
#*   ____ __  __       _        _     _     _        *
#*  / ___|  \/  | __ _| | _____| |   (_)___| |_ ___  *
#* | |   | |\/| |/ _` | |/ / _ \ |   | / __| __/ __| *
#* | |___| |  | | (_| |   <  __/ |___| \__ \ |_\__ \ *
#*  \____|_|  |_|\__,_|_|\_\___|_____|_|___/\__|___/ *
#*                                                   *
#===-----------------------------------------------------------------------===//
# SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
# SPDX-License-Identifier: MIT
#
# Permission is hereby granted, free of charge, to any person obtaining
# a copy of this software and associated documentation files (the
# “Software”), to deal in the Software without restriction, including
# without limitation the rights to use, copy, modify, merge, publish,
# distribute, sublicense, and/or sell copies of the Software, and to
# permit persons to whom the Software is furnished to do so, subject to
# the following conditions:
#
# The above copyright notice and this permission notice shall be
# included in all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND,
# EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
# MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
# NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
# LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
# OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
# WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
#===-----------------------------------------------------------------------===//
cmake_minimum_required(VERSION 3.20)

# Builds the draw library together with an ST7789 display driver and demo for the
# Raspberry Pi Pico 2 (RP2350).
#
#   cmake -S pico -B build_pico -G Ninja -D PICO_SDK_PATH=/path/to/pico-sdk
#   cmake --build build_pico

set(PICO_BOARD pico2 CACHE STRING "Board type")

# Pull in the Raspberry Pi Pico SDK (must be before project).
include(pico_sdk_import.cmake)

project(draw_pico C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED Yes)

pico_sdk_init()

# The draw library itself.
set(DRAW_UNIT_TESTS No CACHE BOOL "Add unit tests?" FORCE)
set(DRAW_HOSTED No CACHE BOOL "Is this a hosted environment?" FORCE)
set(ICUBABY_UNIT_TESTS No CACHE BOOL "Disable icubaby unit tests" FORCE)
# The demo draws its text in a TrueType font.
set(DRAW_FREETYPE Yes CACHE BOOL "Render glyphs from embedded TrueType fonts using FreeType?" FORCE)
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/.." draw)
if (NOT PICO_CXX_ENABLE_EXCEPTIONS)
  # Like the rest of the program, compile the library without C++ exceptions. Otherwise, its noexcept functions which
  # call C code (such as FreeType) pull in the exception-handling runtime.
  target_compile_options(draw PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>)
endif()

# The display driver. Like the Pico SDK's own libraries, this is an INTERFACE library: its
# sources are compiled as part of the executable that links to it.
add_library(draw-st7789 INTERFACE)
target_sources(draw-st7789 INTERFACE
  "${CMAKE_CURRENT_SOURCE_DIR}/st7789.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/st7789.hpp"
)
target_include_directories(draw-st7789 INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(draw-st7789 INTERFACE draw hardware_dma hardware_gpio hardware_spi pico_time)
set_source_files_properties(st7789.cpp main.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-pedantic")

# A demo program.
add_executable(draw-st7789-demo main.cpp)
target_link_libraries(draw-st7789-demo PRIVATE draw-st7789 pico_stdlib)
pico_set_program_name(draw-st7789-demo "draw ST7789 demo")
pico_enable_stdio_usb(draw-st7789-demo 1)
pico_enable_stdio_uart(draw-st7789-demo 0)
pico_add_extra_outputs(draw-st7789-demo)

# A program to check the display wiring and SPI link.
add_executable(draw-st7789-test test.cpp)
target_link_libraries(draw-st7789-test PRIVATE draw-st7789 pico_stdlib)
set_source_files_properties(test.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-pedantic")
pico_set_program_name(draw-st7789-test "draw ST7789 test")
pico_enable_stdio_usb(draw-st7789-test 1)
pico_enable_stdio_uart(draw-st7789-test 0)
pico_add_extra_outputs(draw-st7789-test)
