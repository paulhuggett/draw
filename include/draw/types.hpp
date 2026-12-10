//===- include/draw/types.hpp -----------------------------*- mode: C++ -*-===//
//*  _                          *
//* | |_ _   _ _ __   ___  ___  *
//* | __| | | | '_ \ / _ \/ __| *
//* | |_| |_| | |_) |  __/\__ \ *
//*  \__|\__, | .__/ \___||___/ *
//*      |___/|_|               *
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
#ifndef DRAW_TYPES_HPP
#define DRAW_TYPES_HPP

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

#if defined(__clang__) && __clang__
#define DRAW_NONNULL _Nonnull
#define DRAW_NULLABLE _Nullable
#else
#define DRAW_NONNULL
#define DRAW_NULLABLE
#endif

namespace draw {

namespace literals {

consteval std::byte operator""_b(unsigned long long arg) noexcept {
  assert(arg < 256);
  return static_cast<std::byte>(arg);
}

}  // end namespace literals

using coordinate = std::int16_t;

struct point {
  constexpr friend bool operator==(point const&, point const&) noexcept = default;

  coordinate x = 0;
  coordinate y = 0;
};

struct rect {
  // NOLINTBEGIN(misc-non-private-member-variables-in-classes)
  coordinate top = 0;
  coordinate left = 0;
  coordinate bottom = 0;
  coordinate right = 0;
  // NOLINTEND(misc-non-private-member-variables-in-classes)

  constexpr friend bool operator==(rect const&, rect const&) noexcept = default;

  [[nodiscard]] constexpr coordinate width() const noexcept {
    return right > left ? static_cast<coordinate>(right - left) : coordinate{0};
  }
  [[nodiscard]] constexpr coordinate height() const noexcept {
    return bottom > top ? static_cast<coordinate>(bottom - top) : coordinate{0};
  }

  [[nodiscard]] constexpr point top_left() const noexcept { return {.x = left, .y = top}; }
  [[nodiscard]] constexpr point bot_right() const noexcept { return {.x = right, .y = bottom}; }
  [[nodiscard]] constexpr rect union_rect(rect const& other) const noexcept {
    return {.top = std::min(top, other.top),
            .left = std::min(left, other.left),
            .bottom = std::max(bottom, other.bottom),
            .right = std::max(right, other.right)};
  }

  [[nodiscard]] constexpr rect offset(point p) const noexcept {
    return {.top = static_cast<coordinate>(top + p.y),
            .left = static_cast<coordinate>(left + p.x),
            .bottom = static_cast<coordinate>(bottom + p.y),
            .right = static_cast<coordinate>(right + p.x)};
  }

  /// Shrinks or expands the rectangle.
  ///
  /// The left and right sides are moved in by dx; the top and bottom in by dy.
  /// If the resulting width or height becomes less than 1, the empty rectangle iis set to the empty rectangle.
  ///
  /// \param dx  The distance by which the left position is incremented and the right decremented
  /// \param dy  The distance by which the top position is incremented and the bottom decremented
  /// \returns  The new rectangle
  [[nodiscard]] constexpr rect inset(coordinate dx, coordinate dy) const noexcept {
    dy = std::min(dy, static_cast<coordinate>(height() / 2));
    dx = std::min(dx, static_cast<coordinate>(width() / 2));
    return {
        .top = static_cast<coordinate>(top + dy),
        .left = static_cast<coordinate>(left + dx),
        .bottom = static_cast<coordinate>(bottom - dy),
        .right = static_cast<coordinate>(right - dy),
    };
  }
};

using pattern = std::array<std::byte, 8>;

namespace details {

/// Returns x / 255 rounded to the nearest integer, for x in the range [0, 0xFF × 0xFF]. Exact halves may be rounded
/// in either direction.
[[nodiscard]] constexpr unsigned div255(unsigned const x) noexcept {
  return (x + 0x80U + (x >> 8U)) >> 8U;
}

}  // end namespace details

struct rgba {
  constexpr bool operator==(rgba const& rhs) const noexcept = default;
  std::uint8_t r = 0x00;
  std::uint8_t g = 0x00;
  std::uint8_t b = 0x00;
  std::uint8_t a = 0xFF;
};

class rgba_premult {
public:
  constexpr rgba_premult() noexcept = default;
  constexpr explicit rgba_premult(rgba const& other) noexcept
      : r{premultiply(other.r, other.a)},
        g{premultiply(other.g, other.a)},
        b{premultiply(other.b, other.a)},
        a{other.a} {}
  constexpr rgba_premult(std::uint8_t const r_, std::uint8_t const g_, std::uint8_t const b_,
                         std::uint8_t const a_ = 0xFF) noexcept
      : r{r_}, g{g_}, b{b_}, a{a_} {}
  constexpr bool operator==(rgba_premult const& rhs) const noexcept = default;

