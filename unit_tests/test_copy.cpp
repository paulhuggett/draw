//===- unit_tests/test_copy.cpp -------------------------------------------===//
//*                         *
//*   ___ ___  _ __  _   _  *
//*  / __/ _ \| '_ \| | | | *
//* | (_| (_) | |_) | |_| | *
//*  \___\___/| .__/ \__, | *
//*           |_|    |___/  *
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

// DUT
#include "draw/basic_bitmap.hpp"
#include "draw/gray_bitmap.hpp"
#include "draw/mono_bitmap.hpp"
#include "draw/rgba_bitmap.hpp"
#include "draw/types.hpp"

// Standard library
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

// Google test/mock/fuzz
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#if defined(DRAW_FUZZ_TESTS) && DRAW_FUZZ_TESTS
#include <fuzztest/fuzztest.h>
#endif

// Local include
#include "create_bitmap.hpp"
#include "rect.hpp"

namespace {

using testing::ElementsAre;
using testing::ElementsAreArray;
using namespace draw::literals;

std::tuple<std::vector<std::byte>, draw::mono_bitmap> create_pattern_filled_bitmap_and_store(std::uint16_t const width,
                                                                                             std::uint16_t const height,
                                                                                             draw::pattern const& pat) {
  auto [store, bmp] = create_bitmap_and_store(width, height);
  bmp.paint_rect(bmp.bounds(), draw::mono_pen{.pat = pat});
  return {std::move(store), std::move(bmp)};
}

std::tuple<std::vector<std::byte>, draw::mono_bitmap> create_black_filled_bitmap_and_store(std::uint16_t const width,
                                                                                           std::uint16_t const height) {
  return create_pattern_filled_bitmap_and_store(width, height, draw::black);
}

std::tuple<std::vector<std::byte>, draw::mono_bitmap> create_framed_bitmap_and_store(std::uint16_t const width,
                                                                                     std::uint16_t const height) {
  auto [store, bmp] = create_bitmap_and_store(width, height);
  bmp.frame_rect(bmp.bounds(), draw::mono_pen{.pat = draw::black});
  return std::make_tuple(std::move(store), std::move(bmp));
}

constexpr std::array empty{
    0b00000000_b,  // [0]
    0b00000000_b,  // [1]
    0b00000000_b,  // [2]
    0b00000000_b,  // [3]
    0b00000000_b,  // [4]
    0b00000000_b,  // [5]
    0b00000000_b,  // [6]
    0b00000000_b   // [7]
};

TEST(Copy, SmallerCopiedToTopLeft) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(5U, 4U);
  bmp.copy(bmp2, {.x = 0, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b11111000_b,  // [0]
                                       0b11111000_b,  // [1]
                                       0b11111000_b,  // [2]
                                       0b11111000_b,  // [3]
                                       0b00000000_b,  // [4]
                                       0b00000000_b,  // [5]
                                       0b00000000_b,  // [6]
                                       0b00000000_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 3, .right = 4}));
}

TEST(Copy, SmallerCopiedToMiddleCopyMode) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  // Fill the destination bitmap with gray.
  bmp.paint_rect(bmp.bounds(), draw::mono_pen{.pat = draw::gray});
  // Reset the dirty area.
  bmp.clean();

  auto [store2, bmp2] = create_black_filled_bitmap_and_store(4U, 4U);
  bmp.copy(bmp2, {.x = 2, .y = 2}, draw::transfer_mode::mode_copy);

  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b,  // [0]
                                       0b01010101_b,  // [1]
                                       0b10111110_b,  // [2]
                                       0b01111101_b,  // [3]
                                       0b10111110_b,  // [4]
                                       0b01111101_b,  // [5]
                                       0b10101010_b,  // [6]
                                       0b01010101_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 2, .left = 2, .bottom = 5, .right = 5}));
}

TEST(Copy, SmallerCrossingDestinationBytesCopiedToMiddleCopyMode) {
  auto [store, bmp] = create_bitmap_and_store(16U, 8U);

  auto [store2, bmp2] = create_black_filled_bitmap_and_store(4U, 4U);
  bmp.copy(bmp2, {.x = 6, .y = 2}, draw::transfer_mode::mode_copy);

  EXPECT_THAT(bmp.store(), ElementsAre(0b00000000_b, 0b00000000_b,  // [0]
                                       0b00000000_b, 0b00000000_b,  // [1]
                                       0b00000011_b, 0b11000000_b,  // [2]
                                       0b00000011_b, 0b11000000_b,  // [3]
                                       0b00000011_b, 0b11000000_b,  // [4]
                                       0b00000011_b, 0b11000000_b,  // [5]
                                       0b00000000_b, 0b00000000_b,  // [6]
                                       0b00000000_b, 0b00000000_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 2, .left = 6, .bottom = 5, .right = 9}));
}

TEST(Copy, SmallerCrossingDestinationBytesCopiedToCornerCopyMode) {
  auto [store, bmp] = create_bitmap_and_store(16U, 8U);

  auto [store2, bmp2] = create_black_filled_bitmap_and_store(4U, 4U);
  bmp.copy(bmp2, {.x = 13, .y = 5}, draw::transfer_mode::mode_copy);

  EXPECT_THAT(bmp.store(), ElementsAre(0b00000000_b, 0b00000000_b,  // [0]
                                       0b00000000_b, 0b00000000_b,  // [1]
                                       0b00000000_b, 0b00000000_b,  // [2]
                                       0b00000000_b, 0b00000000_b,  // [3]
                                       0b00000000_b, 0b00000000_b,  // [4]
                                       0b00000000_b, 0b00000111_b,  // [5]
                                       0b00000000_b, 0b00000111_b,  // [6]
                                       0b00000000_b, 0b00000111_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 5, .left = 13, .bottom = 7, .right = 15}));
}

