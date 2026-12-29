/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <cstdint>
#include <iterator>
#include <type_traits>

namespace gmr::yoga {

/**
 * Count of ordinals in a Yoga enum which is sequential
 */
template <typename EnumT>
constexpr int32_t ordinalCount();

/**
 * Count of bits needed to represent every ordinal
 */
template <typename EnumT>
constexpr int32_t bitCount() {
  int32_t bits = 0;
  for (int32_t v = ordinalCount<EnumT>() - 1; v > 0; v >>= 1) {
    ++bits;
  }
  return bits;
}

/**
 * Polyfill of C++ 23 to_underlying()
 * https://en.cppreference.com/w/cpp/utility/to_underlying
 */
template <
    typename EnumT,
    typename = std::enable_if_t<std::is_enum_v<EnumT>>>
constexpr auto to_underlying(EnumT e) noexcept {
  return static_cast<std::underlying_type_t<decltype(e)>>(e);
}

/**
 * Convenience function to iterate through every value in a Yoga enum as part of
 * a range-based for loop.
 */
template <typename EnumT>
auto ordinals() {
  struct Iterator {
    EnumT e{};

    EnumT operator*() const {
      return e;
    }

    Iterator& operator++() {
      e = static_cast<EnumT>(to_underlying(e) + 1);
      return *this;
    }

    bool operator==(const Iterator& other) const {
      return e == other.e;
    }
    bool operator!=(const Iterator& other) const {
      return e != other.e;
    }
  };

  struct Range {
    Iterator begin() const {
      return Iterator{};
    }
    Iterator end() const {
      return Iterator{static_cast<EnumT>(ordinalCount<EnumT>())};
    }
  };

  return Range{};
}

} // namespace gmr::yoga
