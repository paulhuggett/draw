//===- unit_tests/test_line32.cpp -----------------------------------------===//
//* _ _            _________    *
//* | (_)_ __   ___|___ /___ \  *
//* | | | '_ \ / _ \ |_ \ __) | *
//* | | | | | |  __/___) / __/  *
//* |_|_|_| |_|\___|____/_____| *
//*                             *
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
#include "draw/rgba_bitmap.hpp"

// Google test/mock
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <optional>

// Local include
#include "create_bitmap.hpp"
#include "draw/rgba_pen.hpp"
#include "draw/types.hpp"
#include "rect.hpp"

using testing::ElementsAre;
using namespace draw::literals;

namespace {

constexpr auto red = draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00};
auto const red_pen =
    draw::rgba_pen{.pat = draw::black, .foreground = red, .background = {.r = 0, .g = 0, .b = 0, .a = 0}};
constexpr auto r = draw::rgba_premult{red};
constexpr auto x = draw::rgba_premult{};

TEST(Line32, Horizontal) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 3U);
  bmp.line(draw::point{.x = 1, .y = 1}, draw::point{.x = 3, .y = 1}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, r, r, r,  // [1]
                                       x, x, x, x   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 1, .bottom = 1, .right = 3}));
}

TEST(Line32, HorizontalReverse) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 3U);
  bmp.line(draw::point{.x = 3, .y = 1}, draw::point{.x = 1, .y = 1}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, r, r, r,  // [1]
                                       x, x, x, x   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 1, .bottom = 1, .right = 3}));
}

TEST(Line32, OverLongHorizontal) {
  // The line end is too far in the x direction. Check that it is correctly clipped.
  auto [store, bmp] = create_bitmap32_and_store(4U, 3U);
  bmp.line(draw::point{.x = 2, .y = 1}, draw::point{.x = 21, .y = 1}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, r, r,  // [1]
                                       x, x, x, x   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 2, .bottom = 1, .right = 3}));
}

TEST(Line32, OverLongHorizontalLastRow) {
  // Similar to the OverLongHorizontal test in that the x-ordinate of the line end is too large. This checks that we do
  // not write beyond the end of the bitmap storage vector.
  auto [store, bmp] = create_bitmap32_and_store(4U, 3U);
  bmp.line(draw::point{.x = 0, .y = 2}, draw::point{.x = 4, .y = 2}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, x, x,  // [1]
                                       r, r, r, r   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 2, .left = 0, .bottom = 2, .right = 3}));
}

TEST(Line32, HorizontalClippedXTooLarge) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 3U);
  bmp.line(draw::point{.x = 5, .y = 1}, draw::point{.x = 25, .y = 1}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, x, x,  // [1]
                                       x, x, x, x   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(Line32, HorizontalClippedYTooLarge) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 3U);
  bmp.line(draw::point{.x = 0, .y = 4}, draw::point{.x = 3, .y = 4}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, x, x,  // [1]
                                       x, x, x, x   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(Line32, Vertical) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 5U);
  bmp.line(draw::point{.x = 2, .y = 1}, draw::point{.x = 2, .y = 3}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, r, x,  // [1]
                                       x, x, r, x,  // [2]
                                       x, x, r, x,  // [3]
                                       x, x, x, x   // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 2, .bottom = 3, .right = 2}));
}

TEST(Line32, VerticalReversed) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 5U);
  bmp.line(draw::point{.x = 2, .y = 3}, draw::point{.x = 2, .y = 1}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, r, x,  // [1]
                                       x, x, r, x,  // [2]
                                       x, x, r, x,  // [3]
                                       x, x, x, x   // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 2, .bottom = 3, .right = 2}));
}

TEST(Line32, LastVerticalColumn) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 5U);
  bmp.line(draw::point{.x = 3, .y = 1}, draw::point{.x = 3, .y = 3}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, x, r,  // [1]
                                       x, x, x, r,  // [2]
                                       x, x, x, r,  // [3]
                                       x, x, x, x   // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 1, .left = 3, .bottom = 3, .right = 3}));
}