TEST(Copy, SmallerCopiedToMiddleOrMode) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  bmp.paint_rect(bmp.bounds(), draw::mono_pen{.pat = draw::gray});
  bmp.clean();

  auto [store2, bmp2] = create_bitmap_and_store(4U, 4U);
  bmp2.frame_rect(bmp2.bounds(), draw::mono_pen{});
  bmp2.clean();

  bmp.copy(bmp2, {.x = 2, .y = 2}, draw::transfer_mode::mode_or);
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b,  // [0]
                                       0b01010101_b,  // [1]
                                       0b10111110_b,  // [2]
                                       0b01110101_b,  // [3]
                                       0b10101110_b,  // [4]
                                       0b01111101_b,  // [5]
                                       0b10101010_b,  // [6]
                                       0b01010101_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 2, .left = 2, .bottom = 5, .right = 5}));
}

TEST(Copy, SmallerBitmapWithNegativeXAndPartiallyVisible) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(4U, 4U);
  bmp.copy(bmp2, {.x = -2, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b11000000_b,  // [0]
                                       0b11000000_b,  // [1]
                                       0b11000000_b,  // [2]
                                       0b11000000_b,  // [3]
                                       0b00000000_b,  // [4]
                                       0b00000000_b,  // [5]
                                       0b00000000_b,  // [6]
                                       0b00000000_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 3, .right = 1}));
}

TEST(Copy, SmallerBitmapWithVeryNegativeX) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_bitmap_and_store(4U, 4U);
  bmp2.paint_rect(bmp2.bounds(), draw::mono_pen{.pat = draw::black});
  bmp.copy(bmp2, draw::point{.x = -8, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAreArray(empty));
}

TEST(Copy, SmallerBitmapWithPositiveXMakingItPartiallyVisible) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_bitmap_and_store(4U, 4U);
  bmp2.paint_rect(bmp2.bounds(), draw::mono_pen{.pat = draw::black});
  bmp.copy(bmp2, draw::point{.x = 6, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b00000011_b,  // [0]
                                       0b00000011_b,  // [1]
                                       0b00000011_b,  // [2]
                                       0b00000011_b,  // [3]
                                       0b00000000_b,  // [4]
                                       0b00000000_b,  // [5]
                                       0b00000000_b,  // [6]
                                       0b00000000_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 6, .bottom = 3, .right = 7}));
}

TEST(Copy, SmallerBitmapWithLargeX) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_bitmap_and_store(4U, 4U);
  bmp2.paint_rect(bmp2.bounds(), draw::mono_pen{.pat = draw::black});
  bmp.copy(bmp2, draw::point{.x = 10, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAreArray(empty));
}

TEST(Copy, SmallerBitmapWithNegativeYAndPartiallyVisible) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(4U, 4U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = -2}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b11110000_b,  // [0]
                                       0b11110000_b,  // [1]
                                       0b00000000_b,  // [2]
                                       0b00000000_b,  // [3]
                                       0b00000000_b,  // [4]
                                       0b00000000_b,  // [5]
                                       0b00000000_b,  // [6]
                                       0b00000000_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 1, .right = 3}));
}

TEST(Copy, SmallerBitmapWithVeryNegativeY) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(4U, 4U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = -10}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAreArray(empty));
}

TEST(Copy, SmallerBitmapWithYMakingItPartiallyVisible) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(4U, 4U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = 6}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b00000000_b,  // [0]
                                       0b00000000_b,  // [1]
                                       0b00000000_b,  // [2]
                                       0b00000000_b,  // [3]
                                       0b00000000_b,  // [4]
                                       0b00000000_b,  // [5]
                                       0b11110000_b,  // [6]
                                       0b11110000_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 6, .left = 0, .bottom = 7, .right = 3}));
}

TEST(Copy, SmallerBitmapWithLargeY) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(4U, 4U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = 10}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAreArray(empty));
}

TEST(Copy, LargerCopiedToTopLeft) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(16U, 16U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b11111111_b,  // [0]
                                       0b11111111_b,  // [1]
                                       0b11111111_b,  // [2]
                                       0b11111111_b,  // [3]
                                       0b11111111_b,  // [4]
                                       0b11111111_b,  // [5]
                                       0b11111111_b,  // [6]
                                       0b11111111_b   // [7]
                                       ));
  EXPECT_EQ(bmp.bounds(), (draw::rect{.top = 0, .left = 0, .bottom = 7, .right = 7}));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 7, .right = 7}));
}

TEST(Copy, LargerBitmapWithNegativeXAndPartiallyVisible) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(16U, 16U);
  bmp.copy(bmp2, draw::point{.x = -14, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b11000000_b,  // [0]
                                       0b11000000_b,  // [1]
                                       0b11000000_b,  // [2]
                                       0b11000000_b,  // [3]
                                       0b11000000_b,  // [4]
                                       0b11000000_b,  // [5]
                                       0b11000000_b,  // [6]
                                       0b11000000_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 7, .right = 1}));
}

TEST(Copy, LargerBitmapWithVeryNegativeX) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_bitmap_and_store(16U, 16U);
  bmp2.paint_rect(bmp2.bounds(), draw::mono_pen{.pat = draw::black});
  bmp.copy(bmp2, draw::point{.x = -24, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAreArray(empty));
}

TEST(Copy, LargerBitmapWithXMakingItPartiallyVisible) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_bitmap_and_store(16U, 16U);
  bmp2.paint_rect(bmp2.bounds(), draw::mono_pen{.pat = draw::black});
  bmp.copy(bmp2, draw::point{.x = 6, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b00000011_b,  // [0]
                                       0b00000011_b,  // [1]
                                       0b00000011_b,  // [2]
                                       0b00000011_b,  // [3]
                                       0b00000011_b,  // [4]
                                       0b00000011_b,  // [5]
                                       0b00000011_b,  // [6]
                                       0b00000011_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 6, .bottom = 7, .right = 7}));
}

TEST(Copy, LargerBitmapWithLargeX) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_bitmap_and_store(16U, 16U);
  bmp2.paint_rect(bmp2.bounds(), draw::mono_pen{.pat = draw::black});
  bmp.copy(bmp2, draw::point{.x = 20, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAreArray(empty));
}

