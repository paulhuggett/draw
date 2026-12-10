//===- lib/composite_rows.hpp -----------------------------*- mode: C++ -*-===//
//*                                      _ _                                *
//*   ___ ___  _ __ ___  _ __   ___  ___(_) |_ ___   _ __ _____      _____  *
//*  / __/ _ \| '_ ` _ \| '_ \ / _ \/ __| | __/ _ \ | '__/ _ \ \ /\ / / __| *
//* | (_| (_) | | | | | | |_) | (_) \__ \ | ||  __/ | | | (_) \ V  V /\__ \ *
//*  \___\___/|_| |_| |_| .__/ \___/|___/_|\__\___| |_|  \___/ \_/\_/ |___/ *
//*                     |_|                                                 *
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
/// \file composite_rows.hpp
/// \brief Compositing rows of monochrome and grayscale pixels onto rows of color pixels.
///
/// The functions are templates over the destination pixel type, which must provide a member function
/// composite(rgba_premult const&) that returns the result of compositing the supplied color over the pixel.
//===----------------------------------------------------------------------===//
#ifndef DRAW_COMPOSITE_ROWS_HPP
#define DRAW_COMPOSITE_ROWS_HPP

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>

#include "draw/types.hpp"

namespace draw::details {

/// Returns true if pixel x of a pattern row (or monochrome bitmap row) is set. The most significant bit of a byte is
/// its leftmost pixel.
[[nodiscard]] constexpr bool is_set(std::byte const bits, unsigned const x) noexcept {
  return (bits & (std::byte{0x80U} >> (x % 8U))) != std::byte{0};
}

/// Composites a row of a monochrome bitmap onto a row of color pixels.
///
/// \param src_row  The source row.
/// \param src_x  The x ordinate of the first source pixel to be converted.
/// \param dest  The destination pixels. One source pixel is converted for each element of dest.
/// \param foreground  The color composited for set source pixels.
/// \param background  The color composited for clear source pixels.
template <typename Pixel>
void expand_mono_row(std::span<std::byte const> const src_row, unsigned src_x, std::span<Pixel> const dest,
                     rgba_premult const& foreground, rgba_premult const& background) noexcept {
  auto const put = [&](std::size_t const index, bool const on) {
    dest[index] = dest[index].composite(on ? foreground : background);
  };
  auto const fill = [](std::span<Pixel> const out, rgba_premult const& color) {
    std::ranges::transform(out, out.begin(), [&color](Pixel const& in) { return in.composite(color); });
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

/// Mixes two premultiplied colors, returning (foreground × alpha) + (background × (1 - alpha)) where alpha is in the
/// range [0, 0xFF].
[[nodiscard]] constexpr rgba_premult mix(rgba_premult const& foreground, rgba_premult const& background,
                                         unsigned const alpha) noexcept {
  auto const inverse = 0xFFU - alpha;
  auto const channel = [alpha, inverse](std::uint8_t const fg, std::uint8_t const bg) {
    return static_cast<std::uint8_t>(div255((fg * alpha) + (bg * inverse)));
  };
  return {channel(foreground.r, background.r), channel(foreground.g, background.g), channel(foreground.b, background.b),
          channel(foreground.a, background.a)};
}

/// Composites a row of a grayscale coverage bitmap onto a row of color pixels.
///
/// \param src  The source pixels: the opacity of the foreground color over the background color.
/// \param dest  The destination pixels. Must be the same size as src.
/// \param foreground  The color composited where the source is 0xFF.
/// \param background  The color composited where the source is 0x00.
template <typename Pixel>
void expand_gray_row(std::span<std::uint8_t const> const src, std::span<Pixel> const dest,
                     rgba_premult const& foreground, rgba_premult const& background) noexcept {
  assert(src.size() == dest.size());
  std::ranges::transform(src, dest, dest.begin(), [&foreground, &background](std::uint8_t const alpha, Pixel const& d) {
    // Fully covered and fully uncovered pixels are the common cases (for example, the interior and surroundings of a
    // glyph) and need no mixing.
    if (alpha == 0xFFU) {
      return d.composite(foreground);
    }
    if (alpha == 0x00U) {
      return d.composite(background);
    }
    return d.composite(mix(foreground, background, alpha));
  });
}

}  // end namespace draw::details

#endif  // DRAW_COMPOSITE_ROWS_HPP
