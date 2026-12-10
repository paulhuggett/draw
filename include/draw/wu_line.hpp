//===- include/draw/wu_line.hpp ---------------------------*- mode: C++ -*-===//
//*                   _ _             *
//* __      ___   _  | (_)_ __   ___  *
//* \ \ /\ / / | | | | | | '_ \ / _ \ *
//*  \ V  V /| |_| | | | | | | |  __/ *
//*   \_/\_/  \__,_| |_|_|_| |_|\___| *
//*                                   *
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
/// \file wu_line.hpp
/// \brief The pixel-format independent part of drawing anti-aliased lines.
///
/// The header is named after Xiaolin Wu, whose line algorithm ("An Efficient Antialiasing Technique", SIGGRAPH '91)
/// it implements. Rather than drawing each pixel as either on or off, Wu's algorithm shares the line's coverage
/// between the two pixels that straddle the ideal line at each step, which gives smooth lines rather than jagged
/// ones.
///
/// Deciding which pixels a line touches, and by how much, is the same whatever the bitmap's pixel format, but what
/// should then be done to those pixels is not: an RGBA bitmap composites the pen color with its alpha scaled by the
/// coverage whereas a grayscale bitmap, which has no alpha channel, blends the pen's intensity with the existing
/// pixel. wu_line() therefore does the stepping and clipping and leaves the drawing of each pixel to a function
/// supplied by the bitmap. This keeps a single implementation of the algorithm, so lines are rasterized identically
/// on every bitmap type.
//===----------------------------------------------------------------------===//
#ifndef DRAW_WU_LINE_HPP
#define DRAW_WU_LINE_HPP

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <type_traits>
#include <utility>

#include "draw/types.hpp"

namespace draw::details {

/// The fraction of a pixel that is covered by an anti-aliased line. The fraction is held exactly as a numerator and
/// denominator.
class coverage {
public:
  constexpr coverage(std::int64_t const num, std::int64_t const den) noexcept : num_{num}, den_{den} {
    assert(den > 0 && num >= 0 && num <= den && "coverage must lie in the range [0, 1]");
  }