TEST(Copy, LargerBitmapWithNegativeYAndPartiallyVisible) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(16U, 16U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = -12}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b11111111_b,  // [0]
                                       0b11111111_b,  // [1]
                                       0b11111111_b,  // [2]
                                       0b11111111_b,  // [3]
                                       0b00000000_b,  // [4]
                                       0b00000000_b,  // [5]
                                       0b00000000_b,  // [6]
                                       0b00000000_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 3, .right = 7}));
}

TEST(Copy, LargerBitmapWithVeryNegativeY) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(16U, 16U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = -20}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAreArray(empty));
}

TEST(Copy, LargerBitmapWithYMakingItPartiallyVisible) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(16U, 16U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = 6}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b00000000_b,  // [0]
                                       0b00000000_b,  // [1]
                                       0b00000000_b,  // [2]
                                       0b00000000_b,  // [3]
                                       0b00000000_b,  // [4]
                                       0b00000000_b,  // [5]
                                       0b11111111_b,  // [6]
                                       0b11111111_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 6, .left = 0, .bottom = 7, .right = 7}));
}

TEST(Copy, LargerBitmapWithLargeY) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(16U, 16U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = 10}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAreArray(empty));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
}

TEST(Copy, SmallerFramedTransferModeOr) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  auto [store2, bmp2] = create_framed_bitmap_and_store(4U, 4U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = 0}, draw::transfer_mode::mode_or);
  EXPECT_THAT(bmp.store(), ElementsAre(0b11110000_b,  // [0]
                                       0b10010000_b,  // [1]
                                       0b10010000_b,  // [2]
                                       0b11110000_b,  // [3]
                                       0b00000000_b,  // [4]
                                       0b00000000_b,  // [5]
                                       0b00000000_b,  // [6]
                                       0b00000000_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 3, .right = 3}));
}

TEST(Copy, GrayWithSmallerFramedTransferModeCopy) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  bmp.paint_rect(bmp.bounds(), draw::mono_pen{.pat = draw::gray});
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b,  // [0]
                                       0b01010101_b,  // [1]
                                       0b10101010_b,  // [2]
                                       0b01010101_b,  // [3]
                                       0b10101010_b,  // [4]
                                       0b01010101_b,  // [5]
                                       0b10101010_b,  // [6]
                                       0b01010101_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 7, .right = 7}));
  auto [store2, bmp2] = create_framed_bitmap_and_store(4U, 4U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b11111010_b,  // [0]
                                       0b10010101_b,  // [1]
                                       0b10011010_b,  // [2]
                                       0b11110101_b,  // [3]
                                       0b10101010_b,  // [4]
                                       0b01010101_b,  // [5]
                                       0b10101010_b,  // [6]
                                       0b01010101_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 7, .right = 7}));
}
TEST(Copy, GrayWithSmallerFramedTransferModeOr) {
  auto [store, bmp] = create_bitmap_and_store(8U, 8U);
  bmp.paint_rect(bmp.bounds(), draw::mono_pen{.pat = draw::gray});
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b,  // [0]
                                       0b01010101_b,  // [1]
                                       0b10101010_b,  // [2]
                                       0b01010101_b,  // [3]
                                       0b10101010_b,  // [4]
                                       0b01010101_b,  // [5]
                                       0b10101010_b,  // [6]
                                       0b01010101_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 7, .right = 7}));
  auto [store2, bmp2] = create_framed_bitmap_and_store(4U, 4U);
  bmp.copy(bmp2, draw::point{.x = 0, .y = 0}, draw::transfer_mode::mode_or);
  EXPECT_THAT(bmp.store(), ElementsAre(0b11111010_b,  // [0]
                                       0b11010101_b,  // [1]
                                       0b10111010_b,  // [2]
                                       0b11110101_b,  // [3]
                                       0b10101010_b,  // [4]
                                       0b01010101_b,  // [5]
                                       0b10101010_b,  // [6]
                                       0b01010101_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 7, .right = 7}));
}

TEST(Copy, CopyAlignedBytesTransferModeCopy) {
  constexpr auto bmp_width = 4U * 8U;
  auto [store, bmp] = create_bitmap_and_store(bmp_width, 8U);
  bmp.paint_rect(bmp.bounds(), draw::mono_pen{.pat = draw::gray});
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [0]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [1]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [2]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [3]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [4]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [5]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [6]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(),
            (draw::rect{.top = 0, .left = 0, .bottom = 7, .right = static_cast<draw::coordinate>(bmp_width) - 1}));
  auto [store2, bmp2] = create_framed_bitmap_and_store(2U * 8U, 4U);
  bmp.copy(bmp2, draw::point{.x = 8, .y = 2}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [0]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [1]
                                       0b10101010_b, 0b11111111_b, 0b11111111_b, 0b10101010_b,  // [2]
                                       0b01010101_b, 0b10000000_b, 0b00000001_b, 0b01010101_b,  // [3]
                                       0b10101010_b, 0b10000000_b, 0b00000001_b, 0b10101010_b,  // [4]
                                       0b01010101_b, 0b11111111_b, 0b11111111_b, 0b01010101_b,  // [5]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [6]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(),
            (draw::rect{.top = 0, .left = 0, .bottom = 7, .right = static_cast<draw::coordinate>(bmp_width) - 1}));
}

TEST(Copy, CopyAlignedBytesPartialRightEdgeTransferModeCopy) {
  constexpr auto bmp_width = 4U * 8U;
  auto [store, bmp] = create_bitmap_and_store(bmp_width, 8U);
  bmp.paint_rect(bmp.bounds(), draw::mono_pen{.pat = draw::gray});
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [0]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [1]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [2]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [3]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [4]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [5]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [6]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(),
            (draw::rect{.top = 0, .left = 0, .bottom = 7, .right = static_cast<draw::coordinate>(bmp_width) - 1}));
  auto [store2, bmp2] = create_framed_bitmap_and_store(2U * 8U - 4U, 4U);
  bmp.copy(bmp2, draw::point{.x = 8, .y = 2}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [0]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [1]
                                       0b10101010_b, 0b11111111_b, 0b11111010_b, 0b10101010_b,  // [2]
                                       0b01010101_b, 0b10000000_b, 0b00010101_b, 0b01010101_b,  // [3]
                                       0b10101010_b, 0b10000000_b, 0b00011010_b, 0b10101010_b,  // [4]
                                       0b01010101_b, 0b11111111_b, 0b11110101_b, 0b01010101_b,  // [5]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [6]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b   // [7]
                                       ));
  EXPECT_EQ(bmp.dirty(),
            (draw::rect{.top = 0, .left = 0, .bottom = 7, .right = static_cast<draw::coordinate>(bmp_width) - 1}));
}

