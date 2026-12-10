//===- lib/ft_font.cpp ----------------------------------------------------===//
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
#include "draw/ft_font.hpp"

// Standard library
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>

// FreeType
#include <freetype/freetype.h>
#include <freetype/ftadvanc.h>
#include <freetype/ftoutln.h>
#include <ft2build.h>

// Local includes
#include "draw/font.hpp"
#include "draw/glyph_font.hpp"
#include "draw/gray_bitmap.hpp"
#include "draw/mono_bitmap.hpp"
#include "draw/types.hpp"

static_assert(std::is_same_v<FT_Error, draw::ft_error>);
static_assert(std::is_same_v<FT_Library, FT_LibraryRec_*>);
static_assert(std::is_same_v<FT_Face, FT_FaceRec_*>);

namespace {

/// Rounds a 26.6 fixed-point value down to a whole number of pixels.
[[nodiscard]] constexpr FT_Pos floor_26_6(FT_Pos const v) noexcept {
  // Masking off the six fraction bits rounds toward negative infinity, including for negative values, because C++20
  // guarantees a two's complement representation. This is FreeType's own FT_PIX_FLOOR().
  // NOLINTNEXTLINE(hicpp-signed-bitwise)
  return v & ~FT_Pos{63};
}
/// Rounds a 26.6 fixed-point value up to a whole number of pixels.
[[nodiscard]] constexpr FT_Pos ceil_26_6(FT_Pos const v) noexcept {
  return floor_26_6(v + 63);
}
/// Converts a 26.6 fixed-point value that is a whole number of pixels to an integer.
[[nodiscard]] constexpr FT_Pos pixels_26_6(FT_Pos const v) noexcept {
  assert(v % 64 == 0 && "Expected a whole number of pixels");
  return v / 64;
}

template <typename To, typename From>
[[nodiscard]] constexpr To clamp_to(From const v) noexcept {
  return static_cast<To>(std::clamp(v, static_cast<From>(std::numeric_limits<To>::min()),
                                    static_cast<From>(std::numeric_limits<To>::max())));
}

/// The properties of glyph rendering that depend on the pixel type.
///
/// The load flags are used both to render glyphs and to obtain their advance widths so that text layout agrees with
/// the rendered glyphs. Embedded bitmaps are ignored because glyph outlines are always rendered.
template <typename Color>
struct traits;
template <>
struct traits<bool> {
  using bitmap_type = draw::mono_bitmap;
  /// Hints for monochrome output.
  static constexpr FT_Int32 load_flags = FT_LOAD_TARGET_MONO | FT_LOAD_NO_BITMAP;
  static constexpr unsigned char pixel_mode = FT_PIXEL_MODE_MONO;
  static constexpr decltype(FT_Bitmap::num_grays) num_grays = 2;
  [[nodiscard]] static constexpr std::span<std::byte> pixels(std::span<std::byte> const store) noexcept {
    return store;
  }
};
template <>
struct traits<std::uint8_t> {
  using bitmap_type = draw::gray_bitmap;
  /// Hints with the font's own instructions. FreeType's TrueType interpreter (version 40) applies them mostly in the
  /// vertical direction, which keeps glyph shapes close to their design. The auto-hinter is not built (see
  /// draw_ftmodule.h), so FT_LOAD_NO_AUTOHINT just makes the choice explicit.
  static constexpr FT_Int32 load_flags = FT_LOAD_TARGET_NORMAL | FT_LOAD_NO_AUTOHINT | FT_LOAD_NO_BITMAP;
  static constexpr unsigned char pixel_mode = FT_PIXEL_MODE_GRAY;
  static constexpr decltype(FT_Bitmap::num_grays) num_grays = 256;
  [[nodiscard]] static std::span<std::uint8_t> pixels(std::span<std::byte> const store) noexcept {
    // std::byte and std::uint8_t (unsigned char) may alias one another.
    return {reinterpret_cast<std::uint8_t*>(store.data()), store.size()};
  }
};

}  // end anonymous namespace

