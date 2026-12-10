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
//
/// \file composite_rows.hpp
/// \brief Compositing colors and rows of monochrome and grayscale pixels onto rows of color pixels.
///
/// The functions are templates over the destination pixel type, which must provide a member function
/// composite(rgba_premult const&) that returns the result of compositing the supplied color over the pixel.
///
/// Where NEON is available (DRAW_NEON is non-zero), rows of rgba_premult pixels are processed eight at a time using
/// NEON instructions. The NEON code computes exactly the same results as the scalar code, which remains in use for
/// other pixel types, other targets, and the pixels left over at the end of a row. Define DRAW_NEON as 0 to disable
/// the NEON code.

#ifndef DRAW_COMPOSITE_ROWS_HPP
#define DRAW_COMPOSITE_ROWS_HPP

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

#include "draw/types.hpp"

#ifndef DRAW_NEON
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#define DRAW_NEON (1)
#else
#define DRAW_NEON (0)
#endif
#endif  // DRAW_NEON

#if DRAW_NEON
#include <arm_neon.h>

#include <cstring>
#endif  // DRAW_NEON

namespace draw::details {

/// Returns true if pixel x of a pattern row (or monochrome bitmap row) is set. The most significant bit of a byte is
/// its leftmost pixel.
///
/// \param bits  The byte of the row that holds the pixel: the states of eight consecutive pixels.
/// \param x  The x ordinate of the pixel. Only its position within the byte (x % 8) is used.
/// \returns True if the pixel is set.
[[nodiscard]] constexpr bool is_set(std::byte const bits, unsigned const x) noexcept {
  return (bits & (std::byte{0x80U} >> (x % 8U))) != std::byte{0};
}

/// Eight colors that repeat along a row: element i is used for pixels i, i + 8, i + 16, and so on.
using color_pattern = std::array<rgba_premult, 8>;

/// Expands a row of a pen's pattern into the colors of eight consecutive pixels starting at x0.
///
/// \param bits  A row of the pen's pattern.
/// \param x0  The x ordinate of the first pixel. The pattern is aligned to x ordinates that are multiples of eight.
/// \param foreground  The color of pixels whose pattern bit is set.
/// \param background  The color of pixels whose pattern bit is clear.
/// \returns The colors of pixels x0 to x0 + 7: element i is the color of pixel x0 + i.
[[nodiscard]] constexpr color_pattern pattern_colors(std::byte const bits, unsigned const x0,
                                                     rgba_premult const& foreground,
                                                     rgba_premult const& background) noexcept {
  color_pattern result{};
  for (auto index = 0U; index < result.size(); ++index) {
    result[index] = is_set(bits, x0 + index) ? foreground : background;
  }
  return result;
}

/// Mixes two premultiplied colors, returning (foreground × alpha) + (background × (1 - alpha)) where alpha is in the
/// range [0, 0xFF].
///
/// \param foreground  The color that is given the weight alpha.
/// \param background  The color that is given the weight 1 - alpha.
/// \param alpha  The weight of the foreground color, from 0x00 (the background alone) to 0xFF (the foreground alone).
/// \returns The mixed color. Each channel is rounded to the nearest integer.
[[nodiscard]] constexpr rgba_premult mix(rgba_premult const& foreground, rgba_premult const& background,
                                         unsigned const alpha) noexcept {
  auto const inverse = 0xFFU - alpha;
  auto const channel = [alpha, inverse](std::uint8_t const fg, std::uint8_t const bg) {
    return static_cast<std::uint8_t>(div255((fg * alpha) + (bg * inverse)));
  };
  return {channel(foreground.r, background.r), channel(foreground.g, background.g), channel(foreground.b, background.b),
          channel(foreground.a, background.a)};
}

namespace scalar {

/// Composites a repeating pattern of colors over a row of pixels: colors[i % 8] over dest[i].
///
/// \tparam Pixel  The type of the destination pixels. It must provide a member function composite(rgba_premult const&)
///   that returns the result of compositing the supplied color over the pixel.
/// \param dest  The pixels over which the colors are composited.
/// \param colors  The colors: colors[i % 8] is composited over dest[i].
template <typename Pixel>
void composite_pattern_row(std::span<Pixel> const dest, color_pattern const& colors) noexcept {
  auto index = std::size_t{0};
  for (auto& pixel : dest) {
    pixel = pixel.composite(colors[index % colors.size()]);
    ++index;
  }
}

/// Composites a row of a grayscale coverage bitmap onto a row of color pixels. See details::expand_gray_row().
///
/// \tparam Pixel  The type of the destination pixels. It must provide a member function composite(rgba_premult const&)
///   that returns the result of compositing the supplied color over the pixel.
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

}  // end namespace scalar

#if DRAW_NEON
namespace neon {

// The NEON code treats a row of pixels as a row of bytes in the order r, g, b, a.
static_assert(sizeof(rgba_premult) == 4U && offsetof(rgba_premult, r) == 0U && offsetof(rgba_premult, g) == 1U &&
              offsetof(rgba_premult, b) == 2U && offsetof(rgba_premult, a) == 3U);

/// Returns a pointer to the bytes of a pixel, so that a row of pixels can be loaded into and stored from NEON
/// registers.
///
/// \param p  A pointer to a pixel.
/// \returns A pointer to the pixel's first byte: its red channel.
[[nodiscard]] inline std::uint8_t* as_bytes(rgba_premult* const p) noexcept {
  return reinterpret_cast<std::uint8_t*>(p);
}

/// Returns details::div255() of each element of x, narrowed to eight bits. vraddhn_u16(x, x >> 8) computes
/// (x + (x >> 8) + 0x80) >> 8, which is exactly div255(). The sum can't overflow for x <= 0xFF × 0xFF.
///
/// \param x  Eight values, each no greater than 0xFF × 0xFF.
/// \returns Each value divided by 255, rounded to the nearest integer.
[[nodiscard]] inline uint8x8_t div255(uint16x8_t const x) noexcept {
  return vraddhn_u16(x, vshrq_n_u16(x, 8));
}

/// Returns div255(a × b) for each of the sixteen pairs of bytes.
///
/// \param a  Sixteen bytes to be scaled.
/// \param b  Sixteen scale factors, where 0xFF represents 1.0.
/// \returns The sixteen scaled bytes: element i is div255(a[i] × b[i]).
[[nodiscard]] inline uint8x16_t scale(uint8x16_t const a, uint8x16_t const b) noexcept {
  return vcombine_u8(div255(vmull_u8(vget_low_u8(a), vget_low_u8(b))),
                     div255(vmull_u8(vget_high_u8(a), vget_high_u8(b))));
}

/// Composites a repeating pattern of colors over a row of pixels: colors[i % 8] over dest[i].
///
/// Each channel of a pixel is multiplied by the inverse alpha of the color composited over it, so there's no need
/// to separate the channels: the row is processed as bytes, sixteen (four pixels) per instruction.
///
/// \param dest  The pixels over which the colors are composited.
/// \param colors  The colors: colors[i % 8] is composited over dest[i].
inline void composite_pattern_row(std::span<rgba_premult> const dest, color_pattern const& colors) noexcept {
  // The bytes of the eight colors and, in the same positions, the inverse of each color's alpha.
  std::array<std::uint8_t, 32> color_bytes{};
  std::array<std::uint8_t, 32> inverse_bytes{};
  for (auto index = std::size_t{0}; index < colors.size(); ++index) {
    auto const& c = colors[index];
    auto const offset = index * 4U;
    color_bytes[offset + 0U] = c.r;
    color_bytes[offset + 1U] = c.g;
    color_bytes[offset + 2U] = c.b;
    color_bytes[offset + 3U] = c.a;
    std::fill_n(inverse_bytes.begin() + static_cast<std::ptrdiff_t>(offset), 4U,
                static_cast<std::uint8_t>(0xFFU - c.a));
  }
  auto const color0 = vld1q_u8(color_bytes.data());
  auto const color1 = vld1q_u8(color_bytes.data() + 16);
  auto const inverse0 = vld1q_u8(inverse_bytes.data());
  auto const inverse1 = vld1q_u8(inverse_bytes.data() + 16);

  auto* out = as_bytes(dest.data());
  auto remaining = dest.size();
  for (; remaining >= colors.size(); remaining -= colors.size()) {
    vst1q_u8(out, vaddq_u8(color0, scale(vld1q_u8(out), inverse0)));
    out += 16;
    vst1q_u8(out, vaddq_u8(color1, scale(vld1q_u8(out), inverse1)));
    out += 16;
  }
  // A whole number of patterns has been done, so the leftover pixels start at the beginning of the pattern.
  scalar::composite_pattern_row(dest.last(remaining), colors);
}

/// Composites a row of a grayscale coverage bitmap onto a row of pixels. See details::expand_gray_row().
///
/// Pixels are processed eight at a time with the channels separated by vld4/vst4: the color composited over each
/// pixel is different so each channel must be multiplied by the alpha of the color in the same pixel.
///
/// \param src  The source pixels: the opacity of the foreground color over the background color.
/// \param dest  The destination pixels. Must be the same size as src.
/// \param foreground  The color composited where the source is 0xFF.
/// \param background  The color composited where the source is 0x00.
inline void expand_gray_row(std::span<std::uint8_t const> const src, std::span<rgba_premult> const dest,
                            rgba_premult const& foreground, rgba_premult const& background) noexcept {
  assert(src.size() == dest.size());
  // Blocks of pixels that are entirely uncovered with a transparent background (such as the space around a glyph),
  // or entirely covered with an opaque foreground (the interior of a glyph) need no arithmetic.
  auto const clear_background = background == rgba_premult{0, 0, 0, 0};
  auto const opaque_foreground = foreground.a == 0xFFU;
  uint8x8x4_t const fg{
      {vdup_n_u8(foreground.r), vdup_n_u8(foreground.g), vdup_n_u8(foreground.b), vdup_n_u8(foreground.a)}};
  uint8x8x4_t const bg{
      {vdup_n_u8(background.r), vdup_n_u8(background.g), vdup_n_u8(background.b), vdup_n_u8(background.a)}};
  constexpr auto block = std::size_t{8};

  auto const* in = src.data();
  auto* out = as_bytes(dest.data());
  auto remaining = dest.size();
  for (; remaining >= block; remaining -= block, in += block, out += block * 4U) {
    // The coverage is checked in core registers: moving values from NEON registers to core registers stalls the
    // Cortex-A9's pipeline.
    std::uint64_t coverage = 0;
    std::memcpy(&coverage, in, sizeof(coverage));
    if (coverage == 0U && clear_background) {
      continue;
    }
    if (coverage == ~std::uint64_t{0} && opaque_foreground) {
      vst4_u8(out, fg);
      continue;
    }
    // Mix the foreground and background colors: (foreground × alpha) + (background × (1 - alpha)).
    auto const alpha = vld1_u8(in);
    auto const inverse = vmvn_u8(alpha);  // 0xFF - alpha
    auto const mix = [alpha, inverse](uint8x8_t const f, uint8x8_t const b) {
      return div255(vmlal_u8(vmull_u8(f, alpha), b, inverse));
    };
    uint8x8x4_t const color{
        {mix(fg.val[0], bg.val[0]), mix(fg.val[1], bg.val[1]), mix(fg.val[2], bg.val[2]), mix(fg.val[3], bg.val[3])}};
    // Composite the mixed colors over the pixels.
    auto const transmitted = vmvn_u8(color.val[3]);  // 0xFF - alpha of each mixed color
    auto pixels = vld4_u8(out);
    pixels.val[0] = vadd_u8(color.val[0], div255(vmull_u8(pixels.val[0], transmitted)));
    pixels.val[1] = vadd_u8(color.val[1], div255(vmull_u8(pixels.val[1], transmitted)));
    pixels.val[2] = vadd_u8(color.val[2], div255(vmull_u8(pixels.val[2], transmitted)));
    pixels.val[3] = vadd_u8(color.val[3], div255(vmull_u8(pixels.val[3], transmitted)));
    vst4_u8(out, pixels);
  }
  auto const done = dest.size() - remaining;
  scalar::expand_gray_row(src.subspan(done), dest.subspan(done), foreground, background);
}

}  // end namespace neon
#endif  // DRAW_NEON

/// Composites a repeating pattern of colors over a row of pixels: colors[i % 8] over dest[i].
///
/// \tparam Pixel  The type of the destination pixels. It must provide a member function composite(rgba_premult const&)
///   that returns the result of compositing the supplied color over the pixel.
/// \param dest  The pixels over which the colors are composited.
/// \param colors  The colors: colors[i % 8] is composited over dest[i].
template <typename Pixel>
void composite_pattern_row(std::span<Pixel> const dest, color_pattern const& colors) noexcept {
#if DRAW_NEON
  if constexpr (std::is_same_v<Pixel, rgba_premult>) {
    neon::composite_pattern_row(dest, colors);
    return;
  }
#endif  // DRAW_NEON
  scalar::composite_pattern_row(dest, colors);
}

/// Composites a color over every pixel of a row.
///
/// \tparam Pixel  The type of the destination pixels. It must provide a member function composite(rgba_premult const&)
///   that returns the result of compositing the supplied color over the pixel.
/// \param dest  The pixels over which the color is composited.
/// \param color  The color to be composited.
template <typename Pixel>
void composite_row(std::span<Pixel> const dest, rgba_premult const& color) noexcept {
  if (color.a == 0xFFU) {
    std::ranges::fill(dest, Pixel{color});  // An opaque color replaces the pixels.
    return;
  }
  if (color == rgba_premult{0, 0, 0, 0}) {
    return;  // A transparent color changes nothing.
  }
  color_pattern colors{};
  colors.fill(color);
  composite_pattern_row(dest, colors);
}

/// Composites a row of a monochrome bitmap onto a row of color pixels.
///
/// \tparam Pixel  The type of the destination pixels. It must provide a member function composite(rgba_premult const&)
///   that returns the result of compositing the supplied color over the pixel.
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

