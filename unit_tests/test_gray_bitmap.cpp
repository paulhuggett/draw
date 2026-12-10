//===- unit_tests/test_gray_bitmap.cpp ------------------------------------===//
//*  _            _                             _     _ _                          *
//* | |_ ___  ___| |_    __ _ _ __ __ _ _   _  | |__ (_) |_ _ __ ___   __ _ _ __   *
//* | __/ _ \/ __| __|  / _` | '__/ _` | | | | | '_ \| | __| '_ ` _ \ / _` | '_ \  *
//* | ||  __/\__ \ |_  | (_| | | | (_| | |_| | | |_) | | |_| | | | | | (_| | |_) | *
//*  \__\___||___/\__|  \__, |_|  \__,_|\__, | |_.__/|_|\__|_| |_| |_|\__,_| .__/  *
//*                     |___/           |___/                              |_|     *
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
#include "draw/gray_bitmap.hpp"

// Standard library
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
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
#include "draw/mono_bitmap.hpp"
#include "draw/rgba_bitmap.hpp"
#include "draw/rgba_pen.hpp"
#include "draw/text.hpp"
#include "draw/types.hpp"

using testing::ElementsAre;
using testing::ElementsAreArray;
using namespace draw::literals;

namespace {

constexpr std::uint8_t o = 0x00;  // Untouched (black)
constexpr std::uint8_t X = 0xFF;  // White
constexpr std::uint8_t F = 0xC0;  // A foreground intensity
constexpr std::uint8_t B = 0x40;  // A background intensity

draw::gray_pen const white_pen{};

/// Overwrites the contents of a bitmap's store without reallocating it (which would invalidate the bitmap).
template <typename T>
void set_contents(std::vector<T>& store, std::initializer_list<T> const values) {
  ASSERT_EQ(store.size(), values.size());
  std::ranges::copy(values, store.begin());
}
draw::gray_pen const gray_pen{.pat = draw::gray, .foreground = F, .background = B};

/// Returns the intensity drawn by the draw::gray pattern at (x, y) with foreground F and background B.
constexpr std::uint8_t gray_at(unsigned const x, unsigned const y) {
  return (x + y) % 2U == 0U ? F : B;
}

TEST(GrayBitmap, Sizes) {
  EXPECT_EQ(draw::gray_bitmap::required_stride(13U), 13U);
  EXPECT_EQ(draw::gray_bitmap::required_store_size(13U, 3U), 39U);

  auto [store, bmp] = create_gray_bitmap_and_store(13U, 3U);
  EXPECT_EQ(bmp.width(), 13U);
  EXPECT_EQ(bmp.height(), 3U);
  EXPECT_EQ(bmp.stride(), 13U);
  EXPECT_EQ(std::as_const(bmp).store().size(), 39U);
}

#if defined(DRAW_HOSTED) && DRAW_HOSTED
TEST(GrayBitmap, Dump) {
  auto [store, bmp] = create_gray_bitmap_and_store(3U, 2U);
  set_contents<std::uint8_t>(store, {0x00, 0xFF, 0x7F,  // [0]
                                     0x10, 0x20, 0x3A});
  std::unique_ptr<std::FILE, decltype(&std::fclose)> const file{std::tmpfile(), &std::fclose};
  ASSERT_NE(file, nullptr);
  bmp.dump(file.get());
  std::rewind(file.get());
  std::string actual;
  for (int c = std::fgetc(file.get()); c != EOF; c = std::fgetc(file.get())) {
    actual.push_back(static_cast<char>(c));
  }
  EXPECT_EQ(actual, "00 FF 7F\n10 20 3A\n");
}
#endif  // DRAW_HOSTED

TEST(GrayBitmap, Set) {
  auto [store, bmp] = create_gray_bitmap_and_store(3U, 2U);
  bmp.set({.x = 1, .y = 1}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o,  // [0]
                                       o, X, o   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 1, .bottom = 1, .right = 1}));
}

TEST(GrayBitmap, SetPattern) {
  auto [store, bmp] = create_gray_bitmap_and_store(2U, 2U);
  for (auto y = draw::coordinate{0}; y < 2; ++y) {
    for (auto x = draw::coordinate{0}; x < 2; ++x) {
      bmp.set({.x = x, .y = y}, gray_pen);
    }
  }
  EXPECT_THAT(bmp.store(), ElementsAre(F, B,  // [0]
                                       B, F   // [1]
                                       ));
}

