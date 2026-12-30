#include "display_test_fixture.hpp"

namespace nwk {
  namespace {
    using test::Output;

    constexpr int32_t kPushed = 1 << 0;
    constexpr int32_t kFirstBulbBroken = 1 << 1;
    constexpr int32_t kSecondBulbBroken = 1 << 2;
    constexpr int32_t kAfdsContact = 1 << 3;
    constexpr int32_t kLampTest = 1 << 13;
    constexpr int32_t kFirstBulbLit = 1 << 14;
    constexpr int32_t kSecondBulbLit = 1 << 15;
    constexpr int32_t kAnyBulbLit = 1 << 16;
    constexpr int32_t kFirstOnly = kFirstBulbLit | kAnyBulbLit;
    constexpr int32_t kSecondOnly = kSecondBulbLit | kAnyBulbLit;
    constexpr int32_t kBothLit = kFirstBulbLit | kSecondBulbLit | kAnyBulbLit;

    class McpIntegratedLightsTest : public test::DisplayReceiveFixture {
    protected:
      void receivePower(int32_t first, int32_t second) {
        // Qs323 carries dimRelayK4a in field 9 and dimRelayK6b in field 12.
        const auto row = std::format("Qs323=0;0;0;0;0;0;0;0;{};0;0;{};0;0;0;0\r\n", first, second);
        receive({ row });
      }

      void receiveSwitch(int qhNumber, int32_t status) {
        const auto message = std::format("Qh{}={}\r\n", qhNumber, status);
        receive({ message });
      }

      void expectThr(int32_t value) {
        const std::vector<Output> expected{ { Qcode::McpPshThr, value } };
        EXPECT_EQ(flushAndCheckDisplays(), expected);
      }
    };

