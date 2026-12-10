//===- include/draw/gray_bitmap.hpp -----------------------*- mode: C++ -*-===//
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
#ifndef DRAW_GRAY_BITMAP_HPP
#define DRAW_GRAY_BITMAP_HPP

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
#include "draw/types.hpp"

#ifndef DRAW_HOSTED
#define DRAW_HOSTED (0)
#endif

namespace draw {

/// A pen for drawing into a grayscale bitmap. Pixels whose corresponding bit in the pattern is set are drawn using
/// the foreground intensity; the remainder use the background intensity. Intensities run from 0x00 (black) to 0xFF
/// (white).
template <>
struct basic_pen<std::uint8_t> {
  pattern pat = black;
  std::uint8_t foreground = 0xFF;
  std::uint8_t background = 0x00;
};

using gray_pen = basic_pen<std::uint8_t>;

template <typename Color>
class basic_bitmap;

/// A bitmap with eight bits of intensity per pixel where 0x00 is black and 0xFF is white. Each pixel occupies a
/// single byte of the store; rows are stored contiguously from top to bottom.
template <>
class basic_bitmap<std::uint8_t> {
public:
  constexpr basic_bitmap() noexcept = default;
  constexpr basic_bitmap(std::span<std::uint8_t> const& store, std::uint16_t const width,
                         std::uint16_t const height) noexcept
      : width_{width}, height_{height}, stride_{required_stride(width)}, store_{store} {
    assert(store.size() >= this->actual_store_size() && "store is too small");
    assert(width <= static_cast<std::uint16_t>(std::numeric_limits<coordinate>::max()) && "width is too great");
    assert(height <= static_cast<std::uint16_t>(std::numeric_limits<coordinate>::max()) && "height is too great");
  }

  [[nodiscard]] static constexpr std::uint16_t required_stride(std::uint16_t const width) noexcept {
    assert(width <= static_cast<std::uint16_t>(std::numeric_limits<coordinate>::max()) && "width is too great");
    return width;
  }
  /// Returns the store size required for a bitmap with the supplied dimensions.
  /// \param width  The desired width of the bitmap in pixels.
  /// \param height  The desired height of the bitmap in pixels.
  /// \returns The size, in bytes, of the required frame store for a bitmap with the supplied dimensions.
  [[nodiscard]] static constexpr std::size_t required_store_size(std::uint16_t const width,
                                                                 std::uint16_t const height) noexcept {
    assert(height <= static_cast<std::uint16_t>(std::numeric_limits<coordinate>::max()) && "height is too great");
    return required_stride(width) * static_cast<std::size_t>(height);
  }
  [[nodiscard]] constexpr std::span<std::uint8_t const> store() const noexcept { return store_; }
  [[nodiscard]] constexpr std::span<std::uint8_t> store() noexcept { return store_; }

  /// Copies a grayscale bitmap into this bitmap. The source and destination stores must not overlap.
  ///
  /// \param source  The bitmap to be copied.
  /// \param dest_pos  The position in this bitmap of the source's top-left pixel.
  /// \param mode  mode_copy replaces the destination pixels; mode_or combines the source and destination intensities
  ///   with a bitwise OR.
  void copy(basic_bitmap const& source, point dest_pos, transfer_mode mode) noexcept;
  /// Copies a monochrome bitmap into this bitmap. Set source pixels are drawn with the foreground intensity, clear
  /// pixels with the background intensity.
  ///
  /// \param source  The monochrome bitmap to be copied.
  /// \param dest_pos  The position in this bitmap of the source's top-left pixel.
  /// \param foreground  The intensity used for set source pixels.
  /// \param background  The intensity used for clear source pixels.
  void copy(basic_bitmap<bool> const& source, point dest_pos, std::uint8_t foreground,
            std::uint8_t background) noexcept;
  /// Copies a monochrome bitmap into this bitmap. Set source pixels are drawn with the foreground intensity; the
  /// destination pixels corresponding to clear source pixels are left unchanged.
  ///
  /// \param source  The monochrome bitmap to be copied.
  /// \param dest_pos  The position in this bitmap of the source's top-left pixel.
  /// \param foreground  The intensity used for set source pixels.
  void copy(basic_bitmap<bool> const& source, point dest_pos, std::uint8_t foreground) noexcept;
  /// Composites a grayscale coverage bitmap onto this bitmap. Each source pixel is the opacity of the foreground
  /// intensity over the background intensity: 0xFF gives the foreground, 0x00 the background, and values in between
  /// a proportional mix of the two. The source and destination stores must not overlap.
  ///
  /// \param source  The grayscale bitmap whose pixels give the foreground intensity's opacity.
  /// \param dest_pos  The position in this bitmap of the source's top-left pixel.
  /// \param foreground  The intensity used where the source is 0xFF.
  /// \param background  The intensity used where the source is 0x00.
  void copy(basic_bitmap const& source, point dest_pos, std::uint8_t foreground, std::uint8_t background) noexcept;
  /// Composites a grayscale coverage bitmap onto this bitmap. The foreground intensity is blended with each
  /// destination pixel with the opacity given by the corresponding source pixel: destination pixels where the source
  /// is 0x00 are unchanged. This is how anti-aliased text is drawn over existing content. The source and destination
  /// stores must not overlap.
  ///
  /// \param source  The grayscale bitmap whose pixels give the foreground intensity's opacity.
  /// \param dest_pos  The position in this bitmap of the source's top-left pixel.
  /// \param foreground  The intensity used where the source is 0xFF.
  void copy(basic_bitmap const& source, point dest_pos, std::uint8_t foreground) noexcept;

