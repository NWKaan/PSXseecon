#include "display_test_fixture.hpp"

namespace nwk {
  namespace {
    using test::Output;

    constexpr int32_t kContact = 1 << 0;
    constexpr int32_t kFirstBulbBroken = 1 << 1;
    constexpr int32_t kSecondBulbBroken = 1 << 2;
    constexpr int32_t kLampTest = 1 << 13;
    constexpr int32_t kFirstBulbLit = 1 << 14;
    constexpr int32_t kSecondBulbLit = 1 << 15;
    constexpr int32_t kAnyBulbLit = 1 << 16;
    constexpr int32_t kBothLit = kFirstBulbLit | kSecondBulbLit | kAnyBulbLit;

    constexpr std::array kBulbCases{
      std::pair{ 0, kBothLit },
      std::pair{ kFirstBulbBroken, kSecondBulbLit | kAnyBulbLit },
      std::pair{ kSecondBulbBroken, kFirstBulbLit | kAnyBulbLit },
      std::pair{ kFirstBulbBroken | kSecondBulbBroken, 0 },
    };

    class IndicatorLightNotIntegratedTest : public test::DisplayReceiveFixture {
    protected:
      void receivePower(int32_t faultLight, int32_t demandPressureLight) {
        // Qi46 uses dimRelayK4a (Qs323 field 9) and Qi50 uses dimRelayK6b (field 12).
        const auto row = std::format("Qs323=0;0;0;0;0;0;0;0;{};0;0;{};0;0;0;0\r\n", faultLight, demandPressureLight);
        receive({ row });
      }

      void receiveDemandPressureStatus(int32_t status) {
        const auto message = std::format("Qi50={}\r\n", status);
        receive({ message });
      }

      void expectDemandPressureOutput(int32_t value) {
        const std::vector<Output> expected{ { Qcode::Qi50, value } };
        EXPECT_EQ(flushAndCheckDisplays(), expected);
      }
    };

    TEST_F(IndicatorLightNotIntegratedTest, RequiresAClosedContactAndPowerFromTheMatchingRelay) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi50 }));

      receiveDemandPressureStatus(kContact);
      expectDemandPressureOutput(kContact);
      receivePower(1, 0);
      EXPECT_TRUE(flushAndCheckDisplays().empty());

      receivePower(1, 2);
      expectDemandPressureOutput(kContact | kBothLit);
      receiveDemandPressureStatus(0);
      expectDemandPressureOutput(0);

      receiveDemandPressureStatus(kContact);
      expectDemandPressureOutput(kContact | kBothLit);
      receivePower(1, 0);
      expectDemandPressureOutput(kContact);
    }

    TEST_F(IndicatorLightNotIntegratedTest, PreservesFaultBitsAndLightsEachWorkingBulbWithNormalPower) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi50 }));
      receivePower(0, 1);

      for (const auto& [failures, lamps] : kBulbCases) {
        SCOPED_TRACE(failures);
        receiveDemandPressureStatus(kContact | failures);
        expectDemandPressureOutput(kContact | failures | lamps);
      }

      receiveDemandPressureStatus(kFirstBulbBroken);
      expectDemandPressureOutput(kFirstBulbBroken);
    }

    TEST_F(IndicatorLightNotIntegratedTest, LampTestIlluminatesWorkingBulbsWithPowerOffAndContactOpen) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi50 }));

      for (const auto& [failures, lamps] : kBulbCases) {
        SCOPED_TRACE(failures);
        receiveDemandPressureStatus(kLampTest | failures);
        expectDemandPressureOutput(kLampTest | failures | lamps);
      }

      receiveDemandPressureStatus(0);
      expectDemandPressureOutput(0);
    }

    TEST_F(IndicatorLightNotIntegratedTest, LeavingLampTestUsesTheCurrentPowerAndContact) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi50 }));
      constexpr auto status = kContact | kSecondBulbBroken;
      constexpr auto workingBulb = kFirstBulbLit | kAnyBulbLit;
      receivePower(0, 1);
      receiveDemandPressureStatus(status);
      expectDemandPressureOutput(status | workingBulb);

      receiveDemandPressureStatus(status | kLampTest);
      expectDemandPressureOutput(status | kLampTest | workingBulb);
      receivePower(0, 0);
      EXPECT_TRUE(flushAndCheckDisplays().empty());

      receiveDemandPressureStatus(status);
      expectDemandPressureOutput(status);
      receivePower(0, 1);
      expectDemandPressureOutput(status | workingBulb);
    }

    TEST_F(IndicatorLightNotIntegratedTest, RoutesInterleavedStatusAndPowerOnlyToTheRegisteredLights) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi46, Qcode::Qi50 }));

      receive({ "Qi50=3\r\n" });
      receivePower(1, 0);
      receive({ "Qi47=8192\r\n", "Qi46=1\r\n" });
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qi46));
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qi50));
      EXPECT_FALSE(receiver_.hasBufferedUpdate(Qcode::Qi47));
      receiver_.flushBuffer();
      EXPECT_TRUE(takeSiocOutput().empty());

      const std::vector<Output> firstPowered{
        { Qcode::Qi46, kContact | kBothLit }, { Qcode::Qi50, kContact | kFirstBulbBroken },
      };
      EXPECT_EQ(flushAndCheckDisplays(), firstPowered);

      receivePower(0, 1);
      const std::vector<Output> secondPowered{
        { Qcode::Qi46, kContact }, { Qcode::Qi50, kContact | kFirstBulbBroken | kSecondBulbLit | kAnyBulbLit },
      };
      EXPECT_EQ(flushAndCheckDisplays(), secondPowered);
      receive({ "Qi46=1\r\n", "Qi50=3\r\n" });
      EXPECT_TRUE(flushAndCheckDisplays().empty());
    }
  }
}