  auto const size = dest.size();
  auto index = std::size_t{0};
  // Individual pixels until we reach a byte boundary in the source.
  for (; index < size && src_x % 8U != 0U; ++index, ++src_x) {
    put(index, is_set(src_row[src_x / 8U], src_x));
  }
  // Now eight pixels at a time. Bytes that are all clear or all set are common (especially when rendering glyphs).
  // A run of them is composited with one color in a single call.
  while (index + 8U <= size) {
    auto const bits = src_row[src_x / 8U];
    if (bits == std::byte{0xFF} || bits == std::byte{0x00}) {
      auto run = 8U;
      while (index + run + 8U <= size && src_row[(src_x + run) / 8U] == bits) {
        run += 8U;
      }
      composite_row(dest.subspan(index, run), bits == std::byte{0xFF} ? foreground : background);
      index += run;
      src_x += run;
    } else {
      for (auto bit = 0U; bit < 8U; ++bit) {
        put(index + bit, is_set(bits, bit));
      }
      index += 8U;
      src_x += 8U;
    }
  }
  // The trailing pixels.
  for (; index < size; ++index, ++src_x) {
    put(index, is_set(src_row[src_x / 8U], src_x));
  }
}

/// Composites a row of a grayscale coverage bitmap onto a row of color pixels.
///
/// \tparam Pixel  The type of the destination pixels. It must provide a member function composite(rgba_premult const&)
///   that returns the result of compositing the supplied color over the pixel.
/// \param src  The source pixels: the opacity of the foreground color over the background color.
/// \param dest  The destination pixels. Must be the same size as src.
/// \param foreground  The color composited where the source is 0xFF.
/// \param background  The color composited where the source is 0x00.
template <typename Pixel>
void expand_gray_row(std::span<std::uint8_t const> const src, std::span<Pixel> const dest,
                     rgba_premult const& foreground, rgba_premult const& background) noexcept {
#if DRAW_NEON
  if constexpr (std::is_same_v<Pixel, rgba_premult>) {
    neon::expand_gray_row(src, dest, foreground, background);
    return;
  }
#endif  // DRAW_NEON
  scalar::expand_gray_row(src, dest, foreground, background);
}

}  // end namespace draw::details

#endif  // DRAW_COMPOSITE_ROWS_HPP