    TEST_F(McpIntegratedLightsTest, RequiresAnAfdsContactAndEachBulbsOwnRelay) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::McpPshThr }));
      receiveSwitch(63, kAfdsContact);
      expectThr(kAfdsContact);

      receivePower(1, 0);
      expectThr(kAfdsContact | kFirstOnly);
      receivePower(0, 2);
      expectThr(kAfdsContact | kSecondOnly);
      receivePower(1, 1);
      expectThr(kAfdsContact | kBothLit);

      receiveSwitch(63, kPushed);
      expectThr(kPushed);
      receiveSwitch(63, kPushed | kAfdsContact);
      expectThr(kPushed | kAfdsContact | kBothLit);
    }

    TEST_F(McpIntegratedLightsTest, ReportsEachBulbFailureAndClearsAnyLitWhenBothFail) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::McpPshThr }));
      receivePower(1, 1);

      receiveSwitch(63, kAfdsContact | kFirstBulbBroken);
      expectThr(kAfdsContact | kFirstBulbBroken | kSecondOnly);
      receiveSwitch(63, kAfdsContact | kSecondBulbBroken);
      expectThr(kAfdsContact | kSecondBulbBroken | kFirstOnly);
      receiveSwitch(63, kAfdsContact | kFirstBulbBroken | kSecondBulbBroken);
      expectThr(kAfdsContact | kFirstBulbBroken | kSecondBulbBroken);

      receivePower(1, 0);
      receiveSwitch(63, kAfdsContact | kFirstBulbBroken);
      expectThr(kAfdsContact | kFirstBulbBroken);
      receivePower(0, 1);
      expectThr(kAfdsContact | kFirstBulbBroken | kSecondOnly);
    }

    TEST_F(McpIntegratedLightsTest, LampTestLightsOnlyWorkingBulbsWithNeitherRelayPowered) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::McpPshThr }));

      receiveSwitch(63, kLampTest);
      expectThr(kLampTest | kBothLit);
      receiveSwitch(63, kLampTest | kFirstBulbBroken);
      expectThr(kLampTest | kFirstBulbBroken | kSecondOnly);
      receiveSwitch(63, kLampTest | kSecondBulbBroken);
      expectThr(kLampTest | kSecondBulbBroken | kFirstOnly);
      receiveSwitch(63, kLampTest | kFirstBulbBroken | kSecondBulbBroken);
      expectThr(kLampTest | kFirstBulbBroken | kSecondBulbBroken);

      receiveSwitch(63, 0);
      expectThr(0);
    }

    TEST_F(McpIntegratedLightsTest, LeavingLampTestRestoresTheAfdsContactAndCurrentRelayState) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::McpPshThr }));
      receivePower(1, 0);
      receiveSwitch(63, kAfdsContact);
      expectThr(kAfdsContact | kFirstOnly);

      receiveSwitch(63, kAfdsContact | kLampTest);
      expectThr(kAfdsContact | kLampTest | kBothLit);
      receivePower(0, 1);
      EXPECT_TRUE(flushAndCheckDisplays().empty());

      receiveSwitch(63, kAfdsContact);
      expectThr(kAfdsContact | kSecondOnly);
      receiveSwitch(63, 0);
      expectThr(0);
    }

    TEST_F(McpIntegratedLightsTest, RoutesInterleavedStatusOnlyToRegisteredIndicators) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::McpPshThr, Qcode::McpPshApp }));

      receiveSwitch(72, kLampTest);
      receivePower(1, 0);
      receiveSwitch(64, kAfdsContact);
      receiveSwitch(63, kAfdsContact);
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qh63));
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qh72));
      EXPECT_FALSE(receiver_.hasBufferedUpdate(Qcode::Qh64));
      receiver_.flushBuffer();
      EXPECT_TRUE(takeSiocOutput().empty());

      const std::vector<Output> initial{
        { Qcode::McpPshThr, kAfdsContact | kFirstOnly }, { Qcode::McpPshApp, kLampTest | kBothLit },
      };
      EXPECT_EQ(flushAndCheckDisplays(), initial);

      receivePower(0, 1);
      expectThr(kAfdsContact | kSecondOnly);
      receiveSwitch(72, kLampTest);
      receiveSwitch(63, kAfdsContact);
      EXPECT_TRUE(flushAndCheckDisplays().empty());

      receiveSwitch(72, 0);
      const std::vector<Output> appOff{ { Qcode::McpPshApp, 0 } };
      EXPECT_EQ(flushAndCheckDisplays(), appOff);
    }

    TEST_F(McpIntegratedLightsTest, MapsEachMcpSwitchQhCodeToItsSiocIndicator) {
      constexpr std::array switches{
        std::pair{ 63, Qcode::McpPshThr }, std::pair{ 64, Qcode::McpPshSpd }, std::pair{ 65, Qcode::McpPshLnv },
        std::pair{ 66, Qcode::McpPshVnv }, std::pair{ 67, Qcode::McpPshFlc }, std::pair{ 68, Qcode::McpPshHdgHld },
        std::pair{ 69, Qcode::McpPshVs }, std::pair{ 70, Qcode::McpPshAltHld }, std::pair{ 71, Qcode::McpPshLoc },
        std::pair{ 72, Qcode::McpPshApp }, std::pair{ 73, Qcode::McpPshCmdL }, std::pair{ 74, Qcode::McpPshCmdC },
        std::pair{ 75, Qcode::McpPshCmdR },
      };
      QcodeSet indicators;
      for (const auto& entry : switches) {
        indicators.insert(entry.second);
      }
      ASSERT_NO_FATAL_FAILURE(startReceiver(indicators));
      receivePower(1, 1);
      ASSERT_EQ(flushAndCheckDisplays().size(), switches.size());

      for (const auto& [qhNumber, indicator] : switches) {
        SCOPED_TRACE(qhNumber);
        receiveSwitch(qhNumber, kAfdsContact);
        const std::vector<Output> on{ { indicator, kAfdsContact | kBothLit } };
        EXPECT_EQ(flushAndCheckDisplays(), on);

        receiveSwitch(qhNumber, 0);
        const std::vector<Output> off{ { indicator, 0 } };
        EXPECT_EQ(flushAndCheckDisplays(), off);
      }
    }
  }
}
