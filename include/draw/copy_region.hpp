//===- include/draw/copy_region.hpp -----------------------*- mode: C++ -*-===//
//*                                         _              *
//*   ___ ___  _ __  _   _   _ __ ___  __ _(_) ___  _ __   *
//*  / __/ _ \| '_ \| | | | | '__/ _ \/ _` | |/ _ \| '_ \  *
//* | (_| (_) | |_) | |_| | | | |  __/ (_| | | (_) | | | | *
//*  \___\___/| .__/ \__, | |_|  \___|\__, |_|\___/|_| |_| *
//*           |_|    |___/            |___/                *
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
/// \file copy_region.hpp
/// \brief Clipping of a source bitmap that is to be copied into a destination bitmap.
//===----------------------------------------------------------------------===//
#ifndef DRAW_COPY_REGION_HPP
#define DRAW_COPY_REGION_HPP

#include <algorithm>
#include <optional>

#include "draw/types.hpp"

namespace draw::details {

/// The portion of a source bitmap that is visible once it is placed in a destination bitmap.
struct copy_region {
  unsigned src_x;
  unsigned src_y;
  unsigned dest_x;
  unsigned dest_y;
  unsigned width;
  unsigned height;

  /// Returns the area of the destination bitmap covered by the region.
  [[nodiscard]] constexpr rect dest_rect() const noexcept {
    return {
        .top = static_cast<coordinate>(dest_y),
        .left = static_cast<coordinate>(dest_x),
        .bottom = static_cast<coordinate>(dest_y + height - 1U),
        .right = static_cast<coordinate>(dest_x + width - 1U),
    };
  }
};

/// Clips a source bitmap of size (src_width × src_height) placed at dest_pos to the bounds of a destination bitmap of
/// size (dest_width × dest_height).
///
/// \returns The visible region or std::nullopt if no part of the source is visible.
[[nodiscard]] constexpr std::optional<copy_region> clip(point const dest_pos, int const src_width, int const src_height,
                                                        int const dest_width, int const dest_height) noexcept {
  auto const src_x = std::max(0, -int{dest_pos.x});
  auto const src_y = std::max(0, -int{dest_pos.y});
  auto const dest_x = std::max(0, int{dest_pos.x});
  auto const dest_y = std::max(0, int{dest_pos.y});
  auto const width = std::min(src_width - src_x, dest_width - dest_x);
  auto const height = std::min(src_height - src_y, dest_height - dest_y);
  if (width <= 0 || height <= 0) {
    return std::nullopt;
  }
  return copy_region{
      .src_x = static_cast<unsigned>(src_x),
      .src_y = static_cast<unsigned>(src_y),
      .dest_x = static_cast<unsigned>(dest_x),
      .dest_y = static_cast<unsigned>(dest_y),
      .width = static_cast<unsigned>(width),
      .height = static_cast<unsigned>(height),
  };
}

}  // end namespace draw::details

#endif  // DRAW_COPY_REGION_HPP
