//===- lib/font.cpp -------------------------------------------------------===//
//*   __             _    *
//*  / _| ___  _ __ | |_  *
//* | |_ / _ \| '_ \| __| *
//* |  _| (_) | | | | |_  *
//* |_|  \___/|_| |_|\__| *
//*                       *
//===----------------------------------------------------------------------===//
// SPDX-FileCopyrightText: Copyright © 2025 Paul Bowen-Huggett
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
#include "draw/font.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>

// Local includes
#include "draw/glyph_font.hpp"
#include "draw/mono_bitmap.hpp"
#include "draw/tracer.hpp"
#include "draw/types.hpp"

namespace {

[[maybe_unused, nodiscard]] constexpr char get_pixel_for_trace(std::byte const pixels, unsigned const bit) {
  return (pixels & (std::byte{1U} << bit)) != std::byte{0U} ? 'X' : ' ';
}

/// Returns true if a glyph's pixel is set.
///
/// \param bitmaps  The glyph's pixels, stored in columns of \p height bytes as described by draw::font.
/// \param height  The font's height in bytes.
/// \param x  The column of the pixel.
/// \param y  The row of the pixel.
[[nodiscard]] bool is_pixel_set(draw::trivial_span<std::byte const> const& bitmaps, unsigned const height,
                                unsigned const x, std::size_t const y) {
  auto const src_index = (static_cast<std::size_t>(x) * height) + (y / 8U);
  assert(src_index < bitmaps.size() && "The source byte is not within the bitmap");
  return (bitmaps[src_index] & (std::byte{1U} << (y % 8U))) != std::byte{0U};
}

/// Returns eight horizontally adjacent pixels of a glyph packed into a byte: the pixel at \p x is in the most
/// significant bit, the pixel at x + 7 in the least.
///
/// \param bitmaps  The glyph's pixels, stored in columns of \p height bytes as described by draw::font.
/// \param height  The font's height in bytes.
/// \param x  The column of the first pixel.
/// \param y  The row of the pixels.
[[nodiscard]] std::byte pack_pixels(draw::trivial_span<std::byte const> const& bitmaps, unsigned const height,
                                    unsigned const x, std::size_t const y) {
  auto pixels = std::byte{0U};
  for (auto bit = 0U; bit < 8U; ++bit) {
    if (is_pixel_set(bitmaps, height, x + bit, y)) {
      pixels |= std::byte{0x80U} >> bit;
    }
  }
  return pixels;
}

}  // end anonymous namespace

namespace draw {

glyph_image font::render(char32_t const code_point, std::span<std::byte> bitmap_store) const {
  // Enable to inspect the unpacking and rotation of the font data.
  // ReSharper disable once CppTooWideScope
  constexpr tracer<false> trace;

  auto const pixel_height = static_cast<std::uint16_t>(this->height * 8U);
  auto const* const glyph = this->find_glyph(code_point);
  auto const black_pen = mono_pen{};

  auto const& bitmaps = glyph->bm;
  auto const width = this->width(*glyph);
  mono_bitmap bitmap{bitmap_store, width, pixel_height};
  for (auto y = std::size_t{0U}; y < pixel_height; ++y) {
    trace("|");

    auto x = 0U;

    // Assign whole bytes.
    for (; x < (width & ~0b111U); x += 8U) {
      auto const pixels = pack_pixels(bitmaps, this->height, x, y);
      auto const dest_index = y * bitmap.stride() + (x / 8U);
      assert(dest_index < bitmap_store.size() && "The destination byte is not within the bitmap store");
      bitmap_store[dest_index] = pixels;
      for (auto ctr = 0U; ctr < 8U; ++ctr) {
        trace("{}", get_pixel_for_trace(pixels, 7 - ctr));
      }
    }

    if (x < width) {
      // The final byte of the row is only partly used and its bits are only ever set below.
      // Clear it first so that nothing remains of a glyph that previously used this store.
      auto const dest_index = y * bitmap.stride() + (x / 8U);
      assert(dest_index < bitmap_store.size() && "The destination byte is not within the bitmap store");
      bitmap_store[dest_index] = std::byte{0U};
    }
    for (; x < width; ++x) {
      auto const pixel = is_pixel_set(bitmaps, this->height, x, y);
      if (pixel) {
        bitmap.set(point{.x = static_cast<coordinate>(x), .y = static_cast<coordinate>(y)}, black_pen);
      }
      trace("{}", pixel ? 'X' : ' ');
    }
    trace("|{0}\n", y == this->baseline ? "<-" : "");
  }
  return glyph_image{.bitmap = bitmap, .offset = point{}};
}

}  // end namespace draw