TEST(Line32, VerticalClippedXTooLarge) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 5U);
  bmp.line(draw::point{.x = 16, .y = 2}, draw::point{.x = 16, .y = 6}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, x, x,  // [1]
                                       x, x, x, x,  // [2]
                                       x, x, x, x,  // [3]
                                       x, x, x, x   // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(Line32, VerticalClippedYTooLarge) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 5U);
  bmp.line(draw::point{.x = 1, .y = 5}, draw::point{.x = 1, .y = 10}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, x, x,  // [1]
                                       x, x, x, x,  // [2]
                                       x, x, x, x,  // [3]
                                       x, x, x, x   // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(Line32, HorizontalEntirelyLeftOfBitmap) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 3U);
  bmp.line(draw::point{.x = -5, .y = 1}, draw::point{.x = -2, .y = 1}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, x, x,  // [1]
                                       x, x, x, x   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(Line32, VerticalEntirelyAboveBitmap) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 3U);
  bmp.line(draw::point{.x = 1, .y = -5}, draw::point{.x = 1, .y = -2}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, x, x,  // [1]
                                       x, x, x, x   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

/// The result of compositing red with alpha \p a onto the (opaque black) initial bitmap contents.
constexpr draw::rgba_premult red_alpha(std::uint8_t const a) {
  return draw::rgba_premult{a, 0x00, 0x00};
}

TEST(Line32, Diagonal1) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 5U);
  bmp.line(draw::point{.x = 0, .y = 0}, draw::point{.x = 3, .y = 4}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(r, x, x, x,                              // [0]
                                       red_alpha(0x40), red_alpha(0xBF), x, x,  // [1]
                                       x, red_alpha(0x80), red_alpha(0x80), x,  // [2]
                                       x, x, red_alpha(0xBF), red_alpha(0x40),  // [3]
                                       x, x, x, r                               // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 4, .right = 3}));
}

TEST(Line32, Diagonal2) {
  // The same as Diagonal1 but with the end points swapped: the result should be identical.
  auto [store, bmp] = create_bitmap32_and_store(4U, 5U);
  bmp.line(draw::point{.x = 3, .y = 4}, draw::point{.x = 0, .y = 0}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(r, x, x, x,                              // [0]
                                       red_alpha(0x40), red_alpha(0xBF), x, x,  // [1]
                                       x, red_alpha(0x80), red_alpha(0x80), x,  // [2]
                                       x, x, red_alpha(0xBF), red_alpha(0x40),  // [3]
                                       x, x, x, r                               // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 4, .right = 3}));
}

TEST(Line32, Diagonal3) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 5U);
  bmp.line(draw::point{.x = 0, .y = 0}, draw::point{.x = 3, .y = 1}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(r, red_alpha(0xAA), red_alpha(0x55), x,  // [0]
                                       x, red_alpha(0x55), red_alpha(0xAA), r,  // [1]
                                       x, x, x, x,                              // [2]
                                       x, x, x, x,                              // [3]
                                       x, x, x, x                               // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 1, .right = 3}));
}

TEST(Line32, DiagonalAscending) {
  // Diagonal1 reflected vertically: y decreases as x increases.
  auto [store, bmp] = create_bitmap32_and_store(4U, 5U);
  bmp.line(draw::point{.x = 0, .y = 4}, draw::point{.x = 3, .y = 0}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, r,                              // [0]
                                       x, x, red_alpha(0xBF), red_alpha(0x40),  // [1]
                                       x, red_alpha(0x80), red_alpha(0x80), x,  // [2]
                                       red_alpha(0x40), red_alpha(0xBF), x, x,  // [3]
                                       r, x, x, x                               // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 4, .right = 3}));
}

TEST(Line32, DiagonalAscendingShallow) {
  // Diagonal3 reflected vertically.
  auto [store, bmp] = create_bitmap32_and_store(4U, 2U);
  bmp.line(draw::point{.x = 0, .y = 1}, draw::point{.x = 3, .y = 0}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, red_alpha(0x55), red_alpha(0xAA), r,  // [0]
                                       r, red_alpha(0xAA), red_alpha(0x55), x   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 1, .right = 3}));
}

TEST(Line32, FortyFiveDegrees) {
  // A line at exactly 45 degrees falls precisely on pixel centers so needs no anti-aliasing.
  auto [store, bmp] = create_bitmap32_and_store(4U, 4U);
  bmp.line(draw::point{.x = 0, .y = 0}, draw::point{.x = 3, .y = 3}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(r, x, x, x,  // [0]
                                       x, r, x, x,  // [1]
                                       x, x, r, x,  // [2]
                                       x, x, x, r   // [3]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 3, .right = 3}));
}

TEST(Line32, ShallowClippedRight) {
  // The line continues beyond the right edge of the bitmap. The visible part must keep the line's true slope.
  auto [store, bmp] = create_bitmap32_and_store(4U, 5U);
  bmp.line(draw::point{.x = 0, .y = 0}, draw::point{.x = 7, .y = 3}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(r, red_alpha(0x92), red_alpha(0x24), x,                // [0]
                                       x, red_alpha(0x6D), red_alpha(0xDB), red_alpha(0xB6),  // [1]
                                       x, x, x, red_alpha(0x49),                              // [2]
                                       x, x, x, x,                                            // [3]
                                       x, x, x, x                                             // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 2, .right = 3}));
}

TEST(Line32, SteepClippedBottom) {
  // The line continues beyond the bottom edge of the bitmap.
  auto [store, bmp] = create_bitmap32_and_store(4U, 5U);
  bmp.line(draw::point{.x = 0, .y = 0}, draw::point{.x = 1, .y = 8}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(r, x, x, x,                              // [0]
                                       red_alpha(0xDF), red_alpha(0x20), x, x,  // [1]
                                       red_alpha(0xBF), red_alpha(0x40), x, x,  // [2]
                                       red_alpha(0x9F), red_alpha(0x60), x, x,  // [3]
                                       red_alpha(0x80), red_alpha(0x80), x, x   // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 4, .right = 1}));
}

TEST(Line32, ClippedMinorAxis) {
  // A shallow line which leaves the bottom of the bitmap before reaching its right edge. The pixels below the bitmap
  // must be clipped.
  auto [store, bmp] = create_bitmap32_and_store(6U, 2U);
  bmp.line(draw::point{.x = 0, .y = 0}, draw::point{.x = 5, .y = 3}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(r, red_alpha(0x66), x, x, x, x,                             // [0]
                                       x, red_alpha(0x99), red_alpha(0xCC), red_alpha(0x33), x, x  // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 1, .right = 3}));
}

TEST(Line32, CoverageTooSmallToDraw) {
  // A long, shallow line. At x=1, the pixel at y=1 has a coverage of 1/600 which rounds to an alpha of 0: it is left
  // unchanged and isn't included in the dirty rectangle.
  auto [store, bmp] = create_bitmap32_and_store(2U, 2U);
  bmp.line(draw::point{.x = 0, .y = 0}, draw::point{.x = 600, .y = 1}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(r, r,  // [0]
                                       x, x   // [1]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 0, .right = 1}));
}

TEST(Line32, ShallowClippedTopLeft) {
  // The line starts above and to the left of the bitmap.
  auto [store, bmp] = create_bitmap32_and_store(4U, 3U);
  bmp.line(draw::point{.x = -3, .y = -1}, draw::point{.x = 3, .y = 2}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(red_alpha(0x80), x, x, x,                // [0]
                                       red_alpha(0x80), r, red_alpha(0x80), x,  // [1]
                                       x, x, red_alpha(0x80), r                 // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 2, .right = 3}));
}

TEST(Line32, DiagonalEntirelyOutsideBitmap) {
  auto [store, bmp] = create_bitmap32_and_store(4U, 3U);
  bmp.line(draw::point{.x = 10, .y = 10}, draw::point{.x = 20, .y = 15}, red_pen);
  bmp.line(draw::point{.x = -20, .y = -15}, draw::point{.x = -10, .y = -10}, red_pen);
  bmp.line(draw::point{.x = -5, .y = 10}, draw::point{.x = 10, .y = 20}, red_pen);
  EXPECT_THAT(bmp.store(), ElementsAre(x, x, x, x,  // [0]
                                       x, x, x, x,  // [1]
                                       x, x, x, x   // [2]
                                       ));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

}  // end anonymous namespace
