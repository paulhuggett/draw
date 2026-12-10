//===- include/draw/font.hpp ------------------------------*- mode: C++ -*-===//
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
#ifndef DRAW_FONT_HPP
#define DRAW_FONT_HPP

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>
#include <unordered_map>

#include "draw/glyph_font.hpp"
#include "draw/iumap.hpp"
#include "draw/types.hpp"

namespace draw {

namespace details {

/// The hash function used for the glyph container. This is intended to be a perfect hash: the result for
/// every code-point is unique and less than the container's capacity.
struct glyph_hasher {
  constexpr std::size_t operator()(std::uint32_t const cp) const noexcept {
    switch (cp) {
    // The following two code-points are mapped to missing glyphs.
    case 0x25a1: return 127;  // WHITE SQUARE
    case 0xfffd:
      return 144;  // REPLACEMENT CHARACTER
    // Most code point map directly to their hash.
    default: return cp;
    }
  }
};

}  // end namespace details

constexpr auto white_square = std::uint32_t{0x25A1U};

struct kerning_pair {
  /// Code point of the preceding glyph
  std::uint32_t preceding : 21;
  std::uint32_t pad : 3;
  std::uint32_t distance : 8;

  friend constexpr bool operator==(kerning_pair const&, kerning_pair const&) noexcept = default;
};

/// Trivial_span is roughly equivalent to std::span<> but is a trivial type so that it can be used
/// as an argument to a constexpr iumap.
template <typename T>
struct trivial_span {
  using element_type = T;
  using value_type = std::remove_cv_t<T>;
  using size_type = std::size_t;
  using difference_type = std::ptrdiff_t;
  using pointer = T* DRAW_NONNULL;
  using const_pointer = T const* DRAW_NONNULL;
  using reference = T&;
  using const_reference = T const&;
  using iterator = pointer;
  using const_iterator = const_pointer;

  T* DRAW_NONNULL data_;
  std::size_t size_;

  [[nodiscard]] constexpr pointer data() const noexcept { return data_; }
  [[nodiscard]] constexpr std::size_t size() const noexcept { return size_; }
  [[nodiscard]] constexpr bool empty() const noexcept { return size_ == 0U; }

  [[nodiscard]] constexpr iterator begin() noexcept { return data_; }
  [[nodiscard]] constexpr const_iterator begin() const noexcept { return data_; }
  [[nodiscard]] constexpr const_iterator cbegin() const noexcept { return data_; }

  [[nodiscard]] constexpr iterator end() noexcept { return data_ + size_; }
  [[nodiscard]] constexpr const_iterator end() const noexcept { return data_ + size_; }
  [[nodiscard]] constexpr const_iterator cend() const noexcept { return data_ + size_; }

  [[nodiscard]] constexpr reference operator[](size_type idx) const { return *(data_ + idx); }

  template <std::size_t Size>
  [[nodiscard]] static constexpr trivial_span from_array(std::array<T const, Size> const& arr) noexcept {
    return {.data_ = arr.data(), .size_ = Size};
  }
  template <std::size_t Size>
  [[nodiscard]] static constexpr trivial_span from_array(std::array<std::remove_const_t<T>, Size> const& arr) noexcept {
    return {.data_ = arr.data(), .size_ = Size};
  }
};
static_assert(std::is_trivial_v<trivial_span<int>>,
              "The trivial_span<> type must be trivial so that glyph_map can be constexpr");

struct glyph {
  trivial_span<kerning_pair const> kerns;
  trivial_span<std::byte const> bm;
};
static_assert(std::is_trivial_v<glyph>, "The glyph type must be trivial so that glyph_map can be constexpr");

// The glyphs in a font are always a multiple of 8 pixels tall as given by the font's 'height'
// member. The glyph data consists of an array of bytes which are grouped according to the font height: a
// height of 2 implies groups of 2 bytes each representing 8 pixels; a height of 4 indicates
// groups of 4 bytes give a total of 32 pixels per group. Each group of bytes represents a single
// column of pixels in the font. The least significant bit in each byte holds the pixel value for
// the smallest y position.
struct font {
  // NOLINTBEGIN(misc-non-private-member-variables-in-classes)
  std::uint8_t id = 0U;  ///< A unique ID for the font
  std::uint8_t baseline = 0U;
  std::uint8_t widest = 0U;       ///< The width in pixels of the widest glyph in the font.
  std::uint8_t height : 4 = 0U;   ///< Height of a glyph (measured in bytes rather than pixels).
  std::uint8_t spacing : 4 = 0U;  ///< The default number of pixels between glyphs (before kerning adjustment).

