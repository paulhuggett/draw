//===- pico/st7789.cpp ------------------------------------*- mode: C++ -*-===//
//*      _  _____ _____ ___  ___   *
//*  ___| ||___  |___  ( _ )/ _ \  *
//* / __| __| / /   / // _ \ (_) | *
//* \__ \ |_ / /   / /| (_) \__, | *
//* |___/\__/_/   /_/  \___/  /_/  *
//*                                *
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
#include "st7789.hpp"

#include <algorithm>
#include <cassert>
#include <utility>

#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "pico/time.h"

namespace {

// ST7789 command codes.
constexpr std::uint8_t swreset = 0x01;  // Software reset
constexpr std::uint8_t slpin = 0x10;    // Sleep in
constexpr std::uint8_t slpout = 0x11;   // Sleep out
constexpr std::uint8_t noron = 0x13;    // Normal display mode on
constexpr std::uint8_t invoff = 0x20;   // Display inversion off
constexpr std::uint8_t invon = 0x21;    // Display inversion on
constexpr std::uint8_t dispon = 0x29;   // Display on
constexpr std::uint8_t caset = 0x2A;    // Column address set
constexpr std::uint8_t raset = 0x2B;    // Row address set
constexpr std::uint8_t ramwr = 0x2C;    // Memory write
constexpr std::uint8_t madctl = 0x36;   // Memory data access control
constexpr std::uint8_t colmod = 0x3A;   // Interface pixel format

// MADCTL bits.
constexpr std::uint8_t madctl_my = 0x80;   // Row address order
constexpr std::uint8_t madctl_mx = 0x40;   // Column address order
constexpr std::uint8_t madctl_mv = 0x20;   // Row/column exchange
constexpr std::uint8_t madctl_bgr = 0x08;  // BGR colour order

// The ST7789 frame memory is 240x320. A 240x240 panel is connected to one end of it so
// some orientations need an offset to put the visible area in the right place.
constexpr auto memory_height = 320;

[[nodiscard]] constexpr std::uint8_t hi(unsigned v) noexcept {
  return static_cast<std::uint8_t>(v >> 8U);
}
[[nodiscard]] constexpr std::uint8_t lo(unsigned v) noexcept {
  return static_cast<std::uint8_t>(v & 0xFFU);
}

/// Writes a pixel in the display's byte order: most significant byte first.
inline void put_pixel(std::uint8_t*& out, draw::rgb565 const c) noexcept {
  *out++ = hi(c.value());
  *out++ = lo(c.value());
}

}  // end anonymous namespace

