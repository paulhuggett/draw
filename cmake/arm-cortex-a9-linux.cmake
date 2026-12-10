#===- cmake/arm-cortex-a9-linux.cmake -------------------------------------===//
#*   ____ __  __       _        _     _     _        *
#*  / ___|  \/  | __ _| | _____| |   (_)___| |_ ___  *
#* | |   | |\/| |/ _` | |/ / _ \ |   | / __| __/ __| *
#* | |___| |  | | (_| |   <  __/ |___| \__ \ |_\__ \ *
#*  \____|_|  |_|\__,_|_|\_\___|_____|_|___/\__|___/ *
#*                                                   *
#===----------------------------------------------------------------------===//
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
#===----------------------------------------------------------------------===//
#
# A toolchain file for 32-bit ARM Linux on a Cortex-A9 (as in the Zynq-7000
# series), with hard-float VFPv3 and NEON. Programs are run with QEMU's
# user-mode emulator, so CTest and gtest_discover_tests() work as they do on
# the host.
#
# On Debian or Ubuntu, install the g++-arm-linux-gnueabihf and qemu-user
# packages, then configure with:
#
#   cmake -B build_a9 -D CMAKE_TOOLCHAIN_FILE=cmake/arm-cortex-a9-linux.cmake

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(DRAW_ARM_TRIPLE arm-linux-gnueabihf)
# The directory holding the target's C library and headers.
set(DRAW_ARM_SYSROOT "/usr/${DRAW_ARM_TRIPLE}")

set(CMAKE_C_COMPILER "${DRAW_ARM_TRIPLE}-gcc")
set(CMAKE_CXX_COMPILER "${DRAW_ARM_TRIPLE}-g++")

# -Wno-psabi silences GCC's notes that the ABI for passing some types changed
# in GCC 7.1: they matter only when linking with code built by an older GCC.
set(draw_a9_flags "-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -Wno-psabi")
set(CMAKE_C_FLAGS_INIT "${draw_a9_flags}")
set(CMAKE_CXX_FLAGS_INIT "${draw_a9_flags}")

# CTest, and the test discovery that gtest_discover_tests() runs at build time,
# run target executables through this command.
set(CMAKE_CROSSCOMPILING_EMULATOR qemu-arm -cpu cortex-a9 -L "${DRAW_ARM_SYSROOT}")

# Look for libraries and headers only in the target's directories, and for
# programs only on the host.
set(CMAKE_FIND_ROOT_PATH "${DRAW_ARM_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