TEST(GrayBitmap, SetOutOfBounds) {
  auto [store, bmp] = create_gray_bitmap_and_store(2U, 2U);
  bmp.set({.x = -1, .y = 0}, white_pen);
  bmp.set({.x = 0, .y = -1}, white_pen);
  bmp.set({.x = 2, .y = 0}, white_pen);
  bmp.set({.x = 0, .y = 2}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(GrayBitmap, Clear) {
  auto [store, bmp] = create_gray_bitmap_and_store(2U, 2U);
  bmp.paint_rect(bmp.bounds(), white_pen);
  bmp.clear();
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o));
}

TEST(GrayBitmap, LineHorizontal) {
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 3U);
  bmp.line({.x = 3, .y = 1}, {.x = 1, .y = 1}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o,  // [0]
                                       o, X, X, X,  // [1]
                                       o, o, o, o   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 1, .bottom = 1, .right = 3}));
}

TEST(GrayBitmap, LineHorizontalClipped) {
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 2U);
  bmp.line({.x = -3, .y = 0}, {.x = 21, .y = 0}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, X, X, X,  // [0]
                                       o, o, o, o   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 0, .right = 3}));
}

TEST(GrayBitmap, LineHorizontalEntirelyClipped) {
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 2U);
  bmp.line({.x = -5, .y = 0}, {.x = -2, .y = 0}, white_pen);  // left
  bmp.line({.x = 4, .y = 0}, {.x = 8, .y = 0}, white_pen);    // right
  bmp.line({.x = 0, .y = -1}, {.x = 3, .y = -1}, white_pen);  // above
  bmp.line({.x = 0, .y = 2}, {.x = 3, .y = 2}, white_pen);    // below
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o, o, o, o, o));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(GrayBitmap, LineHorizontalPatternUnaligned) {
  // A patterned line which starts part way through the pattern and is long enough to need both whole blocks of eight
  // pixels and a partial block.
  constexpr auto width = 24U;
  auto [store, bmp] = create_gray_bitmap_and_store(width, 2U);
  bmp.line({.x = 3, .y = 1}, {.x = 22, .y = 1}, gray_pen);

  std::vector<std::uint8_t> expected(std::size_t{2} * width, o);
  for (auto x = 3U; x <= 22U; ++x) {
    expected[width + x] = gray_at(x, 1U);
  }
  EXPECT_THAT(bmp.store(), ElementsAreArray(expected));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 3, .bottom = 1, .right = 22}));
}

TEST(GrayBitmap, LineVertical) {
  auto [store, bmp] = create_gray_bitmap_and_store(3U, 5U);
  bmp.line({.x = 1, .y = 4}, {.x = 1, .y = 1}, gray_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o,  // [0]
                                       o, F, o,  // [1]
                                       o, B, o,  // [2]
                                       o, F, o,  // [3]
                                       o, B, o   // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 1, .bottom = 4, .right = 1}));
}

TEST(GrayBitmap, LineVerticalClipped) {
  auto [store, bmp] = create_gray_bitmap_and_store(2U, 3U);
  bmp.line({.x = 1, .y = -4}, {.x = 1, .y = 10}, white_pen);
  bmp.line({.x = 0, .y = -4}, {.x = 0, .y = -1}, white_pen);
  bmp.line({.x = 2, .y = 0}, {.x = 2, .y = 2}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, X,  // [0]
                                       o, X,  // [1]
                                       o, X   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 1, .bottom = 2, .right = 1}));
}

// Diagonal lines are anti-aliased. With a white pen on a black bitmap, each pixel's intensity is its coverage.

TEST(GrayBitmap, LineDiagonal) {
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 5U);
  bmp.line({.x = 0, .y = 0}, {.x = 3, .y = 4}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, o, o, o,        // [0]
                                       0x40, 0xBF, o, o,  // [1]
                                       o, 0x80, 0x80, o,  // [2]
                                       o, o, 0xBF, 0x40,  // [3]
                                       o, o, o, X         // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 4, .right = 3}));
}

