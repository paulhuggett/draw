//===- pico/main.cpp --------------------------------------*- mode: C++ -*-===//
//*                  _        *
//*  _ __ ___   __ _(_)_ __   *
//* | '_ ` _ \ / _` | | '_ \  *
//* | | | | | | (_| | | | | | *
//* |_| |_| |_|\__,_|_|_| |_| *
//*                           *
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
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <utility>

#include "pico/stdlib.h"

#include "draw/dejavu_sans_ttf.hpp"
#include "draw/ft_font.hpp"
#include "draw/glyph_cache.hpp"
#include "draw/rgb565_bitmap.hpp"
#include "draw/text.hpp"
#include "st7789.hpp"

using draw::coordinate;
using draw::point;
using draw::rect;
using draw::rgba;
using pico::st7789;

namespace {

constexpr auto frame_width = st7789::width;
constexpr auto frame_height = st7789::height;

constexpr rgba black{.r = 0x00, .g = 0x00, .b = 0x00};
constexpr rgba white{.r = 0xFF, .g = 0xFF, .b = 0xFF};
constexpr rgba orange{.r = 0xFF, .g = 0x80, .b = 0x00};

[[nodiscard]] constexpr draw::rgba_pen pen(rgba const& c) noexcept {
  return {.pat = draw::black, .foreground = c, .background = c};
}

[[nodiscard]] std::u8string_view as_u8(std::string_view const s) noexcept {
  return {reinterpret_cast<char8_t const*>(s.data()), s.size()};
}

/// The demo's text is drawn in DejaVu Sans, anti-aliased by FreeType, at two sizes.
struct fonts {
  // The library must outlive the fonts, so it is declared (and constructed) first and destroyed last.
  draw::ft_library library;
  draw::ft_gray_font title;
  draw::ft_gray_font text;
};

[[nodiscard]] std::expected<fonts, draw::ft_error> open_fonts() {
  auto library = draw::ft_library::create();
  if (!library) {
    return std::unexpected{library.error()};
  }
  // Fonts sharing a glyph cache must have different IDs.
  auto title = draw::ft_gray_font::create(*library, draw::dejavu_sans_ttf, /*id=*/1, /*pixel_height=*/32);
  if (!title) {
    return std::unexpected{title.error()};
  }
  auto text = draw::ft_gray_font::create(*library, draw::dejavu_sans_ttf, /*id=*/2, /*pixel_height=*/16);
  if (!text) {
    return std::unexpected{text.error()};
  }
  return fonts{.library = std::move(*library), .title = std::move(*title), .text = std::move(*text)};
}

void draw_background(draw::rgb565_bitmap& bm, draw::gray_glyph_cache& gc, fonts const& f) {
  bm.paint_rect(bm.bounds(), pen(black));
  draw::draw_string(bm, gc, f.title, u8"draw", {.x = 8, .y = 4}, white, black);
  draw::draw_string(bm, gc, f.text, u8"ST7789 240×240 on Pico 2", {.x = 8, .y = 40}, orange, black);

  // Colour bars.
  constexpr std::array bars{
      rgba{.r = 0xFF, .g = 0xFF, .b = 0xFF}, rgba{.r = 0xFF, .g = 0xFF, .b = 0x00}, rgba{.r = 0x00, .g = 0xFF, .b = 0xFF},
      rgba{.r = 0x00, .g = 0xFF, .b = 0x00}, rgba{.r = 0xFF, .g = 0x00, .b = 0xFF}, rgba{.r = 0xFF, .g = 0x00, .b = 0x00},
      rgba{.r = 0x00, .g = 0x00, .b = 0xFF}, rgba{.r = 0x40, .g = 0x40, .b = 0x40},
  };
  constexpr auto bar_width = static_cast<coordinate>(frame_width / bars.size());
  auto x = coordinate{0};
  for (auto const& c : bars) {
    bm.paint_rect({.top = 62, .left = x, .bottom = 92, .right = static_cast<coordinate>(x + bar_width - 1)}, pen(c));
    x += bar_width;
  }

  // A grey gradient to check the RGB565 conversion.
  for (auto gx = coordinate{0}; gx < static_cast<coordinate>(frame_width); ++gx) {
    auto const v = static_cast<std::uint8_t>(gx * 255 / (frame_width - 1));
    bm.line({.x = gx, .y = 94}, {.x = gx, .y = 104}, pen({.r = v, .g = v, .b = v}));
  }

  // The arena in which the ball bounces.
  bm.frame_rect({.top = 108, .left = 0, .bottom = 215, .right = frame_width - 1}, pen(white));
}

/// A square ball that bounces around inside an arena.
class ball {
public:
  /// Erases the ball, moves it one step, and draws it again. The bitmap's dirty area grows to
  /// cover both positions so only that region is sent to the display.
  void step(draw::rgb565_bitmap& bm) {
    bm.paint_rect(this->bounds(), pen(black));
    bounce(pos_.x, velocity_.x, arena.left, arena.right);
    bounce(pos_.y, velocity_.y, arena.top, arena.bottom);
    bm.paint_rect(this->bounds(), pen(orange));
  }

private:
  static constexpr rect arena{.top = 109, .left = 1, .bottom = 214, .right = frame_width - 2};
  static constexpr coordinate size = 16;

