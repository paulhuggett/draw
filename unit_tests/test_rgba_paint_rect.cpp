//===- unit_tests/test_rgba_paint_rect.cpp --------------------------------===//
//*              _       _                   _    *
//*  _ __   __ _(_)_ __ | |_   _ __ ___  ___| |_  *
//* | '_ \ / _` | | '_ \| __| | '__/ _ \/ __| __| *
//* | |_) | (_| | | | | | |_  | | |  __/ (__| |_  *
//* | .__/ \__,_|_|_| |_|\__| |_|  \___|\___|\__| *
//* |_|                                           *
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
#include "draw/rgba_bitmap.hpp"

// Standard library
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

// Draw library
#include "draw/mono_bitmap.hpp"

// Google test/mock
#include <gmock/gmock.h>
#include <gtest/gtest.h>

// Local includes
#include "create_bitmap.hpp"
#include "draw/rgba_pen.hpp"
#include "draw/types.hpp"

using testing::ElementsAre;
using namespace draw::literals;
using draw::rgba_pen;
using draw::rgba_premult;

namespace {

TEST(RGBAFrame, WhiteOnBlack) {
  auto const b = draw::rgba_premult{0x00, 0x00, 0x00, 0xFF};
  auto const w = draw::rgba_premult{0xFF, 0xFF, 0xFF, 0xFF};
  auto [store, bitmap] = create_bitmap32_and_store(8U, 8U);
  bitmap.paint_rect(draw::rect{.top = 1, .left = 1, .bottom = 6, .right = 6}, rgba_pen{});
  EXPECT_THAT(bitmap.store(), ElementsAre(b, b, b, b, b, b, b, b, b, w, w, w, w, w, w, b, b, w, w, w, w, w, w, b, b, w,
                                          w, w, w, w, w, b, b, w, w, w, w, w, w, b, b, w, w, w, w, w, w, b, b, w, w, w,
                                          w, w, w, b, b, b, b, b, b, b, b, b));
}

using draw::rgba_premult;

TEST(RGBAFrame, RedAndGreenOnWhite) {
  auto const b = draw::rgba{.r = 0x00, .g = 0x00, .b = 0x00, .a = 0xFF};
  auto const r = draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00, .a = 0x80};
  auto const g = draw::rgba{.r = 0x00, .g = 0xFF, .b = 0x00, .a = 0x80};

  auto const B = rgba_premult{b};
  auto const R = B.composite(draw::rgba_premult{r});
  auto const G = B.composite(draw::rgba_premult{g});
  auto const X = B.composite(R).composite(draw::rgba_premult{g});

  auto [store, bitmap] = create_bitmap32_and_store(8U, 8U);
  bitmap.paint_rect(draw::rect{.top = 1, .left = 1, .bottom = 4, .right = 4}, rgba_pen{.foreground = r});
  bitmap.paint_rect(draw::rect{.top = 3, .left = 3, .bottom = 7, .right = 7}, rgba_pen{.foreground = g});
  EXPECT_THAT(bitmap.store(), ElementsAre(B, B, B, B, B, B, B, B,  // [0]
                                          B, R, R, R, R, B, B, B,  // [1]
                                          B, R, R, R, R, B, B, B,  // [2]
                                          B, R, R, X, X, G, G, G,  // [3]
                                          B, R, R, X, X, G, G, G,  // [4]
                                          B, B, B, G, G, G, G, G,  // [5]
                                          B, B, B, G, G, G, G, G,  // [6]
                                          B, B, B, G, G, G, G, G   // [7]
                                          ));
}

/// Returns true if pixel (x,y) of a monochrome bitmap is set.
bool mono_pixel(draw::mono_bitmap const& bm, unsigned const x, unsigned const y) {
  return (bm.store()[(std::size_t{y} * bm.stride()) + (x / 8U)] & (std::byte{0x80} >> (x % 8U))) != std::byte{0};
}

/// Draws the same shape onto a monochrome and an RGBA bitmap using the same pattern and checks that the two pictures
/// match pixel-for-pixel: a set monochrome pixel should be the RGBA pen's foreground and a clear one its background.
/// Pixels outside the shape (as determined by drawing it a second time with a solid pattern) must be left untouched.
void check_rgba_pattern_matches_mono(std::uint16_t const width, std::uint16_t const height, draw::pattern const& pat,
                                     std::function<void(draw::mono_bitmap&, draw::mono_pen const&)> const& draw_mono,
                                     std::function<void(draw::rgba_bitmap&, rgba_pen const&)> const& draw_rgba) {
  static constexpr auto red = draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00};
  static constexpr auto green = draw::rgba{.r = 0x00, .g = 0xFF, .b = 0x00};
  static constexpr auto blank = rgba_premult{};

  auto [mono_store, mono] = create_bitmap_and_store(width, height);
  draw_mono(mono, draw::mono_pen{.pat = pat});
  auto [coverage_store, coverage] = create_bitmap_and_store(width, height);
  draw_mono(coverage, draw::mono_pen{.pat = draw::black});

  auto [rgba_store, rgba] = create_bitmap32_and_store(width, height);
  draw_rgba(rgba, rgba_pen{.pat = pat, .foreground = red, .background = green});

  std::vector<rgba_premult> expected;
  expected.reserve(rgba.store().size());
  for (auto y = 0U; y < height; ++y) {
    for (auto x = 0U; x < width; ++x) {
      if (!mono_pixel(coverage, x, y)) {
        expected.push_back(blank);
      } else {
        expected.push_back(rgba_premult{mono_pixel(mono, x, y) ? red : green});
      }
    }
  }
  EXPECT_THAT(rgba.store(), testing::ElementsAreArray(expected));
}

