//===- include/draw/glyph_font.hpp ------------------------*- mode: C++ -*-===//
//*        _             _        __             _    *
//*   __ _| |_   _ _ __ | |__    / _| ___  _ __ | |_  *
//*  / _` | | | | | '_ \| '_ \  | |_ / _ \| '_ \| __| *
//* | (_| | | |_| | |_) | | | | |  _| (_) | | | | |_  *
//*  \__, |_|\__, | .__/|_| |_| |_|  \___/|_| |_|\__| *
//*  |___/   |___/|_|                                 *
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
#ifndef DRAW_GLYPH_FONT_HPP
#define DRAW_GLYPH_FONT_HPP

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "draw/gray_bitmap.hpp"
#include "draw/mono_bitmap.hpp"
#include "draw/types.hpp"

namespace draw {

/// A rendered glyph as held by the glyph cache.
///
/// \tparam Color  The bitmap's pixel type: bool for one bit per pixel, std::uint8_t for eight bits of coverage per
///   pixel.
template <typename Color>
struct basic_glyph_image {
  /// The glyph's pixels.
  basic_bitmap<Color> bitmap;
  /// The position of the top-left corner of the bitmap relative to the pen position. The pen's y coordinate is the
  /// top of the line of text; its x coordinate is the horizontal position of the glyph's origin.
  point offset{};
};

/// A glyph rendered with one bit per pixel.
using glyph_image = basic_glyph_image<bool>;
/// A glyph rendered with eight bits per pixel. Each pixel is the glyph's coverage of that pixel: 0x00 is not
/// covered at all, 0xFF entirely covered.
using gray_glyph_image = basic_glyph_image<std::uint8_t>;

/// The requirements for a font whose glyphs can be drawn by draw_char() and draw_string() and held by the glyph
/// cache.
///
/// - pixel_type: The pixel type of the font's rendered glyphs (bool or std::uint8_t).
/// - cache_id(): A value which distinguishes this font from the others whose glyphs share a glyph cache.
/// - glyph_store_size(): The number of bytes required to hold the largest of the font's rendered glyphs.
/// - space_before(prev, cp): The number of pixels by which the pen is moved before drawing code point cp when it
///   follows code point prev (or begins a string when prev is empty). This includes any kerning adjustment.
/// - advance(cp): The number of pixels by which the pen is moved after drawing code point cp.
/// - render(cp, store): Renders code point cp into the supplied store, which is at least glyph_store_size() bytes
///   long. Every byte of the store used by the returned bitmap must be written.
template <typename Font>
concept glyph_font = requires(Font const& f, char32_t const code_point, std::optional<char32_t> const prev,
                              std::span<std::byte> const store) {
  typename Font::pixel_type;
  { f.cache_id() } -> std::convertible_to<std::uint8_t>;
  { f.glyph_store_size() } -> std::convertible_to<std::size_t>;
  { f.space_before(prev, code_point) } -> std::convertible_to<coordinate>;
  { f.advance(code_point) } -> std::convertible_to<coordinate>;
  { f.render(code_point, store) } -> std::same_as<basic_glyph_image<typename Font::pixel_type>>;
};

}  // end namespace draw

#endif  // DRAW_GLYPH_FONT_HPP
