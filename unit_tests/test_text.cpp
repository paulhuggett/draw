//===- unit_tests/test_text.cpp ---------------------------*- mode: C++ -*-===//
//*  _            _    *
//* | |_ _____  _| |_  *
//* | __/ _ \ \/ / __| *
//* | ||  __/>  <| |_  *
//*  \__\___/_/\_\\__| *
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
#include <gtest/gtest.h>

#include <array>
#include <string_view>

#include "draw/sans16.hpp"
#include "draw/sans32.hpp"
#include "draw/text.hpp"
#include "draw/types.hpp"

using namespace std::string_view_literals;

TEST(Text, ScanString) {
  EXPECT_EQ(draw::string_width(draw::sans32, u8"ab"sv), draw::coordinate{26});
}

TEST(Text, IncompleteCodePointAtEndIsReplaced) {
  // The string ends part-way through a two-byte UTF-8 sequence. The incomplete sequence is treated as U+FFFD
  // REPLACEMENT CHARACTER.
  static constexpr std::array truncated{char8_t{u8'a'}, char8_t{0xC3}};
  EXPECT_EQ(draw::string_width(draw::sans16, std::u8string_view{truncated.data(), truncated.size()}),
            draw::string_width(draw::sans16, u8"a\uFFFD"sv));
}
