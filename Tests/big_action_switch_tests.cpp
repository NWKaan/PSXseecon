#include "display_test_fixture.hpp"

namespace nwk {
  namespace {
    using test::Output;

    constexpr int32_t kPushed = 1 << 0;
    constexpr int32_t kUpperFirstBroken = 1 << 1;
    constexpr int32_t kUpperSecondBroken = 1 << 2;
    constexpr int32_t kLowerFirstBroken = 1 << 3;
    constexpr int32_t kLowerSecondBroken = 1 << 4;
    constexpr int32_t kCoveredAndWired = (1 << 5) | (1 << 6);
    constexpr int32_t kUpperContact = 1 << 7;
    constexpr int32_t kLowerContact = 1 << 8;
    constexpr int32_t kLampTest = 1 << 13;

    constexpr int32_t kUpperFirstLit = 1 << 14;
    constexpr int32_t kUpperSecondLit = 1 << 15;
    constexpr int32_t kUpperAnyLit = 1 << 16;
    constexpr int32_t kLowerFirstLit = 1 << 17;
    constexpr int32_t kLowerSecondLit = 1 << 18;
    constexpr int32_t kLowerAnyLit = 1 << 19;
    constexpr int32_t kUpperPressed = 1 << 20;
    constexpr int32_t kLowerPressed = 1 << 21;

    constexpr int32_t kUpperLamps = kUpperFirstLit | kUpperSecondLit | kUpperAnyLit;
    constexpr int32_t kLowerLamps = kLowerFirstLit | kLowerSecondLit | kLowerAnyLit;
    constexpr int32_t kAllLamps = kUpperLamps | kLowerLamps;
    constexpr int32_t kAllBroken = kUpperFirstBroken | kUpperSecondBroken | kLowerFirstBroken | kLowerSecondBroken;

    class BigActionSwitchLightsTest : public test::DisplayReceiveFixture {
    protected:
      void receiveHydEngPower(int32_t upper, int32_t lower) {
        // HYD ENG uses gT38 (Qs324 field 7) and dimRelayK6b (Qs323 field 12).
        const auto mdt = std::format("Qs323=0;0;0;0;0;0;0;0;0;0;0;{};0;0;0;0\r\n", lower);
        const auto panel = std::format("Qs324=0;0;0;0;0;0;{};0;0;0;0;0;0;0;0;0;0;0;0;0;0;0\r\n", upper);
        receive({ mdt, panel });
      }

      void receiveHydEng1(int32_t status) {
        const auto message = std::format("Qh188={}\r\n", status);
        receive({ message });
      }

      void expectHydEng1(int32_t value) {
        const std::vector<Output> expected{ { Qcode::HydEng1, value } };
        EXPECT_EQ(flushAndCheckDisplays(), expected);
      }
    };