TEST(Copy, CopyMultipleAlignedBytesTransferModeCopy) {
  auto [store, bmp] = create_bitmap_and_store(32U, 6U);
  bmp.paint_rect(bmp.bounds(), draw::mono_pen{.pat = draw::gray});
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [0]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [1]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [2]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [3]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [4]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b   // [5]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 5, .right = 31}));
  auto [store2, bmp2] = create_framed_bitmap_and_store(24U, 4U);
  bmp.copy(bmp2, draw::point{.x = 3, .y = 1}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [0]
                                       0b01011111_b, 0b11111111_b, 0b11111111_b, 0b11110101_b,  // [1]
                                       0b10110000_b, 0b00000000_b, 0b00000000_b, 0b00101010_b,  // [2]
                                       0b01010000_b, 0b00000000_b, 0b00000000_b, 0b00110101_b,  // [3]
                                       0b10111111_b, 0b11111111_b, 0b11111111_b, 0b11101010_b,  // [4]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b   // [5]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 5, .right = 31}));
}

TEST(Copy, MisalignedTiny) {
  auto [store, bmp] = create_bitmap_and_store(16U, 1U);
  EXPECT_THAT(bmp.store(), ElementsAre(0b00000000_b, 0b00000000_b));
  EXPECT_EQ(bmp.dirty(), std::nullopt);
  auto [store2, bmp2] = create_black_filled_bitmap_and_store(8U, 1U);
  bmp.copy(bmp2, draw::point{.x = 2, .y = 0}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b00111111_b, 0b11000000_b));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 2, .bottom = 0, .right = 9}));
}

TEST(Copy, MisalignedWideModeCopy) {
  auto [store, bmp] = create_bitmap_and_store(24U, 5U);
  bmp.paint_rect(bmp.bounds(), draw::mono_pen{.pat = draw::gray});
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 4, .right = 23}));
  auto [store2, bmp2] = create_framed_bitmap_and_store(16U, 3U);
  bmp.copy(bmp2, draw::point{.x = 2, .y = 1}, draw::transfer_mode::mode_copy);
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b, 0b10101010_b, 0b10101010_b,  // [0]
                                       0b01111111_b, 0b11111111_b, 0b11010101_b,  // [1]
                                       0b10100000_b, 0b00000000_b, 0b01101010_b,  // [2]
                                       0b01111111_b, 0b11111111_b, 0b11010101_b,  // [3]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b   // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 4, .right = 23}));
}

TEST(Copy, MisalignedWideModeOr) {
  auto [store, bmp] = create_bitmap_and_store(24U, 5U);
  bmp.paint_rect(bmp.bounds(), draw::mono_pen{.pat = draw::gray});
  auto [store2, bmp2] = create_framed_bitmap_and_store(16U, 3U);
  bmp.copy(bmp2, draw::point{.x = 2, .y = 1}, draw::transfer_mode::mode_or);
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b, 0b10101010_b, 0b10101010_b,  // [0]
                                       0b01111111_b, 0b11111111_b, 0b11010101_b,  // [1]
                                       0b10101010_b, 0b10101010_b, 0b11101010_b,  // [2]
                                       0b01111111_b, 0b11111111_b, 0b11010101_b,  // [3]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b   // [4]
                                       ));
  EXPECT_EQ(bmp.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 4, .right = 23}));
}

TEST(Copy, CopyAlignedBytesTransferModeOr) {
  auto [store, bmp] = create_bitmap_and_store(4U * 8U, 8U);
  bmp.paint_rect(bmp.bounds(), draw::mono_pen{.pat = draw::gray});
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [0]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [1]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [2]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [3]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [4]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [5]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [6]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b   // [7]
                                       ));
  auto [store2, bmp2] = create_framed_bitmap_and_store(2U * 8U, 4U);
  bmp.copy(bmp2, draw::point{.x = 8, .y = 2}, draw::transfer_mode::mode_or);
  EXPECT_THAT(bmp.store(), ElementsAre(0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [0]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b,  // [1]
                                       0b10101010_b, 0b11111111_b, 0b11111111_b, 0b10101010_b,  // [2]
                                       0b01010101_b, 0b11010101_b, 0b01010101_b, 0b01010101_b,  // [3]
                                       0b10101010_b, 0b10101010_b, 0b10101011_b, 0b10101010_b,  // [4]
                                       0b01010101_b, 0b11111111_b, 0b11111111_b, 0b01010101_b,  // [5]
                                       0b10101010_b, 0b10101010_b, 0b10101010_b, 0b10101010_b,  // [6]
                                       0b01010101_b, 0b01010101_b, 0b01010101_b, 0b01010101_b   // [7]
                                       ));
}

class CopyToRGBA : public testing::Test {
protected:
  static constexpr auto red = draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00};
  static constexpr auto green = draw::rgba{.r = 0x00, .g = 0xFF, .b = 0x00};
  static constexpr auto R = draw::rgba_premult{red};
  static constexpr auto G = draw::rgba_premult{green};
  static constexpr auto B = draw::rgba_premult{draw::rgba{}};
};

TEST_F(CopyToRGBA, SmallerCopiedToTopLeft) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(4U, 4U);
  auto [src_store, src_bitmap] = create_black_filled_bitmap_and_store(2U, 2U);
  dest_bitmap.copy(src_bitmap, {.x = 0, .y = 0}, red, green);
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(R, R, B, B,  // [0]
                                               R, R, B, B,  // [1]
                                               B, B, B, B,  // [2]
                                               B, B, B, B   // [3]
                                               ));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 1, .right = 1}));
}

