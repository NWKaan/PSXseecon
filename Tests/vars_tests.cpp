#include "display_test_fixture.hpp"
#include "tcp_loopback_fixture.hpp"

#include <limits>

namespace nwk {
  namespace {
    using test::Output;

    class VarsTest : public test::DisplayReceiveFixture {
    protected:
      void startUpdates(const QcodeSet& configured) {
        ASSERT_NO_FATAL_FAILURE(startReceiver(configured));
        fromSioc_.initInicio(pool().getInicio());
      }

      void receiveSioc(std::string_view message) {
        fromSioc_.decodeMessage(message);
        fromSioc_.flushBuffer();
      }

    private:
      FromSiocClient fromSioc_{ std::weak_ptr<ToSiocClient>{} };
    };

    TEST_F(VarsTest, ForwardsMaintainedSwitchChangesAndIgnoresInvalidPositions) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::Qh6 }));
      const auto stormLight = pool().getVarPtr(Qcode::Qh6);
      ASSERT_NE(stormLight, nullptr);

      receiveSioc("Arn.Resp:1006=1:\r\n");
      EXPECT_EQ(stormLight->getValue(), 1);
      const std::vector<Output> on{ { Qcode::Qh6, 1 } };
      EXPECT_EQ(takePsxOutput(), on);

      receiveSioc("Arn.Resp:1006=-1:1006=2:\r\n");
      EXPECT_EQ(stormLight->getValue(), 1);
      EXPECT_TRUE(takePsxOutput().empty());

      receiveSioc("Arn.Resp:1006=0:\r\n");
      EXPECT_EQ(stormLight->getValue(), 0);
      const std::vector<Output> off{ { Qcode::Qh6, 0 } };
      EXPECT_EQ(takePsxOutput(), off);
      EXPECT_TRUE(takeSiocOutput().empty());
    }

    TEST_F(VarsTest, ResendsTheControlPositionWhenSiocHasDominance) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::Qh6 }));
      const auto stormLight = pool().getVarPtr(Qcode::Qh6);
      ASSERT_NE(stormLight, nullptr);

      receiveSioc("Arn.Resp:1006=1:\r\n");
      const std::vector<Output> expected{ { Qcode::Qh6, 1 } };
      ASSERT_EQ(takePsxOutput(), expected);

      receive({ "Qh6=0\r\n" });
      receiver_.flushBuffer();
      EXPECT_EQ(stormLight->getValue(), 1);
      EXPECT_EQ(takePsxOutput(), expected);

      g_cfgDominance.value_ = false;
      const auto restoreDominance = gsl::finally([] { g_cfgDominance.value_ = true; });
      receive({ "Qh6=0\r\n" });
      receiver_.flushBuffer();
      EXPECT_EQ(stormLight->getValue(), 1);
      EXPECT_TRUE(takePsxOutput().empty());
      EXPECT_TRUE(takeSiocOutput().empty());
    }

    TEST_F(VarsTest, SendsMomentaryPulsesOnlyAfterStartupSync) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::Qh15 }));
      const auto button = pool().getVarPtr(Qcode::Qh15);
      ASSERT_NE(button, nullptr);
      const bool previousSyncPhase = ControlVar::syncPhase_;
      const auto restoreSyncPhase = gsl::finally([previousSyncPhase] { ControlVar::syncPhase_ = previousSyncPhase; });
      ControlVar::syncPhase_ = true;

      receiveSioc("Arn.Resp:1015=0:1015=1:\r\n");
      EXPECT_EQ(button->getValue(), 0);
      EXPECT_TRUE(takePsxOutput().empty());

      ControlVar::syncPhase_ = false;
      receiveSioc("Arn.Resp:1015=1:1015=2:1015=0:\r\n");

      const std::vector<Output> pulses{ { Qcode::Qh15, 1 }, { Qcode::Qh15, 1 } };
      EXPECT_EQ(takePsxOutput(), pulses);
      EXPECT_EQ(button->getValue(), 0);
      EXPECT_TRUE(takeSiocOutput().empty());
    }

    TEST_F(VarsTest, ClampsSelectorValuesAndRoutesExpandedControlsToTheirPsxCode) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::Qh134, Qcode::CfgVariantCtrl }));
      constexpr auto variant = gf_qcodeIndex(Qcode::CfgVariantCtrl);

      receiveSioc(std::format("Arn.Resp:1134=-1:{0}=5:1134=4:{0}=2:1134=8:{0}=-1:\r\n", variant));

      const std::vector<Output> expected{
        { Qcode::Qh134, 0 }, { Qcode::Qi0, 4 },
        { Qcode::Qh134, 4 }, { Qcode::Qi0, 2 },
        { Qcode::Qh134, 7 }, { Qcode::Qi0, 0 },
      };
      EXPECT_EQ(takePsxOutput(), expected);
      EXPECT_EQ(pool().getVarPtr(Qcode::Qh134)->getValue(), 7);
      EXPECT_EQ(pool().getVarPtr(Qcode::CfgVariantCtrl)->getValue(), 0);
      EXPECT_TRUE(takeSiocOutput().empty());
    }

    TEST_F(VarsTest, FiltersAnalogJitterAgainstTheLastAcceptedValue) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::Qh302 }));
      const auto temperature = pool().getVarPtr(Qcode::Qh302);
      ASSERT_NE(temperature, nullptr);

      receiveSioc("Arn.Resp:1302=5000:1302=3921:\r\n");
      const std::vector<Output> first{ { Qcode::Qh302, 4000 } };
      EXPECT_EQ(takePsxOutput(), first);
      EXPECT_EQ(temperature->getValue(), 4000);

      receiveSioc("Arn.Resp:1302=3920:1302=3999:1302=4000:1302=-5000:\r\n");
      const std::vector<Output> expected{ { Qcode::Qh302, 3920 }, { Qcode::Qh302, 4000 }, { Qcode::Qh302, -4000 } };
      EXPECT_EQ(takePsxOutput(), expected);
      EXPECT_EQ(temperature->getValue(), -4000);
    }

    TEST_F(VarsTest, ForwardsDirectInfoSamplesInOrderIncludingDuplicates) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::Qi219 }));

      receive({ "Qi219=-2147483648\r\n", "Qi219=2147483647\r\n", "Qi219=2147483647\r\n", "Qi219=0\r\n" });
      EXPECT_TRUE(takeSiocOutput().empty());

      const std::vector<Output> expected{
        { Qcode::Qi219, (std::numeric_limits<int32_t>::min)() },
        { Qcode::Qi219, (std::numeric_limits<int32_t>::max)() },
        { Qcode::Qi219, (std::numeric_limits<int32_t>::max)() },
        { Qcode::Qi219, 0 },
      };
      EXPECT_EQ(flushAndCheckDisplays(), expected);
      EXPECT_EQ(pool().getVarPtr(Qcode::Qi219)->getValue(), 0);
      EXPECT_TRUE(takePsxOutput().empty());
    }

    TEST_F(VarsTest, PublishesPolledInfoOnlyWhenItsOutputChanges) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::Qi50 }));
      constexpr int32_t bulbsOn = 0b111 << 14;
      auto& supply = g_dbp.at(gf_qcodeIndex(Qcode::dimRelayK6b));
      supply = 1;

      receive({ "Qi50=0\r\n" });
      const std::vector<Output> off{ { Qcode::Qi50, 0 } };
      EXPECT_EQ(flushAndCheckDisplays(), off);
      EXPECT_TRUE(flushAndCheckDisplays().empty());

      receive({ "Qi50=1\r\n" });
      receiver_.flushBuffer();
      EXPECT_TRUE(takeSiocOutput().empty());
      EXPECT_EQ(pool().getVarPtr(Qcode::Qi50)->getValue(), 0);

      const std::vector<Output> on{ { Qcode::Qi50, 1 | bulbsOn } };
      EXPECT_EQ(flushAndCheckDisplays(), on);
      EXPECT_EQ(pool().getVarPtr(Qcode::Qi50)->getValue(), 1 | bulbsOn);
      receive({ "Qi50=1\r\n" });
      EXPECT_TRUE(flushAndCheckDisplays().empty());

      supply = 0;
      const std::vector<Output> unpowered{ { Qcode::Qi50, 1 } };
      EXPECT_EQ(flushAndCheckDisplays(), unpowered);
      EXPECT_TRUE(takePsxOutput().empty());
    }

    TEST_F(VarsTest, FiltersCompassChangesOfFiveUnitsOrLessInEitherDirection) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::Qi214 }));

      receive({ "Qi214=100\r\n", "Qi214=105\r\n", "Qi214=106\r\n", "Qi214=101\r\n", "Qi214=100\r\n" });
      const std::vector<Output> expected{ { Qcode::Qi214, 100 }, { Qcode::Qi214, 106 }, { Qcode::Qi214, 100 } };
      EXPECT_EQ(flushAndCheckDisplays(), expected);
      EXPECT_EQ(pool().getVarPtr(Qcode::Qi214)->getValue(), 100);
      EXPECT_TRUE(takePsxOutput().empty());
    }

    TEST_F(VarsTest, SendsInterleavedControlAndInfoUpdatesToTheirRespectivePeers) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::Qh6, Qcode::CfgVariantCtrl, Qcode::Qi219 }));

      receiveSioc("Arn.Resp:1006=1:\r\n");
      receive({ "Qi219=-45\r\n" });
      receiver_.flushBuffer();
      receiveSioc(std::format("Arn.Resp:{}=6:1006=0:\r\n", gf_qcodeIndex(Qcode::CfgVariantCtrl)));
      receive({ "Qi219=23\r\n" });
      receiver_.flushBuffer();

      test::TcpLoopbackConnection psxConnection;
      test::TcpLoopbackConnection siocConnection;
      auto toPsx = std::make_unique<ToPSXClient>();
      auto toSioc = std::make_unique<ToSiocClient>();
      ASSERT_NO_FATAL_FAILURE(psxConnection.connect(*toPsx, {}));
      ASSERT_NO_FATAL_FAILURE(siocConnection.connect(*toSioc, {}));

      // Pass the updates captured at each outbound buffer to its real protocol sender.
      for (const auto& [code, value] : takePsxOutput()) {
        toPsx->writeToBuffer({ code, value });
      }
      for (const auto& [code, value] : takeSiocOutput()) {
        toSioc->writeToBuffer({ code, value });
      }
      toPsx->flushBuffer();
      toSioc->flushBuffer();
      toPsx->exit();
      toSioc->exit();
      EXPECT_FALSE(toPsx->hasPendingSend());
      EXPECT_FALSE(toSioc->hasPendingSend());
      toPsx.reset();
      toSioc.reset();

      EXPECT_EQ(psxConnection.readUntilClosed(), "Qh6=1\r\nQi0=4\r\nQh6=0\r\nexit\r\n");
      EXPECT_EQ(siocConnection.readUntilClosed(), "Arn.Resp:2219=-45:2219=23:\r\nArn.Fin:\r\n");
    }
  }
}
