#===- lib/CMakeLists.txt --------------------------------------------------===//
#*   ____ __  __       _        _     _     _        *
#*  / ___|  \/  | __ _| | _____| |   (_)___| |_ ___  *
#* | |   | |\/| |/ _` | |/ / _ \ |   | / __| __/ __| *
#* | |___| |  | | (_| |   <  __/ |___| \__ \ |_\__ \ *
#*  \____|_|  |_|\__,_|_|\_\___|_____|_|___/\__|___/ *
#*                                                   *
#===----------------------------------------------------------------------===//
# SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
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
#
#===----------------------------------------------------------------------===//
include(setup_target)

add_subdirectory(font)

add_library(draw STATIC )
target_sources(draw PRIVATE
  "${DRAW_PROJECT_ROOT}/include/draw/basic_bitmap.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/copy_region.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/gray_bitmap.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/mono_bitmap.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/rgb565_bitmap.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/rgba_bitmap.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/rgba_pen.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/font.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/glyph_cache.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/glyph_font.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/iumap.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/plru_cache.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/text.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/tracer.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/types.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/uinteger.hpp"
  "${DRAW_PROJECT_ROOT}/include/draw/wu_line.hpp"

  basic_bitmap.cpp
  gray_bitmap.cpp
  mono_bitmap.cpp
  rgb565_bitmap.cpp
  rgba_bitmap.cpp
  composite_rows.hpp
  font.cpp
)
target_include_directories(draw
  INTERFACE "${DRAW_PROJECT_ROOT}/include"
  PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}"
  INTERFACE "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(draw PUBLIC draw-font)
target_link_libraries(draw PUBLIC icubaby)
if (DRAW_FREETYPE)
  target_sources(draw PRIVATE
    "${DRAW_PROJECT_ROOT}/include/draw/ft_font.hpp"
    ft_font.cpp
  )
  target_compile_definitions(draw PUBLIC DRAW_FREETYPE=1)
  target_link_libraries(draw PRIVATE freetype)
  target_link_libraries(draw PUBLIC draw-ft-fonts)
endif()
setup_target(draw)
