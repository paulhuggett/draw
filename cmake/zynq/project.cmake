#===- cmake/zynq/project.cmake --------------------------------------------===//
#*                  _           _    *
#*  _ __  _ __ ___ (_) ___  ___| |_  *
#* | '_ \| '__/ _ \| |/ _ \/ __| __| *
#* | |_) | | | (_) | |  __/ (__| |_  *
#* | .__/|_|  \___// |\___|\___|\__| *
#* |_|           |__/                *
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
#
# Included by the arm-cortex-a9-zynq.cmake toolchain file once the draw
# project has been declared. It configures the project's dependencies for a
# bare-metal target and links every executable in the project with the
# start-up code that must run before newlib's _start.
#===----------------------------------------------------------------------===//

# There are no threads, no file system, and no POSIX regular expressions.
# Without a file system, the test discovery done by gtest_discover_tests()
# logs an error that its JSON output isn't available. It is harmless: CMake
# falls back to reading the list of tests from the program's output.
set(gtest_disable_pthreads Yes CACHE BOOL "Disable gtest's use of pthreads")
set(ICUBABY_UNIT_TESTS No CACHE BOOL "Disable icubaby unit tests")
add_compile_definitions(GTEST_HAS_FILE_SYSTEM=0 GTEST_HAS_POSIX_RE=0)
# GoogleTest calls fileno(), which newlib declares only for POSIX code.
add_compile_definitions(_GNU_SOURCE)

enable_language(ASM)

add_library(draw-zynq-startup OBJECT "${CMAKE_CURRENT_LIST_DIR}/startup.S")

# Adds the start-up code to the executables defined in a directory and its
# subdirectories.
function(draw_zynq_link_startup directory)
  get_property(targets DIRECTORY "${directory}" PROPERTY BUILDSYSTEM_TARGETS)
  foreach(target IN LISTS targets)
    get_target_property(type ${target} TYPE)
    if(type STREQUAL "EXECUTABLE")
      target_link_libraries(${target} PRIVATE draw-zynq-startup)
      target_link_options(${target} PRIVATE LINKER:--entry=draw_zynq_reset)
    endif()
  endforeach()
  get_property(subdirectories DIRECTORY "${directory}" PROPERTY SUBDIRECTORIES)
  foreach(subdirectory IN LISTS subdirectories)
    draw_zynq_link_startup("${subdirectory}")
  endforeach()
endfunction()

# Executables are defined later, so wait until the whole project has been read.
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}"
  CALL draw_zynq_link_startup "${CMAKE_SOURCE_DIR}")
