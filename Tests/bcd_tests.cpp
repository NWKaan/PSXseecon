#include <cstdint>
#include <limits>
#include <stdexcept>

#include "BCDfies.hpp"
#include <gtest/gtest.h>

namespace nwk {
  namespace {
    constexpr auto kMaxUnsigned = (std::numeric_limits<std::uint32_t>::max)();
    constexpr auto kMaxSigned = (std::numeric_limits<std::int32_t>::max)();

    TEST(UnsignedBcd, TwoDigits) {
      EXPECT_EQ(gf_ui2BCD2(0), 0x00U);
      EXPECT_EQ(gf_ui2BCD2(9), 0x09U);
      EXPECT_EQ(gf_ui2BCD2(10), 0x10U);
      EXPECT_EQ(gf_ui2BCD2(99), 0x99U);
      EXPECT_EQ(gf_ui2BCD2(100), 0x00U);
      EXPECT_EQ(gf_ui2BCD2(101), 0x01U);
      EXPECT_EQ(gf_ui2BCD2(kMaxUnsigned), 0x95U);
    }

    TEST(UnsignedBcd, ThreeDigits) {
      EXPECT_EQ(gf_ui2BCD3(0), 0x000U);
      EXPECT_EQ(gf_ui2BCD3(99), 0x099U);
      EXPECT_EQ(gf_ui2BCD3(100), 0x100U);
      EXPECT_EQ(gf_ui2BCD3(909), 0x909U);
      EXPECT_EQ(gf_ui2BCD3(999), 0x999U);
      EXPECT_EQ(gf_ui2BCD3(1'000), 0x000U);
      EXPECT_EQ(gf_ui2BCD3(1'001), 0x001U);
      EXPECT_EQ(gf_ui2BCD3(kMaxUnsigned), 0x295U);
    }

    TEST(UnsignedBcd, FourDigits) {
      EXPECT_EQ(gf_ui2BCD4(0), 0x0000U);
      EXPECT_EQ(gf_ui2BCD4(999), 0x0999U);
      EXPECT_EQ(gf_ui2BCD4(1'000), 0x1000U);
      EXPECT_EQ(gf_ui2BCD4(9'009), 0x9009U);
      EXPECT_EQ(gf_ui2BCD4(9'999), 0x9999U);
      EXPECT_EQ(gf_ui2BCD4(10'000), 0x0000U);
      EXPECT_EQ(gf_ui2BCD4(10'001), 0x0001U);
      EXPECT_EQ(gf_ui2BCD4(kMaxUnsigned), 0x7295U);
    }

    TEST(UnsignedBcd, FiveDigits) {
      EXPECT_EQ(gf_ui2BCD5(0), 0x0'0000U);
      EXPECT_EQ(gf_ui2BCD5(9'999), 0x0'9999U);
      EXPECT_EQ(gf_ui2BCD5(10'000), 0x1'0000U);
      EXPECT_EQ(gf_ui2BCD5(90'009), 0x9'0009U);
      EXPECT_EQ(gf_ui2BCD5(99'999), 0x9'9999U);
      EXPECT_EQ(gf_ui2BCD5(100'000), 0x0'0000U);
      EXPECT_EQ(gf_ui2BCD5(100'001), 0x0'0001U);
      EXPECT_EQ(gf_ui2BCD5(kMaxUnsigned), 0x6'7295U);
    }

    TEST(UnsignedBcd, SixDigits) {
      EXPECT_EQ(gf_ui2BCD6(0), 0x00'0000U);
      EXPECT_EQ(gf_ui2BCD6(99'999), 0x09'9999U);
      EXPECT_EQ(gf_ui2BCD6(100'000), 0x10'0000U);
      EXPECT_EQ(gf_ui2BCD6(900'009), 0x90'0009U);
      EXPECT_EQ(gf_ui2BCD6(999'999), 0x99'9999U);
      EXPECT_EQ(gf_ui2BCD6(1'000'000), 0x00'0000U);
      EXPECT_EQ(gf_ui2BCD6(1'000'001), 0x00'0001U);
      EXPECT_EQ(gf_ui2BCD6(kMaxUnsigned), 0x96'7295U);
    }

    TEST(BlankedBcdDisplay, ThreeDigits) {
      EXPECT_EQ(gf_ui2BCD3b(0), 0xAA0U);
      EXPECT_EQ(gf_ui2BCD3b(9), 0xAA9U);
      EXPECT_EQ(gf_ui2BCD3b(10), 0xA10U);
      EXPECT_EQ(gf_ui2BCD3b(99), 0xA99U);
      EXPECT_EQ(gf_ui2BCD3b(100), 0x100U);
      EXPECT_EQ(gf_ui2BCD3b(909), 0x909U);
      EXPECT_EQ(gf_ui2BCD3b(999), 0x999U);
      EXPECT_EQ(gf_ui2BCD3b(1'000), 0xAA0U);
      EXPECT_EQ(gf_ui2BCD3b(1'001), 0xAA1U);
      EXPECT_EQ(gf_ui2BCD3b(kMaxUnsigned), 0x295U);
    }

    TEST(BlankedBcdDisplay, FourDigits) {
      EXPECT_EQ(gf_ui2BCD4b(0), 0xAAA0U);
      EXPECT_EQ(gf_ui2BCD4b(9), 0xAAA9U);
      EXPECT_EQ(gf_ui2BCD4b(10), 0xAA10U);
      EXPECT_EQ(gf_ui2BCD4b(99), 0xAA99U);
      EXPECT_EQ(gf_ui2BCD4b(100), 0xA100U);
      EXPECT_EQ(gf_ui2BCD4b(999), 0xA999U);
      EXPECT_EQ(gf_ui2BCD4b(1'000), 0x1000U);
      EXPECT_EQ(gf_ui2BCD4b(9'009), 0x9009U);
      EXPECT_EQ(gf_ui2BCD4b(9'999), 0x9999U);
      EXPECT_EQ(gf_ui2BCD4b(10'000), 0xAAA0U);
      EXPECT_EQ(gf_ui2BCD4b(10'001), 0xAAA1U);
      EXPECT_EQ(gf_ui2BCD4b(kMaxUnsigned), 0x7295U);
    }

    TEST(BlankedBcdDisplay, FiveDigits) {
      EXPECT_EQ(gf_ui2BCD5b(0), 0xA'AAA0U);
      EXPECT_EQ(gf_ui2BCD5b(9), 0xA'AAA9U);
      EXPECT_EQ(gf_ui2BCD5b(10), 0xA'AA10U);
      EXPECT_EQ(gf_ui2BCD5b(99), 0xA'AA99U);
      EXPECT_EQ(gf_ui2BCD5b(100), 0xA'A100U);
      EXPECT_EQ(gf_ui2BCD5b(999), 0xA'A999U);
      EXPECT_EQ(gf_ui2BCD5b(1'000), 0xA'1000U);
      EXPECT_EQ(gf_ui2BCD5b(9'999), 0xA'9999U);
      EXPECT_EQ(gf_ui2BCD5b(10'000), 0x1'0000U);
      EXPECT_EQ(gf_ui2BCD5b(90'009), 0x9'0009U);
      EXPECT_EQ(gf_ui2BCD5b(99'999), 0x9'9999U);
      EXPECT_EQ(gf_ui2BCD5b(100'000), 0xA'AAA0U);
      EXPECT_EQ(gf_ui2BCD5b(100'001), 0xA'AAA1U);
      EXPECT_EQ(gf_ui2BCD5b(kMaxUnsigned), 0x6'7295U);
    }

    TEST(BlankedBcdDisplay, SixDigits) {
      EXPECT_EQ(gf_ui2BCD6b(0), 0xAA'AAA0U);
      EXPECT_EQ(gf_ui2BCD6b(9), 0xAA'AAA9U);
      EXPECT_EQ(gf_ui2BCD6b(10), 0xAA'AA10U);
      EXPECT_EQ(gf_ui2BCD6b(99), 0xAA'AA99U);
      EXPECT_EQ(gf_ui2BCD6b(100), 0xAA'A100U);
      EXPECT_EQ(gf_ui2BCD6b(999), 0xAA'A999U);
      EXPECT_EQ(gf_ui2BCD6b(1'000), 0xAA'1000U);
      EXPECT_EQ(gf_ui2BCD6b(9'999), 0xAA'9999U);
      EXPECT_EQ(gf_ui2BCD6b(10'000), 0xA1'0000U);
      EXPECT_EQ(gf_ui2BCD6b(99'999), 0xA9'9999U);
      EXPECT_EQ(gf_ui2BCD6b(100'000), 0x10'0000U);
      EXPECT_EQ(gf_ui2BCD6b(900'009), 0x90'0009U);
      EXPECT_EQ(gf_ui2BCD6b(999'999), 0x99'9999U);
      EXPECT_EQ(gf_ui2BCD6b(1'000'000), 0xAA'AAA0U);
      EXPECT_EQ(gf_ui2BCD6b(1'000'001), 0xAA'AAA1U);
      EXPECT_EQ(gf_ui2BCD6b(kMaxUnsigned), 0x96'7295U);
    }

    TEST(SignedBcdDisplay, BlanksLeadingDigitsForNonNegativeNumbers) {
      EXPECT_EQ(gf_i2BCD3bn(0), 0xAA0U);
      EXPECT_EQ(gf_i2BCD3bn(9), 0xAA9U);
      EXPECT_EQ(gf_i2BCD3bn(10), 0xA10U);
      EXPECT_EQ(gf_i2BCD3bn(99), 0xA99U);
      EXPECT_EQ(gf_i2BCD3bn(100), 0x100U);
      EXPECT_EQ(gf_i2BCD3bn(999), 0x999U);
    }

    TEST(SignedBcdDisplay, KeepsOnlyTheThreeLowestDigitsOfLargerPositiveValues) {
      EXPECT_EQ(gf_i2BCD3bn(1'000), 0xAA0U);
      EXPECT_EQ(gf_i2BCD3bn(1'001), 0xAA1U);
      EXPECT_EQ(gf_i2BCD3bn(kMaxSigned), 0x647U);
    }

    TEST(SignedBcdDisplay, PlacesMinusSignImmediatelyBeforeTheDigits) {
      EXPECT_EQ(gf_i2BCD3bn(-1), 0xAB1U);
      EXPECT_EQ(gf_i2BCD3bn(-9), 0xAB9U);
      EXPECT_EQ(gf_i2BCD3bn(-10), 0xB10U);
      EXPECT_EQ(gf_i2BCD3bn(-80), 0xB80U);
      EXPECT_EQ(gf_i2BCD3bn(-99), 0xB99U);
    }

    TEST(SignedBcdDisplay, RejectsNegativeValuesThatNeedMoreThanThreeDisplayPositions) {
      EXPECT_THROW(gf_i2BCD3bn(-100), std::runtime_error);
      EXPECT_THROW(gf_i2BCD3bn(-999), std::runtime_error);
      EXPECT_THROW(gf_i2BCD3bn(-1'000), std::runtime_error);
      EXPECT_THROW(gf_i2BCD3bn(-1'001), std::runtime_error);
      EXPECT_THROW(gf_i2BCD3bn((std::numeric_limits<std::int32_t>::min)()), std::runtime_error);
    }
  }
}