namespace pico {

st7789::st7789(config const& cfg) : cfg_{cfg}, actual_baudrate_{spi_init(cfg_.spi, cfg_.baudrate)} {
  // Modules without a CS pin must use SPI mode 3 (CPOL=1, CPHA=1).
  spi_set_format(cfg_.spi, 8U, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
  gpio_set_function(cfg_.sck, GPIO_FUNC_SPI);
  gpio_set_function(cfg_.mosi, GPIO_FUNC_SPI);

  gpio_init(cfg_.dc);
  gpio_set_dir(cfg_.dc, GPIO_OUT);
  gpio_put(cfg_.dc, true);

  gpio_init(cfg_.reset);
  gpio_set_dir(cfg_.reset, GPIO_OUT);
  gpio_put(cfg_.reset, true);

  if (cfg_.cs) {
    gpio_init(*cfg_.cs);
    gpio_set_dir(*cfg_.cs, GPIO_OUT);
    gpio_put(*cfg_.cs, true);
  }
  if (cfg_.backlight) {
    gpio_init(*cfg_.backlight);
    gpio_set_dir(*cfg_.backlight, GPIO_OUT);
    gpio_put(*cfg_.backlight, false);
  }

  dma_channel_ = dma_claim_unused_channel(true);
  auto c = dma_channel_get_default_config(static_cast<unsigned>(dma_channel_));
  channel_config_set_transfer_data_size(&c, DMA_SIZE_8);
  channel_config_set_read_increment(&c, true);
  channel_config_set_write_increment(&c, false);
  channel_config_set_dreq(&c, spi_get_dreq(cfg_.spi, true));
  dma_channel_configure(static_cast<unsigned>(dma_channel_), &c, &spi_get_hw(cfg_.spi)->dr, nullptr, 0U, false);
}

st7789::~st7789() noexcept {
  if (dma_channel_ >= 0) {
    dma_channel_wait_for_finish_blocking(static_cast<unsigned>(dma_channel_));
    dma_channel_unclaim(static_cast<unsigned>(dma_channel_));
  }
  spi_deinit(cfg_.spi);
}

void st7789::hardware_reset() const {
  gpio_put(cfg_.reset, true);
  sleep_ms(5);
  gpio_put(cfg_.reset, false);
  sleep_ms(20);
  gpio_put(cfg_.reset, true);
  sleep_ms(150);
}

void st7789::init() {
  this->hardware_reset();
  this->command(swreset);
  sleep_ms(150);
  this->command(slpout);
  sleep_ms(120);
  this->command(colmod, std::array<std::uint8_t, 1>{0x55});  // 16 bits/pixel
  sleep_ms(10);
  this->set_rotation(cfg_.rot);
  this->set_inversion(cfg_.invert);
  this->command(noron);
  sleep_ms(10);
  this->fill(rgb565{});
  this->command(dispon);
  sleep_ms(10);
  this->set_backlight(true);
}

void st7789::set_rotation(rotation const rot) {
  cfg_.rot = rot;
  std::uint8_t mode = 0;
  using enum rotation;
  switch (rot) {
  case r0:
    mode = 0;
    offset_ = {.x = 0, .y = 0};
    break;
  case r90:
    mode = madctl_mx | madctl_mv;
    offset_ = {.x = 0, .y = 0};
    break;
  case r180:
    mode = madctl_mx | madctl_my;
    offset_ = {.x = 0, .y = memory_height - height};
    break;
  case r270:
    mode = madctl_my | madctl_mv;
    offset_ = {.x = memory_height - height, .y = 0};
    break;
  }
  if (cfg_.bgr) {
    mode |= madctl_bgr;
  }
  this->command(madctl, std::array{mode});
}

unsigned st7789::set_baudrate(unsigned const baudrate) {
  this->wait_idle();
  cfg_.baudrate = baudrate;
  actual_baudrate_ = spi_set_baudrate(cfg_.spi, baudrate);
  return actual_baudrate_;
}

void st7789::set_backlight(bool const on) {
  if (cfg_.backlight) {
    gpio_put(*cfg_.backlight, on);
  }
}

void st7789::set_inversion(bool const on) {
  cfg_.invert = on;
  this->command(on ? invon : invoff);
}

void st7789::sleep(bool const on) {
  this->command(on ? slpin : slpout);
  sleep_ms(120);
}

void st7789::select() const {
  if (cfg_.cs) {
    gpio_put(*cfg_.cs, false);
  }
}
void st7789::deselect() const {
  if (cfg_.cs) {
    gpio_put(*cfg_.cs, true);
  }
}

void st7789::wait_idle() const {
  dma_channel_wait_for_finish_blocking(static_cast<unsigned>(dma_channel_));
  while (spi_is_busy(cfg_.spi)) {
    tight_loop_contents();
  }
  // The DMA transfers ignore the data received so drain the RX FIFO and clear the overrun flag.
  auto* const hw = spi_get_hw(cfg_.spi);
  while (spi_is_readable(cfg_.spi)) {
    (void)hw->dr;
  }
  hw->icr = SPI_SSPICR_RORIC_BITS;
}

void st7789::start_dma(std::span<std::uint8_t const> const data) const {
  dma_channel_transfer_from_buffer_now(static_cast<unsigned>(dma_channel_), data.data(),
                                       static_cast<std::uint32_t>(data.size()));
}

void st7789::command(std::uint8_t const cmd, std::span<std::uint8_t const> const data) const {
  this->wait_idle();
  this->select();
  gpio_put(cfg_.dc, false);
  spi_write_blocking(cfg_.spi, &cmd, 1U);
  gpio_put(cfg_.dc, true);
  if (!data.empty()) {
    spi_write_blocking(cfg_.spi, data.data(), data.size());
  }
  this->deselect();
}

void st7789::set_window(draw::rect const& r) const {
  auto const x0 = static_cast<unsigned>(r.left + offset_.x);
  auto const x1 = static_cast<unsigned>(r.right + offset_.x);
  auto const y0 = static_cast<unsigned>(r.top + offset_.y);
  auto const y1 = static_cast<unsigned>(r.bottom + offset_.y);
  this->command(caset, std::array{hi(x0), lo(x0), hi(x1), lo(x1)});
  this->command(raset, std::array{hi(y0), lo(y0), hi(y1), lo(y1)});
}

std::optional<draw::rect> st7789::clip(draw::rect const& r, std::uint16_t const bm_width,
                                       std::uint16_t const bm_height) noexcept {
  auto const max_x = static_cast<draw::coordinate>(std::min(bm_width, width)) - 1;
  auto const max_y = static_cast<draw::coordinate>(std::min(bm_height, height)) - 1;
  draw::rect const result{.top = std::max(r.top, draw::coordinate{0}),
                          .left = std::max(r.left, draw::coordinate{0}),
                          .bottom = static_cast<draw::coordinate>(std::min(static_cast<int>(r.bottom), max_y)),
                          .right = static_cast<draw::coordinate>(std::min(static_cast<int>(r.right), max_x))};
  if (result.bottom < result.top || result.right < result.left) {
    return std::nullopt;
  }
  return result;
}

template <typename RowFn>
void st7789::send_rect(draw::rect const& r, RowFn row_fn) {
  this->set_window(r);
  this->command(ramwr);

  auto const row_bytes = static_cast<std::size_t>(r.right - r.left + 1) * 2U;
  assert(row_bytes <= line_buffers_[0].size());
  this->select();
  // DC is left high by command() so what follows is pixel data.
  auto buffer = 0U;
  for (auto y = r.top; y <= r.bottom; ++y) {
    // Fill one buffer while the DMA sends the other.
    auto const out = std::span{line_buffers_[buffer]}.first(row_bytes);
    row_fn(y, r.left, out);
    dma_channel_wait_for_finish_blocking(static_cast<unsigned>(dma_channel_));
    this->start_dma(out);
    buffer ^= 1U;
  }
  this->wait_idle();
  this->deselect();
}

void st7789::fill(rgb565 const color) {
  for (auto& buffer : line_buffers_) {
    for (auto it = buffer.begin(); it != buffer.end();) {
      *it++ = hi(color.value());
      *it++ = lo(color.value());
    }
  }
  draw::rect const all{.top = 0, .left = 0, .bottom = height - 1, .right = width - 1};
  this->set_window(all);
  this->command(ramwr);
  this->select();
  for (auto y = 0U; y < height; ++y) {
    dma_channel_wait_for_finish_blocking(static_cast<unsigned>(dma_channel_));
    this->start_dma(line_buffers_[y % 2U]);
  }
  this->wait_idle();
  this->deselect();
}

namespace {

/// Returns a function that copies a row of an RGB565 bitmap into the display's byte order.
[[nodiscard]] auto rgb565_rows(draw::rgb565_bitmap const& bm) {
  return [store = bm.store(), stride = bm.stride()](draw::coordinate const y, draw::coordinate const left,
                                                    std::span<std::uint8_t> const out) {
    auto const* src = store.data() + static_cast<std::size_t>(y) * stride + static_cast<std::size_t>(left);
    auto* dest = out.data();
    for (auto n = out.size() / 2U; n > 0U; --n) {
      put_pixel(dest, *src++);
    }
  };
}

/// Returns a function that converts a row of a monochrome bitmap to RGB565.
[[nodiscard]] auto mono_rows(draw::mono_bitmap const& bm, rgb565 const foreground, rgb565 const background) {
  return [store = bm.store(), stride = bm.stride(), foreground, background](
             draw::coordinate const y, draw::coordinate const left, std::span<std::uint8_t> const out) {
    auto const* const row = store.data() + static_cast<std::size_t>(y) * stride;
    auto* dest = out.data();
    auto x = static_cast<unsigned>(left);
    for (auto n = out.size() / 2U; n > 0U; --n, ++x) {
      auto const bit = static_cast<unsigned>(std::to_underlying(row[x / 8U])) & (0x80U >> (x % 8U));
      put_pixel(dest, bit != 0U ? foreground : background);
    }
  };
}

}  // end anonymous namespace

bool st7789::full_refresh_due() const noexcept {
  return cfg_.full_refresh_interval_ms > 0U &&
         time_us_64() - last_full_refresh_us_ >= std::uint64_t{cfg_.full_refresh_interval_ms} * 1000U;
}

void st7789::update(draw::rgb565_bitmap& bm) {
  if (this->full_refresh_due()) {
    this->refresh(bm);
    return;
  }
  if (auto const& dirty = bm.dirty()) {
    if (auto const r = clip(*dirty, bm.width(), bm.height())) {
      this->send_rect(*r, rgb565_rows(bm));
    }
    bm.clean();
  }
}

void st7789::refresh(draw::rgb565_bitmap& bm) {
  last_full_refresh_us_ = time_us_64();
  if (auto const r = clip(bm.bounds(), bm.width(), bm.height())) {
    this->send_rect(*r, rgb565_rows(bm));
  }
  bm.clean();
}

void st7789::update(draw::mono_bitmap& bm, rgb565 const foreground, rgb565 const background) {
  if (this->full_refresh_due()) {
    this->refresh(bm, foreground, background);
    return;
  }
  if (auto const& dirty = bm.dirty()) {
    if (auto const r = clip(*dirty, bm.width(), bm.height())) {
      this->send_rect(*r, mono_rows(bm, foreground, background));
    }
    bm.clean();
  }
}

void st7789::refresh(draw::mono_bitmap& bm, rgb565 const foreground, rgb565 const background) {
  last_full_refresh_us_ = time_us_64();
  if (auto const r = clip(bm.bounds(), bm.width(), bm.height())) {
    this->send_rect(*r, mono_rows(bm, foreground, background));
  }
  bm.clean();
}

}  // end namespace pico