TEST_F(CopyToRGBA, SmallerGrayCopiedToTopLeft) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(4U, 4U);
  auto [src_store, src_bitmap] = create_pattern_filled_bitmap_and_store(2U, 2U, draw::gray);
  dest_bitmap.copy(src_bitmap, {.x = 0, .y = 0}, red, green);
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(R, G, B, B,  // [0]
                                               G, R, B, B,  // [1]
                                               B, B, B, B,  // [2]
                                               B, B, B, B   // [3]
                                               ));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 1, .right = 1}));
}

TEST_F(CopyToRGBA, SmallerCopiedToBottomRight) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(4U, 4U);
  auto [src_store, src_bitmap] = create_black_filled_bitmap_and_store(2U, 2U);
  dest_bitmap.copy(src_bitmap, {.x = 2, .y = 2}, red, green);
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(B, B, B, B,  // [0]
                                               B, B, B, B,  // [1]
                                               B, B, R, R,  // [2]
                                               B, B, R, R   // [3]
                                               ));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 2, .left = 2, .bottom = 3, .right = 3}));
}

TEST_F(CopyToRGBA, SmallerGrayCopiedToBottomRight) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(4U, 4U);
  auto [src_store, src_bitmap] = create_pattern_filled_bitmap_and_store(2U, 2U, draw::gray);
  dest_bitmap.copy(src_bitmap, {.x = 2, .y = 2}, red, green);
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(B, B, B, B,  // [0]
                                               B, B, B, B,  // [1]
                                               B, B, R, G,  // [2]
                                               B, B, G, R   // [3]
                                               ));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 2, .left = 2, .bottom = 3, .right = 3}));
}

TEST_F(CopyToRGBA, SmallerGrayCopiedToOverlapLeftEdge) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(4U, 4U);
  auto [src_store, src_bitmap] = create_pattern_filled_bitmap_and_store(2U, 2U, draw::gray);
  dest_bitmap.copy(src_bitmap, {.x = -1, .y = 1}, red, green);
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(B, B, B, B,  // [0]
                                               G, B, B, B,  // [1]
                                               R, B, B, B,  // [2]
                                               B, B, B, B   // [3]
                                               ));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 1, .left = 0, .bottom = 2, .right = 0}));
}

TEST_F(CopyToRGBA, SmallerGrayCopiedPartiallyBeyondRightEdge) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(4U, 4U);
  auto [src_store, src_bitmap] = create_pattern_filled_bitmap_and_store(2U, 2U, draw::gray);
  dest_bitmap.copy(src_bitmap, {.x = 3, .y = 1}, red, green);
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(B, B, B, B,  // [0]
                                               B, B, B, R,  // [1]
                                               B, B, B, G,  // [2]
                                               B, B, B, B   // [3]
                                               ));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 1, .left = 3, .bottom = 2, .right = 3}));
}

TEST_F(CopyToRGBA, SmallerGrayCopiedPartiallyBeyondTopEdge) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(4U, 4U);
  auto [src_store, src_bitmap] = create_pattern_filled_bitmap_and_store(2U, 2U, draw::gray);
  dest_bitmap.copy(src_bitmap, {.x = 1, .y = -1}, red, green);
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(B, G, R, B,  // [0]
                                               B, B, B, B,  // [1]
                                               B, B, B, B,  // [2]
                                               B, B, B, B   // [3]
                                               ));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 0, .left = 1, .bottom = 0, .right = 2}));
}

TEST_F(CopyToRGBA, SmallerGrayCopiedPartiallyBeyondBottomEdge) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(4U, 4U);
  auto [src_store, src_bitmap] = create_pattern_filled_bitmap_and_store(2U, 2U, draw::gray);
  dest_bitmap.copy(src_bitmap, {.x = 1, .y = 3}, red, green);
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(B, B, B, B,  // [0]
                                               B, B, B, B,  // [1]
                                               B, B, B, B,  // [2]
                                               B, R, G, B   // [3]
                                               ));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 3, .left = 1, .bottom = 3, .right = 2}));
}

TEST_F(CopyToRGBA, LargerGrayFullOverlap) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(4U, 4U);
  auto [src_store, src_bitmap] = create_pattern_filled_bitmap_and_store(8U, 8U, draw::gray);
  dest_bitmap.copy(src_bitmap, {.x = 0, .y = 0}, red, green);
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(R, G, R, G,  // [0]
                                               G, R, G, R,  // [1]
                                               R, G, R, G,  // [2]
                                               G, R, G, R   // [3]
                                               ));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 3, .right = 3}));
}

TEST_F(CopyToRGBA, EightPixelWideSource) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(8U, 4U);
  auto [src_store, src_bitmap] = create_pattern_filled_bitmap_and_store(8U, 8U, draw::black);
  dest_bitmap.copy(src_bitmap, {.x = 0, .y = -4}, red, green);
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(R, R, R, R, R, R, R, R,  // [0]
                                               R, R, R, R, R, R, R, R,  // [1]
                                               R, R, R, R, R, R, R, R,  // [2]
                                               R, R, R, R, R, R, R, R   // [3]
                                               ));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 3, .right = 7}));
}

/// Returns true if pixel (x,y) of a monochrome bitmap is set.
bool mono_pixel(draw::mono_bitmap const& bm, unsigned const x, unsigned const y) {
  return (bm.store()[(std::size_t{y} * bm.stride()) + (x / 8U)] & (std::byte{0x80} >> (x % 8U))) != std::byte{0};
}