  using glyph_map = iumap<std::uint32_t, glyph, 256U, details::glyph_hasher>;
  glyph_map glyphs;
  // NOLINTEND(misc-non-private-member-variables-in-classes)

  /// Returns the width of the specified glyph in pixels. It does not include any inter-character spacing allowance.
  ///
  /// \param g  The glph
  /// \returns The width of the specified glyph
  [[nodiscard]] constexpr std::uint16_t width(glyph const& g) const noexcept {
    return static_cast<std::uint16_t>(g.bm.size() / this->height);
  }

  [[nodiscard]] constexpr glyph const* DRAW_NONNULL find_glyph(char32_t const code_point) const {
    assert(!glyphs.empty());
    auto pos = glyphs.find(code_point);
    if (auto const end = glyphs.end(); pos == end) {
      pos = glyphs.find(white_square);
      if (pos == end) {
        // We've got no definition for the requested code point and no definition for U+25A1 (WHITE SQUARE). Last resort
        // is the first glyph.
        pos = glyphs.begin();
      }
    }
    return &pos->second;
  }

  // The members below allow the font to be used by the glyph cache and text functions. See the glyph_font concept.

  /// Glyphs are rendered with one bit per pixel.
  using pixel_type = bool;

  /// Returns the value used to distinguish this font's glyphs in a glyph cache.
  [[nodiscard]] constexpr std::uint8_t cache_id() const noexcept { return id; }

  /// Returns the number of bytes required to hold the largest glyph in the font.
  [[nodiscard]] constexpr std::size_t glyph_store_size() const noexcept {
    std::size_t const stride = (widest + 7U) / 8U;
    auto const pixel_height = height * 8U;
    return stride * pixel_height;
  }

  /// Returns the number of pixels between the preceding glyph and the glyph for \p code_point, allowing for any
  /// kerning between them. There is no space before the first glyph of a string.
  ///
  /// \param prev_code_point  The preceding code point or std::nullopt if \p code_point begins a string
  /// \param code_point  The code point being drawn
  [[nodiscard]] constexpr coordinate space_before(std::optional<char32_t> const prev_code_point,
                                                  char32_t const code_point) const {
    if (!prev_code_point.has_value()) {
      return 0;
    }
    auto space = static_cast<coordinate>(spacing);
    auto const& kerns = find_glyph(code_point)->kerns;
    if (auto const kern_pos = std::ranges::find_if(
            kerns, [&prev_code_point](kerning_pair const& kp) { return kp.preceding == *prev_code_point; });
        kern_pos != std::end(kerns)) {
      space = static_cast<coordinate>(space - static_cast<coordinate>(kern_pos->distance));
    }
    return space;
  }

  /// Returns the width of the glyph for \p code_point in pixels. It does not include any inter-character spacing.
  [[nodiscard]] constexpr coordinate advance(char32_t const code_point) const {
    return static_cast<coordinate>(width(*find_glyph(code_point)));
  }

  /// Renders the glyph for \p code_point into the supplied store.
  ///
  /// \param code_point  The code point whose glyph is to be rendered
  /// \param store  Memory to hold the glyph's bitmap; at least glyph_store_size() bytes
  /// \returns The rendered glyph
  [[nodiscard]] glyph_image render(char32_t code_point, std::span<std::byte> store) const;
};

static_assert(glyph_font<font>);

constexpr std::array<kerning_pair const, 0> empty_kern;

}  // end namespace draw

#endif  // DRAW_FONT_HPP