TEST(RGBAPattern, PaintRectLightGrayMatchesMono) {
  constexpr auto r = draw::rect{.top = 1, .left = 1, .bottom = 9, .right = 11};
  check_rgba_pattern_matches_mono(
      13U, 11U, draw::light_gray, [&r](draw::mono_bitmap& bm, draw::mono_pen const& pen) { bm.paint_rect(r, pen); },
      [&r](draw::rgba_bitmap& bm, rgba_pen const& pen) { bm.paint_rect(r, pen); });
}

TEST(RGBAPattern, PaintRectStripesMatchesMono) {
  // Rows of the pattern that are entirely set or entirely clear are drawn with a single color.
  constexpr auto stripes = draw::pattern{std::byte{0xFF}, std::byte{0x00}, std::byte{0xAA}, std::byte{0x00},
                                         std::byte{0xFF}, std::byte{0x55}, std::byte{0x00}, std::byte{0xFF}};
  constexpr auto r = draw::rect{.top = 0, .left = 1, .bottom = 9, .right = 11};
  check_rgba_pattern_matches_mono(
      13U, 10U, stripes, [&r](draw::mono_bitmap& bm, draw::mono_pen const& pen) { bm.paint_rect(r, pen); },
      [&r](draw::rgba_bitmap& bm, rgba_pen const& pen) { bm.paint_rect(r, pen); });
}

TEST(RGBAPattern, PaintRectGrayMatchesMono) {
  constexpr auto r = draw::rect{.top = 0, .left = 0, .bottom = 7, .right = 12};
  check_rgba_pattern_matches_mono(
      13U, 8U, draw::gray, [&r](draw::mono_bitmap& bm, draw::mono_pen const& pen) { bm.paint_rect(r, pen); },
      [&r](draw::rgba_bitmap& bm, rgba_pen const& pen) { bm.paint_rect(r, pen); });
}

TEST(RGBAPattern, FrameRectLightGrayMatchesMono) {
  // A frame exercises vertical lines as well as horizontal ones.
  constexpr auto r = draw::rect{.top = 0, .left = 0, .bottom = 10, .right = 12};
  check_rgba_pattern_matches_mono(
      13U, 11U, draw::light_gray, [&r](draw::mono_bitmap& bm, draw::mono_pen const& pen) { bm.frame_rect(r, pen); },
      [&r](draw::rgba_bitmap& bm, rgba_pen const& pen) { bm.frame_rect(r, pen); });
}

TEST(RGBAPattern, VerticalLinesLightGrayMatchMono) {
  check_rgba_pattern_matches_mono(
      13U, 8U, draw::light_gray,
      [](draw::mono_bitmap& bm, draw::mono_pen const& pen) {
        for (auto x = draw::coordinate{0}; x < 13; ++x) {
          bm.line({.x = x, .y = 0}, {.x = x, .y = 7}, pen);
        }
      },
      [](draw::rgba_bitmap& bm, rgba_pen const& pen) {
        for (auto x = draw::coordinate{0}; x < 13; ++x) {
          bm.line({.x = x, .y = 0}, {.x = x, .y = 7}, pen);
        }
      });
}

TEST(RGBAPattern, DiagonalLinesLightGrayMatchMono) {
  // Diagonal lines are drawn pixel-by-pixel with set().
  check_rgba_pattern_matches_mono(
      16U, 8U, draw::light_gray,
      [](draw::mono_bitmap& bm, draw::mono_pen const& pen) {
        for (auto x = draw::coordinate{0}; x < 9; ++x) {
          bm.line({.x = x, .y = 0}, {.x = static_cast<draw::coordinate>(x + 7), .y = 7}, pen);
        }
      },
      [](draw::rgba_bitmap& bm, rgba_pen const& pen) {
        for (auto x = draw::coordinate{0}; x < 9; ++x) {
          bm.line({.x = x, .y = 0}, {.x = static_cast<draw::coordinate>(x + 7), .y = 7}, pen);
        }
      });
}

}  // end anonymous namespace
