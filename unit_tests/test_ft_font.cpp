//===- unit_tests/test_ft_font.cpp ----------------------------------------===//
//*  _            _      __ _      __             _    *
//* | |_ ___  ___| |_   / _| |_   / _| ___  _ __ | |_  *
//* | __/ _ \/ __| __| | |_| __| | |_ / _ \| '_ \| __| *
//* | ||  __/\__ \ |_  |  _| |_  |  _| (_) | | | | |_  *
//*  \__\___||___/\__| |_|  \__| |_|  \___/|_| |_|\__| *
//*                                                    *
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
#include "draw/basic_bitmap.hpp"
#include "draw/font.hpp"
#include "draw/ft_font.hpp"
#include "draw/glyph_cache.hpp"
#include "draw/gray_bitmap.hpp"
#include "draw/mono_bitmap.hpp"
#include "draw/rgba_pen.hpp"
#include "draw/sans16.hpp"
#include "draw/text.hpp"

// Standard library
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <ios>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Google test/mock
#include <gmock/gmock.h>
#include <gtest/gtest.h>

// Local includes
#include "create_bitmap.hpp"
#include "draw/dejavu_sans_ttf.hpp"
#include "draw/types.hpp"

namespace {

using testing::Each;
using testing::ElementsAre;
using testing::Eq;

/// Converts a monochrome bitmap to a vector of strings, one per row, with '#' for set pixels and '.' for clear.
std::vector<std::string> rows(draw::mono_bitmap const& bm) {
  std::vector<std::string> result;
  auto const store = bm.store();
  for (auto y = 0U; y < bm.height(); ++y) {
    std::string row;
    for (auto x = 0U; x < bm.width(); ++x) {
      auto const byte = store[(std::size_t{y} * bm.stride()) + (x / 8U)];
      row += (byte & (std::byte{0x80U} >> (x % 8U))) != std::byte{0} ? '#' : '.';
    }
    result.push_back(std::move(row));
  }
  return result;
}

/// Converts a grayscale bitmap to a vector of strings, one per row. Each pixel is shown as '.' if it is 0 or otherwise
/// as a hexadecimal digit giving its value divided by 16.
std::vector<std::string> rows(draw::gray_bitmap const& bm) {
  std::vector<std::string> result;
  auto const store = bm.store();
  for (auto y = 0U; y < bm.height(); ++y) {
    std::string row;
    for (auto x = 0U; x < bm.width(); ++x) {
      auto const v = store[(std::size_t{y} * bm.stride()) + x];
      row += v == 0U ? '.' : "0123456789ABCDEF"[v / 16U];
    }
    result.push_back(std::move(row));
  }
  return result;
}

class FtFont : public testing::Test {
protected:
  static constexpr auto font_id = std::uint8_t{0x40};
  static constexpr auto pixel_height = std::uint16_t{16};

  [[nodiscard]] draw::ft_font const& font() const noexcept { return font_; }

private:
  static draw::ft_library create_library() {
    auto library = draw::ft_library::create();
    EXPECT_TRUE(library.has_value());
    return std::move(library).value();
  }
  static draw::ft_font create_font(draw::ft_library const& library) {
    auto font = draw::ft_font::create(library, draw::dejavu_sans_ttf, font_id, pixel_height);
    EXPECT_TRUE(font.has_value());
    return std::move(font).value();
  }