TEST(GrayBitmap, LineDiagonalReversed) {
  // The same as LineDiagonal but with the end points swapped: the result should be identical.
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 5U);
  bmp.line({.x = 3, .y = 4}, {.x = 0, .y = 0}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, o, o, o,        // [0]
                                       0x40, 0xBF, o, o,  // [1]
                                       o, 0x80, 0x80, o,  // [2]
                                       o, o, 0xBF, 0x40,  // [3]
                                       o, o, o, X         // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 4, .right = 3}));
}

TEST(GrayBitmap, LineShallow) {
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 3U);
  bmp.line({.x = 0, .y = 0}, {.x = 3, .y = 1}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, 0xAA, 0x55, o,  // [0]
                                       o, 0x55, 0xAA, X,  // [1]
                                       o, o, o, o         // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 1, .right = 3}));
}

TEST(GrayBitmap, LineAscending) {
  // LineDiagonal reflected vertically: y decreases as x increases.
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 5U);
  bmp.line({.x = 0, .y = 4}, {.x = 3, .y = 0}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, X,        // [0]
                                       o, o, 0xBF, 0x40,  // [1]
                                       o, 0x80, 0x80, o,  // [2]
                                       0x40, 0xBF, o, o,  // [3]
                                       X, o, o, o         // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 4, .right = 3}));
}

TEST(GrayBitmap, LineAscendingShallow) {
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 2U);
  bmp.line({.x = 0, .y = 1}, {.x = 3, .y = 0}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, 0x55, 0xAA, X,  // [0]
                                       X, 0xAA, 0x55, o   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 1, .right = 3}));
}

TEST(GrayBitmap, LineFortyFiveDegrees) {
  // A line at exactly 45 degrees falls precisely on pixel centers so needs no anti-aliasing.
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 4U);
  bmp.line({.x = 0, .y = 0}, {.x = 3, .y = 3}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, o, o, o,  // [0]
                                       o, X, o, o,  // [1]
                                       o, o, X, o,  // [2]
                                       o, o, o, X   // [3]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 3, .right = 3}));
}

TEST(GrayBitmap, LineShallowClippedRight) {
  // The line continues beyond the right edge of the bitmap. The visible part must keep the line's true slope.
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 5U);
  bmp.line({.x = 0, .y = 0}, {.x = 7, .y = 3}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, 0x92, 0x24, o,     // [0]
                                       o, 0x6D, 0xDB, 0xB6,  // [1]
                                       o, o, o, 0x49,        // [2]
                                       o, o, o, o,           // [3]
                                       o, o, o, o            // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 2, .right = 3}));
}

TEST(GrayBitmap, LineSteepClippedBottom) {
  // The line continues beyond the bottom edge of the bitmap.
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 5U);
  bmp.line({.x = 0, .y = 0}, {.x = 1, .y = 8}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, o, o, o,        // [0]
                                       0xDF, 0x20, o, o,  // [1]
                                       0xBF, 0x40, o, o,  // [2]
                                       0x9F, 0x60, o, o,  // [3]
                                       0x80, 0x80, o, o   // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 4, .right = 1}));
}

TEST(GrayBitmap, LineShallowClippedTopLeft) {
  // The line starts above and to the left of the bitmap.
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 3U);
  bmp.line({.x = -3, .y = -1}, {.x = 3, .y = 2}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(0x80, o, o, o,     // [0]
                                       0x80, X, 0x80, o,  // [1]
                                       o, o, 0x80, X      // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 2, .right = 3}));
}

TEST(GrayBitmap, LineClippedMinorAxis) {
  // A shallow line which leaves the bottom of the bitmap before reaching its right edge. The pixels below the bitmap
  // must be clipped.
  auto [store, bmp] = create_gray_bitmap_and_store(6U, 2U);
  bmp.line({.x = 0, .y = 0}, {.x = 5, .y = 3}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, 0x66, o, o, o, o,       // [0]
                                       o, 0x99, 0xCC, 0x33, o, o  // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 1, .right = 3}));
}

TEST(GrayBitmap, LineCoverageTooSmallToDraw) {
  // A long, shallow line. At x=1, the pixel at y=1 has a coverage of 1/600 which rounds to an opacity of 0: it is
  // left unchanged and isn't included in the dirty rectangle.
  auto [store, bmp] = create_gray_bitmap_and_store(2U, 2U);
  bmp.line({.x = 0, .y = 0}, {.x = 600, .y = 1}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, X,  // [0]
                                       o, o   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 0, .right = 1}));
}

