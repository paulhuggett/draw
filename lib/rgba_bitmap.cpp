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

#include "draw/copy_region.hpp"
#include "draw/gray_bitmap.hpp"
#include "draw/mono_bitmap.hpp"
#include "draw/wu_line.hpp"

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

/// Approximates x / 255 rounded to the nearest integer, using the same formula as rgba_premult::composite().
[[nodiscard]] constexpr unsigned div255(unsigned const x) noexcept {
  return (x + 0x80U + (x >> 8U)) >> 8U;
}

/// Mixes two premultiplied colors, returning (foreground × alpha) + (background × (1 - alpha)) where alpha is in the
/// range [0, 0xFF].
[[nodiscard]] constexpr draw::rgba_premult mix(draw::rgba_premult const& foreground,
                                               draw::rgba_premult const& background, unsigned const alpha) noexcept {
  auto const inverse = 0xFFU - alpha;
  auto const channel = [alpha, inverse](std::uint8_t const fg, std::uint8_t const bg) {
    return static_cast<std::uint8_t>(div255((fg * alpha) + (bg * inverse)));
  };
  return {channel(foreground.r, background.r), channel(foreground.g, background.g), channel(foreground.b, background.b),
          channel(foreground.a, background.a)};
}

/// Composites a row of a grayscale coverage bitmap onto a row of RGBA pixels.
///
/// \param src  The source pixels: the opacity of the foreground color over the background color.
/// \param dest  The destination pixels. Must be the same size as src.
/// \param foreground  The color composited where the source is 0xFF.
/// \param background  The color composited where the source is 0x00.
void expand_gray_row(std::span<std::uint8_t const> const src, std::span<draw::rgba_premult> const dest,
                     draw::rgba_premult const& foreground, draw::rgba_premult const& background) noexcept {
  assert(src.size() == dest.size());
  std::ranges::transform(src, dest, dest.begin(),
                         [&foreground, &background](std::uint8_t const alpha, draw::rgba_premult const& d) {
                           // Fully covered and fully uncovered pixels are the common cases (for example, the
                           // interior and surroundings of a glyph) and need no mixing.
                           if (alpha == 0xFFU) {
                             return d.composite(foreground);
                           }
                           if (alpha == 0x00U) {
                             return d.composite(background);
                           }
                           return d.composite(mix(foreground, background, alpha));
                         });
}

}  // end anonymous namespace

namespace draw {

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