/// Creates a monochrome bitmap whose pixels are all distinguishable from those of their neighbours. Each row contains
/// a mixture of whole set bytes, whole clear bytes, and partial bytes so that both the whole-byte fast paths and the
/// bit-by-bit paths of a copy are exercised.
std::tuple<std::vector<std::byte>, draw::mono_bitmap> create_irregular_bitmap_and_store(std::uint16_t const width,
                                                                                        std::uint16_t const height) {
  auto [store, bmp] = create_bitmap_and_store(width, height);
  for (auto y = draw::coordinate{0}; y < static_cast<draw::coordinate>(height); ++y) {
    for (auto x = draw::coordinate{0}; x < static_cast<draw::coordinate>(width); ++x) {
      // Bytes 1 (mod 3) are solid, bytes 2 (mod 3) are empty; the remainder carry a pattern that varies with y.
      auto const byte = (x / 8) % 3;
      auto const on = byte == 1 || (byte == 0 && ((x * 5 + y * 3) % 7) < 3);
      bmp.set({.x = x, .y = y}, draw::mono_pen{.pat = on ? draw::black : draw::white});
    }
  }
  return {std::move(store), std::move(bmp)};
}

/// Copies \p source to a new RGBA bitmap of size (dest_width × dest_height) at \p pos and checks the result against a
/// simple pixel-by-pixel reference implementation. The dirty rectangle must cover exactly the visible part of the
/// source.
void check_copy_mono_to_rgba(draw::mono_bitmap const& source, std::uint16_t const dest_width,
                             std::uint16_t const dest_height, draw::point const pos) {
  static constexpr auto red = draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00};
  static constexpr auto green = draw::rgba{.r = 0x00, .g = 0xFF, .b = 0x00};
  static constexpr auto blank = draw::rgba_premult{};

  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(dest_width, dest_height);
  dest_bitmap.copy(source, pos, red, green);

  std::vector<draw::rgba_premult> expected;
  std::optional<draw::rect> expected_dirty;
  for (auto y = 0; y < int{dest_height}; ++y) {
    for (auto x = 0; x < int{dest_width}; ++x) {
      auto const sx = x - int{pos.x};
      auto const sy = y - int{pos.y};
      if (sx < 0 || sy < 0 || sx >= int{source.width()} || sy >= int{source.height()}) {
        expected.push_back(blank);
        continue;
      }
      expected.push_back(
          draw::rgba_premult{mono_pixel(source, static_cast<unsigned>(sx), static_cast<unsigned>(sy)) ? red : green});
      auto const pixel = draw::rect{.top = static_cast<draw::coordinate>(y),
                                    .left = static_cast<draw::coordinate>(x),
                                    .bottom = static_cast<draw::coordinate>(y),
                                    .right = static_cast<draw::coordinate>(x)};
      expected_dirty = expected_dirty ? expected_dirty->union_rect(pixel) : pixel;
    }
  }
  EXPECT_THAT(dest_bitmap.store(), ElementsAreArray(expected));
  EXPECT_EQ(dest_bitmap.dirty(), expected_dirty);
}

TEST(CopyToRGBAClip, OverlapLeftEdge) {
  for (auto const src_width : {std::uint16_t{16}, std::uint16_t{13}, std::uint16_t{21}}) {
    auto [src_store, src_bitmap] = create_irregular_bitmap_and_store(src_width, 3U);
    for (auto offset = draw::coordinate{1}; offset <= 7; ++offset) {
      SCOPED_TRACE(testing::Message() << "src_width=" << src_width << " x=" << -offset);
      check_copy_mono_to_rgba(src_bitmap, 24U, 4U, {.x = static_cast<draw::coordinate>(-offset), .y = 1});
    }
  }
}

TEST(CopyToRGBAClip, OverlapLeftEdgeByMoreThanAByte) {
  auto [src_store, src_bitmap] = create_irregular_bitmap_and_store(29U, 3U);
  for (auto offset = draw::coordinate{8}; offset <= 20; ++offset) {
    SCOPED_TRACE(testing::Message() << "x=" << -offset);
    check_copy_mono_to_rgba(src_bitmap, 16U, 3U, {.x = static_cast<draw::coordinate>(-offset), .y = 0});
  }
}

TEST(CopyToRGBAClip, OverlapRightEdge) {
  for (auto const src_width : {std::uint16_t{16}, std::uint16_t{13}, std::uint16_t{21}}) {
    auto [src_store, src_bitmap] = create_irregular_bitmap_and_store(src_width, 3U);
    for (auto offset = draw::coordinate{1}; offset < static_cast<draw::coordinate>(src_width); ++offset) {
      SCOPED_TRACE(testing::Message() << "src_width=" << src_width << " visible=" << offset);
      check_copy_mono_to_rgba(src_bitmap, 20U, 3U, {.x = static_cast<draw::coordinate>(20 - offset), .y = 0});
    }
  }
}

TEST(CopyToRGBAClip, OverlapBothEdges) {
  auto [src_store, src_bitmap] = create_irregular_bitmap_and_store(32U, 5U);
  for (auto offset = draw::coordinate{1}; offset <= 7; ++offset) {
    SCOPED_TRACE(testing::Message() << "x=" << -offset);
    check_copy_mono_to_rgba(src_bitmap, 19U, 3U, {.x = static_cast<draw::coordinate>(-offset), .y = -1});
  }
}

TEST(CopyToRGBAClip, OverlapTopAndBottomEdges) {
  auto [src_store, src_bitmap] = create_irregular_bitmap_and_store(13U, 9U);
  for (auto y = draw::coordinate{-8}; y < 4; ++y) {
    SCOPED_TRACE(testing::Message() << "y=" << y);
    check_copy_mono_to_rgba(src_bitmap, 16U, 4U, {.x = 2, .y = y});
    check_copy_mono_to_rgba(src_bitmap, 16U, 4U, {.x = -3, .y = y});
  }
}

TEST(CopyToRGBAClip, Unclipped) {
  auto [src_store, src_bitmap] = create_irregular_bitmap_and_store(21U, 3U);
  for (auto x = draw::coordinate{0}; x <= 11; ++x) {
    SCOPED_TRACE(testing::Message() << "x=" << x);
    check_copy_mono_to_rgba(src_bitmap, 32U, 4U, {.x = x, .y = 1});
  }
}

