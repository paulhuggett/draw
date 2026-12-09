//===- include/draw/ft_font.hpp ---------------------------*- mode: C++ -*-===//
//*   __ _      __             _    *
//*  / _| |_   / _| ___  _ __ | |_  *
//* | |_| __| | |_ / _ \| '_ \| __| *
//* |  _| |_  |  _| (_) | | | | |_  *
//* |_|  \__| |_|  \___/|_| |_|\__| *
//*                                 *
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
#ifndef DRAW_FT_FONT_HPP
#define DRAW_FT_FONT_HPP

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>

#include "draw/glyph_font.hpp"
#include "draw/types.hpp"

// FreeType's handle types are pointers to these structures. Declaring them here means that clients of this header
// don't need FreeType's headers.
struct FT_LibraryRec_;
struct FT_FaceRec_;

namespace draw {

/// An error code returned by FreeType (an FT_Error).
using ft_error = int;

/// Owns an instance of the FreeType library. It must outlive every ft_font created from it.
class ft_library {
public:
  /// Creates an instance of the FreeType library.
  [[nodiscard]] static std::expected<ft_library, ft_error> create() noexcept;

  ft_library(ft_library const&) = delete;
  ft_library(ft_library&& other) noexcept;
  ~ft_library() noexcept;

  ft_library& operator=(ft_library const&) = delete;
  ft_library& operator=(ft_library&& other) noexcept;

  [[nodiscard]] FT_LibraryRec_* DRAW_NULLABLE get() const noexcept { return library_; }

private:
  explicit ft_library(FT_LibraryRec_* DRAW_NONNULL library) noexcept : library_{library} {}

  FT_LibraryRec_* DRAW_NULLABLE library_ = nullptr;
};

/// A scalable font, such as a TrueType font, at a particular pixel size whose glyphs are rendered by FreeType.
///
/// A code point for which the font has no glyph is drawn using the glyph for U+25A1 WHITE SQUARE if it has one,
/// otherwise the font's "missing glyph" glyph.
///
/// \tparam Color  The pixel type of rendered glyphs. With bool, glyphs are rendered with one bit per pixel and
///   hinted for monochrome output. With std::uint8_t, they are anti-aliased: each pixel holds the glyph's coverage
///   of that pixel (0x00 to 0xFF). Both are hinted by the font's own TrueType instructions; FreeType's auto-hinter is
///   not used.
template <typename Color>
class basic_ft_font {
public:
  using pixel_type = Color;

  /// Opens a font held in memory.
  ///
  /// \param library  The FreeType library instance. It must outlive the font.
  /// \param data  The contents of a font file. It is used in place (not copied), so it must outlive the font.
  /// \param id  The font's cache ID. It must differ from the cache IDs of any other fonts sharing a glyph cache.
  /// \param pixel_height  The nominal height of the font in pixels (its em size).
  /// \returns The font or a FreeType error code
  [[nodiscard]] static std::expected<basic_ft_font, ft_error> create(ft_library const& library,
                                                                     std::span<std::uint8_t const> data,
                                                                     std::uint8_t id,
                                                                     std::uint16_t pixel_height) noexcept;

  basic_ft_font(basic_ft_font const&) = delete;
  basic_ft_font(basic_ft_font&& other) noexcept;
  ~basic_ft_font() noexcept;

  basic_ft_font& operator=(basic_ft_font const&) = delete;
  basic_ft_font& operator=(basic_ft_font&& other) noexcept;

  /// The distance in pixels from the top of a line of text to its baseline.
  [[nodiscard]] constexpr coordinate ascender() const noexcept { return ascender_; }
  /// The distance in pixels between the baselines of consecutive lines of text.
  [[nodiscard]] constexpr coordinate line_height() const noexcept { return line_height_; }

  // The members below allow the font to be used by the glyph cache and text functions. See the glyph_font concept.

  /// Returns the value used to distinguish this font's glyphs in a glyph cache.
  [[nodiscard]] constexpr std::uint8_t cache_id() const noexcept { return id_; }
  /// Returns the number of bytes required to hold the largest glyph in the font.
  [[nodiscard]] std::size_t glyph_store_size() const noexcept;
  /// Returns the kerning adjustment in pixels between the glyphs for \p prev_code_point and \p code_point, or 0 if
  /// \p prev_code_point is std::nullopt.
  [[nodiscard]] coordinate space_before(std::optional<char32_t> prev_code_point, char32_t code_point) const noexcept;
  /// Returns the advance width of the glyph for \p code_point in pixels.
  [[nodiscard]] coordinate advance(char32_t code_point) const noexcept;
  /// Renders the glyph for \p code_point into the supplied store.
  ///
  /// \param code_point  The code point whose glyph is to be rendered
  /// \param store  Memory to hold the glyph's bitmap; at least glyph_store_size() bytes
  /// \returns The rendered glyph. A glyph with no outline (such as a space) produces an empty bitmap.
  [[nodiscard]] basic_glyph_image<Color> render(char32_t code_point, std::span<std::byte> store) const noexcept;

private:
  basic_ft_font(FT_FaceRec_* DRAW_NONNULL face, std::uint8_t id) noexcept;

  /// Returns the index of the glyph used to draw \p code_point.
  [[nodiscard]] unsigned glyph_index(char32_t code_point) const noexcept;

  FT_FaceRec_* DRAW_NULLABLE face_ = nullptr;
  std::uint8_t id_ = 0U;
  /// The width and height in pixels of the largest glyph that will be rendered. Any part of a glyph beyond these
  /// bounds is clipped.
  std::uint16_t max_width_ = 0U;
  std::uint16_t max_height_ = 0U;
  coordinate ascender_ = 0;
  coordinate line_height_ = 0;
};

// The two instantiations are defined in ft_font.cpp.
extern template class basic_ft_font<bool>;
extern template class basic_ft_font<std::uint8_t>;

/// A FreeType font whose glyphs are rendered with one bit per pixel.
using ft_font = basic_ft_font<bool>;
/// A FreeType font whose glyphs are anti-aliased, with eight bits of coverage per pixel.
using ft_gray_font = basic_ft_font<std::uint8_t>;

static_assert(glyph_font<ft_font>);
static_assert(glyph_font<ft_gray_font>);

}  // end namespace draw

#endif  // DRAW_FT_FONT_HPP
