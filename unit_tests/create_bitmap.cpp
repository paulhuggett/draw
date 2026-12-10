//===- unit_tests/create_bitmap.cpp ---------------------------------------===//
//*                      _         _     _ _                          *
//*   ___ _ __ ___  __ _| |_ ___  | |__ (_) |_ _ __ ___   __ _ _ __   *
//*  / __| '__/ _ \/ _` | __/ _ \ | '_ \| | __| '_ ` _ \ / _` | '_ \  *
//* | (__| | |  __/ (_| | ||  __/ | |_) | | |_| | | | | | (_| | |_) | *
//*  \___|_|  \___|\__,_|\__\___| |_.__/|_|\__|_| |_| |_|\__,_| .__/  *
//*                                                           |_|     *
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

#include "create_bitmap.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "draw/gray_bitmap.hpp"
#include "draw/mono_bitmap.hpp"
#include "draw/rgb565_bitmap.hpp"
#include "draw/rgba_bitmap.hpp"
#include "draw/types.hpp"

std::tuple<std::vector<std::byte>, draw::mono_bitmap> create_bitmap_and_store(std::uint16_t const width,
                                                                              std::uint16_t const height) {
  std::vector store{draw::mono_bitmap::required_store_size(width, height), std::byte{0U}};
  return std::tuple(std::move(store), draw::mono_bitmap{std::span{store}, width, height});
}

std::tuple<std::vector<draw::rgba_premult>, draw::rgba_bitmap> create_bitmap32_and_store(std::uint16_t width,
                                                                                         std::uint16_t height) {
  std::vector store{draw::rgba_bitmap::required_store_size(width, height), draw::rgba_premult{}};
  return std::tuple(std::move(store), draw::rgba_bitmap{std::span{store}, width, height});
}

std::tuple<std::vector<std::uint8_t>, draw::gray_bitmap> create_gray_bitmap_and_store(std::uint16_t const width,
                                                                                      std::uint16_t const height) {
  std::vector store(draw::gray_bitmap::required_store_size(width, height), std::uint8_t{0});
  return std::tuple(std::move(store), draw::gray_bitmap{std::span{store}, width, height});
}

std::tuple<std::vector<draw::rgb565>, draw::rgb565_bitmap> create_rgb565_bitmap_and_store(std::uint16_t const width,
                                                                                        std::uint16_t const height) {
  std::vector store(draw::rgb565_bitmap::required_store_size(width, height), draw::rgb565{});
  return std::tuple(std::move(store), draw::rgb565_bitmap{std::span{store}, width, height});
}
