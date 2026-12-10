//===- unit_tests/test_iumap.cpp ------------------------------------------===//
//*  _                              *
//* (_)_   _ _ __ ___   __ _ _ __   *
//* | | | | | '_ ` _ \ / _` | '_ \  *
//* | | |_| | | | | | | (_| | |_) | *
//* |_|\__,_|_| |_| |_|\__,_| .__/  *
//*                         |_|     *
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

// DUT
#include "draw/iumap.hpp"

// Standard library
#include <cstddef>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// Google Test/Mock/Fuzz
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#if defined(DRAW_FUZZ_TESTS) && DRAW_FUZZ_TESTS
#include <fuzztest/fuzztest.h>
#endif

using namespace std::string_literals;

namespace {

TEST(IUMap, Empty) {
  draw::iumap<int, std::string, 8> const h;
  EXPECT_EQ(h.size(), 0U);
  EXPECT_EQ(h.max_size(), 8U);
  EXPECT_EQ(h.capacity(), 8U);
  EXPECT_EQ(h.begin(), h.end());
  EXPECT_EQ(h.cbegin(), h.cend());
  EXPECT_TRUE(h.empty());
}

TEST(IUMap, CtorInitializerList) {
  using map_type = draw::iumap<int, std::string, 8>;
  using value_type = map_type::value_type;
  map_type const h{
      {1, "one"},
      {2, "two"},
      {3, "three"},
  };
  ASSERT_EQ(h.size(), 3U);

  ASSERT_NE(h.find(1), h.end());
  EXPECT_EQ(*h.find(1), (value_type{1, "one"}));

  ASSERT_NE(h.find(2), h.end());
  EXPECT_EQ(*h.find(2), (value_type{2, "two"}));

  ASSERT_NE(h.find(3), h.end());
  EXPECT_EQ(*h.find(3), (value_type{3, "three"}));
}

TEST(IUMap, Insert) {
  draw::iumap<int, std::string, 8> h;
  using value_type = decltype(h)::value_type;

  auto [pos1, did_insert1] = h.insert(std::make_pair(1, "one"s));
  ASSERT_TRUE(did_insert1);
  EXPECT_FALSE(h.empty());
  EXPECT_EQ(h.size(), 1U);
  EXPECT_EQ(*pos1, (value_type{1, "one"s}));

  auto [pos2, did_insert2] = h.insert(std::make_pair(2, "two"s));
  ASSERT_TRUE(did_insert2);
  EXPECT_FALSE(h.empty());
  EXPECT_EQ(h.size(), 2U);
  EXPECT_EQ(*pos2, (value_type{2, "two"s}));

  auto [pos3, did_insert3] = h.insert(std::make_pair(3, "three"s));
  ASSERT_TRUE(did_insert3);
  EXPECT_FALSE(h.empty());
  EXPECT_EQ(h.size(), 3U);
  EXPECT_EQ(*pos3, (value_type{3, "three"s}));
}

TEST(IUMap, InsertIntoAFullMap) {
  draw::iumap<int, std::string, 2> h;
  h.insert(std::make_pair(1, "one"s));
  h.insert(std::make_pair(2, "two"s));
  auto [pos, did_insert] = h.insert(std::make_pair(3, "three"s));
  ASSERT_FALSE(did_insert);
  EXPECT_EQ(pos, h.end());
}

TEST(IUMap, InsertOrAssign) {
  draw::iumap<int, std::string, 8> h;
  using value_type = decltype(h)::value_type;

  auto [pos1, did_insert1] = h.insert_or_assign(10, "ten"s);
  ASSERT_TRUE(did_insert1);
  EXPECT_EQ(h.size(), 1U);
  EXPECT_EQ(*pos1, (value_type{10, "ten"s}));

  auto [pos2, did_insert2] = h.insert_or_assign(10, "ten ten"s);
  EXPECT_FALSE(did_insert2);
  EXPECT_EQ(h.size(), 1U);
  EXPECT_EQ(*pos2, (value_type{10, "ten ten"s}));
}

TEST(IUMap, InsertOrAssignIntoAFullMap) {
  draw::iumap<int, std::string, 2> h;
  h.insert(std::make_pair(1, "one"s));
  h.insert(std::make_pair(2, "two"s));
  auto [pos, did_insert] = h.insert_or_assign(3, "three"s);
  ASSERT_FALSE(did_insert);
  EXPECT_EQ(pos, h.end());
}

TEST(IUMap, TryEmplace) {
  draw::iumap<int, std::string, 8> h;
  using value_type = decltype(h)::value_type;
  {
    auto const& [pos1, did_insert1] = h.try_emplace(1, "one"s);
    ASSERT_TRUE(did_insert1);
    EXPECT_FALSE(h.empty());
    EXPECT_EQ(h.size(), 1U);
    EXPECT_EQ(*pos1, (value_type{1, "one"s}));
  }
  {
    auto const& [pos2, did_insert2] = h.try_emplace(2, "two"s);
    ASSERT_TRUE(did_insert2);
    EXPECT_FALSE(h.empty());
    EXPECT_EQ(h.size(), 2U);
    EXPECT_EQ(*pos2, (value_type{2, "two"s}));
  }
  {
    auto const& [pos3, did_insert3] = h.try_emplace(3, "three"s);
    ASSERT_TRUE(did_insert3);
    EXPECT_FALSE(h.empty());
    EXPECT_EQ(h.size(), 3U);
    EXPECT_EQ(*pos3, (value_type{3, "three"s}));
  }
  {
    auto const& [pos1b, did_insert1b] = h.try_emplace(1, "one second"s);
    ASSERT_FALSE(did_insert1b);
    EXPECT_FALSE(h.empty());
    EXPECT_EQ(h.size(), 3U);
    EXPECT_EQ(*pos1b, (value_type{1, "one"s}));
  }
}

TEST(IUMap, Erase) {
  draw::iumap<int, std::string, 8> h;
  auto [pos1, did_insert1] = h.insert(std::make_pair(10, "ten"s));
  h.erase(pos1);
  EXPECT_EQ(h.size(), 0U);
  EXPECT_TRUE(h.empty());
}

TEST(IUMap, TryEmplaceAtTombstone) {
  draw::iumap<int, std::string, 4> h{
      {1, "one"s},
      {2, "two"s},
  };
  using value_type = decltype(h)::value_type;
  EXPECT_EQ(h.size(), 2U);
  h.erase(1);

  auto const [pos1, did_insert1] = h.try_emplace(1, "ichi");
  ASSERT_TRUE(did_insert1);
  EXPECT_EQ(*pos1, (value_type{1, "ichi"s}));
  EXPECT_EQ(h.size(), 2U);
}

TEST(IUMap, FindFound) {
  draw::iumap<int, std::string, 8> h;
  h.insert(std::make_pair(10, "ten"s));
  auto const pos = h.find(10);
  ASSERT_NE(pos, h.end());
  EXPECT_EQ(pos->first, 10);
  EXPECT_EQ(pos->second, "ten"s);
}

TEST(IUMap, FindNotFound) {
  draw::iumap<int, std::string, 8> h;
  h.insert(std::make_pair(10, "ten"s));
  auto const pos = h.find(11);
  EXPECT_EQ(pos, h.end());
}

TEST(IUMapConstexpr, FindNotFound) {
  static constexpr draw::iumap<int, int, 4> h{{42, 420}};
  constexpr auto pos = h.find(43);
  EXPECT_EQ(pos, h.end());
}

TEST(IUMap, CopyAssign) {
  draw::iumap<int, std::string, 4> a;
  a.insert(std::make_pair(1, "one"));
  auto pa2 = a.insert(std::make_pair(2, "two")).first;
  a.insert(std::make_pair(3, "three"));
  a.erase(pa2);  // an erase so that the container holds a tombstone record

  auto const four = std::pair<int const, std::string>{4, "four"s};
  auto const six = std::pair<int const, std::string>{6, "six"s};
  auto const seven = std::pair<int const, std::string>{7, "seven"s};

  draw::iumap<int, std::string, 4> b;
  b.insert(four);
  auto pb5 = b.insert(std::make_pair(5, "five")).first;
  b.insert(six);
  b.erase(pb5);  // an erase so that the container holds a tombstone record
  b.insert(seven);

  a = b;
  EXPECT_EQ(a.size(), 3);
  EXPECT_EQ(a.find(1), a.end());
  EXPECT_EQ(a.find(2), a.end());
  EXPECT_EQ(a.find(3), a.end());

  ASSERT_NE(a.find(4), a.end());
  EXPECT_EQ(*a.find(4), four);

  EXPECT_EQ(a.find(5), a.end());

  ASSERT_NE(a.find(6), a.end());
  EXPECT_EQ(*a.find(6), six);
  ASSERT_NE(a.find(7), a.end());
  EXPECT_EQ(*a.find(7), seven);
}

TEST(IUMapConstexpr, CopyCtor) {
  constexpr draw::iumap<int, int, 4> a{{1, 10}, {2, 20}, {3, 30}};
  constexpr draw::iumap<int, int, 4> b = a;
  EXPECT_EQ(b.size(), 3);
}

TEST(IUMap, MoveAssign) {
  draw::iumap<int, std::string, 4> a;
  a.insert(std::make_pair(1, "one"));
  auto pa2 = a.insert(std::make_pair(2, "two")).first;
  a.insert(std::make_pair(3, "three"));
  a.erase(pa2);  // an erase so that the container holds a tombstone record

  auto const four = std::pair<int const, std::string>{4, "four"s};
  auto const six = std::pair<int const, std::string>{6, "six"s};
  auto const seven = std::pair<int const, std::string>{7, "seven"s};

  draw::iumap<int, std::string, 4> b;
  b.insert(four);
  auto pb5 = b.insert(std::make_pair(5, "five")).first;
  b.insert(six);
  b.erase(pb5);  // an erase so that the container holds a tombstone record
  b.insert(seven);

  a = std::move(b);
  EXPECT_EQ(a.size(), 3);
  EXPECT_EQ(a.find(1), a.end());
  EXPECT_EQ(a.find(2), a.end());
  EXPECT_EQ(a.find(3), a.end());

  ASSERT_NE(a.find(4), a.end());
  EXPECT_EQ(*a.find(4), four);

  EXPECT_EQ(a.find(5), a.end());

  ASSERT_NE(a.find(6), a.end());
  EXPECT_EQ(*a.find(6), six);
  ASSERT_NE(a.find(7), a.end());
  EXPECT_EQ(*a.find(7), seven);
}

TEST(IUMap, CopyCtor) {
  auto const one = std::pair<int const, std::string>{1, "one"s};
  auto const three = std::pair<int const, std::string>{3, "three"s};

  draw::iumap<int, std::string, 4> a;
  a.insert(one);
  auto pa2 = a.insert(std::make_pair(2, "two")).first;
  a.insert(three);
  a.erase(pa2);  // an erase so that the container holds a tombstone record

  draw::iumap<int, std::string, 4> b(a);
  EXPECT_EQ(b.size(), 2U);
  ASSERT_NE(b.find(1), b.end());
  EXPECT_EQ(*a.find(1), one);
  ASSERT_EQ(a.find(2), a.end());
  ASSERT_NE(a.find(3), a.end());
  EXPECT_EQ(*a.find(3), three);
}

TEST(IUMap, MoveCtor) {
  auto const one = std::pair<int const, std::string>{1, "one"s};
  auto const three = std::pair<int const, std::string>{3, "three"s};

  draw::iumap<int, std::string, 4> a;
  a.insert(one);
  auto pa2 = a.insert(std::make_pair(2, "two")).first;
  a.insert(three);
  a.erase(pa2);  // an erase so that the container holds a tombstone record

  draw::iumap<int, std::string, 4> const b{std::move(a)};
  EXPECT_EQ(b.size(), 2U);
  ASSERT_NE(b.find(1), b.end());
  EXPECT_EQ(*b.find(1), one);
  ASSERT_EQ(b.find(2), b.end());
  ASSERT_NE(b.find(3), b.end());
  EXPECT_EQ(*b.find(3), three);
}

TEST(IUMap, IteratorBackwards) {
  auto const hasher = [](int v) constexpr { return static_cast<std::size_t>(v); };
  using map_type = draw::iumap<int, int, 4U, decltype(hasher)>;
  using value_type = map_type::value_type;
  map_type h{{
                 value_type{1, 2},
                 value_type{2, 4},
                 value_type{3, 6},
             },
             hasher};
  auto const new_size = h.erase(2);
  EXPECT_EQ(new_size, 2);

  auto pos = h.end();
  ASSERT_NE(pos, h.begin());
  --pos;
  ASSERT_NE(pos, h.begin());
  EXPECT_EQ(*pos, (value_type{3, 6}));
  --pos;
  ASSERT_EQ(pos, h.begin());
  EXPECT_EQ(*pos, (value_type{1, 2}));
}

class move_only {
public:
  constexpr explicit move_only(int a) noexcept : a_{a} {}
  constexpr move_only(move_only const&) = delete;
  constexpr move_only(move_only&&) noexcept = default;

