//===- unit_tests/test_rgb565_bitmap.cpp ----------------------------------===//
//*            _    ____   __  ____    _     _ _                          *
//*  _ __ __ _| |__| ___| / /_| ___|  | |__ (_) |_ _ __ ___   __ _ _ __   *
//* | '__/ _` | '_ \___ \| '_ \___ \  | '_ \| | __| '_ ` _ \ / _` | '_ \  *
//* | | | (_| | |_) |__) | (_) |__) | | |_) | | |_| | | | | | (_| | |_) | *
//* |_|  \__, |_.__/____/ \___/____/  |_.__/|_|\__|_| |_| |_|\__,_| .__/  *
//*      |___/                                                    |_|     *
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

// DUT
#include "draw/basic_bitmap.hpp"
#include "draw/rgb565_bitmap.hpp"

// Standard library
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <ostream>
#include <ranges>
#include <tuple>
#include <utility>
#include <vector>

// Google test/mock
#include <gmock/gmock.h>
#include <gtest/gtest.h>

// Local includes
#include "create_bitmap.hpp"
#include "draw/font.hpp"
#include "draw/glyph_cache.hpp"
#include "draw/gray_bitmap.hpp"
#include "draw/mono_bitmap.hpp"
#include "draw/rgba_bitmap.hpp"
#include "draw/rgba_pen.hpp"
#include "draw/text.hpp"
#include "draw/types.hpp"

using testing::ElementsAre;
using testing::ElementsAreArray;
using namespace draw::literals;

namespace draw {

// Tells Google Test how to print a color when an expectation fails.
void PrintTo(rgb565 const& c, std::ostream* os);

}  // end namespace draw

namespace {

using draw::rgb565;
using draw::rgba;
using draw::rgba_pen;

constexpr rgb565 o{};        // Untouched (black)
constexpr rgb565 X{0xFFFF};  // White
constexpr rgb565 R{0xF800};  // Red
constexpr rgb565 U{0x001F};  // Blue

constexpr rgba red{.r = 0xFF, .g = 0x00, .b = 0x00, .a = 0xFF};
constexpr rgba blue{.r = 0x00, .g = 0x00, .b = 0xFF, .a = 0xFF};
constexpr rgba white{.r = 0xFF, .g = 0xFF, .b = 0xFF, .a = 0xFF};
constexpr rgba black{.r = 0x00, .g = 0x00, .b = 0x00, .a = 0xFF};
constexpr rgba transparent{.r = 0x00, .g = 0x00, .b = 0x00, .a = 0x00};
constexpr rgba half_red{.r = 0xFF, .g = 0x00, .b = 0x00, .a = 0x80};
// Half-opaque red composited over blue.
constexpr rgb565 half_red_on_blue{0x800F};

rgba_pen const white_pen{};
rgba_pen const red_blue_pen{.pat = draw::gray, .foreground = red, .background = blue};

/// Overwrites the contents of a bitmap's store without reallocating it (which would invalidate the bitmap).
void set_contents(std::vector<rgb565>& store, std::initializer_list<rgb565> const values) {
  ASSERT_EQ(store.size(), values.size());
  std::ranges::copy(values, store.begin());
}

TEST(Rgb565Bitmap, Sizes) {
  EXPECT_EQ(draw::rgb565_bitmap::required_stride(13U), 13U);
  EXPECT_EQ(draw::rgb565_bitmap::required_store_size(13U, 3U), 39U);

  auto [store, bmp] = create_rgb565_bitmap_and_store(13U, 3U);
  EXPECT_EQ(bmp.width(), 13U);
  EXPECT_EQ(bmp.height(), 3U);
  EXPECT_EQ(bmp.stride(), 13U);
  EXPECT_EQ(std::as_const(bmp).store().size(), 39U);
  EXPECT_EQ(bmp.bounds(), (draw::rect{.top = 0, .left = 0, .bottom = 2, .right = 12}));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(Rgb565Bitmap, Set) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(3U, 2U);
  bmp.set({.x = 1, .y = 1}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o,  // [0]
                                       o, X, o   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 1, .bottom = 1, .right = 1}));
}

TEST(Rgb565Bitmap, SetPattern) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(2U, 2U);
  for (auto y = draw::coordinate{0}; y < 2; ++y) {
    for (auto x = draw::coordinate{0}; x < 2; ++x) {
      bmp.set({.x = x, .y = y}, red_blue_pen);
    }
  }
  EXPECT_THAT(bmp.store(), ElementsAre(R, U,  // [0]
                                       U, R   // [1]
                                       ));
}

