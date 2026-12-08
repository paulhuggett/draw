//===- lib/gray_bitmap.cpp ------------------------------------------------===//
//*                          _     _ _                          *
//*   __ _ _ __ __ _ _   _  | |__ (_) |_ _ __ ___   __ _ _ __   *
//*  / _` | '__/ _` | | | | | '_ \| | __| '_ ` _ \ / _` | '_ \  *
//* | (_| | | | (_| | |_| | | |_) | | |_| | | | | | (_| | |_) | *
//*  \__, |_|  \__,_|\__, | |_.__/|_|\__|_| |_| |_|\__,_| .__/  *
//*  |___/           |___/                              |_|     *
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
#include "draw/gray_bitmap.hpp"

// Standard library
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <span>
#include <utility>
#include <version>
#if defined(__cpp_lib_print) && __cpp_lib_print >= 202207L
#include <print>
#endif

// Local includes
#include "draw/basic_bitmap.hpp"
#include "draw/mono_bitmap.hpp"
#include "draw/types.hpp"

namespace {

/// The portion of a source bitmap that is visible once it is placed in a destination bitmap.
struct copy_region {
  unsigned src_x;
  unsigned src_y;
  unsigned dest_x;
  unsigned dest_y;
  unsigned width;
  unsigned height;

  /// Returns the area of the destination bitmap covered by the region.
  [[nodiscard]] constexpr draw::rect dest_rect() const noexcept {
    return {.top = static_cast<draw::coordinate>(dest_y),
            .left = static_cast<draw::coordinate>(dest_x),
            .bottom = static_cast<draw::coordinate>(dest_y + height - 1U),
            .right = static_cast<draw::coordinate>(dest_x + width - 1U)};
  }
};

/// Clips a source bitmap of size (src_width × src_height) placed at dest_pos to the bounds of a destination bitmap of
/// size (dest_width × dest_height).
///
/// \returns The visible region or std::nullopt if no part of the source is visible.
[[nodiscard]] constexpr std::optional<copy_region> clip(draw::point const dest_pos, int const src_width,
                                                        int const src_height, int const dest_width,
                                                        int const dest_height) noexcept {
  auto const src_x = std::max(0, -int{dest_pos.x});
  auto const src_y = std::max(0, -int{dest_pos.y});
  auto const dest_x = std::max(0, int{dest_pos.x});
  auto const dest_y = std::max(0, int{dest_pos.y});
  auto const width = std::min(src_width - src_x, dest_width - dest_x);
  auto const height = std::min(src_height - src_y, dest_height - dest_y);
  if (width <= 0 || height <= 0) {
    return std::nullopt;
  }
  return copy_region{.src_x = static_cast<unsigned>(src_x),
                     .src_y = static_cast<unsigned>(src_y),
                     .dest_x = static_cast<unsigned>(dest_x),
                     .dest_y = static_cast<unsigned>(dest_y),
                     .width = static_cast<unsigned>(width),
                     .height = static_cast<unsigned>(height)};
}

/// Returns true if pixel x of a pattern row (or monochrome bitmap row) is set.
[[nodiscard]] constexpr bool is_set(std::byte const bits, unsigned const x) noexcept {
  return (bits & (std::byte{0x80U} >> (x % 8U))) != std::byte{0};
}

/// Returns x / 255, rounded. This is the same approximation as is used by draw::rgba_premult.
[[nodiscard]] constexpr unsigned div255(unsigned const x) noexcept {
  return (x + 0x80U + (x >> 8U)) >> 8U;
}

/// Blends intensity \p color over \p dest with opacity \p alpha (0x00 transparent to 0xFF opaque). The rounding
/// matches draw::rgba_premult::composite() so that a grayscale result is identical to a channel of the equivalent
/// (opaque) RGBA result.
[[nodiscard]] constexpr std::uint8_t blend(std::uint8_t const dest, std::uint8_t const color,
                                           std::uint8_t const alpha) noexcept {
  return static_cast<std::uint8_t>(div255(unsigned{color} * alpha) + div255(unsigned{dest} * (0xFFU - alpha)));
}

/// Expands a row of a pattern into eight intensities. The result is rotated such that element 0 is the intensity for
/// pixel x0; this allows the result to be repeatedly copied to a row starting at x0 without regard to alignment.
[[nodiscard]] constexpr std::array<std::uint8_t, 8> expand_pattern(std::byte const bits, unsigned const x0,
                                                                   std::uint8_t const foreground,
                                                                   std::uint8_t const background) noexcept {
  std::array<std::uint8_t, 8> result{};
  for (auto ctr = 0U; ctr < result.size(); ++ctr) {
    result[ctr] = is_set(bits, x0 + ctr) ? foreground : background;
  }
  return result;
}

/// Converts a row of a monochrome bitmap to grayscale.
///
/// \tparam Transparent  If true, the destination pixels corresponding to clear source pixels are left unchanged.
/// \param src_row  The source row.
/// \param src_x  The x ordinate of the first source pixel to be converted.
/// \param dest  The destination pixels. One source pixel is converted for each element of dest.
/// \param foreground  The intensity used for set source pixels.
/// \param background  The intensity used for clear source pixels. Ignored if Transparent is true.
template <bool Transparent>
void expand_mono_row(std::span<std::byte const> const src_row, unsigned src_x, std::span<std::uint8_t> const dest,
                     std::uint8_t const foreground, std::uint8_t const background) noexcept {
  auto const put = [&](std::size_t const index, bool const on) {
    if constexpr (Transparent) {
      if (on) {
        dest[index] = foreground;
      }
    } else {
      dest[index] = on ? foreground : background;
    }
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
      std::ranges::fill(dest.subspan(index, 8U), foreground);
    } else if (bits == std::byte{0x00}) {
      if constexpr (!Transparent) {
        std::ranges::fill(dest.subspan(index, 8U), background);
      }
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

#if defined(DRAW_HOSTED) && DRAW_HOSTED
void basic_bitmap<std::uint8_t>::dump(std::FILE* const stream) const {
  for (auto y = 0U; y < height_; ++y) {
    auto const* separator = "";
    for (auto const v : store_.subspan(std::size_t{y} * stride_, width_)) {
#if defined(__cpp_lib_print) && __cpp_lib_print >= 202207L
      std::print(stream, "{}{:02X}", separator, v);
#else
      std::fprintf(stream, "%s%02X", separator, static_cast<unsigned>(v));  // NOLINT(*-vararg)
#endif
      separator = " ";
    }
    (void)std::fputc('\n', stream);
  }
}
#endif  // DRAW_HOSTED

void basic_bitmap<std::uint8_t>::copy(basic_bitmap const& source, point const dest_pos,
                                      transfer_mode const mode) noexcept {
  auto const region = clip(dest_pos, source.width_, source.height_, width_, height_);
  if (!region) {
    return;
  }
  auto row_length = std::size_t{region->width};
  auto rows = region->height;
  if (region->width == source.stride_ && region->width == stride_) {
    // Whole rows of both bitmaps are being copied so the source and destination areas are both contiguous. Treat
    // them as a single long row.
    row_length *= rows;
    rows = 1U;
  }

  auto src_index = (std::size_t{region->src_y} * source.stride_) + region->src_x;
  auto dest_index = (std::size_t{region->dest_y} * stride_) + region->dest_x;
  for (; rows > 0U; --rows) {
    auto const src = source.store_.subspan(src_index, row_length);
    auto const dest = store_.subspan(dest_index, row_length);
    using enum transfer_mode;
    switch (mode) {
    case mode_copy: std::ranges::copy(src, dest.begin()); break;
    case mode_or:
      std::ranges::transform(src, dest, dest.begin(), [](std::uint8_t const s, std::uint8_t const d) {
        return static_cast<std::uint8_t>(s | d);
      });
      break;
    default: assert(false && "unknown transfer mode"); break;
    }
    src_index += source.stride_;
    dest_index += stride_;
  }
  this->mark_dirty(region->dest_rect());
}

void basic_bitmap<std::uint8_t>::copy_mono(basic_bitmap<bool> const& source, point const dest_pos,
                                           std::uint8_t const foreground,
                                           std::optional<std::uint8_t> const background) noexcept {
  auto const region = clip(dest_pos, source.width(), source.height(), width_, height_);
  if (!region) {
    return;
  }
  auto const src_store = source.store();
  for (auto row = 0U; row < region->height; ++row) {
    auto const src_row = src_store.subspan(std::size_t{region->src_y + row} * source.stride(), source.stride());
    auto const dest = store_.subspan((std::size_t{region->dest_y + row} * stride_) + region->dest_x, region->width);
    if (background) {
      expand_mono_row<false>(src_row, region->src_x, dest, foreground, *background);
    } else {
      expand_mono_row<true>(src_row, region->src_x, dest, foreground, std::uint8_t{0});
    }
  }
  this->mark_dirty(region->dest_rect());
}

void basic_bitmap<std::uint8_t>::copy(basic_bitmap<bool> const& source, point const dest_pos,
                                      std::uint8_t const foreground, std::uint8_t const background) noexcept {
  this->copy_mono(source, dest_pos, foreground, background);
}

void basic_bitmap<std::uint8_t>::copy(basic_bitmap<bool> const& source, point const dest_pos,
                                      std::uint8_t const foreground) noexcept {
  this->copy_mono(source, dest_pos, foreground, std::nullopt);
}

void basic_bitmap<std::uint8_t>::fill_row(unsigned const x0, unsigned const x1, unsigned const y,
                                          gray_pen const& pen) noexcept {
  assert(x0 <= x1 && x1 < width_ && y < height_);
  auto const row = store_.subspan((std::size_t{y} * stride_) + x0, x1 - x0 + 1U);
  auto const bits = pen.pat[y % 8U];
  if (bits == std::byte{0xFF} || pen.foreground == pen.background) {
    std::ranges::fill(row, pen.foreground);
    return;
  }
  if (bits == std::byte{0x00}) {
    std::ranges::fill(row, pen.background);
    return;
  }
  // A mixture of foreground and background. Expand the pattern into eight pixels that can be copied as a block.
  auto const pixels = expand_pattern(bits, x0, pen.foreground, pen.background);
  auto out = row.begin();
  auto remaining = row.size();
  for (; remaining >= pixels.size(); remaining -= pixels.size()) {
    out = std::ranges::copy(pixels, out).out;
  }
  std::ranges::copy_n(pixels.begin(), static_cast<std::ptrdiff_t>(remaining), out);
}

void basic_bitmap<std::uint8_t>::line_horizontal(coordinate x0, coordinate x1, coordinate const y,
                                                 gray_pen const& pen) noexcept {
  if (x0 > x1) {
    std::swap(x0, x1);
  }
  // Clip to the bitmap bounds.
  if (y < 0 || y >= height_ || x1 < 0 || x0 >= width_) {
    return;
  }
  x0 = std::max(x0, coordinate{0});
  x1 = std::min(x1, static_cast<coordinate>(width_ - 1U));
  this->fill_row(static_cast<unsigned>(x0), static_cast<unsigned>(x1), static_cast<unsigned>(y), pen);
  this->mark_dirty({.top = y, .left = x0, .bottom = y, .right = x1});
}

void basic_bitmap<std::uint8_t>::line_vertical(coordinate const x, coordinate y0, coordinate y1,
                                               gray_pen const& pen) noexcept {
  if (y0 > y1) {
    std::swap(y0, y1);
  }
  // Clip to the bitmap bounds.
  if (x < 0 || x >= width_ || y1 < 0 || y0 >= height_) {
    return;
  }
  y0 = std::max(y0, coordinate{0});
  y1 = std::min(y1, static_cast<coordinate>(height_ - 1U));

  auto const ux = static_cast<unsigned>(x);
  auto index = (static_cast<std::size_t>(y0) * stride_) + ux;
  for (auto y = static_cast<unsigned>(y0); y <= static_cast<unsigned>(y1); ++y) {
    assert(index < store_.size() && "index is not within the bitmap");
    store_[index] = is_set(pen.pat[y % 8U], ux) ? pen.foreground : pen.background;
    index += stride_;
  }
  this->mark_dirty({.top = y0, .left = x, .bottom = y1, .right = x});
}

void basic_bitmap<std::uint8_t>::line(point p0, point p1, gray_pen const& pen) noexcept {
  if (p0.y == p1.y) {
    this->line_horizontal(p0.x, p1.x, p0.y, pen);
    return;
  }
  if (p0.x == p1.x) {
    this->line_vertical(p0.x, p0.y, p1.y, pen);
    return;
  }
  this->line_diagonal(p0, p1, pen);
}

void basic_bitmap<std::uint8_t>::line_diagonal(point const p0, point const p1, gray_pen const& pen) noexcept {
  // If the line's bounding box lies entirely outside the bitmap, there's nothing to draw.
  if (std::max(p0.x, p1.x) < 0 || std::min(p0.x, p1.x) >= width_ || std::max(p0.y, p1.y) < 0 ||
      std::min(p0.y, p1.y) >= height_) {
    return;
  }

  // An anti-aliased line using Xiaolin Wu's algorithm. This follows the RGBA implementation step for step; see
  // basic_bitmap<rgba>::line() for a fuller description.
  //
  // We step one pixel at a time along the "major" axis (x for a shallow line, y for a steep one). At each step the
  // ideal line crosses the "minor" axis at an exact fraction, whole + rem/den: 'whole' selects the first of two
  // pixels and rem/den is the coverage of the second (the first receives the remainder). A grayscale bitmap has no
  // alpha channel so each pixel's coverage is used as the opacity with which the pen's intensity is blended over
  // the existing pixel.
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
  // Blends the pen's intensity into the pixel whose (major, minor) position is given with opacity 'weight'/'den'.
  auto const plot = [&](std::int32_t const major, std::int32_t const minor, std::int64_t const weight) {
    if (minor < 0 || minor >= minor_limit) {
      return;  // Clip along the minor axis.
    }
    auto const x = static_cast<unsigned>(steep ? minor : major);
    auto const y = static_cast<unsigned>(steep ? major : minor);
    auto const alpha = static_cast<std::uint8_t>(((0xFF * weight) + (den / 2)) / den);
    if (alpha == 0U) {
      return;
    }
    auto const index = (std::size_t{y} * stride_) + x;
    assert(index < store_.size() && "index is not within the bitmap");
    store_[index] = blend(store_[index], is_set(pen.pat[y % 8U], x) ? pen.foreground : pen.background, alpha);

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

void basic_bitmap<std::uint8_t>::paint_rect(rect const& r, gray_pen const& pen) noexcept {
  if (r.bottom < r.top || r.right < r.left) {
    return;
  }
  // Clip the rectangle to the bitmap bounds once rather than for every row.
  auto const top = std::max(int{r.top}, 0);
  auto const left = std::max(int{r.left}, 0);
  auto const bottom = std::min(int{r.bottom}, int{height_} - 1);
  auto const right = std::min(int{r.right}, int{width_} - 1);
  if (top > bottom || left > right) {
    return;
  }
  for (auto y = top; y <= bottom; ++y) {
    this->fill_row(static_cast<unsigned>(left), static_cast<unsigned>(right), static_cast<unsigned>(y), pen);
  }
  this->mark_dirty({.top = static_cast<coordinate>(top),
                    .left = static_cast<coordinate>(left),
                    .bottom = static_cast<coordinate>(bottom),
                    .right = static_cast<coordinate>(right)});
}

}  // end namespace draw
