#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include <cstdint>

namespace nwk {

  // === BCD ===
  using bcd = uint32_t;
  inline constexpr bcd gkBcdBlankDigit{ 0xAU };
  inline constexpr bcd gkBcdMinusDigit{ 0xBU };

  constexpr auto gf_ui2BCD2(const uint32_t i) noexcept -> bcd {
    return i % 10U + ((i % 100U) / 10U) * 0x10U;
  }

  constexpr auto gf_ui2BCD3(const uint32_t i) noexcept -> bcd {
    return gf_ui2BCD2(i) + ((i % 1'000U) / 100U) * 0x100U;
  }

  constexpr auto gf_ui2BCD4(const uint32_t i) noexcept -> bcd {
    return gf_ui2BCD3(i) + ((i % 10'000U) / 1'000U) * 0x1000U;
  }

  constexpr auto gf_ui2BCD5(const uint32_t i) noexcept -> bcd {
    return gf_ui2BCD4(i) + ((i % 100'000U) / 10'000U) * 0x1'0000U;
  }

  constexpr auto gf_ui2BCD6(const uint32_t i) noexcept -> bcd {
    return gf_ui2BCD5(i) + ((i % 1'000'000U) / 100'000U) * 0x10'0000U;
  }

  constexpr auto gf_ui2BCD3b(const uint32_t i) noexcept -> bcd {
    const auto d0 = i % 10U;
    auto d1 = (i % 100U) / 10U;
    auto d2 = (i % 1'000U) / 100U;
    if (d2 == 0) {
      d2 = gkBcdBlankDigit;
      if (d1 == 0) {
        d1 = gkBcdBlankDigit;
      }
    }
    return d0 + d1 * 0x10U + d2 * 0x100U;
  }

  constexpr auto gf_ui2BCD4b(const uint32_t i) noexcept -> bcd {
    const auto d0 = i % 10U;
    auto d1 = (i % 100U) / 10U;
    auto d2 = (i % 1'000U) / 100U;
    auto d3 = (i % 10'000U) / 1'000U;
    if (d3 == 0) {
      d3 = gkBcdBlankDigit;
      if (d2 == 0) {
        d2 = gkBcdBlankDigit;
        if (d1 == 0) {
          d1 = gkBcdBlankDigit;
        }
      }
    }
    return d0 + d1 * 0x10U + d2 * 0x100U + d3 * 0x1000U;
  }

  constexpr auto gf_ui2BCD5b(const uint32_t i) noexcept -> bcd {
    const auto d0 = i % 10U;
    auto d1 = (i % 100U) / 10U;
    auto d2 = (i % 1'000U) / 100U;
    auto d3 = (i % 10'000U) / 1'000U;
    auto d4 = (i % 100'000U) / 10'000U;
    if (d4 == 0) {
      d4 = gkBcdBlankDigit;
      if (d3 == 0) {
        d3 = gkBcdBlankDigit;
        if (d2 == 0) {
          d2 = gkBcdBlankDigit;
          if (d1 == 0) {
            d1 = gkBcdBlankDigit;
          }
        }
      }
    }
    return d0 + d1 * 0x10U + d2 * 0x100U + d3 * 0x1000U + d4 * 0x1'0000U;
  }

  constexpr auto gf_ui2BCD6b(const uint32_t i) noexcept -> bcd {
    const auto d0 = i % 10U;
    auto d1 = (i % 100U) / 10U;
    auto d2 = (i % 1'000U) / 100U;
    auto d3 = (i % 10'000U) / 1'000U;
    auto d4 = (i % 100'000U) / 10'000U;
    auto d5 = (i % 1'000'000U) / 100'000U;
    if (d5 == 0) {
      d5 = gkBcdBlankDigit;
      if (d4 == 0) {
        d4 = gkBcdBlankDigit;
        if (d3 == 0) {
          d3 = gkBcdBlankDigit;
          if (d2 == 0) {
            d2 = gkBcdBlankDigit;
            if (d1 == 0) {
              d1 = gkBcdBlankDigit;
            }
          }
        }
      }
    }
    return d0 + d1 * 0x10U + d2 * 0x100U + d3 * 0x1000U + d4 * 0x1'0000U + d5 * 0x10'0000U;
  }

  // Signed version declaration
  auto gf_i2BCD3bn(const int32_t i) -> bcd;

  namespace {

    static_assert(gf_ui2BCD2(42) == 0x42, "BCD2(42) should be 0x42");
    static_assert(gf_ui2BCD3(123) == 0x123, "BCD3(123) should be 0x123");
    static_assert(gf_ui2BCD4(5678) == 0x5678, "BCD4(5678) should be 0x5678");
    static_assert(gf_ui2BCD5(12345) == 0x12345, "BCD5(12345) should be 0x12345");
    static_assert(gf_ui2BCD6(999999) == 0x99'9999U,
                  "BCD6(999999) should match manual encoding");

    // Blanked versions: leading zeros replaced by 10
    static_assert(gf_ui2BCD3b(5) == 0xAA5U, "BCD3b(5) blanks correctly");
    static_assert(gf_ui2BCD4b(42) == 0xAA42U, "BCD4b(42) blanks correctly");
    static_assert(gf_ui2BCD5b(7) == 0xA'AAA7U, "BCD5b(7) blanks correctly");
    static_assert(gf_ui2BCD6b(0) == 0xAA'AAA0U,
                  "BCD6b(0) keeps the units digit visible");

  }
 

} // namespace nwk

