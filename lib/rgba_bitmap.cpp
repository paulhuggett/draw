//===- include/draw/bitmap32.hpp --------------------------*- mode: C++ -*-===//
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
#include <ranges>
#include <span>
#include <utility>

#include "draw/mono_bitmap.hpp"

namespace {

/// Returns true if pixel x of a pattern row (or monochrome bitmap row) is set. The most significant bit of a byte is
/// its leftmost pixel.
[[nodiscard]] constexpr bool is_set(std::byte const bits, unsigned const x) noexcept {
  return (bits & (std::byte{0x80U} >> (x % 8U))) != std::byte{0};
}

/// Composites a row of a monochrome bitmap onto a row of RGBA pixels.
///
/// \param src_row  The source row.
/// \param src_x  The x ordinate of the first source pixel to be converted.
/// \param dest  The destination pixels. One source pixel is converted for each element of dest.
/// \param foreground  The color composited for set source pixels.
/// \param background  The color composited for clear source pixels.
void expand_mono_row(std::span<std::byte const> const src_row, unsigned src_x, std::span<draw::rgba_premult> const dest,
                     draw::rgba_premult const& foreground, draw::rgba_premult const& background) noexcept {
  auto const put = [&](std::size_t const index, bool const on) {
    dest[index] = dest[index].composite(on ? foreground : background);
  };
  auto const fill = [](std::span<draw::rgba_premult> const out, draw::rgba_premult const& color) {
    std::ranges::transform(out, out.begin(), [&color](draw::rgba_premult const& in) { return in.composite(color); });
  };

  auto const size = dest.size();
  auto index = std::size_t{0};
  // Individual pixels until we reach a byte boundary in the source.
  for (; index < size && src_x % 8U != 0U; ++index, ++src_x) {
    put(index, is_set(src_row[src_x / 8U], src_x));
  }
  // Now eight pixels at a time. Bytes that are all clear or all set are common (especially when rendering glyphs)
  // and are handled with a simple fill.
  for (; index + 8U <= size; index += 8U, src_x += 8U) {
    auto const bits = src_row[src_x / 8U];
    if (bits == std::byte{0xFF}) {
      fill(dest.subspan(index, 8U), foreground);
    } else if (bits == std::byte{0x00}) {
      fill(dest.subspan(index, 8U), background);
    } else {
      for (auto bit = 0U; bit < 8U; ++bit) {
        put(index + bit, is_set(bits, bit));
      }
    }
  }
  // The trailing pixels.
  for (; index < size; ++index, ++src_x) {
    put(index, is_set(src_row[src_x / 8U], src_x));
  }
}

}  // end anonymous namespace