  draw::ft_library library_ = create_library();
  draw::ft_font font_ = create_font(library_);
};

TEST(FtFontCreate, BadDataIsAnError) {
  auto library = draw::ft_library::create();
  ASSERT_TRUE(library.has_value());
  std::array<std::uint8_t, 64> const not_a_font{};
  auto const font = draw::ft_font::create(*library, not_a_font, 1, 16);
  EXPECT_FALSE(font.has_value());
}

TEST(FtFontCreate, ZeroPixelHeightIsAnError) {
  auto library = draw::ft_library::create();
  ASSERT_TRUE(library.has_value());
  auto const font = draw::ft_font::create(*library, draw::dejavu_sans_ttf, 1, 0);
  EXPECT_FALSE(font.has_value());
}

TEST_F(FtFont, Metrics) {
  EXPECT_EQ(font().cache_id(), font_id);
  EXPECT_EQ(font().ascender(), 15);
  EXPECT_EQ(font().line_height(), 19);
  // The store must be large enough for a glyph that is at least as large as the em square.
  EXPECT_GE(font().glyph_store_size(), draw::mono_bitmap::required_store_size(pixel_height, pixel_height));
}

TEST_F(FtFont, RenderA) {
  std::vector<std::byte> store(font().glyph_store_size());
  auto const glyph = font().render(U'A', store);
  EXPECT_THAT(rows(glyph.bitmap), ElementsAre(".....#.....",  // [0]
                                              ".....#.....",  // [1]
                                              "....#.#....",  // [2]
                                              "....#.#....",  // [3]
                                              "...#...#...",  // [4]
                                              "...#...#...",  // [5]
                                              "..#.....#..",  // [6]
                                              "..#.....#..",  // [7]
                                              "..#######..",  // [8]
                                              ".#.......#.",  // [9]
                                              ".#.......#.",  // [10]
                                              "#.........#"   // [11]
                                              ));
  // The bottom of the 'A' sits on the baseline.
  EXPECT_EQ(glyph.offset, (draw::point{.x = 0, .y = static_cast<draw::coordinate>(font().ascender() - 12)}));
  EXPECT_EQ(font().advance(U'A'), 11);
}

TEST_F(FtFont, DescenderIsBelowTheBaseline) {
  std::vector<std::byte> store(font().glyph_store_size());
  auto const glyph = font().render(U'g', store);
  EXPECT_GT(glyph.offset.y + glyph.bitmap.height(), font().ascender());
  EXPECT_LE(glyph.offset.y + glyph.bitmap.height(), font().line_height());
}

TEST_F(FtFont, NegativeLeftBearing) {
  std::vector<std::byte> store(font().glyph_store_size());
  EXPECT_LT(font().render(U'j', store).offset.x, 0);
}

TEST_F(FtFont, SpaceHasNoPixels) {
  std::vector<std::byte> store(font().glyph_store_size());
  auto const glyph = font().render(U' ', store);
  EXPECT_EQ(glyph.bitmap.width(), 0U);
  EXPECT_EQ(glyph.bitmap.height(), 0U);
  EXPECT_GT(font().advance(U' '), 0);
}

TEST_F(FtFont, MissingGlyphIsWhiteSquare) {
  constexpr auto missing = char32_t{0xFFFF};  // A noncharacter, so no font has a glyph for it.
  std::vector<std::byte> store1(font().glyph_store_size());
  std::vector<std::byte> store2(font().glyph_store_size());
  auto const glyph = font().render(missing, store1);
  auto const square = font().render(draw::white_square, store2);
  EXPECT_EQ(rows(glyph.bitmap), rows(square.bitmap));
  EXPECT_EQ(glyph.offset, square.offset);
  EXPECT_EQ(font().advance(missing), font().advance(draw::white_square));
}

TEST_F(FtFont, Kerning) {
  EXPECT_EQ(font().space_before(std::nullopt, U'V'), 0);
  // DejaVu Sans moves 'V' closer to a preceding 'A'.
  EXPECT_LT(font().space_before(U'A', U'V'), 0);
  EXPECT_EQ(font().space_before(U'A', U'A'), 0);
}

TEST_F(FtFont, StringWidthIncludesKerning) {
  EXPECT_EQ(draw::string_width(font(), u8"AV"),
            font().advance(U'A') + font().space_before(U'A', U'V') + font().advance(U'V'));
  EXPECT_EQ(draw::char_width(font(), U'A'), font().advance(U'A'));
}

TEST_F(FtFont, RenderIntoDirtyStore) {
  // A glyph rendered into memory that has been used for something else must not contain any of the previous pixels.
  std::vector clean(font().glyph_store_size(), std::byte{0x00});
  std::vector dirty(font().glyph_store_size(), std::byte{0xFF});
  for (auto const c : std::u32string_view{U"A.gj@"}) {
    EXPECT_EQ(rows(font().render(c, dirty).bitmap), rows(font().render(c, clean).bitmap))
        << "glyph U+" << std::hex << static_cast<std::uint32_t>(c);
  }
}

TEST_F(FtFont, DrawCharAppliesOffset) {
  auto [store, bitmap] = create_bitmap_and_store(24U, 24U);
  std::vector<std::byte> cache_store(draw::glyph_cache::get_size(font()));
  draw::glyph_cache gc{font(), cache_store};

  constexpr auto pos = draw::point{.x = 2, .y = 1};
  draw::draw_char(bitmap, gc, font(), U'A', pos, draw::transfer_mode::mode_or);
  auto const& glyph = gc.get(font(), U'A');
  auto const top = static_cast<draw::coordinate>(pos.y + glyph.offset.y);
  auto const left = static_cast<draw::coordinate>(pos.x + glyph.offset.x);
  EXPECT_EQ(bitmap.dirty(), (draw::rect{.top = top,
                                        .left = left,
                                        .bottom = static_cast<draw::coordinate>(top + glyph.bitmap.height() - 1),
                                        .right = static_cast<draw::coordinate>(left + glyph.bitmap.width() - 1)}));
}

TEST_F(FtFont, DrawSpaceChangesNothing) {
  auto [store, bitmap] = create_bitmap_and_store(24U, 24U);
  std::vector<std::byte> cache_store(draw::glyph_cache::get_size(font()));
  draw::glyph_cache gc{font(), cache_store};
  draw::draw_char(bitmap, gc, font(), U' ', draw::point{.x = 0, .y = 0}, draw::transfer_mode::mode_or);
  EXPECT_FALSE(bitmap.dirty().has_value());
  EXPECT_THAT(bitmap.store(), Each(Eq(std::byte{0})));
}

TEST_F(FtFont, DrawStringReturnsPenPosition) {
  auto [store, bitmap] = create_bitmap_and_store(64U, 24U);
  std::vector<std::byte> cache_store(draw::glyph_cache::get_size(font()));
  draw::glyph_cache gc{font(), cache_store};
  constexpr auto text = std::u8string_view{u8"AV ja"};
  auto const end =
      draw::draw_string(bitmap, gc, font(), text, draw::point{.x = 3, .y = 2}, draw::transfer_mode::mode_or);
  EXPECT_EQ(end, (draw::point{.x = static_cast<draw::coordinate>(3 + draw::string_width(font(), text)), .y = 2}));
  EXPECT_TRUE(bitmap.dirty().has_value());
}

TEST_F(FtFont, DrawStringToRGBA) {
  auto [store, bitmap] = create_bitmap32_and_store(32U, 20U);
  std::vector<std::byte> cache_store(draw::glyph_cache::get_size(font()));
  draw::glyph_cache gc{font(), cache_store};
  constexpr auto red = draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00};
  (void)draw::draw_string(bitmap, gc, font(), u8"Hi", draw::point{.x = 0, .y = 0}, red, draw::rgba{});
  auto const expected = draw::rgba_premult{red};
  EXPECT_TRUE(std::ranges::any_of(bitmap.store(), [&expected](draw::rgba_premult const& p) { return p == expected; }));
}

