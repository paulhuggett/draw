//===- lib/rgba_bitmap.cpp ------------------------------------------------===//
//*  _     _ _                        _________   *
//* | |__ (_) |_ _ __ ___   __ _ _ __|___ /___ \  *
//* | '_ \| | __| '_ ` _ \ / _` | '_ \ |_ \ __) | *
//* | |_) | | |_| | | | | | (_| | |_) |__) / __/  *
//* |_.__/|_|\__|_| |_| |_|\__,_| .__/____/_____| *
//*                             |_|               *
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

#include "draw/rgba_bitmap.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <utility>

#include "composite_rows.hpp"
#include "draw/copy_region.hpp"
#include "draw/gray_bitmap.hpp"
#include "draw/mono_bitmap.hpp"
#include "draw/rgba_pen.hpp"
#include "draw/types.hpp"
#include "draw/wu_line.hpp"

namespace draw {

using details::composite_pattern_row;
using details::composite_row;
using details::expand_gray_row;
using details::expand_mono_row;
using details::is_set;
using details::pattern_colors;

void basic_bitmap<rgba>::copy(basic_bitmap<bool> const& source, point const dest_pos, rgba const& foreground,
                              rgba const& background) noexcept {
  auto const region = details::clip(dest_pos, source.width(), source.height(), width_, height_);
  if (!region) {
    return;  // No part of the source is visible.
  }
  auto const fg = rgba_premult{foreground};
  auto const bg = rgba_premult{background};
  auto const src_store = source.store();
  auto const src_stride = std::size_t{source.stride()};
  for (auto row = 0U; row < region->height; ++row) {
    auto const src_row = src_store.subspan((std::size_t{region->src_y} + row) * src_stride, src_stride);
    auto const dest = store_.subspan(((std::size_t{region->dest_y} + row) * stride_) + region->dest_x, region->width);
    expand_mono_row(src_row, region->src_x, dest, fg, bg);
  }
  this->mark_dirty(region->dest_rect());
}

void basic_bitmap<rgba>::copy(basic_bitmap<std::uint8_t> const& source, point const dest_pos, rgba const& foreground,
                              rgba const& background) noexcept {
  auto const region = details::clip(dest_pos, source.width(), source.height(), width_, height_);
  if (!region) {
    return;  // No part of the source is visible.
  }
  auto const fg = rgba_premult{foreground};
  auto const bg = rgba_premult{background};
  auto const src_store = source.store();
  auto const src_stride = std::size_t{source.stride()};
  for (auto row = 0U; row < region->height; ++row) {
    auto const src =
        src_store.subspan(((std::size_t{region->src_y} + row) * src_stride) + region->src_x, region->width);
    auto const dest = store_.subspan(((std::size_t{region->dest_y} + row) * stride_) + region->dest_x, region->width);
    expand_gray_row(src, dest, fg, bg);
  }
  this->mark_dirty(region->dest_rect());
}

void basic_bitmap<rgba>::line_horizontal(unsigned x0, unsigned x1, unsigned const y,
                                         rgba_premult_pen const& pen) noexcept {
  if (x0 > x1) {
    std::swap(x0, x1);  // Ensure that we always go from lower to higher addresses.
  }
  // A gross clipping check.
  if (x0 >= width_ || y >= height_) {
    return;
  }
  // Clamp x1 to the bitmap's right edge.
  x1 = std::min(x1, width_ - 1U);
  this->mark_dirty({.top = static_cast<coordinate>(y),
                    .left = static_cast<coordinate>(x0),
                    .bottom = static_cast<coordinate>(y),
                    .right = static_cast<coordinate>(x1)});

  auto const row = store_.subspan((std::size_t{y} * stride_) + x0, x1 - x0 + 1U);
  // A solid pattern (the common case) composites a single color, which is a simple fill when the color is opaque.
  switch (auto const pattern = pen.pat[y % 8]; pattern) {
  case std::byte{0xFF}: composite_row(row, pen.foreground); break;
  case std::byte{0x00}: composite_row(row, pen.background); break;
  default: composite_pattern_row(row, pattern_colors(pattern, x0, pen.foreground, pen.background)); break;
  }
}

void basic_bitmap<rgba>::line_vertical(unsigned const x, unsigned y0, unsigned y1,
                                       rgba_premult_pen const& pen) noexcept {
  using namespace draw::literals;
  if (x >= width_) {
    return;
  }
  if (y0 > y1) {
    std::swap(y0, y1);
  }
  if (y0 >= height_) {
    return;
  }
  y1 = std::min(y1 + 1U, static_cast<unsigned>(height_));
  assert(y0 < y1);

  auto index = y0 * stride_ + x;
  auto const mask = std::byte{0x80U} >> (x % 8U);
  for (auto y = y0; y < y1; ++y) {
    auto const pattern = pen.pat[y % 8];
    auto const& color = (pattern & mask) != std::byte{0} ? pen.foreground : pen.background;
    assert(index < store_.size() && "index is not within the bitmap");
    store_[index] = store_[index].composite(color);
    index += stride_;
  }

  this->mark_dirty({.top = static_cast<coordinate>(y0),
                    .left = static_cast<coordinate>(x),
                    .bottom = static_cast<coordinate>(y1 - 1U),
                    .right = static_cast<coordinate>(x)});
}

void basic_bitmap<rgba>::line(point p0, point p1, rgba_pen const& pen) noexcept {
  using namespace draw::literals;
  auto const pen_pm = rgba_premult_pen{pen};
  if (p0.y == p1.y) {
    // Skip the line if it lies entirely above, below, or to the left of the bitmap. (Clamping both ends to zero
    // would otherwise turn a line that is wholly off the left edge into a single pixel at x=0.)
    if (p0.y >= 0 && std::cmp_less(p0.y, height_) && std::max(p0.x, p1.x) >= 0) {
      this->line_horizontal(static_cast<std::uint16_t>(std::max(p0.x, coordinate{0})),
                            static_cast<std::uint16_t>(std::max(p1.x, coordinate{0})), static_cast<std::uint16_t>(p0.y),
                            pen_pm);
    }
    return;
  }
  if (p0.x == p1.x) {
    if (p0.x >= 0 && std::cmp_less(p0.x, width_) && std::max(p0.y, p1.y) >= 0) {
      this->line_vertical(static_cast<unsigned>(p0.x), static_cast<unsigned>(std::max(p0.y, coordinate{0})),
                          static_cast<unsigned>(std::max(p1.y, coordinate{0})), pen_pm);
    }
    return;
  }

  // An anti-aliased line: each pixel touched by the line is composited with the pen color's alpha scaled by the
  // pixel's coverage.
  auto const modified = details::wu_line(p0, p1, width_, height_,
                                         [this, &pen](unsigned const x, unsigned const y, details::coverage const cov) {
                                           auto color = is_set(pen.pat[y % 8U], x) ? pen.foreground : pen.background;
                                           color.a = cov.scale(color.a);
                                           if (color.a == 0U) {
                                             return false;
                                           }
                                           auto const index = (y * stride_) + x;
                                           assert(index < store_.size() && "index is not within the bitmap");
                                           store_[index] = store_[index].composite(rgba_premult{color});
                                           return true;
                                         });
  if (modified) {
    this->mark_dirty(*modified);
  }
}

}  // end namespace draw