namespace draw {

void basic_bitmap<rgba>::copy(basic_bitmap<bool> const& source, point const dest_pos, rgba const& foreground,
                              rgba const& background) noexcept {
  // Clip the source to the bounds of this bitmap.
  auto const src_x = std::max(0, -int{dest_pos.x});
  auto const src_y = std::max(0, -int{dest_pos.y});
  auto const dest_x = std::max(0, int{dest_pos.x});
  auto const dest_y = std::max(0, int{dest_pos.y});
  auto const w = std::min(int{source.width()} - src_x, int{width_} - dest_x);
  auto const h = std::min(int{source.height()} - src_y, int{height_} - dest_y);
  if (w <= 0 || h <= 0) {
    return;  // No part of the source is visible.
  }

  auto const fg = rgba_premult{foreground};
  auto const bg = rgba_premult{background};
  auto const src_store = source.store();
  auto const src_stride = std::size_t{source.stride()};
  for (auto row = 0; row < h; ++row) {
    auto const src_row = src_store.subspan(static_cast<std::size_t>(src_y + row) * src_stride, src_stride);
    auto const dest =
        store_.subspan((static_cast<std::size_t>(dest_y + row) * stride_) + static_cast<std::size_t>(dest_x),
                       static_cast<std::size_t>(w));
    expand_mono_row(src_row, static_cast<unsigned>(src_x), dest, fg, bg);
  }

  this->mark_dirty({.top = static_cast<coordinate>(dest_y),
                    .left = static_cast<coordinate>(dest_x),
                    .bottom = static_cast<coordinate>(dest_y + h - 1),
                    .right = static_cast<coordinate>(dest_x + w - 1)});
}

void basic_bitmap<rgba>::line_horizontal(unsigned x0, unsigned x1, unsigned const y,
                                         rgba_premult_pen const& pen) noexcept {
  using namespace draw::literals;
  if (x0 > x1) {
    std::swap(x0, x1);  // Ensure that we always go from lower to higher addresses.
  }
  // A gross clipping check.
  if (x0 >= width_ || y >= height_) {
    return;
  }
  // Clamp x1 to the bitmap's right edge.
  x1 = std::min(x1, width_ - 1U);
  auto it = store_.begin();
  std::advance(it, (y * stride_) + x0);
  assert(it < store_.end() && "iterator is not within the bitmap");

  this->mark_dirty({.top = static_cast<coordinate>(y),
                    .left = static_cast<coordinate>(x0),
                    .bottom = static_cast<coordinate>(y),
                    .right = static_cast<coordinate>(x1)});

  auto const pattern = pen.pat[y % 8];
  for (auto x = x0; x <= x1; ++x, ++it) {
    assert(it < store_.end() && "iterator is not within the bitmap");
    auto const mask = std::byte{0x80U} >> (x % 8U);
    auto const& color = (pattern & mask) != std::byte{0} ? pen.foreground : pen.background;
    *it = it->composite(color);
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
    if (p0.y >= 0 && p0.y < height_ && std::max(p0.x, p1.x) >= 0) {
      this->line_horizontal(static_cast<std::uint16_t>(std::max(p0.x, coordinate{0})),
                            static_cast<std::uint16_t>(std::max(p1.x, coordinate{0})), static_cast<std::uint16_t>(p0.y),
                            pen_pm);
    }
    return;
  }
  if (p0.x == p1.x) {
    if (p0.x >= 0 && p0.x < width_ && std::max(p0.y, p1.y) >= 0) {
      this->line_vertical(static_cast<unsigned>(p0.x), static_cast<unsigned>(std::max(p0.y, coordinate{0})),
                          static_cast<unsigned>(std::max(p1.y, coordinate{0})), pen_pm);
    }
    return;
  }

  // An anti-aliased line using Xiaolin Wu's algorithm.
  //
  // We step one pixel at a time along the "major" axis (x for a shallow line, y for a steep one). At each step the
  // ideal line crosses the "minor" axis somewhere between two pixels; each of those pixels is drawn with an alpha
  // proportional to its share of the coverage.
  //
  // The crossing point is computed directly for each step as an exact fraction, whole + rem/den, rather than by
  // repeatedly adding a floating-point gradient. 'whole' selects the first of the two pixels and rem/den is the
  // coverage of the second (the first receives the remainder), from which each pixel's alpha is derived. Because
  // the arithmetic is exact there's no accumulated error, the end points are always hit precisely, and the result
  // is identical on every platform.
  bool const steep = std::abs(p1.y - p0.y) > std::abs(p1.x - p0.x);
  // (major, minor) coordinates of the two end points.
  std::int32_t maj0 = steep ? p0.y : p0.x;
  std::int32_t min0 = steep ? p0.x : p0.y;
  std::int32_t maj1 = steep ? p1.y : p1.x;
  std::int32_t min1 = steep ? p1.x : p1.y;
  if (maj0 > maj1) {
    std::swap(maj0, maj1);
    std::swap(min0, min1);
  }
  // The horizontal and vertical cases were handled above, so the line has extent along the major axis.
  assert(maj1 > maj0);
  std::int64_t const den = maj1 - maj0;
  std::int64_t const dminor = min1 - min0;  // Signed: the line may ascend or descend along the minor axis.

  auto const major_limit = static_cast<std::int32_t>(steep ? height_ : width_);
  auto const minor_limit = static_cast<std::int32_t>(steep ? width_ : height_);

  // Clip along the major axis: only the steps that lie within the bitmap are visited. The position along the
  // minor axis is computed from the original end points, so clipping doesn't change the slope of the line.
  auto const first = std::max(maj0, std::int32_t{0});
  auto const last = std::min(maj1, major_limit - 1);

  std::optional<rect> modified;
  // Composites a pixel whose (major, minor) position is given with 'weight'/'den' of the pen color's alpha.
  auto const plot = [&](std::int32_t const major, std::int32_t const minor, std::int64_t const weight) {
    if (minor < 0 || minor >= minor_limit) {
      return;  // Clip along the minor axis.
    }
    auto const x = static_cast<unsigned>(steep ? minor : major);
    auto const y = static_cast<unsigned>(steep ? major : minor);
    auto const mask = std::byte{1} << (x % 8U);
    auto color = (pen.pat[y % 8U] & mask) != std::byte{0} ? pen.foreground : pen.background;
    color.a = static_cast<std::uint8_t>(((color.a * weight) + (den / 2)) / den);
    if (color.a == 0U) {
      return;
    }
    auto const index = (y * stride_) + x;
    assert(index < store_.size() && "index is not within the bitmap");
    store_[index] = store_[index].composite(rgba_premult{color});

    auto const p = point{.x = static_cast<coordinate>(x), .y = static_cast<coordinate>(y)};
    auto const pr = rect{.top = p.y, .left = p.x, .bottom = p.y, .right = p.x};
    modified = modified ? modified->union_rect(pr) : pr;
  };

  for (auto major = first; major <= last; ++major) {
    // The ideal line crosses this major-axis step at minor = min0 + dminor * (major - maj0) / den. Split that into
    // a whole part (rounded toward negative infinity) and a remainder in [0, den).
    auto const num = dminor * (major - maj0);
    auto whole = num / den;
    auto rem = num % den;
    if (rem < 0) {
      rem += den;
      --whole;
    }
    auto const minor = static_cast<std::int32_t>(min0 + whole);
    plot(major, minor, den - rem);
    plot(major, minor + 1, rem);
  }

  if (modified) {
    this->mark_dirty(*modified);
  }
}

}  // end namespace draw