  /// Sets every pixel in the bitmap to black. The bitmap is not marked as dirty.
  void clear() noexcept { std::ranges::fill(this->store(), std::uint8_t{0}); }
  /// Sets an individual pixel.
  /// \param p The pixel to be set
  /// \param pen The pen with which the pixel is drawn
  constexpr void set(point p, gray_pen const& pen) noexcept;
  /// Draws a straight line from p0 to p1. Lines that are neither horizontal nor vertical are anti-aliased: the pen's
  /// intensity is blended with the existing pixels in proportion to each pixel's coverage.
  /// \param p0  Coordinate of one end of the line
  /// \param p1  Coordinate of the other end of the line
  /// \param pen The pen with which the line is drawn
  void line(point p0, point p1, gray_pen const& pen) noexcept;

  /// Draws a rectangle parallel to the bitmap with the specified bounds and pen
  /// \param r  The bounds of the rectangle drawn
  /// \param pen  The pen with which the rectangle is drawn
  void frame_rect(rect const& r, gray_pen const& pen) noexcept { generic_frame_rect(*this, r, pen); }
  /// Fills a rectangle parallel to the bitmap with the specified bounds and pen
  /// \param r  The bounds of the rectangle drawn
  /// \param pen  The pen with which the rectangle is drawn
  void paint_rect(rect const& r, gray_pen const& pen) noexcept;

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

#if defined(DRAW_HOSTED) && DRAW_HOSTED
  void dump(std::FILE* stream = stdout) const;
#endif

private:
  std::uint16_t width_ = 0U;       ///< Width of the bitmap in pixels
  std::uint16_t height_ = 0U;      ///< Height of the bitmap in pixels
  std::uint16_t stride_ = 0U;      ///< Number of bytes per row
  std::optional<rect> dirty_;      ///< The area of the bitmap modified since the last call to clean(), if any.
  std::span<std::uint8_t> store_;  ///< The backing store containing the bitmap's pixel data

  [[nodiscard]] constexpr std::size_t actual_store_size() const noexcept {
    return static_cast<std::size_t>(stride_) * height_;
  }
  /// Fills pixels [x0, x1] of row y using the pen's pattern. The coordinates must lie within the bitmap.
  void fill_row(unsigned x0, unsigned x1, unsigned y, gray_pen const& pen) noexcept;
  void line_horizontal(coordinate x0, coordinate x1, coordinate y, gray_pen const& pen) noexcept;
  void line_vertical(coordinate x, coordinate y0, coordinate y1, gray_pen const& pen) noexcept;
  void copy_mono(basic_bitmap<bool> const& source, point dest_pos, std::uint8_t foreground,
                 std::optional<std::uint8_t> background) noexcept;
  void copy_coverage(basic_bitmap const& source, point dest_pos, std::uint8_t foreground,
                     std::optional<std::uint8_t> background) noexcept;

  /// Adds the supplied rectangle to the "dirty" area.
  constexpr void mark_dirty(rect const& modified) noexcept {
    assert(modified.top >= 0 && modified.bottom >= modified.top && modified.bottom < height_);
    assert(modified.left >= 0 && modified.right >= modified.left && modified.right < width_);
    dirty_ = dirty_ ? dirty_->union_rect(modified) : modified;
  }
};

constexpr void basic_bitmap<std::uint8_t>::set(point const p, gray_pen const& pen) noexcept {
  if (p.x < 0 || p.y < 0) {
    return;
  }
  auto const x = static_cast<unsigned>(p.x);
  auto const y = static_cast<unsigned>(p.y);
  if (x >= width_ || y >= height_) {
    return;
  }
  auto const bit = std::byte{0x80U} >> (x % 8U);
  auto const index = (y * stride_) + x;
  assert(index < this->actual_store_size());
  store_[index] = (pen.pat[y % 8U] & bit) != std::byte{0} ? pen.foreground : pen.background;
  this->mark_dirty({.top = p.y, .left = p.x, .bottom = p.y, .right = p.x});
}

using gray_bitmap = basic_bitmap<std::uint8_t>;

}  // end namespace draw

#endif  // DRAW_GRAY_BITMAP_HPP