  /// Moves along one axis, reversing direction on reaching either edge of the arena.
  static void bounce(coordinate& pos, coordinate& velocity, coordinate const low, coordinate const high) {
    pos += velocity;
    if (pos <= low || pos + size - 1 >= high) {
      velocity = static_cast<coordinate>(-velocity);
      pos = std::clamp(pos, low, static_cast<coordinate>(high - size + 1));
    }
  }

  [[nodiscard]] constexpr rect bounds() const noexcept {
    return {.top = pos_.y,
            .left = pos_.x,
            .bottom = static_cast<coordinate>(pos_.y + size - 1),
            .right = static_cast<coordinate>(pos_.x + size - 1)};
  }

  point pos_{.x = 20, .y = 130};
  point velocity_{.x = 3, .y = 2};
};

/// Shows the frame rate in the bitmap. The frame rate and the longest time taken to update
/// the display are also written to stdio.
void show_stats(draw::rgb565_bitmap& bm, draw::gray_glyph_cache& gc, fonts const& f, st7789 const& display,
                unsigned const frames, std::int64_t const max_update_us) {
  constexpr std::string_view prefix = "fps: ";
  std::array<char, 16> buffer{};
  auto* out = std::ranges::copy(prefix, buffer.data()).out;
  out = std::to_chars(out, buffer.data() + buffer.size(), frames).ptr;
  bm.paint_rect({.top = 218, .left = 0, .bottom = frame_height - 1, .right = frame_width - 1}, pen(black));
  draw::draw_string(bm, gc, f.text, as_u8({buffer.data(), static_cast<std::size_t>(out - buffer.data())}),
                    {.x = 8, .y = 220}, white, black);
  std::printf("fps: %u, longest update: %lld us (SPI %u Hz)\n", frames, static_cast<long long>(max_update_us),
              display.baudrate());
}

}  // end anonymous namespace

int main() {
  stdio_init_all();

  // Static storage rather than the (small) stack: the frame buffer alone is 112.5 KiB.
  static std::array<draw::rgb565, draw::rgb565_bitmap::required_store_size(frame_width, frame_height)> frame_store;

  auto const f = open_fonts();
  if (!f) {
    // Keep reporting the error so that it is seen whenever a serial terminal is connected.
    for (;;) {
      std::printf("Could not open the fonts: FreeType error %d\n", f.error());
      sleep_ms(1000);
    }
  }
  // The glyph cache's slots must be large enough for the glyphs of both fonts. Its size depends on the fonts, so it
  // is allocated once they have been opened. (Not as a std::vector<>: it can throw std::length_error, which would add
  // the C++ exception-handling runtime to the program.)
  std::array const cached_fonts{std::cref(f->title), std::cref(f->text)};
  auto const glyph_cache_size = draw::gray_glyph_cache::get_size(cached_fonts);
  auto const glyph_cache_store = std::make_unique<std::byte[]>(glyph_cache_size);
  draw::gray_glyph_cache gc{cached_fonts, std::span{glyph_cache_store.get(), glyph_cache_size}};

  st7789 display{st7789::config{}};
  display.init();

  draw::rgb565_bitmap bitmap{frame_store, frame_width, frame_height};

  draw_background(bitmap, gc, *f);
  display.refresh(bitmap);

  // Run at (up to) 60 frames per second.
  constexpr auto frame_period_us = std::int64_t{1'000'000 / 60};
  auto next_frame = get_absolute_time();
  auto last_report = next_frame;
  auto frames = 0U;
  auto max_update_us = std::int64_t{0};
  ball b;
  for (;;) {
    sleep_until(next_frame);
    next_frame = delayed_by_us(next_frame, frame_period_us);

    // The display reads the bitmap while it is sent, so the previous frame must have been sent before the bitmap is
    // changed. Normally it was finished long ago, but a full refresh takes longer than a frame.
    auto const wait_start = get_absolute_time();
    display.wait();
    auto const wait_us = absolute_time_diff_us(wait_start, get_absolute_time());

    b.step(bitmap);
    // Once a second, report the frame rate and update time. The text is sent to the display
    // with the ball so that the time this takes is measured too.
    if (auto const now = get_absolute_time(); absolute_time_diff_us(last_report, now) >= 1'000'000) {
      show_stats(bitmap, gc, *f, display, frames, max_update_us);
      frames = 0U;
      max_update_us = 0;
      last_report = now;
    }

    // The time spent waiting for the display: starting each update, including the driver's periodic full refresh,
    // and waiting for the previous one to finish.
    auto const start = get_absolute_time();
    display.update(bitmap);
    max_update_us = std::max(max_update_us, wait_us + absolute_time_diff_us(start, get_absolute_time()));
    ++frames;
  }
}
