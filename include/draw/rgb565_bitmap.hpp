//===- include/draw/rgb565_bitmap.hpp ---------------------*- mode: C++ -*-===//
//*            _    ____   __  ____    _     _ _                          *
//*  _ __ __ _| |__| ___| / /_| ___|  | |__ (_) |_ _ __ ___   __ _ _ __   *
//* | '__/ _` | '_ \___ \| '_ \___ \  | '_ \| | __| '_ ` _ \ / _` | '_ \  *
//* | | | (_| | |_) |__) | (_) |__) | | |_) | | |_| | | | | | (_| | |_) | *
//* |_|  \__, |_.__/____/ \___/____/  |_.__/|_|\__|_| |_| |_|\__,_| .__/  *
//*      |___/                                                    |_|     *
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
/// \file rgb565_bitmap.hpp
/// \brief A bitmap whose pixels are opaque 16-bit RGB565 colors.
//===----------------------------------------------------------------------===//
#ifndef DRAW_RGB565_BITMAP_HPP
#define DRAW_RGB565_BITMAP_HPP

// IWYU pragma: always_keep
// clang-tidy's include-cleaner attributes uses of a basic_bitmap<> specialization to the primary
// template in basic_bitmap.hpp, so it would otherwise report this header as unused.

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

#include "draw/basic_bitmap.hpp"
#include "draw/rgba_pen.hpp"
#include "draw/types.hpp"

namespace draw {

/// A bitmap with 16 bits per pixel: five of red, six of green, and five of blue. Pixels are opaque. Drawing uses
/// RGBA pens whose colors are composited onto the bitmap, so a translucent pen blends with the pixels beneath it.
///
/// It uses half the memory of an RGBA bitmap and is the native pixel format of many small LCD controllers, which
/// makes it a good choice for a frame buffer. Pixels are stored in the host's byte order; rows are stored
/// contiguously from top to bottom.
template <>
class basic_bitmap<rgb565> {
public:
  constexpr basic_bitmap() noexcept = default;
  constexpr basic_bitmap(std::span<rgb565> const& store, std::uint16_t const width, std::uint16_t const height) noexcept
      : width_{width}, height_{height}, stride_{required_stride(width)}, store_{store} {
    assert(store.size() >= this->actual_store_size() && "store is too small");
    assert(width <= static_cast<std::uint16_t>(std::numeric_limits<coordinate>::max()) && "width is too great");
    assert(height <= static_cast<std::uint16_t>(std::numeric_limits<coordinate>::max()) && "height is too great");
  }

  /// Returns the number of pixels in each row of the store for a bitmap of the supplied width.
  [[nodiscard]] static constexpr std::uint16_t required_stride(std::uint16_t const width) noexcept {
    assert(width <= static_cast<std::uint16_t>(std::numeric_limits<coordinate>::max()) && "width is too great");
    return std::min(width, static_cast<std::uint16_t>(std::numeric_limits<coordinate>::max()));
  }
  /// Returns the store size required for a bitmap with the supplied dimensions.
  /// \param width  The desired width of the bitmap in pixels.
  /// \param height  The desired height of the bitmap in pixels.
  /// \returns The number of rgb565 elements in the frame store required for a bitmap with the supplied dimensions.
  [[nodiscard]] static constexpr std::size_t required_store_size(std::uint16_t const width,
                                                                 std::uint16_t const height) noexcept {
    assert(height <= static_cast<std::uint16_t>(std::numeric_limits<coordinate>::max()) && "height is too great");
    return required_stride(width) * static_cast<std::size_t>(std::min(
                                        height, static_cast<std::uint16_t>(std::numeric_limits<coordinate>::max())));
  }
  [[nodiscard]] constexpr std::span<rgb565 const> store() const noexcept { return store_; }
  [[nodiscard]] constexpr std::span<rgb565> store() noexcept { return store_; }