TEST(CopyToRGBAClip, FullyClipped) {
  auto [src_store, src_bitmap] = create_irregular_bitmap_and_store(13U, 3U);
  for (auto const pos : {draw::point{.x = -13, .y = 0}, draw::point{.x = -20, .y = 0}, draw::point{.x = 8, .y = 0},
                         draw::point{.x = 9, .y = 0}, draw::point{.x = 0, .y = -3}, draw::point{.x = 0, .y = -4},
                         draw::point{.x = 0, .y = 4}, draw::point{.x = 0, .y = 5}, draw::point{.x = -13, .y = -3}}) {
    SCOPED_TRACE(testing::Message() << "x=" << pos.x << " y=" << pos.y);
    auto [dest_store, dest_bitmap] = create_bitmap32_and_store(8U, 4U);
    dest_bitmap.copy(src_bitmap, pos, draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00},
                     draw::rgba{.r = 0x00, .g = 0xFF, .b = 0x00});
    EXPECT_EQ(dest_bitmap.dirty(), std::nullopt);
    EXPECT_THAT(dest_bitmap.store(), testing::Each(draw::rgba_premult{}));
  }
}

void CopyMonoToMono(draw::point src_size, draw::point dest_size, draw::point pos) {
  if (constexpr auto valid_size = [](draw::point const size) constexpr { return size.x > 0 && size.y > 0; };
      !valid_size(src_size) || !valid_size(dest_size)) {
    return;
  }
  if (constexpr auto sensible_size = [](draw::point const size) constexpr { return size.x < 32 && size.y < 32; };
      !sensible_size(src_size) || !sensible_size(dest_size)) {
    return;
  }
  auto [src_store, src_bitmap] = create_pattern_filled_bitmap_and_store(
      static_cast<std::uint16_t>(src_size.x), static_cast<std::uint16_t>(src_size.y), draw::black);
  auto [dest_store, dest_bitmap] =
      create_bitmap_and_store(static_cast<std::uint16_t>(dest_size.x), static_cast<std::uint16_t>(dest_size.y));
  dest_bitmap.copy(src_bitmap, pos, draw::transfer_mode::mode_copy);
}
#if defined(DRAW_FUZZ_TESTS) && DRAW_FUZZ_TESTS
// NOLINTNEXTLINE
FUZZ_TEST(CopyMonoToMonoFuzz, CopyMonoToMono);
#endif
// NOLINTNEXTLINE
TEST(CopyMonoToMonoFuzz, Empty) {
  CopyMonoToMono({.x = 1, .y = 1}, {.x = 1, .y = 1}, {.x = 0, .y = 0});
}

void CopyMonoToRGBA(draw::point src_size, draw::point dest_size, draw::point pos) {
  if (constexpr auto valid_size = [](draw::point const size) constexpr { return size.x > 0 && size.y > 0; };
      !valid_size(src_size) || !valid_size(dest_size)) {
    return;
  }
  if (constexpr auto sensible_size = [](draw::point const size) constexpr { return size.x < 32 && size.y < 32; };
      !sensible_size(src_size) || !sensible_size(dest_size)) {
    return;
  }
  auto [src_store, src_bitmap] = create_pattern_filled_bitmap_and_store(
      static_cast<std::uint16_t>(src_size.x), static_cast<std::uint16_t>(src_size.y), draw::black);
  auto [dest_store, dest_bitmap] =
      create_bitmap32_and_store(static_cast<std::uint16_t>(dest_size.x), static_cast<std::uint16_t>(dest_size.y));
  dest_bitmap.copy(src_bitmap, pos, draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00},
                   draw::rgba{.r = 0x00, .g = 0xFF, .b = 0x00});
}

#if defined(DRAW_FUZZ_TESTS) && DRAW_FUZZ_TESTS
// NOLINTNEXTLINE
FUZZ_TEST(CopyToRGBAFuzz, CopyMonoToRGBA);
#endif
// NOLINTNEXTLINE
TEST(CopyToRGBAFuzz, Empty) {
  CopyMonoToRGBA({.x = 1, .y = 1}, {.x = 1, .y = 1}, {.x = 0, .y = 0});
}

/// Creates a grayscale bitmap of size (width × height) whose pixels are given in row order by \p pixels.
std::tuple<std::vector<std::uint8_t>, draw::gray_bitmap> create_gray_bitmap_with_contents(
    std::uint16_t const width, std::uint16_t const height, std::span<std::uint8_t const> const pixels) {
  auto [store, bmp] = create_gray_bitmap_and_store(width, height);
  assert(pixels.size() == bmp.store().size());
  std::ranges::copy(pixels, bmp.store().begin());
  return {std::move(store), bmp};
}

class CopyGrayToRGBA : public testing::Test {
protected:
  static constexpr auto red = draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00};
  static constexpr auto green = draw::rgba{.r = 0x00, .g = 0xFF, .b = 0x00};
  static constexpr auto transparent = draw::rgba{.r = 0x00, .g = 0x00, .b = 0x00, .a = 0x00};
  static constexpr auto R = draw::rgba_premult{red};
  static constexpr auto G = draw::rgba_premult{green};
  static constexpr auto B = draw::rgba_premult{draw::rgba{}};
};

TEST_F(CopyGrayToRGBA, FullAndZeroCoverage) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(4U, 4U);
  static constexpr auto src = std::array<std::uint8_t, 4>{
      0xFF, 0x00,  // [0]
      0x00, 0xFF   // [1]
  };
  auto [src_store, src_bitmap] = create_gray_bitmap_with_contents(2U, 2U, src);
  dest_bitmap.copy(src_bitmap, {.x = 1, .y = 1}, red, green);
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(B, B, B, B,  // [0]
                                               B, R, G, B,  // [1]
                                               B, G, R, B,  // [2]
                                               B, B, B, B   // [3]
                                               ));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 1, .left = 1, .bottom = 2, .right = 2}));
}

TEST_F(CopyGrayToRGBA, PartialCoverageMixesForegroundAndBackground) {
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(3U, 1U);
  auto [src_store, src_bitmap] =
      create_gray_bitmap_with_contents(3U, 1U, std::array<std::uint8_t, 3>{0x40, 0x80, 0xC0});
  dest_bitmap.copy(src_bitmap, {.x = 0, .y = 0}, red, green);
  EXPECT_THAT(dest_bitmap.store(),
              ElementsAre(draw::rgba_premult{0x40, 0xBF, 0x00, 0xFF}, draw::rgba_premult{0x80, 0x7F, 0x00, 0xFF},
                          draw::rgba_premult{0xC0, 0x3F, 0x00, 0xFF}));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 0, .right = 2}));
}

