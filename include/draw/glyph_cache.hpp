//===- include/draw/glyph_cache.hpp -----------------------*- mode: C++ -*-===//
//*        _             _                      _           *
//*   __ _| |_   _ _ __ | |__     ___ __ _  ___| |__   ___  *
//*  / _` | | | | | '_ \| '_ \   / __/ _` |/ __| '_ \ / _ \ *
//* | (_| | | |_| | |_) | | | | | (_| (_| | (__| | | |  __/ *
//*  \__, |_|\__, | .__/|_| |_|  \___\__,_|\___|_| |_|\___| *
//*  |___/   |___/|_|                                       *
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
#ifndef DRAW_GLYPH_CACHE_HPP
#define DRAW_GLYPH_CACHE_HPP

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <ranges>
#include <span>
#include <type_traits>

// icubaby dependency
#include "icubaby/icubaby.hpp"

// Local includes
#include "draw/font.hpp"
#include "draw/glyph_font.hpp"
#include "draw/gray_bitmap.hpp"
#include "draw/mono_bitmap.hpp"
#include "draw/plru_cache.hpp"

namespace draw {

namespace details {

/// The font type held by a range of fonts or of references to fonts.
template <std::ranges::input_range Range>
using range_font_t =
    std::remove_cvref_t<std::unwrap_reference_t<std::ranges::range_value_t<std::remove_cvref_t<Range>>>>;

}  // end namespace details

/// A font whose glyphs are rendered with pixels of type Color.
template <typename Font, typename Color>
concept glyph_font_of = glyph_font<Font> && std::same_as<typename Font::pixel_type, Color>;

/// Holds a small number of recently drawn glyphs. Each glyph occupies one of a fixed number of equally sized slots
/// in a block of memory supplied by the caller. Glyphs from more than one font may share a cache provided that the
/// fonts have distinct cache IDs, that they render glyphs with the same pixel type, and that the slots are large
/// enough for the glyphs of every font.
///
/// \tparam Color  The pixel type of the cached glyphs: bool for one bit per pixel, std::uint8_t for eight bits of
///   coverage per pixel.
template <typename Color>
class basic_glyph_cache {
private:
  template <std::ranges::input_range FontsRange>
  [[nodiscard]] static constexpr std::size_t get_store_size(FontsRange&& fonts) noexcept {
    using font_type = details::range_font_t<FontsRange>;
    return std::ranges::max(std::forward<FontsRange>(fonts) | std::views::transform([](auto const& f) {
                              return static_cast<font_type const&>(f).glyph_store_size();
                            }));
  }

public:
  using image_type = basic_glyph_image<Color>;

  /// Creates a cache whose slots are large enough for the glyphs of every font in a range.
  template <std::ranges::input_range Range>
    requires glyph_font_of<details::range_font_t<Range>, Color>
  constexpr basic_glyph_cache(Range&& fonts, std::span<std::byte> const& store) noexcept
      : basic_glyph_cache(get_store_size(std::forward<Range>(fonts)), store) {}

  /// Creates a cache whose slots are large enough for the glyphs of a single font.
  template <glyph_font_of<Color> Font>
  constexpr basic_glyph_cache(Font const& f, std::span<std::byte> const& store) noexcept
      : basic_glyph_cache(f.glyph_store_size(), store) {}

  /// Creates a cache with slots of the given size. Use this when the cache will hold glyphs from fonts of different
  /// types.
  ///
  /// \param slot_size  The number of bytes in each slot: the largest glyph_store_size() of the fonts to be cached
  /// \param store  Memory for the cached glyphs: at least get_size(slot_size) bytes
  constexpr basic_glyph_cache(std::size_t const slot_size, std::span<std::byte> const& store) noexcept
      : store_size_{slot_size}, store_{store} {
    assert(store_.size_bytes() >= get_size(slot_size) && "The glyph cache store is too small");
  }

  /// Returns the rendered glyph for \p code_point in font \p f, rendering it if it is not in the cache.
  ///
  /// The returned reference remains valid until the next call to get().
  template <glyph_font_of<Color> Font>
  [[nodiscard]] image_type const& get(Font const& f, char32_t const code_point) {
    assert(f.glyph_store_size() <= store_size_ && "The font's glyphs are too large for this cache");
    auto const key =
        (static_cast<std::uint32_t>(f.cache_id()) << icubaby::code_point_bits) | static_cast<std::uint32_t>(code_point);
    return cache_.access(key, [this, &f, code_point](std::uint32_t const /*key*/, std::size_t const index) {
      // Called when the glyph was not found in the cache.
      return f.render(code_point, this->slot(index));
    });
  }

  /// Returns the number of bytes of store needed for a cache holding glyphs from a range of fonts.
  template <std::ranges::input_range FontsRange>
    requires glyph_font_of<details::range_font_t<FontsRange>, Color>
  [[nodiscard]] static constexpr std::size_t get_size(FontsRange&& fonts) noexcept {
    return get_size(basic_glyph_cache::get_store_size(std::forward<FontsRange>(fonts)));
  }
  /// Returns the number of bytes of store needed for a cache holding glyphs from a single font.
  template <glyph_font_of<Color> Font>
  [[nodiscard]] static constexpr std::size_t get_size(Font const& f) noexcept {
    return get_size(f.glyph_store_size());
  }
  /// Returns the number of bytes of store needed for a cache whose slots are \p slot_size bytes.
  [[nodiscard]] static constexpr std::size_t get_size(std::size_t const slot_size) noexcept {
    return decltype(cache_)::max_size() * slot_size;
  }

private:
  /// Returns the memory for the cache slot with the given index.
  [[nodiscard]] std::span<std::byte> slot(std::size_t const index) const noexcept {
    assert((index + 1U) * store_size_ <= store_.size() && "The slot is not within the store");
    return store_.subspan(index * store_size_, store_size_);
  }

  /// The size of the largest glyph that can be held by the cache.
  std::size_t store_size_;
  /// A block of memory that is large enough to contain a full cache of the largest glyph in the font.
  std::span<std::byte> store_;
  plru_cache<std::uint32_t, image_type, 8U, 2U> cache_;
};

/// A cache of glyphs rendered with one bit per pixel.
using glyph_cache = basic_glyph_cache<bool>;
/// A cache of glyphs rendered with eight bits of coverage per pixel.
using gray_glyph_cache = basic_glyph_cache<std::uint8_t>;

}  // end namespace draw

#endif  // DRAW_GLYPH_CACHE_HPP
