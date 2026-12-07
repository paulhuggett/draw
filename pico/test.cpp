//===- pico/test.cpp --------------------------------------*- mode: C++ -*-===//
//*  _            _    *
//* | |_ ___  ___| |_  *
//* | __/ _ \/ __| __| *
//* | ||  __/\__ \ |_  *
//*  \__\___||___/\__| *
//*                    *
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
// A step-by-step check of the display wiring and SPI link. Watch the display and
// follow along with the messages printed over USB serial.
//
// 1. The backlight blinks three times. If it doesn't, check the BLK wire (GP22).
// 2. The display is initialized with a slow (1 MHz) SPI clock and filled with red,
//    green, blue, white, and black in turn. If nothing appears, check SCL (GP18),
//    SDA (GP19), DC (GP20), and RES (GP21).
// 3. The same colours are repeated at increasing SPI clock rates. If they stop
//    appearing as the clock rate rises, the wiring can't carry the faster signal.

#include <array>
#include <cstdio>
#include <utility>

#include "pico/stdlib.h"

#include "st7789.hpp"

using pico::rgb565;
using pico::st7789;
using pico::to_rgb565;

namespace {

constexpr std::array<std::pair<char const*, rgb565>, 5> colors{{
    {"red", to_rgb565(0xFF, 0x00, 0x00)},
    {"green", to_rgb565(0x00, 0xFF, 0x00)},
    {"blue", to_rgb565(0x00, 0x00, 0xFF)},
    {"white", to_rgb565(0xFF, 0xFF, 0xFF)},
    {"black", to_rgb565(0x00, 0x00, 0x00)},
}};

void show_colors(st7789& display) {
  for (auto const& [name, color] : colors) {
    std::printf("  %s\n", name);
    display.fill(color);
    sleep_ms(1000);
  }
}

}  // end anonymous namespace

int main() {
  stdio_init_all();
  sleep_ms(3000);  // Allow time for the USB serial port to be opened.

  auto cfg = st7789::config{};
  cfg.baudrate = 1'000'000U;
  st7789 display{cfg};

  for (;;) {
    std::printf("Step 1: blinking the backlight three times\n");
    for (auto i = 0; i < 3; ++i) {
      display.set_backlight(false);
      sleep_ms(500);
      display.set_backlight(true);
      sleep_ms(500);
    }

    display.set_baudrate(1'000'000U);
    std::printf("Step 2: initializing at %u Hz\n", display.baudrate());
    display.init();
    show_colors(display);

    std::printf("Step 3: increasing the SPI clock\n");
    for (auto const baud : {4'000'000U, 10'000'000U, 20'000'000U, 31'250'000U, 37'500'000U, 75'000'000U}) {
      std::printf(" %u Hz\n", display.set_baudrate(baud));
      show_colors(display);
    }
  }
}
