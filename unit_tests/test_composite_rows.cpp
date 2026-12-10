//===- unit_tests/test_composite_rows.cpp ---------------------------------===//
//*                                      _ _                                *
//*   ___ ___  _ __ ___  _ __   ___  ___(_) |_ ___   _ __ _____      _____  *
//*  / __/ _ \| '_ ` _ \| '_ \ / _ \/ __| | __/ _ \ | '__/ _ \ \ /\ / / __| *
//* | (_| (_) | | | | | | |_) | (_) \__ \ | ||  __/ | | | (_) \ V  V /\__ \ *
//*  \___\___/|_| |_| |_| .__/ \___/|___/_|\__\___| |_|  \___/ \_/\_/ |___/ *
//*                     |_|                                                 *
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
#include "composite_rows.hpp"

// Standard library
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <random>
#include <span>
#include <vector>

// Google test/mock
#include <gmock/gmock.h>
#include <gtest/gtest.h>

// Local includes
#include "draw/types.hpp"

// The tests compare the row functions with a straightforward per-pixel implementation. Where NEON is available
// (DRAW_NEON), rows of rgba_premult pixels are composited by the NEON code, which must give exactly the same results.

namespace draw {

// Tell Google Test how to print colors when an expectation fails.
void PrintTo(rgb565 const& c, std::ostream* os);
/// Writes a premultiplied color to a stream.
///
/// \param c  The color to be written.
/// \param os  The stream to which the color is written.
void PrintTo(rgba_premult const& c, std::ostream* os);
void PrintTo(rgba_premult const& c, std::ostream* os) {
  *os << "rgba_premult{" << unsigned{c.r} << ',' << unsigned{c.g} << ',' << unsigned{c.b} << ',' << unsigned{c.a}
      << '}';
}

}  // end namespace draw

namespace {

using draw::rgb565;
using draw::rgba_premult;
using draw::details::color_pattern;

/// The number of untouched pixels on either side of the row given to a function. They catch writes outside the row.
constexpr auto guard = std::size_t{9};
/// The longest row tested. Long enough for several blocks of pixels and every possible number of leftovers.
constexpr auto max_length = std::size_t{70};

/// A source of random values for the tests. It is seeded with a constant so that every run tests the same values.
class random_source {
public:
  /// \returns A random value in the range [0, 0xFF].
  std::uint8_t uint8() { return static_cast<std::uint8_t>(bytes_(generator_)); }
  /// \param n  The number of possible values. Must be greater than 0.
  /// \returns A random value in the range [0, n).
  std::size_t below(std::size_t const n) { return std::uniform_int_distribution<std::size_t>{0, n - 1U}(generator_); }

  /// Returns a color, choosing among the cases that the compositing code handles specially, and arbitrary values.
  /// The arbitrary values are not always valid premultiplied colors: they check that out-of-range results wrap in the
  /// same way.
  ///
  /// \returns A random color.
  rgba_premult color() {
    switch (this->below(7)) {
    case 0: return {0, 0, 0, 0};                                         // Transparent
    case 1: return {this->uint8(), this->uint8(), this->uint8(), 0xFF};  // Opaque
    case 2:                                                              // Almost transparent
      return rgba_premult{draw::rgba{.r = this->uint8(), .g = this->uint8(), .b = this->uint8(), .a = 1}};
    case 3:  // Almost opaque
      return rgba_premult{draw::rgba{.r = this->uint8(), .g = this->uint8(), .b = this->uint8(), .a = 0xFE}};
    case 4:
      return rgba_premult{draw::rgba{.r = this->uint8(), .g = this->uint8(), .b = this->uint8(), .a = this->uint8()}};
    case 5: return {this->uint8(), this->uint8(), this->uint8(), 0};  // Transparent but additive
    default: return {this->uint8(), this->uint8(), this->uint8(), this->uint8()};
    }
  }

  /// Returns a pixel with random contents.
  ///
  /// \tparam Pixel  The type of the pixel: rgba_premult or rgb565.
  /// \returns A random pixel.
  template <typename Pixel>
  Pixel pixel();