TEST(Rgb565Bitmap, SetOutOfBounds) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(2U, 2U);
  bmp.set({.x = -1, .y = 0}, white_pen);
  bmp.set({.x = 0, .y = -1}, white_pen);
  bmp.set({.x = 2, .y = 0}, white_pen);
  bmp.set({.x = 0, .y = 2}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(Rgb565Bitmap, SetTranslucent) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(2U, 1U);
  set_contents(store, {U, U});
  bmp.set({.x = 0, .y = 0}, rgba_pen{.foreground = half_red});
  EXPECT_THAT(bmp.store(), ElementsAre(half_red_on_blue, U));
}

TEST(Rgb565Bitmap, Clear) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(2U, 2U);
  set_contents(store, {X, R, U, X});
  bmp.clear();
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o));
}

TEST(Rgb565Bitmap, LineHorizontal) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(5U, 2U);
  bmp.line({.x = 3, .y = 0}, {.x = 1, .y = 0}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, X, X, X, o,  // [0]
                                       o, o, o, o, o   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 1, .bottom = 0, .right = 3}));
}

TEST(Rgb565Bitmap, LineHorizontalClipped) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(4U, 2U);
  bmp.line({.x = -2, .y = 1}, {.x = 9, .y = 1}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o,  // [0]
                                       X, X, X, X   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 0, .bottom = 1, .right = 3}));
}

TEST(Rgb565Bitmap, LineHorizontalEntirelyClipped) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(4U, 2U);
  bmp.line({.x = -9, .y = 0}, {.x = -1, .y = 0}, white_pen);
  bmp.line({.x = 4, .y = 0}, {.x = 9, .y = 0}, white_pen);
  bmp.line({.x = 0, .y = -1}, {.x = 3, .y = -1}, white_pen);
  bmp.line({.x = 0, .y = 2}, {.x = 3, .y = 2}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAreArray(std::vector<rgb565>(8U, o)));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(Rgb565Bitmap, LineHorizontalPattern) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(4U, 2U);
  bmp.line({.x = 0, .y = 0}, {.x = 3, .y = 0}, red_blue_pen);
  bmp.line({.x = 0, .y = 1}, {.x = 3, .y = 1}, red_blue_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(R, U, R, U,  // [0]
                                       U, R, U, R   // [1]
                                       ));
}

TEST(Rgb565Bitmap, LineHorizontalTranslucent) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(3U, 1U);
  set_contents(store, {U, U, U});
  bmp.line({.x = 0, .y = 0}, {.x = 1, .y = 0}, rgba_pen{.foreground = half_red});
  EXPECT_THAT(bmp.store(), ElementsAre(half_red_on_blue, half_red_on_blue, U));
}

TEST(Rgb565Bitmap, LineVertical) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(2U, 4U);
  bmp.line({.x = 1, .y = 2}, {.x = 1, .y = 0}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, X,  // [0]
                                       o, X,  // [1]
                                       o, X,  // [2]
                                       o, o   // [3]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 1, .bottom = 2, .right = 1}));
}

TEST(Rgb565Bitmap, LineVerticalClipped) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(2U, 3U);
  bmp.line({.x = 0, .y = -5}, {.x = 0, .y = 9}, white_pen);
  bmp.line({.x = 2, .y = 0}, {.x = 2, .y = 2}, white_pen);
  bmp.line({.x = -1, .y = 0}, {.x = -1, .y = 2}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, o,  // [0]
                                       X, o,  // [1]
                                       X, o   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 2, .right = 0}));
}

TEST(Rgb565Bitmap, LineFortyFiveDegreesPartlyClipped) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(3U, 3U);
  bmp.line({.x = -2, .y = -2}, {.x = 5, .y = 5}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, o, o,  // [0]
                                       o, X, o,  // [1]
                                       o, o, X   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 2, .right = 2}));
}

TEST(Rgb565Bitmap, LineDiagonalEntirelyClipped) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(3U, 3U);
  bmp.line({.x = 4, .y = 0}, {.x = 9, .y = 2}, white_pen);
  bmp.line({.x = -9, .y = -9}, {.x = -1, .y = -2}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAreArray(std::vector<rgb565>(9U, o)));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

