#include "rcp_display.hpp"

#include <gtest/gtest.h>

namespace nwk::rcp {
  namespace {
    constexpr int kVhfLeft = 1 << 0;
    constexpr int kVhfCenter = 1 << 1;
    constexpr int kVhfRight = 1 << 2;
    constexpr int kHfLeft = 1 << 3;
    constexpr int kHfRight = 1 << 5;
    constexpr int kOffsideTuning = 1 << 6;
    constexpr int kFail = 1 << 7;
    constexpr int kInop = 1 << 8;
    constexpr int kPanelOn = 1 << 9;
    constexpr int kBlankLcd = 1 << 12;
    constexpr int kLampTest = 1 << 13;
    constexpr auto kBlankDisplay = 0xAA'AAAAU;
    constexpr auto kFailDisplay = 0xBB'BBBBU;
    constexpr auto kTestDisplay = 0x0388'8888U;

    TEST(RcpFrequency, DecodesVhfMegahertzAsKilohertz) {
      EXPECT_EQ(decodeFrequency("118.000"), 118'000);
      EXPECT_EQ(decodeFrequency("123.450"), 123'450);
      EXPECT_EQ(decodeFrequency("136.975"), 136'975);
    }

    TEST(RcpFrequency, DecodesHfWithAThreeDigitFractionAndTrailingSpace) {
      EXPECT_EQ(decodeFrequency("02.850 "), 2'850);
      EXPECT_EQ(decodeFrequency("18.700 "), 18'700);
      EXPECT_EQ(decodeFrequency("30.000 "), 30'000);
    }

    TEST(RcpFrequency, TreatsNonFrequencyDisplayFieldsAsZero) {
      EXPECT_EQ(decodeFrequency("       "), 0);
      EXPECT_EQ(decodeFrequency("SEN 85 "), 0);
      EXPECT_EQ(decodeFrequency("FAIL   "), 0);
      EXPECT_EQ(decodeFrequency("INOP   "), 0);
    }

    TEST(RcpDisplay, UsesSixBcdDigitsAndBit24ForEachVhfContact) {
      EXPECT_EQ(formatFrequency(decodeFrequency("118.000"), kVhfLeft, true), 0x0111'8000U);
      EXPECT_EQ(formatFrequency(decodeFrequency("123.450"), kVhfCenter, true), 0x0112'3450U);
      EXPECT_EQ(formatFrequency(decodeFrequency("136.975"), kVhfRight, true), 0x0113'6975U);
    }

    TEST(RcpDisplay, BlanksLeadingHfDigitsAndUsesBit25ForBothHfContacts) {
      EXPECT_EQ(formatFrequency(decodeFrequency("02.850 "), kHfLeft, true), 0x02AA'2850U);
      EXPECT_EQ(formatFrequency(decodeFrequency("18.700 "), kHfRight, true), 0x02A1'8700U);
    }

    TEST(RcpDisplay, LeavesTheDisplayBlankWithoutAFrequencyOrBandContact) {
      EXPECT_EQ(formatFrequency(0, kVhfLeft, true), kBlankDisplay);
      EXPECT_EQ(formatFrequency(0, kHfRight, true), kBlankDisplay);
      EXPECT_EQ(formatFrequency(123'450, 0, true), kBlankDisplay);
      EXPECT_EQ(formatFrequency(123'450, kOffsideTuning | kPanelOn | (1 << 4), true), kBlankDisplay);
    }

    TEST(RcpDisplay, PowerLossAndBlankingOverrideLampTestAndFaults) {
      const auto status = kVhfLeft | kLampTest | kFail | kInop;
      EXPECT_EQ(formatFrequency(123'450, status, false), kBlankDisplay);
      EXPECT_EQ(formatFrequency(123'450, status | kBlankLcd, true), kBlankDisplay);
    }

    TEST(RcpDisplay, LampTestOverridesFailAndInop) {
      EXPECT_EQ(formatFrequency(0, kLampTest, true), kTestDisplay);
      EXPECT_EQ(formatFrequency(123'450, kLampTest | kFail | kInop | kVhfLeft, true), kTestDisplay);
    }

    TEST(RcpDisplay, FailAndInopOverrideTheFrequency) {
      EXPECT_EQ(formatFrequency(123'450, kFail | kVhfLeft, true), kFailDisplay);
      EXPECT_EQ(formatFrequency(18'700, kInop | kHfRight, true), kFailDisplay);
      EXPECT_EQ(formatFrequency(0, kFail | kInop, true), kFailDisplay);
    }

    TEST(RcpDisplay, PrefersVhfWhenBothBandsHaveActiveContacts) {
      EXPECT_EQ(formatFrequency(123'450, kVhfRight | kHfLeft | kOffsideTuning, true), 0x0112'3450U);
    }
  }
}