TEST(GrayBitmap, LineBlendsWithExistingPixels) {
  // Partially covered pixels are a mix of the pen's intensity and the existing pixel.
  auto [store, bmp] = create_gray_bitmap_and_store(2U, 3U);
  bmp.paint_rect(bmp.bounds(), draw::gray_pen{.foreground = B});
  bmp.line({.x = 0, .y = 0}, {.x = 1, .y = 2}, draw::gray_pen{.foreground = F});
  // Row 1 is half-way between the two columns: each pixel is half 0xC0 and half 0x40.
  EXPECT_THAT(bmp.store(), ElementsAre(F, B,        // [0]
                                       0x80, 0x80,  // [1]
                                       B, F         // [2]
                                       ));
}

TEST(GrayBitmap, LineMatchesRgba) {
  // Drawing a line into a grayscale bitmap should give exactly the same result as drawing it into an (opaque) RGBA
  // bitmap with the equivalent gray pen.
  constexpr auto width = std::uint16_t{9};
  constexpr auto height = std::uint16_t{7};
  constexpr auto initial = std::uint8_t{0x30};
  struct test_line {
    draw::point p0;
    draw::point p1;
  };
  constexpr std::array lines{
      test_line{.p0 = {.x = 0, .y = 0}, .p1 = {.x = 8, .y = 6}},
      test_line{.p0 = {.x = 8, .y = 0}, .p1 = {.x = 0, .y = 6}},
      test_line{.p0 = {.x = 1, .y = 5}, .p1 = {.x = 7, .y = 2}},
      test_line{.p0 = {.x = 2, .y = 0}, .p1 = {.x = 4, .y = 6}},
      test_line{.p0 = {.x = -4, .y = 2}, .p1 = {.x = 12, .y = 5}},
      test_line{.p0 = {.x = 3, .y = -9}, .p1 = {.x = 6, .y = 15}},
      test_line{.p0 = {.x = 0, .y = 3}, .p1 = {.x = 8, .y = 3}},
      test_line{.p0 = {.x = 4, .y = 6}, .p1 = {.x = 4, .y = 0}},
      test_line{.p0 = {.x = -3, .y = -3}, .p1 = {.x = 3, .y = 3}},
  };
  std::array const pens{
      draw::gray_pen{},
      draw::gray_pen{.pat = draw::gray, .foreground = F, .background = B},
      draw::gray_pen{.pat = draw::light_gray, .foreground = 0x10, .background = 0xE0},
  };

  auto const to_rgba = [](std::uint8_t const v) { return draw::rgba{.r = v, .g = v, .b = v, .a = 0xFF}; };
  for (auto const& pen : pens) {
    for (auto const& l : lines) {
      auto [gray_store, gray] = create_gray_bitmap_and_store(width, height);
      std::ranges::fill(gray_store, initial);
      auto [rgba_store, rgba] = create_bitmap32_and_store(width, height);
      std::ranges::fill(rgba_store, draw::rgba_premult{to_rgba(initial)});

      gray.line(l.p0, l.p1, pen);
      rgba.line(
          l.p0, l.p1,
          draw::rgba_pen{.pat = pen.pat, .foreground = to_rgba(pen.foreground), .background = to_rgba(pen.background)});

      std::vector<std::uint8_t> expected;
      std::ranges::transform(rgba_store, std::back_inserter(expected), &draw::rgba_premult::r);
      EXPECT_THAT(gray_store, ElementsAreArray(expected))
          << "line (" << l.p0.x << ',' << l.p0.y << ")-(" << l.p1.x << ',' << l.p1.y << ')';
      EXPECT_EQ(gray.dirty(), rgba.dirty());
    }
  }
}

TEST(GrayBitmap, LineFortyFiveDegreesPartlyClipped) {
  auto [store, bmp] = create_gray_bitmap_and_store(3U, 3U);
  bmp.line({.x = -2, .y = -2}, {.x = 5, .y = 5}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(X, o, o,  // [0]
                                       o, X, o,  // [1]
                                       o, o, X   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 2, .right = 2}));
}