/// Draws with \p draw_fn into both an RGB565 bitmap and an RGBA bitmap filled with the same color and checks that the
/// results are the same. The initial color, which RGB565 represents exactly, is not black so that blending is checked.
template <typename DrawFn>
void check_matches_rgba(std::uint16_t const width, std::uint16_t const height, DrawFn const& draw_fn) {
  constexpr rgb565 initial{0x8410};
  auto [store, bmp] = create_rgb565_bitmap_and_store(width, height);
  std::ranges::fill(store, initial);
  auto [rgba_store, rgba_bmp] = create_bitmap32_and_store(width, height);
  std::ranges::fill(rgba_store, draw::rgba_premult{initial.red(), initial.green(), initial.blue()});

  draw_fn(bmp);
  draw_fn(rgba_bmp);

  std::vector<rgb565> expected;
  std::ranges::transform(rgba_store, std::back_inserter(expected),
                         [](draw::rgba_premult const& c) { return rgb565{c}; });
  EXPECT_THAT(store, ElementsAreArray(expected));
  EXPECT_EQ(bmp.dirty(), rgba_bmp.dirty());
}

TEST(Rgb565Bitmap, LinesMatchRgba) {
  struct test_line {
    draw::point p0;
    draw::point p1;
  };
  std::array const lines{
      test_line{.p0 = {.x = 0, .y = 0}, .p1 = {.x = 7, .y = 5}},
      test_line{.p0 = {.x = 7, .y = 1}, .p1 = {.x = 1, .y = 6}},
      test_line{.p0 = {.x = 3, .y = -9}, .p1 = {.x = 6, .y = 15}},
      test_line{.p0 = {.x = -4, .y = 2}, .p1 = {.x = 12, .y = 4}},
      test_line{.p0 = {.x = 0, .y = 3}, .p1 = {.x = 8, .y = 3}},
      test_line{.p0 = {.x = 4, .y = 6}, .p1 = {.x = 4, .y = 0}},
  };
  std::array const pens{
      white_pen,
      red_blue_pen,
      rgba_pen{.pat = draw::light_gray, .foreground = half_red, .background = transparent},
      rgba_pen{.foreground = rgba{.r = 0x30, .g = 0xC0, .b = 0x70, .a = 0x60}},
  };
  for (auto const& pen : pens) {
    for (auto const& l : lines) {
      SCOPED_TRACE(testing::Message() << "line (" << l.p0.x << ',' << l.p0.y << ")-(" << l.p1.x << ',' << l.p1.y
                                      << ')');
      check_matches_rgba(8U, 7U, [&](auto& bm) { bm.line(l.p0, l.p1, pen); });
    }
  }
}

TEST(Rgb565Bitmap, FrameRect) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(5U, 4U);
  bmp.frame_rect({.top = 0, .left = 1, .bottom = 3, .right = 4}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, X, X, X, X,  // [0]
                                       o, X, o, o, X,  // [1]
                                       o, X, o, o, X,  // [2]
                                       o, X, X, X, X   // [3]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 1, .bottom = 3, .right = 4}));
}

TEST(Rgb565Bitmap, PaintRect) {
  auto [store, bmp] = create_rgb565_bitmap_and_store(4U, 3U);
  bmp.paint_rect({.top = 1, .left = 1, .bottom = 5, .right = 2}, rgba_pen{.foreground = red});
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o,  // [0]
                                       o, R, R, o,  // [1]
                                       o, R, R, o   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 1, .bottom = 2, .right = 2}));
}

TEST(Rgb565Bitmap, PaintRectMatchesRgba) {
  // Rows of the stripes pattern that are entirely set or entirely clear are drawn with a single color.
  constexpr auto stripes = draw::pattern{std::byte{0xFF}, std::byte{0x00}, std::byte{0xAA}, std::byte{0x00},
                                         std::byte{0xFF}, std::byte{0x55}, std::byte{0x00}, std::byte{0xFF}};
  for (auto const& pen : {red_blue_pen, rgba_pen{.pat = draw::light_gray, .foreground = half_red, .background = blue},
                          rgba_pen{.pat = stripes, .foreground = half_red, .background = blue}}) {
    check_matches_rgba(9U, 6U, [&pen](auto& bm) { bm.paint_rect({.top = 1, .left = 2, .bottom = 4, .right = 8}, pen); });
  }
}