TEST_F(FtFont, CacheSharedWithBitmapFont) {
  // A cache whose slots are large enough for both a bitmap font and a FreeType font.
  auto const slot_size = std::max(draw::sans16.glyph_store_size(), font().glyph_store_size());
  std::vector<std::byte> cache_store(draw::glyph_cache::get_size(slot_size));
  draw::glyph_cache gc{slot_size, cache_store};

  std::vector<std::byte> ft_store(font().glyph_store_size());
  auto const ft_a = rows(font().render(U'A', ft_store).bitmap);
  std::vector<std::byte> bm_store(draw::sans16.glyph_store_size());
  auto const bm_a = rows(draw::sans16.render(U'A', bm_store).bitmap);
  ASSERT_NE(ft_a, bm_a);

  for (auto pass = 0U; pass < 2U; ++pass) {
    EXPECT_EQ(rows(gc.get(font(), U'A').bitmap), ft_a);
    EXPECT_EQ(rows(gc.get(draw::sans16, U'A').bitmap), bm_a);
  }
}

TEST_F(FtFont, ReusedCacheSlotIsClean) {
  std::vector<std::byte> shared_store(draw::glyph_cache::get_size(font()));
  draw::glyph_cache shared{font(), shared_store};
  // Enough different glyphs to force the cache to evict and reuse its slots.
  constexpr std::u32string_view text = U"ST7789 240x240 on Pico 2 fps: 61 update: 160 us WMm@#%&";
  for (auto pass = 0U; pass < 2U; ++pass) {
    for (auto const c : text) {
      std::vector<std::byte> fresh_store(font().glyph_store_size());
      EXPECT_EQ(rows(shared.get(font(), c).bitmap), rows(font().render(c, fresh_store).bitmap))
          << "glyph U+" << std::hex << static_cast<std::uint32_t>(c);
    }
  }
}