TEST(GrayBitmap, LineDiagonalEntirelyClipped) {
  auto [store, bmp] = create_gray_bitmap_and_store(3U, 3U);
  bmp.line({.x = 4, .y = 0}, {.x = 9, .y = 2}, white_pen);
  bmp.line({.x = -9, .y = -9}, {.x = -1, .y = -2}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o, o, o, o, o, o));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(GrayBitmap, FrameRect) {
  auto [store, bmp] = create_gray_bitmap_and_store(5U, 4U);
  bmp.frame_rect({.top = 0, .left = 1, .bottom = 3, .right = 4}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, X, X, X, X,  // [0]
                                       o, X, o, o, X,  // [1]
                                       o, X, o, o, X,  // [2]
                                       o, X, X, X, X   // [3]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 1, .bottom = 3, .right = 4}));
}

TEST(GrayBitmap, PaintRect) {
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 4U);
  bmp.paint_rect({.top = 1, .left = 1, .bottom = 2, .right = 3}, white_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o,  // [0]
                                       o, X, X, X,  // [1]
                                       o, X, X, X,  // [2]
                                       o, o, o, o   // [3]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 1, .bottom = 2, .right = 3}));
}

TEST(GrayBitmap, PaintRectPattern) {
  constexpr auto width = 19U;
  constexpr auto height = 10U;
  auto [store, bmp] = create_gray_bitmap_and_store(width, height);
  bmp.paint_rect({.top = -3, .left = -5, .bottom = 30, .right = 40}, gray_pen);

  std::vector<std::uint8_t> expected;
  for (auto y = 0U; y < height; ++y) {
    for (auto x = 0U; x < width; ++x) {
      expected.push_back(gray_at(x, y));
    }
  }
  EXPECT_THAT(bmp.store(), ElementsAreArray(expected));
  EXPECT_EQ(bmp.dirty(), bmp.bounds());
}

TEST(GrayBitmap, PaintRectEmptyPattern) {
  // A pattern with no bits set paints only the background.
  auto [store, bmp] = create_gray_bitmap_and_store(3U, 2U);
  bmp.paint_rect(bmp.bounds(), draw::gray_pen{.pat = draw::white, .foreground = F, .background = B});
  EXPECT_THAT(bmp.store(), ElementsAre(B, B, B, B, B, B));
}

TEST(GrayBitmap, PaintRectSameForegroundAndBackground) {
  auto [store, bmp] = create_gray_bitmap_and_store(3U, 2U);
  bmp.paint_rect(bmp.bounds(), draw::gray_pen{.pat = draw::light_gray, .foreground = F, .background = F});
  EXPECT_THAT(bmp.store(), ElementsAre(F, F, F, F, F, F));
}

TEST(GrayBitmap, PaintRectEntirelyClipped) {
  auto [store, bmp] = create_gray_bitmap_and_store(3U, 2U);
  bmp.paint_rect({.top = -4, .left = 0, .bottom = -1, .right = 2}, white_pen);
  bmp.paint_rect({.top = 0, .left = 3, .bottom = 1, .right = 9}, white_pen);
  bmp.paint_rect({.top = 1, .left = 2, .bottom = 0, .right = 0}, white_pen);  // empty
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o, o, o));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(GrayBitmap, CopyGray) {
  auto [src_store, src] = create_gray_bitmap_and_store(2U, 2U);
  set_contents<std::uint8_t>(src_store, {0x01, 0x02, 0x03, 0x04});
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 3U);
  bmp.copy(src, {.x = 1, .y = 1}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, o, o,        // [0]
                                       o, 0x01, 0x02, o,  // [1]
                                       o, 0x03, 0x04, o   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 1, .bottom = 2, .right = 2}));
}