TEST(Rgb565Bitmap, CopyCoverage) {
  auto [src_store, src] = create_gray_bitmap_and_store(4U, 1U);
  std::ranges::copy(std::array<std::uint8_t, 4>{0x00, 0x80, 0xFF, 0x40}, src_store.begin());
  auto [store, bmp] = create_rgb565_bitmap_and_store(4U, 2U);
  set_contents(store, {U, U, U, U, U, U, U, U});
  // White on black: the result is gray.
  bmp.copy(src, {.x = 0, .y = 0}, white, black);
  // White with no background: blended with the blue beneath.
  bmp.copy(src, {.x = 0, .y = 1}, white, transparent);
  EXPECT_THAT(bmp.store(), ElementsAre(o, rgb565{0x80, 0x80, 0x80}, X, rgb565{0x40, 0x40, 0x40},  // [0]
                                       U, rgb565{0x80, 0x80, 0xFF}, X, rgb565{0x40, 0x40, 0xFF}   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), bmp.bounds());
}

TEST(Rgb565Bitmap, CopyCoverageClipped) {
  auto [src_store, src] = create_gray_bitmap_and_store(3U, 3U);
  std::ranges::copy(std::array<std::uint8_t, 9>{0x00, 0x40, 0x80,  // [0]
                                                0xFF, 0x00, 0x40,  // [1]
                                                0x80, 0xFF, 0x00},
                    src_store.begin());
  check_matches_rgba(2U, 2U, [&src](auto& bm) { bm.copy(src, {.x = -1, .y = -1}, half_red, blue); });

  auto [store, bmp] = create_rgb565_bitmap_and_store(2U, 2U);
  bmp.copy(src, {.x = 2, .y = 0}, white, black);
  bmp.copy(src, {.x = 0, .y = -3}, white, black);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

/// Creates a monochrome bitmap 20 pixels wide with a variety of bytes: all set, all clear, and mixed.
std::tuple<std::vector<std::byte>, draw::mono_bitmap> make_mono_source() {
  auto [store, bmp] = create_bitmap_and_store(20U, 2U);
  std::ranges::copy(std::array{0b10110001_b, 0xFF_b, 0b1101'0000_b,  // [0]
                               0x00_b, 0xFF_b, 0b1010'0000_b},
                    store.begin());
  return std::tuple(std::move(store), bmp);
}

TEST(Rgb565Bitmap, CopyMono) {
  auto [mono_store, mono] = make_mono_source();
  // Offsets which place the source at, to the left of, and to the right of the origin. Negative offsets start part
  // way through a source byte.
  for (auto offset = -7; offset <= 3; ++offset) {
    SCOPED_TRACE(testing::Message() << "offset " << offset);
    for (auto const& background : {blue, transparent}) {
      check_matches_rgba(22U, 2U, [&](auto& bm) {
        bm.copy(mono, {.x = static_cast<draw::coordinate>(offset), .y = 0}, half_red, background);
      });
    }
  }
}

TEST(Rgb565Bitmap, CopyMonoEntirelyClipped) {
  auto [mono_store, mono] = make_mono_source();
  auto [store, bmp] = create_rgb565_bitmap_and_store(4U, 4U);
  bmp.copy(mono, {.x = -20, .y = 0}, white, black);
  bmp.copy(mono, {.x = 0, .y = 4}, white, black);
  EXPECT_THAT(bmp.store(), ElementsAreArray(std::vector<rgb565>(16U, o)));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(Rgb565Bitmap, DrawChar) {
  static constexpr std::array bitmap_0020 = {
      0b01010101_b,
      0b10101010_b,  // column 0
      0b10101010_b,
      0b01010101_b,  // column 1
  };
  constexpr auto character = char32_t{0x20};
  constexpr draw::font const minimal{
      .id = 0xFF,
      .baseline = 12,
      .widest = 1,
      .height = 2,
      .spacing = 1,
      .glyphs = draw::font::glyph_map{
          {character, draw::glyph{.kerns = decltype(draw::glyph::kerns)::from_array(draw::empty_kern),
                                  .bm = decltype(draw::glyph::bm)::from_array(bitmap_0020)}},
      }};
  std::vector glyph_cache_store(draw::glyph_cache::get_size(minimal), std::byte{0U});
  draw::glyph_cache gc{std::ranges::subrange{&minimal, &minimal + 1}, glyph_cache_store};

  check_matches_rgba(8U, 16U, [&](auto& bm) {
    draw::draw_char(bm, gc, minimal, character, draw::point{.x = 0, .y = 0}, red, blue);
  });
}

}  // end anonymous namespace