TEST_F(FtFont, MovedFontStillWorks) {
  auto library = draw::ft_library::create();
  ASSERT_TRUE(library.has_value());
  auto original = draw::ft_font::create(*library, draw::dejavu_sans_ttf, 2, 16);
  ASSERT_TRUE(original.has_value());
  draw::ft_font moved = std::move(original).value();
  std::vector<std::byte> store1(moved.glyph_store_size());
  std::vector<std::byte> store2(font().glyph_store_size());
  EXPECT_EQ(rows(moved.render(U'A', store1).bitmap), rows(font().render(U'A', store2).bitmap));
}

TEST_F(FtFont, MoveAssignment) {
  auto library = draw::ft_library::create();
  ASSERT_TRUE(library.has_value());
  auto source = draw::ft_font::create(*library, draw::dejavu_sans_ttf, 2, 16);
  ASSERT_TRUE(source.has_value());
  auto target = draw::ft_font::create(*library, draw::dejavu_sans_ttf, 3, 32);
  ASSERT_TRUE(target.has_value());

  // The target's existing face is released and replaced by the source's.
  *target = std::move(source).value();
  EXPECT_EQ(target->cache_id(), 2U);
  EXPECT_EQ(target->ascender(), font().ascender());
  EXPECT_EQ(target->line_height(), font().line_height());
  EXPECT_EQ(target->glyph_store_size(), font().glyph_store_size());
  std::vector<std::byte> store1(target->glyph_store_size());
  std::vector<std::byte> store2(font().glyph_store_size());
  EXPECT_EQ(rows(target->render(U'A', store1).bitmap), rows(font().render(U'A', store2).bitmap));
}

TEST(FtLibrary, MoveAssignment) {
  auto source = draw::ft_library::create();
  ASSERT_TRUE(source.has_value());
  auto target = draw::ft_library::create();
  ASSERT_TRUE(target.has_value());
  auto const* const instance = source->get();

  // The target's existing library is released and replaced by the source's.
  *target = std::move(source).value();
  EXPECT_EQ(target->get(), instance);
  auto const font = draw::ft_font::create(*target, draw::dejavu_sans_ttf, 1, 16);
  EXPECT_TRUE(font.has_value());
}

class FtGrayFont : public testing::Test {
protected:
  static constexpr auto font_id = std::uint8_t{0x41};
  static constexpr auto pixel_height = std::uint16_t{16};

  [[nodiscard]] draw::ft_gray_font const& font() const noexcept { return font_; }

private:
  static draw::ft_library create_library() {
    auto library = draw::ft_library::create();
    EXPECT_TRUE(library.has_value());
    return std::move(library).value();
  }
  static draw::ft_gray_font create_font(draw::ft_library const& library) {
    auto font = draw::ft_gray_font::create(library, draw::dejavu_sans_ttf, font_id, pixel_height);
    EXPECT_TRUE(font.has_value());
    return std::move(font).value();
  }

  draw::ft_library library_ = create_library();
  draw::ft_gray_font font_ = create_font(library_);
};

TEST_F(FtGrayFont, Metrics) {
  EXPECT_EQ(font().cache_id(), font_id);
  EXPECT_EQ(font().ascender(), 15);
  EXPECT_EQ(font().line_height(), 19);
  EXPECT_GE(font().glyph_store_size(), draw::gray_bitmap::required_store_size(pixel_height, pixel_height));
}