namespace draw {

std::expected<ft_library, ft_error> ft_library::create() noexcept {
  FT_Library library = nullptr;
  if (FT_Error const error = FT_Init_FreeType(&library); error != FT_Err_Ok) {
    return std::unexpected{error};  // LCOV_EXCL_LINE
  }
  return ft_library{library};
}

ft_library::ft_library(ft_library&& other) noexcept : library_{std::exchange(other.library_, nullptr)} {
}

ft_library::~ft_library() noexcept {
  if (library_ != nullptr) {
    FT_Done_FreeType(library_);
  }
}

ft_library& ft_library::operator=(ft_library&& other) noexcept {
  if (this != &other) {
    if (library_ != nullptr) {
      FT_Done_FreeType(library_);
    }
    library_ = std::exchange(other.library_, nullptr);
  }
  return *this;
}

template <typename Color>
std::expected<basic_ft_font<Color>, ft_error> basic_ft_font<Color>::create(ft_library const& library,
                                                                           std::span<std::uint8_t const> const data,
                                                                           std::uint8_t const id,
                                                                           std::uint16_t const pixel_height) noexcept {
  assert(library.get() != nullptr && "The FreeType library has been moved from");
  if (pixel_height == 0U) {
    return std::unexpected{FT_Err_Invalid_Pixel_Size};
  }
  if (data.size() > static_cast<std::size_t>(std::numeric_limits<FT_Long>::max())) {
    return std::unexpected{FT_Err_Invalid_Argument};  // LCOV_EXCL_LINE
  }
  FT_Face face = nullptr;
  if (FT_Error const error =
          FT_New_Memory_Face(library.get(), data.data(), static_cast<FT_Long>(data.size()), 0, &face);
      error != FT_Err_Ok) {
    return std::unexpected{error};
  }
  // From here on, the font instance owns the face and will release it.
  basic_ft_font result{face, id};
  if (!FT_IS_SCALABLE(face)) {
    return std::unexpected{FT_Err_Invalid_File_Format};  // LCOV_EXCL_LINE
  }
  if (FT_Error const error = FT_Set_Pixel_Sizes(face, 0, pixel_height); error != FT_Err_Ok) {
    return std::unexpected{error};  // LCOV_EXCL_LINE
  }

  FT_Size_Metrics const& metrics = face->size->metrics;
  // For scalable fonts, FreeType rounds the ascender up and the descender down to whole pixels.
  result.ascender_ = clamp_to<coordinate>(pixels_26_6(ceil_26_6(metrics.ascender)));
  result.line_height_ = clamp_to<coordinate>(pixels_26_6(ceil_26_6(metrics.height)));

  // The font's bounding box encloses every glyph. Hinting can move a glyph's outline slightly, so allow an extra pixel
  // on each side.
  constexpr auto hinting_allowance = FT_Pos{2};
  FT_BBox const& bbox = face->bbox;
  auto const x_min = floor_26_6(FT_MulFix(bbox.xMin, metrics.x_scale));
  auto const x_max = ceil_26_6(FT_MulFix(bbox.xMax, metrics.x_scale));
  auto const y_min = floor_26_6(FT_MulFix(bbox.yMin, metrics.y_scale));
  auto const y_max = ceil_26_6(FT_MulFix(bbox.yMax, metrics.y_scale));
  // A glyph is limited to the range of a coordinate.
  constexpr auto max_size = static_cast<FT_Pos>(std::numeric_limits<coordinate>::max());
  result.max_width_ =
      static_cast<std::uint16_t>(std::clamp(pixels_26_6(x_max - x_min) + hinting_allowance, FT_Pos{1}, max_size));
  result.max_height_ =
      static_cast<std::uint16_t>(std::clamp(pixels_26_6(y_max - y_min) + hinting_allowance, FT_Pos{1}, max_size));
  return result;
}

template <typename Color>
basic_ft_font<Color>::basic_ft_font(FT_FaceRec_* const face, std::uint8_t const id) noexcept : face_{face}, id_{id} {
}

template <typename Color>
basic_ft_font<Color>::basic_ft_font(basic_ft_font&& other) noexcept
    : face_{std::exchange(other.face_, nullptr)},
      id_{other.id_},
      max_width_{other.max_width_},
      max_height_{other.max_height_},
      ascender_{other.ascender_},
      line_height_{other.line_height_} {
}

template <typename Color>
basic_ft_font<Color>::~basic_ft_font() noexcept {
  if (face_ != nullptr) {
    FT_Done_Face(face_);
  }
}

template <typename Color>
auto basic_ft_font<Color>::operator=(basic_ft_font&& other) noexcept -> basic_ft_font& {
  if (this != &other) {
    if (face_ != nullptr) {
      FT_Done_Face(face_);
    }
    face_ = std::exchange(other.face_, nullptr);
    id_ = other.id_;
    max_width_ = other.max_width_;
    max_height_ = other.max_height_;
    ascender_ = other.ascender_;
    line_height_ = other.line_height_;
  }
  return *this;
}

template <typename Color>
std::size_t basic_ft_font<Color>::glyph_store_size() const noexcept {
  return traits<Color>::bitmap_type::required_store_size(max_width_, max_height_);
}

template <typename Color>
unsigned basic_ft_font<Color>::glyph_index(char32_t const code_point) const noexcept {
  assert(face_ != nullptr && "The font has been moved from");
  if (FT_UInt const index = FT_Get_Char_Index(face_, code_point); index != 0U) {
    return index;
  }
  // Glyph 0 is the font's "missing glyph" glyph.
  return FT_Get_Char_Index(face_, white_square);
}

template <typename Color>
coordinate basic_ft_font<Color>::space_before(std::optional<char32_t> const prev_code_point,
                                              char32_t const code_point) const noexcept {
  assert(face_ != nullptr && "The font has been moved from");
  if (!prev_code_point.has_value() || !FT_HAS_KERNING(face_)) {
    return 0;
  }
  FT_Vector delta{};
  if (FT_Get_Kerning(face_, this->glyph_index(*prev_code_point), this->glyph_index(code_point), FT_KERNING_DEFAULT,
                     &delta) != FT_Err_Ok) {
    return 0;  // LCOV_EXCL_LINE
  }
  // FT_KERNING_DEFAULT produces a distance that is a whole number of pixels.
  return clamp_to<coordinate>(pixels_26_6(floor_26_6(delta.x)));
}

template <typename Color>
coordinate basic_ft_font<Color>::advance(char32_t const code_point) const noexcept {
  assert(face_ != nullptr && "The font has been moved from");
  FT_Fixed advance = 0;  // A 16.16 fixed-point value.
  if (FT_Get_Advance(face_, this->glyph_index(code_point), traits<Color>::load_flags, &advance) != FT_Err_Ok) {
    return 0;  // LCOV_EXCL_LINE
  }
  return clamp_to<coordinate>((advance + 0x8000) / 0x10000);
}

template <typename Color>
basic_glyph_image<Color> basic_ft_font<Color>::render(char32_t const code_point,
                                                      std::span<std::byte> const store) const noexcept {
  using bitmap_type = typename traits<Color>::bitmap_type;
  assert(face_ != nullptr && "The font has been moved from");
  assert(store.size() >= this->glyph_store_size() && "The glyph store is too small");
  auto const pixels = traits<Color>::pixels(store);
  FT_GlyphSlot const slot = face_->glyph;
  if (FT_Load_Glyph(face_, this->glyph_index(code_point), traits<Color>::load_flags) != FT_Err_Ok ||
      slot->format != FT_GLYPH_FORMAT_OUTLINE) {
    return {};  // LCOV_EXCL_LINE
  }
  FT_Outline& outline = slot->outline;
  FT_BBox cbox{};
  FT_Outline_Get_CBox(&outline, &cbox);
  auto const x_min = floor_26_6(cbox.xMin);
  auto const y_max = ceil_26_6(cbox.yMax);
  auto const width =
      static_cast<std::uint16_t>(std::min(pixels_26_6(ceil_26_6(cbox.xMax) - x_min), FT_Pos{max_width_}));
  auto const height =
      static_cast<std::uint16_t>(std::min(pixels_26_6(y_max - floor_26_6(cbox.yMin)), FT_Pos{max_height_}));
  if (width == 0U || height == 0U) {
    return {};  // An empty glyph: there is nothing to draw.
  }

  bitmap_type const bitmap{pixels, width, height};
  auto const used = pixels.first(bitmap_type::required_store_size(width, height));
  // FreeType only writes the pixels covered by the glyph so the bitmap must start out clear.
  std::ranges::fill(used, typename decltype(used)::value_type{0});

  // Rendering covers outline coordinates from (0,0) to (width,height) with y increasing upwards. Move the outline so
  // that its top-left corner is at the top-left of the bitmap. Anything beyond the bitmap's right or bottom edges is
  // clipped.
  FT_Outline_Translate(&outline, -x_min, -(y_max - (FT_Pos{height} * 64)));
  FT_Bitmap target{};
  target.rows = height;
  target.width = width;
  target.pitch = static_cast<int>(bitmap.stride());  // Positive: the first row is the top of the glyph.
  target.buffer = reinterpret_cast<unsigned char*>(used.data());
  target.num_grays = traits<Color>::num_grays;
  target.pixel_mode = traits<Color>::pixel_mode;
  if (FT_Outline_Get_Bitmap(slot->library, &outline, &target) != FT_Err_Ok) {
    return {};  // LCOV_EXCL_LINE
  }
  return basic_glyph_image<Color>{.bitmap = bitmap,
                                  .offset = point{.x = clamp_to<coordinate>(pixels_26_6(x_min)),
                                                  .y = clamp_to<coordinate>(ascender_ - pixels_26_6(y_max))}};
}

template class basic_ft_font<bool>;
template class basic_ft_font<std::uint8_t>;

}  // end namespace draw