  constexpr move_only& operator=(move_only const&) = delete;
  constexpr move_only& operator=(move_only&&) noexcept = delete;

  constexpr bool operator==(move_only const&) const noexcept = default;

private:
  int a_;
};
TEST(IUMap, MoveOnlyCtor) {
  draw::iumap<int, move_only, 4> a;
  a.try_emplace(3, 43);
  auto const pa5 = a.try_emplace(5, 47).first;
  a.try_emplace(7, 53);
  a.erase(pa5);  // an erase so that the container holds a tombstone record

  draw::iumap<int, move_only, 4> const b{std::move(a)};
  EXPECT_EQ(b.size(), 2U);
  ASSERT_NE(b.find(3), b.end());
  EXPECT_EQ(*b.find(3), (decltype(b)::value_type{3, move_only{43}}));
  ASSERT_EQ(b.find(5), b.end());
  ASSERT_NE(b.find(7), b.end());
  EXPECT_EQ(*b.find(7), (decltype(b)::value_type{7, move_only{53}}));
}
TEST(IUMap, MoveOnlyAssign) {
  draw::iumap<int, move_only, 4> a;
  draw::iumap<int, move_only, 4> b;

  a.try_emplace(3, 43);
  auto const pa5 = a.try_emplace(5, 47).first;
  a.try_emplace(7, 53);
  a.erase(pa5);  // an erase so that the container holds a tombstone record

  b.try_emplace(11, 59);

  b = std::move(a);
  EXPECT_EQ(b.size(), 2U);
  ASSERT_NE(b.find(3), b.end());
  EXPECT_EQ(*b.find(3), (decltype(b)::value_type{3, move_only{43}}));
  ASSERT_EQ(b.find(5), b.end());
  ASSERT_NE(b.find(7), b.end());
  EXPECT_EQ(*b.find(7), (decltype(b)::value_type{7, move_only{53}}));
}

TEST(IUMap, IteratorAdd) {
  draw::iumap<int, int, 4> a;
  a.try_emplace(1, 1);
  a.try_emplace(2, 2);
  a.try_emplace(3, 3);
  auto pos = a.begin();
  pos++;
  pos += 1;
  pos += -2;
  pos = pos + 2;
  pos = pos - 2;
  EXPECT_EQ(pos, a.begin());
}

TEST(IUMap, IteratorSubtract) {
  draw::iumap<int, int, 4> a;
  a.try_emplace(1, 1);
  a.try_emplace(2, 2);
  a.try_emplace(3, 3);
  auto pos = a.end();
  pos--;
  pos -= 1;
  pos -= -2;
  pos = pos - 2;
  pos = pos + 2;
  EXPECT_EQ(pos, a.end());
}

void Thrash(std::vector<int> const& in, std::vector<int> const& del) {
  draw::iumap<int, int, 16> a;
  std::unordered_map<int, int> b;

  for (int const a1 : in) {
    if (a.size() >= a.max_size()) {
      break;
    }
    auto const value = std::make_pair(a1, a1);
    a.insert(value);
    b.insert(value);
  }
  for (int const d1 : del) {
    if (auto const apos = a.find(d1); apos != a.end()) {
      a.erase(apos);
    }
    if (auto const bpos = b.find(d1); bpos != b.end()) {
      b.erase(bpos);
    }
  }
  EXPECT_THAT(a, testing::UnorderedElementsAreArray(b));
}

#if defined(DRAW_FUZZ_TESTS) && DRAW_FUZZ_TESTS
FUZZ_TEST(IUMap, Thrash);
#endif
TEST(IUMap, ThrashNone) {
  Thrash(std::vector<int>{}, std::vector<int>{});
}
TEST(IUMap, ThrashOne) {
  Thrash(std::vector<int>{1}, std::vector<int>{1});
  Thrash(std::vector<int>{1}, std::vector<int>{});
  Thrash(std::vector<int>{}, std::vector<int>{1});
}

TEST(IUMapConstexpr, Empty) {
  constexpr draw::iumap<int, int, 8> h{};
  EXPECT_EQ(h.size(), 0U);
  EXPECT_EQ(h.max_size(), 8U);
  EXPECT_EQ(h.capacity(), 8U);
  EXPECT_EQ(h.begin(), h.end());
  EXPECT_EQ(h.cbegin(), h.cend());
  EXPECT_TRUE(h.empty());
}
TEST(IUMapConstexpr, CtorInitializerList) {
  constexpr draw::iumap<int, int, 8> h{{1, 10}, {2, 20}, {3, 30}};
  using value_type = decltype(h)::value_type;
  EXPECT_EQ(h.size(), 3U);
  EXPECT_FALSE(h.empty());

  ASSERT_NE(h.find(1), h.end());
  EXPECT_EQ(*h.find(1), (value_type{1, 10}));

  ASSERT_NE(h.find(2), h.end());
  EXPECT_EQ(*h.find(2), (value_type{2, 20}));

  ASSERT_NE(h.find(3), h.end());
  EXPECT_EQ(*h.find(3), (value_type{3, 30}));
}
TEST(IUMapConstexpr, ForEach) {
  constexpr draw::iumap<int, int, 8> h{{1, 10}, {2, 20}, {3, 30}};
  using value_type = decltype(h)::value_type;
  std::vector<value_type> contents;
  for (auto kvp : h) {
    contents.push_back(kvp);
  }
  EXPECT_THAT(contents, testing::UnorderedElementsAre(value_type{1, 10}, value_type{2, 20}, value_type{3, 30}));
}
TEST(IUMapConstexpr, FindFound) {
  static constexpr draw::iumap<int, int, 4> h{{42, 420}};
  constexpr auto pos = h.find(42);
  ASSERT_NE(pos, h.end());
  EXPECT_EQ(pos->first, 42);
  EXPECT_EQ(pos->second, 420);
}

}  // end anonymous namespace