  [[nodiscard]] constexpr rgba_premult composite(rgba_premult const& other) const noexcept {
    using details::div255;
    return {static_cast<std::uint8_t>(other.r + div255(r * (0xFF - other.a))),
            static_cast<std::uint8_t>(other.g + div255(g * (0xFF - other.a))),
            static_cast<std::uint8_t>(other.b + div255(b * (0xFF - other.a))),
            static_cast<std::uint8_t>(other.a + div255(a * (0xFF - other.a)))};
  }
  [[nodiscard]] constexpr rgba to_straight() const noexcept {
    return a == 0 ? rgba{.r = 0, .g = 0, .b = 0, .a = 0}
                  : rgba{.r = undo_premultiply(r, a), .g = undo_premultiply(g, a), .b = undo_premultiply(b, a), .a = a};
  }

  std::uint8_t r = 0x00;
  std::uint8_t g = 0x00;
  std::uint8_t b = 0x00;
  std::uint8_t a = 0xFF;

private:
  [[nodiscard]] static constexpr std::uint8_t premultiply(std::uint8_t const c, std::uint8_t const a) noexcept {
    return static_cast<std::uint8_t>(details::div255(static_cast<unsigned>(c) * a));
  }
  [[nodiscard]] static constexpr std::uint8_t undo_premultiply(std::uint8_t const c, std::uint8_t const a) noexcept {
    assert(a != 0);
    return static_cast<std::uint8_t>(std::min((c * 0xFFU + a / 2U) / a, 0xFFU));
  }
};

/// An opaque color with five bits of red, six bits of green, and five bits of blue packed into 16 bits, red in the
/// most significant bits. This is the native pixel format of many small LCD controllers and needs half the memory
/// of rgba_premult.
class rgb565 {
public:
  constexpr rgb565() noexcept = default;
  /// Constructs a color from its packed 16-bit representation.
  constexpr explicit rgb565(std::uint16_t const value) noexcept : value_{value} {}
  /// Constructs a color from 8-bit channels, each rounded to the nearest value that can be represented.
  constexpr rgb565(std::uint8_t const r, std::uint8_t const g, std::uint8_t const b) noexcept
      : value_{static_cast<std::uint16_t>((narrow(r, red_bits) << (green_bits + blue_bits)) |
                                          (narrow(g, green_bits) << blue_bits) | narrow(b, blue_bits))} {}
  /// Converts a premultiplied color. The color is composited over black.
  constexpr explicit rgb565(rgba_premult const& c) noexcept : rgb565{c.r, c.g, c.b} {}
  /// Converts a straight color. The color is composited over black.
  constexpr explicit rgb565(rgba const& c) noexcept : rgb565{rgba_premult{c}} {}

  constexpr bool operator==(rgb565 const& rhs) const noexcept = default;

  /// Returns the packed 16-bit representation of the color.
  [[nodiscard]] constexpr std::uint16_t value() const noexcept { return value_; }
  /// Returns the red channel widened to eight bits.
  [[nodiscard]] constexpr std::uint8_t red() const noexcept { return widen(value_ >> (green_bits + blue_bits), red_bits); }
  /// Returns the green channel widened to eight bits.
  [[nodiscard]] constexpr std::uint8_t green() const noexcept { return widen(value_ >> blue_bits, green_bits); }
  /// Returns the blue channel widened to eight bits.
  [[nodiscard]] constexpr std::uint8_t blue() const noexcept { return widen(value_, blue_bits); }

  /// Composites the color \p other over this one.
  [[nodiscard]] constexpr rgb565 composite(rgba_premult const& other) const noexcept {
    if (other.a == 0xFFU) {
      return rgb565{other};  // Opaque: this color is replaced.
    }
    if (other.a == 0U) {
      return *this;  // Transparent: nothing changes.
    }
    auto const inverse = 0xFFU - other.a;
    return {static_cast<std::uint8_t>(other.r + details::div255(this->red() * inverse)),
            static_cast<std::uint8_t>(other.g + details::div255(this->green() * inverse)),
            static_cast<std::uint8_t>(other.b + details::div255(this->blue() * inverse))};
  }

private:
  static constexpr unsigned red_bits = 5U;
  static constexpr unsigned green_bits = 6U;
  static constexpr unsigned blue_bits = 5U;

  /// Scales an 8-bit channel to the given number of bits, rounding to the nearest value.
  [[nodiscard]] static constexpr unsigned narrow(std::uint8_t const c, unsigned const bits) noexcept {
    return details::div255(c * ((1U << bits) - 1U));
  }
  /// Scales the least significant \p bits of \p v to eight bits by replicating its high bits in the low bits.
  [[nodiscard]] static constexpr std::uint8_t widen(unsigned v, unsigned const bits) noexcept {
    v &= (1U << bits) - 1U;
    return static_cast<std::uint8_t>((v << (8U - bits)) | (v >> (2U * bits - 8U)));
  }

  std::uint16_t value_ = 0U;
};
static_assert(sizeof(rgb565) == 2U);

}  // end namespace draw

#endif  // DRAW_TYPES_HPP