TEST(GrayBitmap, CopyGrayClipped) {
  auto [src_store, src] = create_gray_bitmap_and_store(3U, 3U);
  set_contents<std::uint8_t>(src_store, {0x01, 0x02, 0x03,  // [0]
                                         0x04, 0x05, 0x06,  // [1]
                                         0x07, 0x08, 0x09});
  auto [store, bmp] = create_gray_bitmap_and_store(2U, 2U);
  bmp.copy(src, {.x = -1, .y = -2}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0x08, 0x09,  // [0]
                                       o, o         // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 0, .right = 1}));

  bmp.clean();
  bmp.copy(src, {.x = 2, .y = 0}, draw::transfer_mode::mode_copy);
  bmp.copy(src, {.x = 0, .y = -3}, draw::transfer_mode::mode_copy);
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(GrayBitmap, CopyGrayWholeRows) {
  // Source and destination have the same width so the copy is a single contiguous block.
  auto [src_store, src] = create_gray_bitmap_and_store(2U, 2U);
  set_contents<std::uint8_t>(src_store, {0x01, 0x02, 0x03, 0x04});
  auto [store, bmp] = create_gray_bitmap_and_store(2U, 3U);
  bmp.copy(src, {.x = 0, .y = 1}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(o, o, 0x01, 0x02, 0x03, 0x04));
}

TEST(GrayBitmap, CopyGrayOr) {
  auto [src_store, src] = create_gray_bitmap_and_store(2U, 1U);
  set_contents<std::uint8_t>(src_store, {0x0F, 0x30});
  auto [store, bmp] = create_gray_bitmap_and_store(2U, 1U);
  set_contents<std::uint8_t>(store, {0xF0, 0x03});
  bmp.copy(src, {.x = 0, .y = 0}, draw::transfer_mode::mode_or);
  EXPECT_THAT(bmp.store(), ElementsAre(0xFF, 0x33));
}

TEST(GrayBitmap, CopyCoverage) {
  auto [src_store, src] = create_gray_bitmap_and_store(4U, 1U);
  set_contents<std::uint8_t>(src_store, {0x00, 0x40, 0x80, 0xFF});
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 2U);
  // White on black: the result is the coverage.
  bmp.copy(src, {.x = 0, .y = 0}, std::uint8_t{0xFF}, std::uint8_t{0x00});
  // Dark gray on light gray: a proportional mix of the two.
  bmp.copy(src, {.x = 0, .y = 1}, std::uint8_t{0x20}, std::uint8_t{0xE0});
  EXPECT_THAT(bmp.store(), ElementsAre(0x00, 0x40, 0x80, 0xFF,  // [0]
                                       0xE0, 0xB0, 0x80, 0x20   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), bmp.bounds());
}

TEST(GrayBitmap, CopyCoverageTransparent) {
  auto [src_store, src] = create_gray_bitmap_and_store(4U, 1U);
  set_contents<std::uint8_t>(src_store, {0x00, 0x40, 0x80, 0xFF});
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 1U);
  set_contents<std::uint8_t>(store, {B, B, B, B});
  // With no background, the foreground is blended over the existing pixels. Uncovered pixels are unchanged.
  bmp.copy(src, {.x = 0, .y = 0}, std::uint8_t{0xFF});
  EXPECT_THAT(bmp.store(), ElementsAre(B, 0x70, 0xA0, 0xFF));
}