  /// Returns \p v scaled by the coverage and rounded to the nearest integer. For example, the scaled alpha of a
  /// color or the opacity with which an intensity is blended.
  [[nodiscard]] constexpr std::uint8_t scale(std::uint8_t const v) const noexcept {
    return static_cast<std::uint8_t>(((v * num_) + (den_ / 2)) / den_);
  }

private:
  std::int64_t num_;
  std::int64_t den_;
};

/// Returns true if the bounding box of the line from \p p0 to \p p1 lies entirely outside a bitmap of the given size.
[[nodiscard]] constexpr bool line_outside(point const p0, point const p1, std::uint16_t const width,
                                          std::uint16_t const height) noexcept {
  return std::max(p0.x, p1.x) < 0 || std::cmp_greater_equal(std::min(p0.x, p1.x), width) || std::max(p0.y, p1.y) < 0 ||
         std::cmp_greater_equal(std::min(p0.y, p1.y), height);
}

/// The quotient and remainder of a division where the quotient is rounded toward negative infinity, so that the
/// remainder always lies in the range [0, den).
struct floor_div_result {
  std::int64_t quot;
  std::int64_t rem;
};
[[nodiscard]] constexpr floor_div_result floor_div(std::int64_t const num, std::int64_t const den) noexcept {
  assert(den > 0);
  auto const quot = num / den;
  auto const rem = num % den;
  return rem < 0 ? floor_div_result{.quot = quot - 1, .rem = rem + den} : floor_div_result{.quot = quot, .rem = rem};
}

/// Steps along an anti-aliased line from \p p0 to \p p1 using Xiaolin Wu's algorithm, calling \p plot for each pixel
/// that the line touches within a bitmap of the given size.
///
/// We step one pixel at a time along the "major" axis (x for a shallow line, y for a steep one). At each step the
/// ideal line crosses the "minor" axis somewhere between two pixels; each of those pixels receives a share of the
/// coverage.
///
/// The crossing point is computed directly for each step as an exact fraction, whole + rem/den, rather than by
/// repeatedly adding a floating-point gradient. 'whole' selects the first of the two pixels and rem/den is the
/// coverage of the second (the first receives the remainder). Because the arithmetic is exact there's no accumulated
/// error, the end points are always hit precisely, and the result is identical on every platform.
///
/// The line is clipped to the bitmap: only the steps along the major axis that lie within the bitmap are visited,
/// and pixels outside the bitmap along the minor axis are skipped. The position along the minor axis is always
/// computed from the original end points, so clipping doesn't change the slope of the line.
///
/// \param p0  Coordinate of one end of the line.
/// \param p1  Coordinate of the other end of the line.
/// \param width  The width of the destination bitmap in pixels.
/// \param height  The height of the destination bitmap in pixels.
/// \param plot  A function called as plot(x, y, coverage) for each pixel touched by the line. x and y are always
///   within the bitmap. It returns true if it modified the pixel, false otherwise (e.g. because the coverage was too
///   small to have a visible effect).
/// \returns  The smallest rectangle enclosing every pixel for which plot returned true, or std::nullopt if there were
///   none.
template <typename PlotFn>
  requires std::is_invocable_r_v<bool, PlotFn&, unsigned, unsigned, coverage>
constexpr std::optional<rect> wu_line(point const p0, point const p1, std::uint16_t const width,
                                      std::uint16_t const height, PlotFn plot) {
  if (line_outside(p0, p1, width, height)) {
    return std::nullopt;
  }

  bool const steep = std::abs(p1.y - p0.y) > std::abs(p1.x - p0.x);
  // Converts between (x, y) and (major, minor) coordinates. The conversion is its own inverse.
  auto const transpose = [steep](std::int32_t const a, std::int32_t const b) {
    return steep ? std::pair{b, a} : std::pair{a, b};
  };
  // (major, minor) coordinates of the two end points.
  auto [maj0, min0] = transpose(p0.x, p0.y);
  auto [maj1, min1] = transpose(p1.x, p1.y);
  if (maj0 > maj1) {
    std::swap(maj0, maj1);
    std::swap(min0, min1);
  }
  // A line of a single pixel has no extent along either axis. Treat it as fully covering that pixel.
  std::int64_t const den = std::max(maj1 - maj0, std::int32_t{1});
  std::int64_t const dminor = min1 - min0;  // Signed: the line may ascend or descend along the minor axis.

  // Plain variables rather than a structured binding: minor_limit is captured by the lambda below, and the clang
  // static analyzer mis-models structured bindings captured by reference (reporting a dereference of an undefined
  // pointer).
  auto const limits = transpose(width, height);
  std::int32_t const major_limit = limits.first;
  std::int32_t const minor_limit = limits.second;
  // Clip along the major axis.
  auto const first = std::max(maj0, std::int32_t{0});
  auto const last = std::min(maj1, major_limit - 1);

  std::optional<rect> modified;
  auto const visit = [&](std::int32_t const major, std::int32_t const minor, std::int64_t const weight) {
    if (minor < 0 || minor >= minor_limit) {
      return;  // Clip along the minor axis.
    }
    auto const [x, y] = transpose(major, minor);
    if (plot(static_cast<unsigned>(x), static_cast<unsigned>(y), coverage{weight, den})) {
      auto const pr = rect{
          .top = static_cast<coordinate>(y),
          .left = static_cast<coordinate>(x),
          .bottom = static_cast<coordinate>(y),
          .right = static_cast<coordinate>(x),
      };
      modified = modified ? modified->union_rect(pr) : pr;
    }
  };

  for (auto major = first; major <= last; ++major) {
    // The ideal line crosses this major-axis step at minor = min0 + dminor * (major - maj0) / den. Split that into
    // a whole part (rounded toward negative infinity) and a remainder in [0, den).
    auto const [whole, rem] = floor_div(dminor * (major - maj0), den);
    auto const minor = static_cast<std::int32_t>(min0 + whole);
    visit(major, minor, den - rem);
    if (rem != 0) {
      visit(major, minor + 1, rem);
    }
  }
  return modified;
}

}  // end namespace draw::details

#endif  // DRAW_WU_LINE_HPP
