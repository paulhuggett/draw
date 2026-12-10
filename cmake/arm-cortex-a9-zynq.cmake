#===- cmake/arm-cortex-a9-zynq.cmake --------------------------------------===//
#*         ___                           *
#*   __ _ / _ \   _____   _ _ __   __ _  *
#*  / _` | (_) | |_  / | | | '_ \ / _` | *
#* | (_| |\__, |  / /| |_| | | | | (_| | *
#*  \__,_|  /_/  /___|\__, |_| |_|\__, | *
#*                    |___/          |_| *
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
# A toolchain file for bare-metal programs on a Cortex-A9 with VFPv3 and NEON,
# run on QEMU's Zynq-7000 machine (xilinx-zynq-a9). It uses the Arm GNU
# Toolchain (arm-none-eabi) and newlib's semihosting library, so a program's
# arguments, output, and exit status pass through QEMU and CTest works as it
# does on the host.
#
# Configure with:
#
#   cmake -B build_zynq -G Ninja -D CMAKE_TOOLCHAIN_FILE=cmake/arm-cortex-a9-zynq.cmake
#
# Then build and run the tests with:
#
#   cmake --build build_zynq && ctest --test-dir build_zynq
#===----------------------------------------------------------------------===//
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_CXX_COMPILER arm-none-eabi-g++)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)

# -Wno-psabi silences GCC's notes that the ABI for passing some types changed
# in GCC 7.1: they matter only when linking with code built by an older GCC.
set(draw_zynq_flags "-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -Wno-psabi")
set(CMAKE_C_FLAGS_INIT "${draw_zynq_flags}")
set(CMAKE_CXX_FLAGS_INIT "${draw_zynq_flags}")
set(CMAKE_ASM_FLAGS_INIT "${draw_zynq_flags}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "--specs=rdimon.specs")

# The compiler checks can't run programs before the start-up code exists.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Configure the project for a bare-metal target and link its executables with
# the start-up code.
set(CMAKE_PROJECT_draw_INCLUDE "${CMAKE_CURRENT_LIST_DIR}/zynq/project.cmake")

# CTest, and the test discovery that gtest_discover_tests() runs at build time,
# run target executables through this command.
set(CMAKE_CROSSCOMPILING_EMULATOR "${CMAKE_CURRENT_LIST_DIR}/zynq/qemu-zynq.sh")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