TEST_F(FtGrayFont, RenderA) {
  std::vector<std::byte> store(font().glyph_store_size());
  auto const glyph = font().render(U'A', store);
  EXPECT_THAT(rows(glyph.bitmap), ElementsAre("....9F8....",  // [0]
                                              "...0FFE0...",  // [1]
                                              "...5F7F4...",  // [2]
                                              "...BD0EA...",  // [3]
                                              "..1F8.9F1..",  // [4]
                                              "..7F2.3F6..",  // [5]
                                              "..DD..0EC..",  // [6]
                                              ".3F7...8F2.",  // [7]
                                              ".9FFFFFFF8.",  // [8]
                                              "0EA.....BE0",  // [9]
                                              "5F5.....5F4",  // [10]
                                              "BF0.....0FA"   // [11]
                                              ));
  // The bottom of the 'A' sits on the baseline.
  EXPECT_EQ(glyph.offset, (draw::point{.x = 0, .y = static_cast<draw::coordinate>(font().ascender() - 12)}));
  EXPECT_EQ(font().advance(U'A'), 11);
}

TEST_F(FtGrayFont, IsAntiAliased) {
  std::vector<std::byte> store(font().glyph_store_size());
  auto const pixels = font().render(U'A', store).bitmap.store();
  EXPECT_TRUE(std::ranges::any_of(pixels, [](std::uint8_t const v) { return v == 0xFFU; }));
  EXPECT_TRUE(std::ranges::any_of(pixels, [](std::uint8_t const v) { return v > 0x00U && v < 0xFFU; }));
}

TEST_F(FtGrayFont, SpaceHasNoPixels) {
  std::vector<std::byte> store(font().glyph_store_size());
  auto const glyph = font().render(U' ', store);
  EXPECT_EQ(glyph.bitmap.width(), 0U);
  EXPECT_EQ(glyph.bitmap.height(), 0U);
  EXPECT_GT(font().advance(U' '), 0);
}

TEST_F(FtGrayFont, Kerning) {
  EXPECT_EQ(font().space_before(std::nullopt, U'V'), 0);
  EXPECT_LT(font().space_before(U'A', U'V'), 0);
  EXPECT_EQ(draw::string_width(font(), u8"AV"),
            font().advance(U'A') + font().space_before(U'A', U'V') + font().advance(U'V'));
}

TEST_F(FtGrayFont, RenderIntoDirtyStore) {
  std::vector clean(font().glyph_store_size(), std::byte{0x00});
  std::vector dirty(font().glyph_store_size(), std::byte{0xFF});
  for (auto const c : std::u32string_view{U"A.gj@"}) {
    EXPECT_EQ(rows(font().render(c, dirty).bitmap), rows(font().render(c, clean).bitmap))
        << "glyph U+" << std::hex << static_cast<std::uint32_t>(c);
  }
}

TEST_F(FtGrayFont, ReusedCacheSlotIsClean) {
  std::vector<std::byte> shared_store(draw::gray_glyph_cache::get_size(font()));
  draw::gray_glyph_cache shared{font(), shared_store};
  // Enough different glyphs to force the cache to evict and reuse its slots.
  constexpr std::u32string_view text = U"ST7789 240x240 on Pico 2 fps: 61 update: 160 us WMm@#%&";
  for (auto pass = 0U; pass < 2U; ++pass) {
    for (auto const c : text) {
      std::vector<std::byte> fresh_store(font().glyph_store_size());
      EXPECT_EQ(rows(shared.get(font(), c).bitmap), rows(font().render(c, fresh_store).bitmap))
          << "glyph U+" << std::hex << static_cast<std::uint32_t>(c);
    }
  }
}

