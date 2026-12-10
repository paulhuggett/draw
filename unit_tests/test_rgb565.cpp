//===- unit_tests/test_rgb565.cpp -----------------------------------------===//
//*  _            _               _    ____   __  ____   *
//* | |_ ___  ___| |_   _ __ __ _| |__| ___| / /_| ___|  *
//* | __/ _ \/ __| __| | '__/ _` | '_ \___ \| '_ \___ \  *
//* | ||  __/\__ \ |_  | | | (_| | |_) |__) | (_) |__) | *
//*  \__\___||___/\__| |_|  \__, |_.__/____/ \___/____/  *
//*                         |___/                        *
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
#include "draw/types.hpp"

// Standard library
#include <cstdint>
#include <ios>
#include <ostream>

// Google Test
#include <gtest/gtest.h>

namespace draw {

// Tells Google Test how to print a color when an expectation fails.
void PrintTo(rgb565 const& c, std::ostream* os);
void PrintTo(rgb565 const& c, std::ostream* os) {
  *os << "rgb565{0x" << std::hex << c.value() << std::dec << '}';
}

}  // end namespace draw

namespace {

using draw::rgb565;
using draw::rgba;
using draw::rgba_premult;

TEST(Rgb565, DefaultIsBlack) {
  EXPECT_EQ(rgb565{}.value(), 0x0000U);
}

TEST(Rgb565, Primaries) {
  EXPECT_EQ((rgb565{0xFF, 0x00, 0x00}.value()), 0xF800U);
  EXPECT_EQ((rgb565{0x00, 0xFF, 0x00}.value()), 0x07E0U);
  EXPECT_EQ((rgb565{0x00, 0x00, 0xFF}.value()), 0x001FU);
  EXPECT_EQ((rgb565{0xFF, 0xFF, 0xFF}.value()), 0xFFFFU);
}

TEST(Rgb565, ChannelsAreRounded) {
  // 0x83 × 31 / 255 is 15.9 so red rounds up to 16 rather than being truncated to 15.
  EXPECT_EQ((rgb565{0x83, 0x00, 0x00}.value()), 16U << 11U);
  // 0x03 × 63 / 255 is 0.74 so green rounds up to 1.
  EXPECT_EQ((rgb565{0x00, 0x03, 0x00}.value()), 1U << 5U);
  // 0x04 × 31 / 255 is 0.49 so blue rounds down to 0.
  EXPECT_EQ((rgb565{0x00, 0x00, 0x04}.value()), 0U);
}

TEST(Rgb565, ChannelsAreWidened) {
  rgb565 const c{0x8410};  // Red 16, green 32, blue 16.
  EXPECT_EQ(c.red(), 0x84U);
  EXPECT_EQ(c.green(), 0x82U);
  EXPECT_EQ(c.blue(), 0x84U);
  EXPECT_EQ(rgb565{0xFFFF}.red(), 0xFFU);
  EXPECT_EQ(rgb565{0xFFFF}.green(), 0xFFU);
  EXPECT_EQ(rgb565{0xFFFF}.blue(), 0xFFU);
}

TEST(Rgb565, RoundTrip) {
  // Widening a color to eight bits per channel and narrowing it again gives the original color.
  for (auto v = 0U; v <= 0xFFFFU; ++v) {
    rgb565 const c{static_cast<std::uint16_t>(v)};
    ASSERT_EQ((rgb565{c.red(), c.green(), c.blue()}), c);
  }
}

TEST(Rgb565, FromRgbaIsCompositedOverBlack) {
  EXPECT_EQ((rgb565{rgba{.r = 0xFF, .g = 0x80, .b = 0x00, .a = 0xFF}}), (rgb565{0xFF, 0x80, 0x00}));
  EXPECT_EQ((rgb565{rgba{.r = 0xFF, .g = 0xFF, .b = 0xFF, .a = 0x80}}), (rgb565{0x80, 0x80, 0x80}));
  EXPECT_EQ((rgb565{rgba{.r = 0xFF, .g = 0xFF, .b = 0xFF, .a = 0x00}}), rgb565{});
  EXPECT_EQ((rgb565{rgba_premult{0x40, 0x20, 0x10, 0x40}}), (rgb565{0x40, 0x20, 0x10}));
}

TEST(Rgb565, CompositeOpaqueReplaces) {
  rgb565 const blue{0x001F};
  EXPECT_EQ(blue.composite(rgba_premult{0xFF, 0x00, 0x00, 0xFF}), rgb565{0xF800});
}

TEST(Rgb565, CompositeTransparentLeavesUnchanged) {
  rgb565 const blue{0x001F};
  EXPECT_EQ(blue.composite(rgba_premult{0x00, 0x00, 0x00, 0x00}), blue);
}

TEST(Rgb565, CompositeTranslucentBlends) {
  rgb565 const blue{0x001F};
  // Half-opaque red over blue gives red 0x80 and blue 0x7F, which are 16 and 15 in five bits.
  auto const half_red = rgba_premult{rgba{.r = 0xFF, .g = 0x00, .b = 0x00, .a = 0x80}};
  EXPECT_EQ(blue.composite(half_red), rgb565{0x800F});
}

TEST(Rgb565, CompositeMatchesRgba) {
  // For a destination color that rgb565 represents exactly, compositing gives the same result as compositing RGBA
  // colors and then converting.
  rgb565 const dest{0x8410};
  rgba_premult const dest32{dest.red(), dest.green(), dest.blue()};
  for (auto const alpha : {0x00U, 0x01U, 0x40U, 0x80U, 0xC0U, 0xFEU, 0xFFU}) {
    auto const src =
        rgba_premult{rgba{.r = 0xFF, .g = 0x30, .b = 0x90, .a = static_cast<std::uint8_t>(alpha)}};
    EXPECT_EQ(dest.composite(src), rgb565{dest32.composite(src)}) << "alpha " << alpha;
  }
}

}  // end anonymous namespace