  /// Returns a byte of coverage or monochrome pixels for a block of eight pixels. Blocks that are entirely set or
  /// entirely clear are common in real images and are handled specially.
  ///
  /// \param kind  Chooses the kind of byte: 0 for all clear, 1 for all set, 2 for either of those, and 3 for an
  ///   arbitrary byte. Only kind % 4 is used.
  /// \returns A coverage value or a byte of eight monochrome pixels.
  std::uint8_t block_byte(unsigned const kind) {
    switch (kind % 4U) {
    case 0: return 0x00;
    case 1: return 0xFF;
    case 2: return this->below(2) == 0 ? 0x00 : 0xFF;
    default: return this->uint8();
    }
  }

private:
  std::mt19937 generator_{20261210U};
  std::uniform_int_distribution<unsigned> bytes_{0U, 0xFFU};
};

template <>
rgba_premult random_source::pixel<rgba_premult>() {
  return {this->uint8(), this->uint8(), this->uint8(), this->uint8()};
}
template <>
rgb565 random_source::pixel<rgb565>() {
  return rgb565{static_cast<std::uint16_t>(this->below(0x10000U))};
}

/// Returns a row of random pixels with the guard pixels on either side.
///
/// \tparam Pixel  The type of the pixels: rgba_premult or rgb565.
/// \param random  The source of the pixels' values.
/// \param length  The number of pixels in the row, excluding the guard pixels.
/// \returns length + 2 × guard pixels.
template <typename Pixel>
std::vector<Pixel> random_row(random_source& random, std::size_t const length) {
  std::vector<Pixel> result(length + 2U * guard);
  std::ranges::generate(result, [&random] { return random.pixel<Pixel>(); });
  return result;
}

/// Returns the part of a row that excludes the guard pixels.
///
/// \tparam Pixel  The type of the pixels.
/// \param row  A row created by random_row().
/// \returns The pixels of the row between the guard pixels.
template <typename Pixel>
std::span<Pixel> inner(std::vector<Pixel>& row) {
  return std::span{row}.subspan(guard, row.size() - 2U * guard);
}

/// The fixture for tests that are run for each type of pixel.
///
/// \tparam Pixel  The type of the destination pixels: rgba_premult or rgb565.
template <typename Pixel>
class CompositeRows : public testing::Test {
protected:
  random_source random_;
};

using pixel_types = testing::Types<rgba_premult, rgb565>;
TYPED_TEST_SUITE(CompositeRows, pixel_types);

TYPED_TEST(CompositeRows, PatternRow) {
  using pixel = TypeParam;
  for (auto length = std::size_t{0}; length <= max_length; ++length) {
    for (auto trial = 0U; trial < 8U; ++trial) {
      color_pattern colors{};
      std::ranges::generate(colors, [this] { return this->random_.color(); });
      auto actual = random_row<pixel>(this->random_, length);
      auto expected = actual;
      auto index = std::size_t{0};
      for (auto& p : inner(expected)) {
        p = p.composite(colors[index++ % colors.size()]);
      }

      draw::details::composite_pattern_row(inner(actual), colors);
      EXPECT_THAT(actual, testing::ElementsAreArray(expected)) << "length=" << length;
    }
  }
}

TYPED_TEST(CompositeRows, SingleColorRow) {
  using pixel = TypeParam;
  for (auto length = std::size_t{0}; length <= max_length; ++length) {
    for (auto trial = 0U; trial < 8U; ++trial) {
      auto const color = this->random_.color();
      auto actual = random_row<pixel>(this->random_, length);
      auto expected = actual;
      for (auto& p : inner(expected)) {
        p = p.composite(color);
      }

      draw::details::composite_row(inner(actual), color);
      EXPECT_THAT(actual, testing::ElementsAreArray(expected)) << "length=" << length;
    }
  }
}

TYPED_TEST(CompositeRows, GrayRow) {
  using pixel = TypeParam;
  for (auto length = std::size_t{0}; length <= max_length; ++length) {
    for (auto trial = 0U; trial < 16U; ++trial) {
      auto const foreground = this->random_.color();
      auto const background = this->random_.color();
      // Each block of eight pixels gets its own kind of coverage.
      std::vector<std::uint8_t> coverage(length);
      for (auto index = std::size_t{0}; index < length; ++index) {
        coverage[index] = this->random_.block_byte(static_cast<unsigned>(index / 8U + trial));
      }
      auto actual = random_row<pixel>(this->random_, length);
      auto expected = actual;
      auto index = std::size_t{0};
      for (auto& p : inner(expected)) {
        p = p.composite(draw::details::mix(foreground, background, coverage[index++]));
      }

      draw::details::expand_gray_row(std::span<std::uint8_t const>{coverage}, inner(actual), foreground, background);
      EXPECT_THAT(actual, testing::ElementsAreArray(expected)) << "length=" << length;
    }
  }
}

TYPED_TEST(CompositeRows, MonoRow) {
  using pixel = TypeParam;
  constexpr auto row_bytes = (max_length + 16U) / 8U + 1U;
  for (auto src_x = 0U; src_x < 16U; ++src_x) {
    for (auto length = std::size_t{0}; length <= max_length; ++length) {
      auto const foreground = this->random_.color();
      auto const background = this->random_.color();
      std::vector<std::byte> source(row_bytes);
      for (auto index = std::size_t{0}; index < source.size(); ++index) {
        // Runs of all-set and all-clear bytes are composited as one.
        source[index] = std::byte{this->random_.block_byte(static_cast<unsigned>(index / 3U + length))};
      }
      auto actual = random_row<pixel>(this->random_, length);
      auto expected = actual;
      auto x = src_x;
      for (auto& p : inner(expected)) {
        p = p.composite(draw::details::is_set(source[x / 8U], x) ? foreground : background);
        ++x;
      }

      draw::details::expand_mono_row(std::span<std::byte const>{source}, src_x, inner(actual), foreground, background);
      EXPECT_THAT(actual, testing::ElementsAreArray(expected)) << "src_x=" << src_x << " length=" << length;
    }
  }
}

}  // end anonymous namespace
