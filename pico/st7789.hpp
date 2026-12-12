//===- pico/st7789.hpp ------------------------------------*- mode: C++ -*-===//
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
#ifndef DRAW_PICO_ST7789_HPP
#define DRAW_PICO_ST7789_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "draw/mono_bitmap.hpp"
#include "draw/rgb565_bitmap.hpp"
#include "draw/types.hpp"
#include "hardware/spi.h"

namespace pico {

using draw::rgb565;

/// A driver for ST7789-based 240x240 IPS SPI displays (such as the common 1.3"
/// modules with GND/VCC/SCL/SDA/RES/DC/BLK pins).
///
/// Pixels are sent by DMA as 16-bit SPI frames, so the program carries on while
/// they are transmitted. An RGB565 bitmap's pixels are sent straight from the
/// bitmap. A monochrome bitmap's pixels are expanded into a pair of line buffers,
/// one line being prepared while the previous one is sent. update(), refresh(),
/// and fill() return before the transfer has finished: call wait() before
/// changing the bitmap. The other member functions wait for it themselves.
///
/// Normally only the "dirty" area of a bitmap is sent to the display, but every
/// so often the whole bitmap is sent so that the display recovers from any data
/// lost or corrupted in transmission.
class st7789 {
public:
  static constexpr std::uint16_t width = 240U;
  static constexpr std::uint16_t height = 240U;

  enum class rotation : std::uint8_t { r0, r90, r180, r270 };

  struct config {
    spi_inst_t* spi = spi0;
    unsigned sck = 18U;    ///< Display "SCL" pin.
    unsigned mosi = 19U;   ///< Display "SDA" pin.
    unsigned dc = 20U;     ///< Display "DC" (data/command) pin.
    unsigned reset = 21U;  ///< Display "RES" pin.
    /// The 7-pin modules have their chip-select tied low and no CS pin.
    std::optional<unsigned> cs;
    /// Display "BLK" (backlight) pin. The backlight is on if left floating.
    std::optional<unsigned> backlight = 22U;
    /// The requested SPI clock. The actual value is limited by clk_peri.
    unsigned baudrate = 62'500'000U;
    rotation rot = rotation::r0;
    /// IPS panels need display inversion enabled to show the correct colours.
    bool invert = true;
    /// Set if the panel's red and blue channels are swapped.
    bool bgr = false;
    /// How often, in milliseconds, update() sends the whole bitmap rather than only its
    /// dirty area. Zero means that update() only ever sends the dirty area.
    std::uint32_t full_refresh_interval_ms = 1000U;
  };

  explicit st7789(config const& cfg);
  st7789(st7789 const&) = delete;
  st7789(st7789&&) noexcept = delete;
  ~st7789() noexcept;

  st7789& operator=(st7789 const&) = delete;
  st7789& operator=(st7789&&) noexcept = delete;

  /// Resets and initializes the display. Must be called before any other drawing function.
  void init();

  void set_rotation(rotation rot);
  void set_backlight(bool on);
  void set_inversion(bool on);
  /// Puts the display into (or takes it out of) sleep mode.
  void sleep(bool on);

  /// Fills the entire display with a single colour. Returns before the transfer has finished.
  void fill(rgb565 color);

  /// Sends the dirty area of the bitmap to the display and then marks the bitmap as clean.
  /// The bitmap's top-left corner is placed at the top-left of the display; pixels outside
  /// the display are clipped. If config::full_refresh_interval_ms has passed since the
  /// whole bitmap was last sent, the whole bitmap is sent instead, even if nothing in it
  /// has changed.
  ///
  /// The pixels are read from the bitmap while they are sent, after this function has
  /// returned: the bitmap must not be changed or destroyed until wait() has returned.
  void update(draw::rgb565_bitmap& bm);
  /// Sends the dirty area of a monochrome bitmap to the display and then marks the bitmap
  /// as clean. Set pixels are drawn in the foreground colour, clear pixels in the background.
  /// Like the RGB565 version, it periodically sends the whole bitmap. It returns once the
  /// last line has been prepared, so the bitmap may be changed straight away.
  void update(draw::mono_bitmap& bm, rgb565 foreground, rgb565 background);

  /// Sends the whole of the bitmap regardless of its dirty area. Like update(), it returns
  /// before the transfer has finished.
  void refresh(draw::rgb565_bitmap& bm);
  void refresh(draw::mono_bitmap& bm, rgb565 foreground, rgb565 background);

  /// Waits until the pixels sent by update(), refresh(), or fill() have been transmitted.
  void wait();

  /// Changes the SPI clock rate. Returns the rate actually set.
  unsigned set_baudrate(unsigned baudrate);
  /// Returns the effective SPI clock rate.
  [[nodiscard]] unsigned baudrate() const noexcept { return actual_baudrate_; }

private:
  /// One DMA transfer of pixels: the values written to the data channel's TRANS_COUNT and
  /// READ_ADDR_TRIG registers by the control channel.
  struct control_block {
    std::uint32_t transfer_count;
    std::uint32_t read_addr;
  };

  void hardware_reset() const;
  void command(std::uint8_t cmd, std::span<std::uint8_t const> data = {});
  void set_window(draw::rect const& r);
  void select() const;
  void deselect() const;
  /// Waits for any earlier transfer, sets the display's window to \p r, and switches the
  /// SPI to 16-bit frames ready for the rectangle's pixels.
  void begin_pixels(draw::rect const& r);
  /// Starts the DMA transfers described by the first \p count control blocks.
  /// \p read_increment is false if each transfer sends a single value repeatedly.
  void start_chain(std::size_t count, bool read_increment);
  /// Returns true if update() should send the whole bitmap rather than only its dirty area.
  [[nodiscard]] bool full_refresh_due() const noexcept;

  /// Clips \p r to the display and the bitmap of the given size. Returns nullopt if nothing is left.
  [[nodiscard]] static std::optional<draw::rect> clip(draw::rect const& r, std::uint16_t bm_width,
                                                      std::uint16_t bm_height) noexcept;

  /// Starts sending rectangle \p r of the bitmap to the display straight from its store.
  void send_bitmap(draw::rgb565_bitmap const& bm, draw::rect const& r);
  /// Streams the pixels of rectangle \p r to the display. \p row_fn is called once per row
  /// with the row's y coordinate, the left x coordinate, and a buffer to be filled with the
  /// row's RGB565 values.
  template <typename RowFn>
  void send_rows(draw::rect const& r, RowFn row_fn);

  config cfg_;
  unsigned actual_baudrate_ = 0U;
  /// Sends pixels to the SPI.
  int data_channel_ = -1;
  /// Programs the data channel from blocks_.
  int control_channel_ = -1;
  draw::point offset_{};
  /// When the whole of a bitmap was last sent, as returned by time_us_64().
  std::uint64_t last_full_refresh_us_ = 0U;
  /// True from begin_pixels() until wait() has found the transfer finished.
  bool sending_ = false;
  /// While the control channel is running, the address just beyond the null control block
  /// that ends its chain; otherwise nullptr.
  control_block const* chain_end_ = nullptr;
  /// The colour sent by fill().
  std::uint16_t fill_color_ = 0U;
  /// A transfer for each row of the display, and a null block to end the chain.
  std::array<control_block, std::size_t{height} + 1U> blocks_{};
  std::array<std::array<std::uint16_t, width>, 2U> line_buffers_{};
};

}  // end namespace pico

#endif  // DRAW_PICO_ST7789_HPP