    TEST_F(BigActionSwitchLightsTest, RequiresTheMatchingContactAndPowerForEachHalf) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::HydEng1 }));
      constexpr auto bothContacts = kCoveredAndWired | kUpperContact | kLowerContact;
      receiveHydEng1(bothContacts);
      expectHydEng1(bothContacts);

      receiveHydEngPower(1, 0);
      expectHydEng1(bothContacts | kUpperLamps);
      receiveHydEngPower(0, 1);
      expectHydEng1(bothContacts | kLowerLamps);
      receiveHydEngPower(1, 1);
      expectHydEng1(bothContacts | kAllLamps);

      receiveHydEng1(kCoveredAndWired | kUpperContact);
      expectHydEng1(kCoveredAndWired | kUpperContact | kUpperLamps);
      receiveHydEng1(kCoveredAndWired | kLowerContact);
      expectHydEng1(kCoveredAndWired | kLowerContact | kLowerLamps);
      receiveHydEng1(kCoveredAndWired);
      expectHydEng1(kCoveredAndWired);
    }

    TEST_F(BigActionSwitchLightsTest, MapsEachBrokenBulbAndTheAnyLitBitsIndependently) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::HydEng1 }));
      receiveHydEngPower(1, 1);
      constexpr auto bothContacts = kUpperContact | kLowerContact;
      constexpr std::array cases{
        std::pair{ 0, kAllLamps },
        std::pair{ kUpperFirstBroken, kUpperSecondLit | kUpperAnyLit | kLowerLamps },
        std::pair{ kUpperSecondBroken, kUpperFirstLit | kUpperAnyLit | kLowerLamps },
        std::pair{ kLowerFirstBroken, kLowerSecondLit | kLowerAnyLit | kUpperLamps },
        std::pair{ kLowerSecondBroken, kLowerFirstLit | kLowerAnyLit | kUpperLamps },
        std::pair{ kUpperFirstBroken | kUpperSecondBroken, kLowerLamps },
        std::pair{ kLowerFirstBroken | kLowerSecondBroken, kUpperLamps },
        std::pair{ kAllBroken, 0 },
      };
      for (const auto& [broken, lamps] : cases) {
        SCOPED_TRACE(broken);
        receiveHydEng1(bothContacts | broken);
        expectHydEng1(bothContacts | broken | lamps);
      }
    }

    TEST_F(BigActionSwitchLightsTest, LampTestLightsOnlyHealthyBulbsWithoutNormalPowerOrContacts) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::HydEng1 }));
      receiveHydEng1(kLampTest);
      expectHydEng1(kLampTest | kAllLamps);

      constexpr auto twoBroken = kUpperSecondBroken | kLowerFirstBroken;
      constexpr auto testStatus = kLampTest | twoBroken;
      receiveHydEng1(testStatus);
      expectHydEng1(testStatus | kUpperFirstLit | kUpperAnyLit | kLowerSecondLit | kLowerAnyLit);

      receiveHydEngPower(1, 1);
      EXPECT_TRUE(flushAndCheckDisplays().empty());

      receiveHydEng1(kLampTest | kAllBroken);
      expectHydEng1(kLampTest | kAllBroken);
    }

    TEST_F(BigActionSwitchLightsTest, PressedBitsFollowPowerAndStayClearDuringLampTest) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::HydEng1 }));
      receiveHydEng1(kPushed);
      expectHydEng1(kPushed);

      receiveHydEngPower(1, 0);
      expectHydEng1(kPushed | kUpperPressed);
      receiveHydEngPower(0, 1);
      expectHydEng1(kPushed | kLowerPressed);
      receiveHydEngPower(1, 1);
      expectHydEng1(kPushed | kUpperPressed | kLowerPressed);

      receiveHydEng1(kPushed | kLampTest);
      expectHydEng1(kPushed | kLampTest | kAllLamps);
      receiveHydEng1(kPushed);
      expectHydEng1(kPushed | kUpperPressed | kLowerPressed);
      receiveHydEng1(0);
      expectHydEng1(0);
    }

    TEST_F(BigActionSwitchLightsTest, RoutesInterleavedStatusToTheRegisteredSwitchesAndSkipsDuplicates) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::HydEng1, Qcode::HydEng2 }));

      receive({ "Qh189=256\r\n" });
      receiveHydEngPower(1, 1);
      receive({ "Qh190=8192\r\n", "Qh188=128\r\n" });
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qh188));
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qh189));
      EXPECT_FALSE(receiver_.hasBufferedUpdate(Qcode::Qh190));
      receiver_.flushBuffer();
      EXPECT_TRUE(takeSiocOutput().empty());

      const std::vector<Output> initial{
        { Qcode::HydEng1, kUpperContact | kUpperLamps }, { Qcode::HydEng2, kLowerContact | kLowerLamps },
      };
      EXPECT_EQ(flushAndCheckDisplays(), initial);

      receiveHydEngPower(0, 1);
      expectHydEng1(kUpperContact);
      receive({ "Qh189=256\r\n", "Qh188=128\r\n" });
      EXPECT_TRUE(flushAndCheckDisplays().empty());

      receive({ "Qh189=0\r\n" });
      const std::vector<Output> secondOff{ { Qcode::HydEng2, 0 } };
      EXPECT_EQ(flushAndCheckDisplays(), secondOff);
    }
  }
}
