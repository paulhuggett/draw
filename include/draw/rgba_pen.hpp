//===- include/draw/rgba_pen.hpp --------------------------*- mode: C++ -*-===//
//*            _                               *
//*  _ __ __ _| |__   __ _   _ __   ___ _ __   *
//* | '__/ _` | '_ \ / _` | | '_ \ / _ \ '_ \  *
//* | | | (_| | |_) | (_| | | |_) |  __/ | | | *
//* |_|  \__, |_.__/ \__,_| | .__/ \___|_| |_| *
//*      |___/              |_|                *
//===----------------------------------------------------------------------===//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
// Permission is hereby granted, free of charge, to any person obtaining
// a copy of this software and associated documentation files (the
// “Software”), to deal in the Software without restriction, including
// without limitation the rights to use, copy, modify, merge, publish,
// distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to
// the following conditions:
//
// The above copyright notice and this permission notice shall be
// included in all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
// MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
// NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
// LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
// OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
// WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//===----------------------------------------------------------------------===//
/// \file rgba_pen.hpp
/// \brief Pens that draw with RGBA colors.
//===----------------------------------------------------------------------===//
#ifndef DRAW_RGBA_PEN_HPP
#define DRAW_RGBA_PEN_HPP

#include "draw/basic_bitmap.hpp"
#include "draw/types.hpp"

namespace draw {

template <>
struct basic_pen<rgba> {
  pattern pat = black;
  rgba foreground{.r = 0xFF, .g = 0xFF, .b = 0xFF, .a = 0xFF};
  rgba background{.r = 0x00, .g = 0x00, .b = 0x00, .a = 0xFF};
};

using rgba_pen = basic_pen<rgba>;

template <>
struct basic_pen<rgba_premult> {
  constexpr basic_pen() noexcept = delete;
  constexpr basic_pen(basic_pen const&) noexcept = default;
  explicit constexpr basic_pen(basic_pen<rgba> const& other) noexcept
      : pat{other.pat}, foreground{other.foreground}, background{other.background} {}

  pattern pat = black;
  rgba_premult foreground{0xFF, 0xFF, 0xFF, 0xFF};
  rgba_premult background{0x00, 0x00, 0x00, 0xFF};
};

using rgba_premult_pen = basic_pen<rgba_premult>;

}  // end namespace draw

#endif  // DRAW_RGBA_PEN_HPP
