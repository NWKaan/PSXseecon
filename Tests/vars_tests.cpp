#include "display_test_fixture.hpp"
#include "readcfg.hpp"
#include "siocclients.hpp"
#include "tcp_loopback_fixture.hpp"
#include "topsxclient.hpp"
#include "vars.hpp"

#include <gsl/util>

#include <format>
#include <future>
#include <iterator>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace nwk {
  namespace {
    using test::Output;

    class VarsTest : public test::DisplayReceiveFixture {
    protected:
      void startUpdates(const QcodeSet& configured) {
        ASSERT_NO_FATAL_FAILURE(startReceiver(configured));
        fromSioc_.initInicio(pool().getInicio(), pool());
      }

      void receiveSioc(std::string_view message) {
        fromSioc_.decodeMessage(message);
        fromSioc_.flushBuffer();
      }

      FromSiocClient fromSioc_;
    };

    class CollectionVarsTest : public VarsTest {
    protected:
      void SetUp() override {
        g_str.fill({});
        ASSERT_NO_FATAL_FAILURE(connection_.connect(*sender_));
      }

      void TearDown() override {
        g_str = std::move(savedStrings_);
        VarsTest::TearDown();
      }

      void startSingleControl(Qcode control, Qcode controller) {
        ASSERT_NO_FATAL_FAILURE(startUpdates({ control }));
        const QcodeSet expectedSioc{ control };
        const QcodeSet expectedPsx{ control, controller };
        EXPECT_EQ(pool().getInicio(), expectedSioc);
        EXPECT_EQ(pool().getInicioPsx(), expectedPsx);
      }

      void expectUnregisteredControl(Qcode control) {
        EXPECT_EQ(pool().getVarPtr(control), nullptr);
        EXPECT_NO_THROW(updateControls({ { control, 1 } }));
        EXPECT_TRUE(takePsxOutput().empty());
      }

      void updateControls(std::initializer_list<Output> changes) {
        std::string message = "Arn.Resp:";
        for (const auto& [code, value] : changes) {
          std::format_to(std::back_inserter(message), "{}={}:", gf_qcodeIndex(code), value);
        }
        message += "\r\n";
        receiveSioc(message);
      }

      void flushPsxUpdates() {
        for (auto& command : takePsxCommands()) {
          sender_->writeToBuffer(std::move(command));
        }
        while (sender_->hasBufferedUpdates()) {
          sender_->flushBuffer();
        }
      }

      auto finishPsxWire() -> std::string {
        sender_->exit();
        EXPECT_FALSE(sender_->hasPendingSend());
        sender_.reset();
        return connection_.readUntilClosed();
      }

    private:
      decltype(g_str) savedStrings_{ g_str };
      test::TcpLoopbackConnection connection_;
      std::unique_ptr<ToPSXClient> sender_ = std::make_unique<ToPSXClient>();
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

      receive({ "Qh6=1\r\n", "Qh6=1\r\n" });
      receiver_.flushBuffer();
      EXPECT_TRUE(takePsxOutput().empty());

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

    TEST_F(VarsTest, ResendsLeadingQiPositionOnlyWhenItDiffers) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::CfgAdfUpCtrl }));
      receiveSioc(std::format("Arn.Resp:{}=1:\r\n", gf_qcodeIndex(Qcode::CfgAdfUpCtrl)));
      const std::vector<Output> expected{ { Qcode::Qi2, 1 } };
      ASSERT_EQ(takePsxOutput(), expected);

      receive({ "Qi2=1\r\n" });
      receiver_.flushBuffer();
      EXPECT_TRUE(takePsxOutput().empty());

      receive({ "Qi2=0\r\n" });
      receiver_.flushBuffer();
      EXPECT_EQ(takePsxOutput(), expected);

      const auto restoreDominance = gsl::finally([previous = *g_cfgQiDominance] { g_cfgQiDominance.value_ = previous; });
      g_cfgQiDominance.value_ = false;
      receive({ "Qi2=0\r\n" });
      receiver_.flushBuffer();
      EXPECT_TRUE(takePsxOutput().empty());
    }

    TEST_F(VarsTest, ResendsSharedSwitchPositionOnlyAfterBothRegisteredContactsAreKnown) {
      constexpr auto left = Qcode::EcpAdfLCpOnL;
      constexpr auto right = Qcode::EcpAdfLCpOnR;
      ASSERT_NO_FATAL_FAILURE(startUpdates({ left, right }));

      receive({ "Qh13=1\r\n" });
      receiver_.flushBuffer();
      EXPECT_TRUE(takePsxOutput().empty());

      const std::vector<Output> leftPosition{ { Qcode::Qh13, -1 } };
      receiveSioc(std::format("Arn.Resp:{}=1:{}=2:\r\n", gf_qcodeIndex(left), gf_qcodeIndex(right)));
      EXPECT_EQ(takePsxOutput(), leftPosition);
      receive({ "Qh13=1\r\n" });
      receiver_.flushBuffer();
      EXPECT_TRUE(takePsxOutput().empty());

      receiveSioc(std::format("Arn.Resp:{}=0:\r\n", gf_qcodeIndex(right)));
      EXPECT_EQ(takePsxOutput(), leftPosition);
      receive({ "Qh13=1\r\n" });
      receiver_.flushBuffer();
      EXPECT_EQ(takePsxOutput(), leftPosition);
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
      ASSERT_NO_FATAL_FAILURE(psxConnection.connect(*toPsx));
      ASSERT_NO_FATAL_FAILURE(siocConnection.connect(*toSioc));

      // Pass the updates captured at each outbound buffer to its real protocol sender.
      for (auto& command : takePsxCommands()) {
        toPsx->writeToBuffer(std::move(command));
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

    TEST_F(CollectionVarsTest, ProcessesCollectionAndInfoUpdatesAfterInitialSync) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::ThrustDiscRight, Qcode::Qi219 }));
      const auto restoreSync = gsl::finally([previous = ControlVar::syncPhase_] { ControlVar::syncPhase_ = previous; });
      ControlVar::syncPhase_ = true;

      updateControls({ { Qcode::ThrustDiscRight, 1 } });
      receive({ "Qi219=-45\r\n" });
      const std::vector<Output> initialInfo{ { Qcode::Qi219, -45 } };
      EXPECT_EQ(flushAndCheckDisplays(), initialInfo);
      EXPECT_TRUE(takePsxOutput().empty());

      ControlVar::syncPhase_ = false;
      updateControls({ { Qcode::ThrustDiscRight, 1 } });
      receive({ "Qi219=23\r\n" });
      const std::vector<Output> liveInfo{ { Qcode::Qi219, 23 } };
      EXPECT_EQ(flushAndCheckDisplays(), liveInfo);
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qh386=2\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, PreservesBothMalfunctionCommandsForOneQcodeInOneFlush) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::MfAilLockout }));
      updateControls({ { Qcode::MfAilLockout, 6 }, { Qcode::MfAilLockout, 0 } });
      flushPsxUpdates();

      const auto wire = finishPsxWire();
      constexpr std::string_view activationPrefix{ "Qs137=1;6;" };
      ASSERT_TRUE(wire.starts_with(activationPrefix));
      const auto timestamp = wire.substr(activationPrefix.size(), 6);
      ASSERT_EQ(timestamp.size(), 6U);
      ASSERT_EQ(timestamp.find_first_not_of("0123456789"), std::string::npos) << wire;
      EXPECT_EQ(wire.substr(activationPrefix.size() + timestamp.size()),
        "\r\nQi130=1\r\nQs137=1;6;-99\r\nQi130=1\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, RoutesBothMomentaryContactsToEachQhControllerInOrder) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({
        Qcode::ThrustDiscLeft, Qcode::ThrustDiscRight, Qcode::ThrustTOGALeft, Qcode::ThrustTOGARight
      }));
      const auto restoreSync = gsl::finally([previous = ControlVar::syncPhase_] { ControlVar::syncPhase_ = previous; });
      ControlVar::syncPhase_ = true;

      updateControls({ { Qcode::ThrustDiscLeft, 1 }, { Qcode::ThrustTOGARight, 0 } });
      EXPECT_TRUE(takePsxOutput().empty());

      ControlVar::syncPhase_ = false;
      updateControls({
        { Qcode::ThrustDiscLeft, 1 }, { Qcode::ThrustTOGARight, 1 }, { Qcode::ThrustDiscRight, 1 },
        { Qcode::ThrustTOGALeft, 0 }, { Qcode::ThrustDiscRight, 2 }, { Qcode::ThrustDiscLeft, 0 }
      });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qh386=1\r\nQh387=2\r\nQh386=2\r\nQh387=1\r\nQh386=1\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, CombinesAnEvacHornPulseWithTheHeldTestSwitchOnQh423) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::EvacHornPush, Qcode::EvacTestPress }));
      const auto restoreSync = gsl::finally([previous = ControlVar::syncPhase_] { ControlVar::syncPhase_ = previous; });
      ControlVar::syncPhase_ = false;

      updateControls({
        { Qcode::EvacTestPress, 1 }, { Qcode::EvacHornPush, 1 }, { Qcode::EvacTestPress, 1 },
        { Qcode::EvacTestPress, 0 }, { Qcode::EvacHornPush, 1 }
      });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qh423=2\r\nQh423=3\r\nQh423=2\r\nQh423=0\r\nQh423=1\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, ComparesTheHeldEvacTestPositionAfterTheHornPulse) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::EvacHornPush, Qcode::EvacTestPress }));
      const auto restoreSync = gsl::finally([previous = ControlVar::syncPhase_] { ControlVar::syncPhase_ = previous; });
      ControlVar::syncPhase_ = false;
      updateControls({ { Qcode::EvacTestPress, 1 }, { Qcode::EvacHornPush, 1 } });
      const std::vector<Output> initial{ { Qcode::Qh423, 2 }, { Qcode::Qh423, 3 } };
      ASSERT_EQ(takePsxOutput(), initial);

      receive({ "Qh423=2\r\n" });
      receiver_.flushBuffer();
      EXPECT_TRUE(takePsxOutput().empty());

      receive({ "Qh423=0\r\n" });
      receiver_.flushBuffer();
      const std::vector<Output> expected{ { Qcode::Qh423, 2 } };
      EXPECT_EQ(takePsxOutput(), expected);
    }

    TEST_F(CollectionVarsTest, CombinesEvacSignalSwitchesAndPreservesPsxStatusBitsOnQh424) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::EvacSigPilot, Qcode::EvacSigFA }));
      const auto restoreDominance = gsl::finally([previous = *g_cfgDominance] { g_cfgDominance.value_ = previous; });
      g_cfgDominance.value_ = false;
      receive({ "Qh424=6\r\n" });
      receiver_.flushBuffer();
      ASSERT_TRUE(takePsxOutput().empty());

      updateControls({
        { Qcode::EvacSigPilot, 1 }, { Qcode::EvacSigFA, 1 }, { Qcode::EvacSigPilot, 0 }, { Qcode::EvacSigFA, 0 }
      });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qh424=7\r\nQh424=15\r\nQh424=14\r\nQh424=6\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, IgnoresPsxOnlyStatusBitsWhenComparingSharedSwitchPositions) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::EvacSigPilot, Qcode::EvacSigFA }));
      updateControls({ { Qcode::EvacSigPilot, 1 }, { Qcode::EvacSigFA, 1 } });
      ASSERT_EQ(takePsxCommands().size(), 2);

      receive({ "Qh424=11\r\n", "Qh424=13\r\n" });
      receiver_.flushBuffer();
      EXPECT_TRUE(takePsxOutput().empty());

      receive({ "Qh424=6\r\n" });
      receiver_.flushBuffer();
      flushPsxUpdates();
      EXPECT_EQ(finishPsxWire(), "Qh424=15\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, ComparesEncodedGuardAndRotaryPositions) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::Qh220, Qcode::EcpNdModeCpMa }));
      updateControls({ { Qcode::Qh220, 1 }, { Qcode::EcpNdModeCpMa, 1 } });
      const std::vector<Output> expected{ { Qcode::Qh220, 2 }, { Qcode::Qh32, 2 } };
      ASSERT_EQ(takePsxOutput(), expected);

      receive({ "Qh220=2\r\n", "Qh32=2\r\n" });
      receiver_.flushBuffer();
      EXPECT_TRUE(takePsxOutput().empty());

      receive({ "Qh220=1\r\n", "Qh32=0\r\n" });
      receiver_.flushBuffer();
      EXPECT_EQ(takePsxOutput(), expected);
    }

    TEST_F(CollectionVarsTest, IsolatesInterleavedAdfRadarAndTcasSwitchUpdates) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({
        Qcode::EcpAdfLCpOnL, Qcode::EcpAdfLCpOnR, Qcode::WxCp, Qcode::WxTFo, Qcode::GCCp, Qcode::GCFo,
        Qcode::TcasPanR, Qcode::TcasPanTA, Qcode::TcasPanBe
      }));

      updateControls({ { Qcode::EcpAdfLCpOnL, 1 }, { Qcode::WxCp, 1 }, { Qcode::TcasPanR, 1 } });
      flushPsxUpdates();
      updateControls({ { Qcode::TcasPanTA, 1 }, { Qcode::EcpAdfLCpOnR, 1 }, { Qcode::WxTFo, 1 } });
      flushPsxUpdates();
      updateControls({ { Qcode::WxCp, 0 }, { Qcode::EcpAdfLCpOnL, 0 }, { Qcode::TcasPanR, 0 }, { Qcode::GCCp, 1 } });
      flushPsxUpdates();
      updateControls({ { Qcode::TcasPanBe, 1 }, { Qcode::GCFo, 1 }, { Qcode::EcpAdfLCpOnR, 0 } });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(),
        "Qh13=-1\r\nQs104=FwTMGAREfWTMG\r\nQs117=0;1;0;0\r\n"
        "Qs117=0;1;0;2\r\nQh13=-1\r\nQs104=FwTMGAREFWtMG\r\n"
        "Qh13=1\r\nQs104=FwTMgAREFWtMG\r\n"
        "Qs117=0;1;2;2\r\nQs104=FwTMgAREFWtMg\r\nQh13=0\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, AppliesBothPeersUpdatesOnlyWhenProcessingTheirBuffers) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::P71A_01, Qcode::P71A_03 }));

      auto receiveOnSocketThread = std::async(std::launch::async, [this] {
        receiver_.decodeMessage("Qs4=nYbNybnnnnnnn\r\n");
        fromSioc_.decodeMessage(std::format("Arn.Resp:{}=1:{}=1:\r\n",
          gf_qcodeIndex(Qcode::P71A_01), gf_qcodeIndex(Qcode::P71A_03)));
      });
      ASSERT_NO_THROW(receiveOnSocketThread.get());

      EXPECT_TRUE(g_str.at(gf_qcodeIndex(Qcode::Qs4)).empty());
      EXPECT_TRUE(takePsxCommands().empty());
      EXPECT_TRUE(fromSioc_.hasBufferedUpdate(Qcode::P71A_01));

      receiver_.decodeBufferedMessages();
      receiver_.flushBuffer();
      fromSioc_.flushBuffer();
      flushPsxUpdates();
      EXPECT_EQ(finishPsxWire(), "Qs4=NYbNybnnnnnnn\r\nQs4=NYBNybnnnnnnn\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, AppliesBothCircuitBreakersToQs4OnceThePsxRowIsComplete) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::P71A_01, Qcode::P71A_03 }));

      updateControls({ { Qcode::P71A_01, 1 }, { Qcode::P71A_03, 1 } });
      EXPECT_TRUE(takePsxOutput().empty());
      receive({ "Qs4=nYb\r\n" });
      EXPECT_TRUE(takePsxOutput().empty());

      receive({ "Qs4=nYbNybnnnnnnn\r\n" });
      flushPsxUpdates();
      updateControls({ { Qcode::P71A_03, 0 } });
      flushPsxUpdates();
      receive({ "Qs4=nybnybnnnnnnn\r\n" });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qs4=NYBNybnnnnnnn\r\nQs4=NYbNybnnnnnnn\r\nQs4=Nybnybnnnnnnn\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, MergesTwoSiocAxesWithTheUnregisteredPsxAxisOnQs120) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::ElevatorStick, Qcode::RudderPedals }));

      updateControls({ { Qcode::ElevatorStick, -123 }, { Qcode::RudderPedals, 310 } });
      EXPECT_TRUE(takePsxOutput().empty());

      receive({ "Qs120=2;97;89\r\n" });
      flushPsxUpdates();
      updateControls({ { Qcode::RudderPedals, -450 } });
      flushPsxUpdates();
      receive({ "Qs120=1;-77;2\r\n" });
      flushPsxUpdates();
      updateControls({ { Qcode::ElevatorStick, 250 } });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(),
        "Qs120=-123;97;310\r\nQs120=-123;97;-450\r\nQs120=-123;-77;-450\r\nQs120=250;-77;-450\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, KeepsEachPsxFlightControlAxisUntilItsFirstSiocValue) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::ElevatorStick, Qcode::RudderPedals }));

      receive({ "Qs120=123;456;789\r\n" });
      EXPECT_TRUE(takePsxCommands().empty());

      updateControls({ { Qcode::ElevatorStick, 0 } });
      flushPsxUpdates();
      receive({ "Qs120=200;410;710\r\n" });
      flushPsxUpdates();
      updateControls({ { Qcode::RudderPedals, 0 } });
      flushPsxUpdates();
      receive({ "Qs120=345;405;705\r\n" });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(),
        "Qs120=0;456;789\r\nQs120=0;410;710\r\nQs120=0;410;0\r\nQs120=0;405;0\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, WaitsForBothSiocBrakeAxesBeforeSendingWithoutAPsxRow) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::ToeBrakeLeft, Qcode::ToeBrakeRight }));

      updateControls({ { Qcode::ToeBrakeLeft, 200 } });
      EXPECT_TRUE(takePsxCommands().empty());

      updateControls({ { Qcode::ToeBrakeRight, 500 } });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qs357=200;500\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, KeepsEachPsxCircuitBreakerUntilItsFirstValidSiocPosition) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::P71A_01, Qcode::P71A_03 }));

      receive({ "Qs4=NYBNybnnnnnnn\r\n" });
      EXPECT_TRUE(takePsxCommands().empty());
      updateControls({ { Qcode::P71A_03, 2 } });
      EXPECT_TRUE(takePsxCommands().empty());

      updateControls({ { Qcode::P71A_01, 0 } });
      flushPsxUpdates();
      receive({ "Qs4=NYbNyBnnnnnnn\r\n" });
      flushPsxUpdates();
      updateControls({ { Qcode::P71A_03, 1 } });
      flushPsxUpdates();
      receive({ "Qs4=NYbNyBnnnnnnn\r\n" });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(),
        "Qs4=nYBNybnnnnnnn\r\nQs4=nYbNyBnnnnnnn\r\nQs4=nYBNyBnnnnnnn\r\nQs4=nYBNyBnnnnnnn\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, OnlyResendsCircuitBreakerRowsThatNeedACorrection) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::P71A_03 }));
      updateControls({ { Qcode::P71A_03, 1 } });

      receive({ "Qs4=NYBNyBnnnnnnn\r\n", "Qs4=nYBNybnnnnnnn\r\n" });
      EXPECT_TRUE(takePsxCommands().empty());

      receive({ "Qs4=nYbNybnnnnnnn\r\n" });
      flushPsxUpdates();
      EXPECT_EQ(finishPsxWire(), "Qs4=nYBNybnnnnnnn\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, MergesRcpEncoderStepsOnTheirOwnFieldAndKeepsSwitchesInOrder) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({
        Qcode::BigFreqKnobL, Qcode::SmallFreqKnobL, Qcode::HFSensL, Qcode::BigFreqKnobC, Qcode::Qh6
      }));

      updateControls({
        { Qcode::BigFreqKnobL, -2 }, { Qcode::BigFreqKnobL, -1 }, { Qcode::Qh6, 1 },
        { Qcode::SmallFreqKnobL, 3 }, { Qcode::BigFreqKnobC, 4 },
        { Qcode::HFSensL, -10 }, { Qcode::Qh6, 0 },
        { Qcode::BigFreqKnobL, 0 }, { Qcode::SmallFreqKnobL, -1 }
      });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qs109=0;3;0\r\nQh6=1\r\nQs109=0;0;-3\r\nQs110=0;-4;0\r\n"
        "Qs109=8;0;0\r\nQh6=0\r\nQs109=0;0;1\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, KeepsTheSelectedStepSizeWithEachQueuedSingleRcpEncoderDelta) {
      ASSERT_NO_FATAL_FAILURE(startUpdates({ Qcode::Qh6 }));
      QsDeltaCollectionVar2 encoder{Qcode::Qs109, "Single RCP encoder"};
      encoder.preInitialise(pool());
      encoder.setElementValue(0, 3);
      encoder.setElementValue(1, 1);
      encoder.setElementValue(0, 2);
      encoder.setElementValue(0, 1);
      encoder.setElementValue(1, 0);
      encoder.setElementValue(0, -2);
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qs109=0;0;3\r\nQs109=0;3;0\r\nQs109=0;0;-2\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, SendsOnlyTheRegisteredMomentaryContactOnQh386) {
      ASSERT_NO_FATAL_FAILURE(startSingleControl(Qcode::ThrustDiscRight, Qcode::Qh386));
      expectUnregisteredControl(Qcode::ThrustDiscLeft);
      const auto restoreSync = gsl::finally([previous = ControlVar::syncPhase_] { ControlVar::syncPhase_ = previous; });
      ControlVar::syncPhase_ = true;

      updateControls({ { Qcode::ThrustDiscRight, 1 } });
      EXPECT_TRUE(takePsxOutput().empty());

      ControlVar::syncPhase_ = false;
      updateControls({ { Qcode::ThrustDiscRight, 1 }, { Qcode::ThrustDiscRight, 2 }, { Qcode::ThrustDiscRight, 0 } });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qh386=2\r\nQh386=2\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, SendsOneRegisteredEvacSignalAndPreservesPsxStatusOnQh424) {
      ASSERT_NO_FATAL_FAILURE(startSingleControl(Qcode::EvacSigFA, Qcode::Qh424));
      expectUnregisteredControl(Qcode::EvacSigPilot);
      const auto restoreDominance = gsl::finally([previous = *g_cfgDominance] { g_cfgDominance.value_ = previous; });
      g_cfgDominance.value_ = false;

      receive({ "Qh424=4\r\n" });
      receiver_.flushBuffer();
      EXPECT_TRUE(takePsxOutput().empty());
      updateControls({ { Qcode::EvacSigFA, 1 } });
      flushPsxUpdates();

      receive({ "Qh424=10\r\n" });
      receiver_.flushBuffer();
      EXPECT_TRUE(takePsxOutput().empty());
      updateControls({ { Qcode::EvacSigFA, 0 } });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qh424=12\r\nQh424=2\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, ChangesOnlyTheRegisteredCircuitBreakerInQs4) {
      ASSERT_NO_FATAL_FAILURE(startSingleControl(Qcode::P71A_03, Qcode::Qs4));
      expectUnregisteredControl(Qcode::P71A_01);

      updateControls({ { Qcode::P71A_03, 1 } });
      EXPECT_TRUE(takePsxOutput().empty());
      receive({ "Qs4=NYb\r\n" });
      EXPECT_TRUE(takePsxOutput().empty());

      receive({ "Qs4=NYbNyBnnnnnnn\r\n" });
      flushPsxUpdates();
      updateControls({ { Qcode::P71A_03, 0 } });
      flushPsxUpdates();
      receive({ "Qs4=nYBNybnnnnnnn\r\n" });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qs4=NYBNyBnnnnnnn\r\nQs4=NYbNyBnnnnnnn\r\nQs4=nYbNybnnnnnnn\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, RoutesOnlyTheRegisteredTcasPositionToQs117) {
      ASSERT_NO_FATAL_FAILURE(startSingleControl(Qcode::TcasPanTA, Qcode::Qs117));
      expectUnregisteredControl(Qcode::TcasPanRATA);
      expectUnregisteredControl(Qcode::TcasPanR);

      updateControls({ { Qcode::TcasPanTA, 0 }, { Qcode::TcasPanTA, 1 }, { Qcode::TcasPanTA, 0 } });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qs117=0;0;0;2\r\nexit\r\n");
    }

    TEST_F(CollectionVarsTest, MergesOneRegisteredSiocAxisWithBothPsxAxesOnQs120) {
      ASSERT_NO_FATAL_FAILURE(startSingleControl(Qcode::AileronControlW, Qcode::Qs120));
      expectUnregisteredControl(Qcode::ElevatorStick);
      expectUnregisteredControl(Qcode::RudderPedals);

      updateControls({ { Qcode::AileronControlW, -240 } });
      EXPECT_TRUE(takePsxOutput().empty());

      receive({ "Qs120=37;180;-82\r\n" });
      flushPsxUpdates();
      updateControls({ { Qcode::AileronControlW, 315 } });
      flushPsxUpdates();
      receive({ "Qs120=-75;0;48\r\n" });
      flushPsxUpdates();

      EXPECT_EQ(finishPsxWire(), "Qs120=37;-240;-82\r\nQs120=37;315;-82\r\nQs120=-75;315;48\r\nexit\r\n");
    }
  }
}