TEST_F(CopyGrayToRGBA, TransparentBackgroundCompositesOnlyCoverage) {
  static constexpr auto blue = draw::rgba_premult{draw::rgba{.r = 0x00, .g = 0x00, .b = 0xFF}};
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(3U, 1U);
  std::ranges::fill(dest_bitmap.store(), blue);
  auto [src_store, src_bitmap] =
      create_gray_bitmap_with_contents(3U, 1U, std::array<std::uint8_t, 3>{0x00, 0x80, 0xFF});
  dest_bitmap.copy(src_bitmap, {.x = 0, .y = 0}, red, transparent);
  // Half-covered red over opaque blue.
  EXPECT_THAT(dest_bitmap.store(), ElementsAre(blue, draw::rgba_premult{0x80, 0x00, 0x7F, 0xFF}, R));
  EXPECT_EQ(dest_bitmap.dirty(), (draw::rect{.top = 0, .left = 0, .bottom = 0, .right = 2}));
}

TEST_F(CopyGrayToRGBA, TranslucentColors) {
  // Both the foreground and the background are partly transparent. Pixels are mixed in premultiplied form, so the
  // alpha channel is mixed in the same way as the color channels.
  static constexpr auto fg = draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00, .a = 0x80};
  static constexpr auto bg = draw::rgba{.r = 0x00, .g = 0x00, .b = 0xFF, .a = 0x40};
  auto [dest_store, dest_bitmap] = create_bitmap32_and_store(3U, 1U);
  std::ranges::fill(dest_bitmap.store(), draw::rgba_premult{0x00, 0x00, 0x00, 0x00});
  auto [src_store, src_bitmap] =
      create_gray_bitmap_with_contents(3U, 1U, std::array<std::uint8_t, 3>{0x00, 0x80, 0xFF});
  dest_bitmap.copy(src_bitmap, {.x = 0, .y = 0}, fg, bg);
  EXPECT_THAT(dest_bitmap.store(),
              ElementsAre(draw::rgba_premult{bg}, draw::rgba_premult{0x40, 0x00, 0x20, 0x60}, draw::rgba_premult{fg}));
}

/// Copies \p source to an RGBA bitmap of size (dest_width × dest_height) at \p pos twice: once as a monochrome bitmap
/// and once as the equivalent grayscale bitmap (0xFF for set pixels, 0x00 for clear ones). The results, including the
/// dirty rectangles, must be identical.
void check_gray_copy_matches_mono(draw::mono_bitmap const& source, std::uint16_t const dest_width,
                                  std::uint16_t const dest_height, draw::point const pos) {
  static constexpr auto red = draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00};
  static constexpr auto green = draw::rgba{.r = 0x00, .g = 0xFF, .b = 0x00};

  auto [gray_store, gray_source] = create_gray_bitmap_and_store(source.width(), source.height());
  for (auto y = 0U; y < source.height(); ++y) {
    for (auto x = 0U; x < source.width(); ++x) {
      gray_source.store()[(std::size_t{y} * gray_source.stride()) + x] = mono_pixel(source, x, y) ? 0xFF : 0x00;
    }
  }

  auto [mono_dest_store, mono_dest] = create_bitmap32_and_store(dest_width, dest_height);
  mono_dest.copy(source, pos, red, green);
  auto [gray_dest_store, gray_dest] = create_bitmap32_and_store(dest_width, dest_height);
  gray_dest.copy(gray_source, pos, red, green);

  EXPECT_THAT(gray_dest.store(), ElementsAreArray(mono_dest.store()));
  EXPECT_EQ(gray_dest.dirty(), mono_dest.dirty());
}

TEST(CopyGrayToRGBAClip, MatchesMono) {
  auto [src_store, src_bitmap] = create_irregular_bitmap_and_store(13U, 5U);
  for (auto y = draw::coordinate{-6}; y <= 5; ++y) {
    for (auto x = draw::coordinate{-14}; x <= 9; ++x) {
      SCOPED_TRACE(testing::Message() << "x=" << x << " y=" << y);
      check_gray_copy_matches_mono(src_bitmap, 8U, 4U, {.x = x, .y = y});
    }
  }
}

void CopyGrayToRGBAFuzzBody(draw::point src_size, draw::point dest_size, draw::point pos) {
  if (constexpr auto valid_size = [](draw::point const size) constexpr { return size.x > 0 && size.y > 0; };
      !valid_size(src_size) || !valid_size(dest_size)) {
    return;
  }
  if (constexpr auto sensible_size = [](draw::point const size) constexpr { return size.x < 32 && size.y < 32; };
      !sensible_size(src_size) || !sensible_size(dest_size)) {
    return;
  }
  auto [src_store, src_bitmap] =
      create_gray_bitmap_and_store(static_cast<std::uint16_t>(src_size.x), static_cast<std::uint16_t>(src_size.y));
  std::ranges::fill(src_bitmap.store(), std::uint8_t{0x80});
  auto [dest_store, dest_bitmap] =
      create_bitmap32_and_store(static_cast<std::uint16_t>(dest_size.x), static_cast<std::uint16_t>(dest_size.y));
  dest_bitmap.copy(src_bitmap, pos, draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00},
                   draw::rgba{.r = 0x00, .g = 0xFF, .b = 0x00});
}

#if defined(DRAW_FUZZ_TESTS) && DRAW_FUZZ_TESTS
// NOLINTNEXTLINE
FUZZ_TEST(CopyGrayToRGBAFuzz, CopyGrayToRGBAFuzzBody);
#endif
// NOLINTNEXTLINE
TEST(CopyGrayToRGBAFuzz, Empty) {
  CopyGrayToRGBAFuzzBody({.x = 1, .y = 1}, {.x = 1, .y = 1}, {.x = 0, .y = 0});
}

}  // end anonymous namespace