  /// Composites a monochrome bitmap onto this bitmap. Set source pixels are drawn with the foreground color, clear
  /// pixels with the background color.
  ///
  /// \param source  The monochrome bitmap to be copied.
  /// \param dest_pos  The position in this bitmap of the source's top-left pixel.
  /// \param foreground  The color used for set source pixels.
  /// \param background  The color used for clear source pixels.
  void copy(basic_bitmap<bool> const& source, point dest_pos, rgba const& foreground, rgba const& background) noexcept;
  /// Composites a grayscale coverage bitmap onto this bitmap. Each source pixel is the opacity of the foreground
  /// color over the background color: 0xFF gives the foreground, 0x00 the background, and values in between a
  /// proportional mix of the two. The resulting color is composited onto the destination pixel.
  ///
  /// \param source  The grayscale bitmap whose pixels give the foreground color's opacity.
  /// \param dest_pos  The position in this bitmap of the source's top-left pixel.
  /// \param foreground  The color used where the source is 0xFF.
  /// \param background  The color used where the source is 0x00.
  void copy(basic_bitmap<std::uint8_t> const& source, point dest_pos, rgba const& foreground,
            rgba const& background) noexcept;
  /// Sets every pixel to black. The dirty area is not changed.
  void clear() noexcept { std::ranges::fill(this->store(), rgb565{}); }
  /// Composites the pen's color onto an individual pixel.
  /// \param p The pixel to be set
  /// \param pen The pen with which the pixel is drawn
  constexpr void set(point p, rgba_pen const& pen) noexcept;
  constexpr void set(point p, rgba_premult_pen const& pen) noexcept;
  /// Draws a straight line from p0 to p1. Lines that are neither horizontal nor vertical are anti-aliased.
  /// \param p0  Coordinate of one end of the line
  /// \param p1  Coordinate of the other end of the line
  /// \param pen The pen with which the line is drawn
  void line(point p0, point p1, rgba_pen const& pen) noexcept;

  void frame_rect(rect const& r, rgba_pen const& pen) noexcept { generic_frame_rect(*this, r, pen); }
  void paint_rect(rect const& r, rgba_pen const& pen) noexcept { generic_paint_rect(*this, r, pen); }

  [[nodiscard]] constexpr std::uint16_t width() const noexcept { return width_; }
  [[nodiscard]] constexpr std::uint16_t height() const noexcept { return height_; }
  [[nodiscard]] constexpr std::uint16_t stride() const noexcept { return stride_; }
  [[nodiscard]] constexpr rect bounds() const noexcept {
    return {.top = 0,
            .left = 0,
            .bottom = static_cast<coordinate>(height() - 1U),
            .right = static_cast<coordinate>(width() - 1U)};
  }
  [[nodiscard]] constexpr std::optional<rect> const& dirty() const noexcept { return dirty_; }
  constexpr void clean() noexcept { dirty_.reset(); }

private:
  std::uint16_t width_ = 0U;   ///< Width of the bitmap in pixels
  std::uint16_t height_ = 0U;  ///< Height of the bitmap in pixels
  std::uint16_t stride_ = 0U;  ///< Number of pixels per row
  std::optional<rect> dirty_;  ///< The area of the bitmap modified since the last call to clean(), if any.
  std::span<rgb565> store_;    ///< The backing store containing the bitmap's pixel data

  [[nodiscard]] constexpr std::size_t actual_store_size() const noexcept {
    return static_cast<std::size_t>(stride_) * height_;
  }
  void line_horizontal(unsigned x0, unsigned x1, unsigned y, rgba_premult_pen const& pen) noexcept;
  void line_vertical(unsigned x, unsigned y0, unsigned y1, rgba_premult_pen const& pen) noexcept;

  /// Adds the supplied rectangle to the "dirty" area.
  constexpr void mark_dirty(rect const& modified) noexcept {
    assert(modified.top >= 0 && modified.bottom >= modified.top && modified.bottom < height_);
    assert(modified.left >= 0 && modified.right >= modified.left && modified.right < width_);
    dirty_ = dirty_ ? dirty_->union_rect(modified) : modified;
  }
};

constexpr void basic_bitmap<rgb565>::set(point const p, rgba_premult_pen const& pen) noexcept {
  if (p.x < 0 || p.y < 0) {
    return;
  }
  auto const x = static_cast<unsigned>(p.x);
  auto const y = static_cast<unsigned>(p.y);
  if (x >= width_ || y >= height_) {
    return;
  }

  auto const mask = std::byte{0x80U} >> (x % 8U);
  auto const& color = (pen.pat[y % 8] & mask) != std::byte{0} ? pen.foreground : pen.background;

  auto const index = (y * stride_) + x;
  assert(index < this->actual_store_size());
  store_[index] = store_[index].composite(color);
  this->mark_dirty({.top = p.y, .left = p.x, .bottom = p.y, .right = p.x});
}
constexpr void basic_bitmap<rgb565>::set(point const p, rgba_pen const& pen) noexcept {
  this->set(p, rgba_premult_pen{pen});
}

using rgb565_bitmap = basic_bitmap<rgb565>;

}  // end namespace draw

#endif  // DRAW_RGB565_BITMAP_HPP
