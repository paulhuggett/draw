//===- include/draw/text.hpp ------------------------------*- mode: C++ -*-===//
//*  _            _    *
//* | |_ _____  _| |_  *
//* | __/ _ \ \/ / __| *
//* | ||  __/>  <| |_  *
//*  \__\___/_/\_\\__| *
//*                    *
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
#ifndef DRAW_TEXT_HPP
#define DRAW_TEXT_HPP

#include <array>
#include <cassert>
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <string_view>
#include <utility>

// icubaby dependency
#include "icubaby/icubaby.hpp"

// Local includes
#include "draw/font.hpp"
#include "draw/glyph_cache.hpp"
#include "draw/glyph_font.hpp"
#include "draw/types.hpp"

namespace draw {

namespace details {

template <glyph_font Font, typename DrawFn>
[[nodiscard]] constexpr coordinate scan_code_point(coordinate x, Font const& f, char32_t const code_point,
                                                   std::optional<char32_t> const prev_code_point, DrawFn&& draw) {
  x = static_cast<coordinate>(x + f.space_before(prev_code_point, code_point));
  std::invoke(std::forward<DrawFn>(draw), code_point, x);
  return static_cast<coordinate>(x + f.advance(code_point));
}

}  // end namespace details

/// Calls \p draw with each code point in a UTF-8 encoded string and the horizontal position of its glyph's origin.
///
/// \param f  The font in which the string is to be drawn
/// \param s  The UTF-8 encoded string
/// \param draw  A function called as draw(char32_t code_point, coordinate x) for each code point in \p s
/// \returns The total width of the string
template <glyph_font Font, typename DrawFn>
constexpr coordinate scan_string(Font const& f, std::u8string_view s, DrawFn draw) {
  auto x = coordinate{0};

  std::optional<char32_t> prev_cp;

  icubaby::t8_32 transcoder;
  std::array<char32_t, 1U> code_point_buffer{};

  auto const begin = std::begin(code_point_buffer);  // NOLINT(*-qualified-auto)
  for (auto const cu : s) {
    if (auto const it = transcoder(cu, begin); it != begin) {  // NOLINT(*-qualified-auto)
      // We have a code point.
      assert(std::distance(begin, it) == 1);
      x = details::scan_code_point(x, f, *begin, prev_cp, draw);
      prev_cp = *begin;
    }
  }
  if (auto const it = transcoder.end_cp(begin); it != begin) {  // NOLINT(*-qualified-auto)
    // We have a code point.
    assert(std::distance(begin, it) == 1);
    x = details::scan_code_point(x, f, *begin, prev_cp, draw);
  }

  return x;
}

/// Returns the advance width of the specified code-point in pixels. It does not include any inter-character
/// spacing allowance or kerning.
///
/// \param f  A font instance
/// \param code_point  The code point specifying the glyph to be drawn
/// \returns The width of the specified glyph
template <glyph_font Font>
constexpr coordinate char_width(Font const& f, char32_t code_point) {
  return f.advance(code_point);
}

template <glyph_font Font>
constexpr coordinate string_width(Font const& f, std::u8string_view s) {
  return scan_string(f, s, [](char32_t /*code_point*/, coordinate /*x*/) constexpr {
    // do nothing
  });
}

/// Renders an individual glyph.
///
/// \tparam Color  A color type
/// \param bitmap  The destination bitmap
/// \param gc  The glyph cache. Its pixel type must match the font's.
/// \param f  The font in which the character will be rendered
/// \param code_point  The code point specifying the glyph to be drawn
/// \param pos The pen position: the top of the line of text and the horizontal position of the glyph's origin
/// \param args  Passed to the destination bitmap's copy() member function after the glyph and its position. For
///   example, the foreground and background colors for an RGBA bitmap or a transfer_mode for a monochrome bitmap.
template <typename Color, glyph_font Font, typename... Args>
void draw_char(basic_bitmap<Color>& bitmap, basic_glyph_cache<typename Font::pixel_type>& gc, Font const& f,
               char32_t const code_point, point pos, Args&&... args) {
  if (pos.x > bitmap.width() || pos.y > bitmap.height()) {
    return;
  }
  auto const& image = gc.get(f, code_point);
  if (image.bitmap.width() == 0U || image.bitmap.height() == 0U) {
    return;  // Nothing to draw (for example, a space).
  }
  bitmap.copy(
      image.bitmap,
      point{.x = static_cast<coordinate>(pos.x + image.offset.x), .y = static_cast<coordinate>(pos.y + image.offset.y)},
      std::forward<Args>(args)...);
}

/// Renders a sequence of codepoints contained in a UTF-8 encoded string.
///
/// \tparam Color  A color type
/// \param bitmap  The destination bitmap
/// \param gc  The glyph cache. Its pixel type must match the font's.
/// \param f  The font in which the character will be rendered
/// \param s  The UTF-8 encoded string to be drawn
/// \param pos  The position for the first of the run of glyphs
/// \returns  The origin position \p pos with the x coordinate increased by the width of all the rendered glyphs.
template <typename Color, glyph_font Font, typename... Args>
point draw_string(basic_bitmap<Color>& bitmap, basic_glyph_cache<typename Font::pixel_type>& gc, Font const& f,
                  std::u8string_view s, point pos, Args&&... args) {
  coordinate const new_x = scan_string(f, s, [&args..., &bitmap, &gc, &f, &pos](char32_t code_point, coordinate x) {
    draw_char(bitmap, gc, f, code_point, {.x = static_cast<coordinate>(pos.x + x), .y = pos.y}, args...);
  });
  return {.x = static_cast<coordinate>(pos.x + new_x), .y = pos.y};
}

}  // end namespace draw

#endif  // DRAW_TEXT_HPP