TEST_F(FtGrayFont, DrawCharToRGBA) {
  constexpr auto blue = draw::rgba{.r = 0x00, .g = 0x00, .b = 0xFF};
  constexpr auto red = draw::rgba{.r = 0xFF, .g = 0x00, .b = 0x00};
  constexpr auto transparent = draw::rgba{.r = 0x00, .g = 0x00, .b = 0x00, .a = 0x00};
  constexpr auto width = std::uint16_t{20};
  constexpr auto height = std::uint16_t{20};
  auto [store, bitmap] = create_bitmap32_and_store(width, height);
  bitmap.paint_rect(bitmap.bounds(), draw::rgba_pen{.foreground = blue});
  bitmap.clean();

  std::vector<std::byte> cache_store(draw::gray_glyph_cache::get_size(font()));
  draw::gray_glyph_cache gc{font(), cache_store};
  constexpr auto pos = draw::point{.x = 2, .y = 1};
  draw::draw_char(bitmap, gc, font(), U'A', pos, red, transparent);

  // With a transparent background, the glyph's coverage decides how much of the red replaces the blue.
  auto const& glyph = gc.get(font(), U'A');
  auto const left = pos.x + glyph.offset.x;
  auto const top = pos.y + glyph.offset.y;
  auto partial = 0U;
  for (auto y = 0; std::cmp_less(y, height); ++y) {
    for (auto x = 0; std::cmp_less(x, width); ++x) {
      auto const gx = x - left;
      auto const gy = y - top;
      auto const coverage =
          (gx >= 0 && std::cmp_less(gx, glyph.bitmap.width()) && gy >= 0 && std::cmp_less(gy, glyph.bitmap.height()))
              ? glyph.bitmap
                    .store()[(static_cast<std::size_t>(gy) * glyph.bitmap.stride()) + static_cast<std::size_t>(gx)]
              : std::uint8_t{0};
      auto const& pixel = bitmap.store()[(static_cast<std::size_t>(y) * bitmap.stride()) + static_cast<std::size_t>(x)];
      if (coverage == 0x00U) {
        EXPECT_EQ(pixel, draw::rgba_premult{blue}) << "x=" << x << " y=" << y;
      } else if (coverage == 0xFFU) {
        EXPECT_EQ(pixel, draw::rgba_premult{red}) << "x=" << x << " y=" << y;
      } else {
        // A mix of the two: some red, some blue, and still opaque.
        EXPECT_GT(pixel.r, 0x00U) << "x=" << x << " y=" << y;
        EXPECT_GT(pixel.b, 0x00U) << "x=" << x << " y=" << y;
        EXPECT_EQ(pixel.a, 0xFFU) << "x=" << x << " y=" << y;
        ++partial;
      }
    }
  }
  EXPECT_GT(partial, 0U);
  EXPECT_EQ(bitmap.dirty(), (draw::rect{.top = static_cast<draw::coordinate>(top),
                                        .left = static_cast<draw::coordinate>(left),
                                        .bottom = static_cast<draw::coordinate>(top + glyph.bitmap.height() - 1),
                                        .right = static_cast<draw::coordinate>(left + glyph.bitmap.width() - 1)}));
}

TEST_F(FtGrayFont, DrawStringToGray) {
  constexpr auto background = std::uint8_t{0x40};
  auto [store, bitmap] = create_gray_bitmap_and_store(48U, 20U);
  std::ranges::fill(store, background);

  std::vector<std::byte> cache_store(draw::gray_glyph_cache::get_size(font()));
  draw::gray_glyph_cache gc{font(), cache_store};
  constexpr auto text = std::u8string_view{u8"AV ja"};
  auto const end = draw::draw_string(bitmap, gc, font(), text, draw::point{.x = 1, .y = 0}, std::uint8_t{0xFF});
  EXPECT_EQ(end, (draw::point{.x = static_cast<draw::coordinate>(1 + draw::string_width(font(), text)), .y = 0}));

  // White text blended over a dark background: every pixel is at least as bright as the background, some are
  // white, some are in between and some are untouched.
  auto const pixels = bitmap.store();
  EXPECT_TRUE(std::ranges::all_of(pixels, [](std::uint8_t const v) { return v >= background; }));
  EXPECT_TRUE(std::ranges::any_of(pixels, [](std::uint8_t const v) { return v == 0xFFU; }));
  EXPECT_TRUE(std::ranges::any_of(pixels, [](std::uint8_t const v) { return v > background && v < 0xFFU; }));
  EXPECT_TRUE(std::ranges::any_of(pixels, [](std::uint8_t const v) { return v == background; }));
}

}  // end anonymous namespace