TEST(GrayBitmap, CopyCoverageClipped) {
  auto [src_store, src] = create_gray_bitmap_and_store(3U, 3U);
  set_contents<std::uint8_t>(src_store, {0x00, 0x40, 0x80,  // [0]
                                         0xFF, 0x00, 0x40,  // [1]
                                         0x80, 0xFF, 0x00});
  auto [store, bmp] = create_gray_bitmap_and_store(2U, 2U);
  bmp.copy(src, {.x = -1, .y = -1}, std::uint8_t{0xFF}, std::uint8_t{0x00});
  EXPECT_THAT(bmp.store(), ElementsAre(0x00, 0x40,  // [0]
                                       0xFF, 0x00   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), bmp.bounds());

  bmp.clean();
  bmp.copy(src, {.x = 2, .y = 0}, std::uint8_t{0xFF});
  bmp.copy(src, {.x = 0, .y = -3}, std::uint8_t{0xFF});
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

/// Creates a monochrome bitmap 20 pixels wide with a variety of bytes: all set, all clear, and mixed.
std::tuple<std::vector<std::byte>, draw::mono_bitmap> make_mono_source() {
  auto [store, bmp] = create_bitmap_and_store(20U, 2U);
  set_contents(store, {0b10110001_b, 0xFF_b, 0b1101'0000_b,  // [0]
                       0x00_b, 0xFF_b, 0b1010'0000_b});
  return std::tuple(std::move(store), bmp);
}

/// Returns the expected result of converting the monochrome bitmap to gray using the supplied colors.
std::vector<std::uint8_t> expected_from_mono(draw::mono_bitmap const& mono, int const src_x0, unsigned const width,
                                             std::optional<std::uint8_t> background, std::uint8_t const untouched) {
  std::vector<std::uint8_t> result;
  for (auto y = 0U; y < mono.height(); ++y) {
    for (auto x = 0U; x < width; ++x) {
      auto const sx = static_cast<int>(x) + src_x0;
      if (sx < 0 || std::cmp_greater_equal(sx, mono.width())) {
        result.push_back(untouched);
        continue;
      }
      auto const usx = static_cast<unsigned>(sx);
      auto const on = (mono.store()[y * mono.stride() + usx / 8U] & (0x80_b >> (usx % 8U))) != 0_b;
      result.push_back(on ? F : background.value_or(untouched));
    }
  }
  return result;
}

TEST(GrayBitmap, CopyMono) {
  auto [mono_store, mono] = make_mono_source();
  auto [store, bmp] = create_gray_bitmap_and_store(20U, 2U);
  bmp.copy(mono, {.x = 0, .y = 0}, F, B);
  EXPECT_THAT(bmp.store(), ElementsAreArray(expected_from_mono(mono, 0, 20U, B, o)));
  EXPECT_EQ(bmp.dirty(), bmp.bounds());
}

TEST(GrayBitmap, CopyMonoUnaligned) {
  // Placing the source to the left of the bitmap's origin means that the copy starts part way through a source byte.
  for (auto offset = 1; offset < 8; ++offset) {
    auto [mono_store, mono] = make_mono_source();
    auto [store, bmp] = create_gray_bitmap_and_store(22U, 2U);
    bmp.copy(mono, {.x = static_cast<draw::coordinate>(-offset), .y = 0}, F, B);
    EXPECT_THAT(bmp.store(), ElementsAreArray(expected_from_mono(mono, offset, 22U, B, o))) << "offset " << offset;
    EXPECT_EQ(bmp.dirty(),
              (draw::rect{.top = 0, .left = 0, .bottom = 1, .right = static_cast<draw::coordinate>(19 - offset)}));
  }
}

TEST(GrayBitmap, CopyMonoClippedRight) {
  auto [mono_store, mono] = make_mono_source();
  auto [store, bmp] = create_gray_bitmap_and_store(13U, 2U);
  bmp.copy(mono, {.x = 2, .y = 0}, F, B);
  EXPECT_THAT(bmp.store(), ElementsAreArray(expected_from_mono(mono, -2, 13U, B, o)));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 2, .bottom = 1, .right = 12}));
}

TEST(GrayBitmap, CopyMonoTransparent) {
  auto [mono_store, mono] = make_mono_source();
  auto [store, bmp] = create_gray_bitmap_and_store(20U, 2U);
  bmp.paint_rect(bmp.bounds(), draw::gray_pen{.foreground = B});
  bmp.copy(mono, {.x = 0, .y = 0}, F);
  EXPECT_THAT(bmp.store(), ElementsAreArray(expected_from_mono(mono, 0, 20U, std::nullopt, B)));
}

TEST(GrayBitmap, CopyMonoEntirelyClipped) {
  auto [mono_store, mono] = make_mono_source();
  auto [store, bmp] = create_gray_bitmap_and_store(4U, 4U);
  bmp.copy(mono, {.x = -20, .y = 0}, F, B);
  bmp.copy(mono, {.x = 0, .y = 4}, F, B);
  EXPECT_THAT(bmp.store(), ElementsAreArray(std::vector<std::uint8_t>(16U, o)));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(GrayBitmap, DrawChar) {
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

  auto [store, bmp] = create_gray_bitmap_and_store(8U, 16U);
  draw::draw_char(bmp, gc, minimal, character, draw::point{.x = 0, .y = 0}, F, B);
  // The glyph cache's rendering of the character gives us the expected result.
  auto const& glyph = gc.get(minimal, character).bitmap;
  ASSERT_EQ(glyph.height(), bmp.height());
  EXPECT_THAT(bmp.store(), ElementsAreArray(expected_from_mono(glyph, 0, bmp.width(), B, o)));
}

}  // end anonymous namespace
