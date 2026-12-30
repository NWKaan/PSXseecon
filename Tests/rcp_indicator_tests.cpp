#include "rcp_display.hpp"

#include <gtest/gtest.h>

namespace nwk::rcp {
  namespace {
    constexpr int kVhfLeftContact = 1 << 0;
    constexpr int kVhfCenterContact = 1 << 1;
    constexpr int kVhfRightContact = 1 << 2;
    constexpr int kHfLeftContact = 1 << 3;
    constexpr int kUnusedContact = 1 << 4;
    constexpr int kHfRightContact = 1 << 5;
    constexpr int kOtlContact = 1 << 6;
    constexpr int kPanelOn = 1 << 9;
    constexpr int kLampTest = 1 << 13;
    constexpr int kVhfLeftLamp = 1 << 14;
    constexpr int kVhfCenterLamp = 1 << 15;
    constexpr int kVhfRightLamp = 1 << 16;
    constexpr int kHfLeftLamp = 1 << 17;
    constexpr int kHfRightLamp = 1 << 18;
    constexpr int kOtlLamp = 1 << 19;
    constexpr int kAmLamp = 1 << 20;
    constexpr int kTestLamps = kVhfLeftLamp | kVhfCenterLamp | kVhfRightLamp | kHfLeftLamp | kHfRightLamp | kOtlLamp;

    TEST(RcpIndicators, MapsVhfAndHfContactsToDistinctSioCLamps) {
      EXPECT_EQ(formatIndicators(kVhfLeftContact, true, {}), kVhfLeftContact | kVhfLeftLamp);
      EXPECT_EQ(formatIndicators(kVhfCenterContact, true, {}), kVhfCenterContact | kVhfCenterLamp);
      EXPECT_EQ(formatIndicators(kVhfRightContact, true, {}), kVhfRightContact | kVhfRightLamp);
      EXPECT_EQ(formatIndicators(kHfLeftContact, true, {}), kHfLeftContact | kHfLeftLamp);
      EXPECT_EQ(formatIndicators(kHfRightContact, true, {}), kHfRightContact | kHfRightLamp);
      EXPECT_EQ(formatIndicators(kUnusedContact, true, {}), kUnusedContact);
    }

    TEST(RcpIndicators, SetsOtlAtBit19AlongsideOtherActiveLamps) {
      EXPECT_EQ(formatIndicators(kOtlContact, true, {}), kOtlContact | kOtlLamp);
      const auto status = kOtlContact | kHfRightContact;
      EXPECT_EQ(formatIndicators(status, true, { .right = true }), status | kOtlLamp | kHfRightLamp | kAmLamp);
    }

    TEST(RcpIndicators, SetsAmAtBit20ForEitherMatchingHfContact) {
      EXPECT_EQ(formatIndicators(kHfLeftContact, true, { .left = true }), kHfLeftContact | kHfLeftLamp | kAmLamp);
      EXPECT_EQ(formatIndicators(kHfRightContact, true, { .right = true }), kHfRightContact | kHfRightLamp | kAmLamp);
      const auto status = kHfLeftContact | kHfRightContact;
      EXPECT_EQ(formatIndicators(status, true, { .left = true, .right = true }), status | kHfLeftLamp | kHfRightLamp | kAmLamp);
    }

    TEST(RcpIndicators, RequiresAmModeOnTheSideWithTheClosedHfContact) {
      EXPECT_EQ(formatIndicators(kHfLeftContact, true, { .right = true }), kHfLeftContact | kHfLeftLamp);
      EXPECT_EQ(formatIndicators(kHfRightContact, true, { .left = true }), kHfRightContact | kHfRightLamp);
      EXPECT_EQ(formatIndicators(kVhfLeftContact, true, { .left = true, .right = true }), kVhfLeftContact | kVhfLeftLamp);
    }

    TEST(RcpIndicators, KeepsOnlyReceivedStatusBitsWithoutPowerOutsideLampTest) {
      const auto status = kPanelOn | kVhfLeftContact | kHfRightContact | kOtlContact;
      EXPECT_EQ(formatIndicators(status, false, { .left = true, .right = true }), status);
    }

    TEST(RcpIndicators, LampTestForcesBits14Through19RegardlessOfPowerAndAmMode) {
      const auto status = kLampTest | kHfLeftContact;
      EXPECT_EQ(formatIndicators(status, true, { .left = true }), status | kTestLamps);
      EXPECT_EQ(formatIndicators(status, false, { .left = true }), status | kTestLamps);
      EXPECT_EQ(formatIndicators(kLampTest, true, {}), kLampTest | kTestLamps);
    }

    TEST(RcpIndicators, SettingAnAlreadySetLampBitDoesNotCarryIntoAnotherLamp) {
      const auto status = kVhfLeftLamp | kVhfLeftContact;
      EXPECT_EQ(formatIndicators(status, true, {}), status);
      const auto testStatus = kLampTest | kVhfLeftLamp | kVhfCenterLamp;
      EXPECT_EQ(formatIndicators(testStatus, true, {}), testStatus | kTestLamps);
    }
  }
}
