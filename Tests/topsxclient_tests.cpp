#include "frompsxclient.hpp"
#include "readcfg.hpp"
#include "tcp_loopback_fixture.hpp"
#include "topsxclient.hpp"

#include <memory>
#include <stdexcept>

namespace nwk {
  namespace {
    class ToPsxClientTest : public testing::Test {
    protected:
      void SetUp() override {
        g_CfgMONITOR_PSX_OUT.value_ = false;
        sender_ = std::make_unique<ToPSXClient>();
        ASSERT_NO_FATAL_FAILURE(connection_.connect(*sender_));
      }

      void TearDown() override {
        sender_.reset();
        g_dbp = savedValues_;
        g_CfgMONITOR_PSX_OUT.value_ = savedMonitor_;
        g_CfgCduLScreen.value_ = savedLeftCdu_;
        g_CfgCduCScreen.value_ = savedCenterCdu_;
        g_CfgCduRScreen.value_ = savedRightCdu_;
      }

      auto finishWire() -> std::string {
        sender_->exit();
        EXPECT_FALSE(sender_->hasPendingSend());
        sender_.reset();
        return connection_.readUntilClosed();
      }

      std::unique_ptr<ToPSXClient> sender_;

    private:
      test::TcpLoopbackConnection connection_;
      const decltype(g_dbp) savedValues_{ g_dbp };
      const bool savedMonitor_{ g_CfgMONITOR_PSX_OUT.value_ };
      const bool savedLeftCdu_{ g_CfgCduLScreen.value_ };
      const bool savedCenterCdu_{ g_CfgCduCScreen.value_ };
      const bool savedRightCdu_{ g_CfgCduRScreen.value_ };
    };

    TEST_F(ToPsxClientTest, SendsTheOptionalClientIdAndDescriptionAsOneLine) {
      sender_->sendClientName("", "");
      sender_->sendClientName("PSC1", "");
      sender_->sendClientName("", "PSXseecon Captain");
      sender_->sendClientName("PSC2", "PSXseecon First Officer");

      EXPECT_EQ(finishWire(),
        "clientName=PSC1\r\n"
        "clientName=:PSXseecon Captain\r\n"
        "clientName=PSC2:PSXseecon First Officer\r\n"
        "exit\r\n");
    }

    TEST_F(ToPsxClientTest, SendsMixedQhQiAndQsUpdatesInQueueOrder) {
      g_dbp.at(gf_qcodeIndex(Qcode::Qh78)) = 99;

      sender_->writeToBuffer({ Qcode::Qh78, -2 });
      sender_->writeToBuffer({ Qcode::Qs109, "1;0;-3; " });
      sender_->writeToBuffer({ Qcode::Qi34, -15 });
      sender_->writeToBuffer({ Qcode::Qi130, 1 });
      sender_->writeToBuffer({ Qcode::Qs561, "" });
      sender_->flushBuffer();

      EXPECT_EQ(g_dbp.at(gf_qcodeIndex(Qcode::Qh78)), 99);
      EXPECT_EQ(finishWire(),
        "Qh78=-2\r\n"
        "Qs109=1;0;-3; \r\n"
        "Qi34=-15\r\n"
        "Qi130=1\r\n"
        "Qs561=\r\n"
        "exit\r\n");
    }

    TEST_F(ToPsxClientTest, PreservesQhSwitchStatusWhileReplacingTheActionBit) {
      auto& state = g_dbp.at(gf_qcodeIndex(Qcode::Qh69));
      state = 0x29;

      sender_->writeToBuffer({ Qcode::Qh69, 0 });
      sender_->flushBuffer();
      EXPECT_EQ(state, 0x28);

      sender_->writeToBuffer({ Qcode::Qh69, 1 });
      sender_->flushBuffer();
      EXPECT_EQ(state, 0x29);

      EXPECT_EQ(finishWire(), "Qh69=40\r\nQh69=41\r\nexit\r\n");
    }

    TEST_F(ToPsxClientTest, CombinesActionAndStatusBitsUsingEachSwitchMask) {
      auto& elt = g_dbp.at(gf_qcodeIndex(Qcode::Qh224));
      auto& fire = g_dbp.at(gf_qcodeIndex(Qcode::Qh275));
      auto& evac = g_dbp.at(gf_qcodeIndex(Qcode::Qh424));
      elt = 0x200B;
      fire = 0xB5;
      evac = 0x07;

      sender_->writeToBuffer({ Qcode::Qh224, 2 });
      sender_->writeToBuffer({ Qcode::Qh275, 2 });
      sender_->writeToBuffer({ Qcode::Qh424, 0 });
      sender_->flushBuffer();

      EXPECT_EQ(elt, 0x200A);
      EXPECT_EQ(fire, 0x16);
      EXPECT_EQ(evac, 0x06);
      EXPECT_EQ(finishWire(), "Qh224=8202\r\nQh275=22\r\nQh424=6\r\nexit\r\n");
    }

    TEST_F(ToPsxClientTest, KeepsCduSelectionLocalAndOmitsCodesOutsideTheWireRanges) {
      sender_->writeToBuffer({ Qcode::Qh998, 1 });
      sender_->writeToBuffer(Qcode::QsSIZE);
      sender_->writeToBuffer(Qcode::QhSIZE);
      sender_->writeToBuffer(Qcode::QiSIZE);
      sender_->flushBuffer();

      EXPECT_FALSE(*g_CfgCduLScreen);
      EXPECT_TRUE(*g_CfgCduCScreen);
      EXPECT_FALSE(*g_CfgCduRScreen);
      EXPECT_EQ(finishWire(), "exit\r\n");
    }

    TEST_F(ToPsxClientTest, ReleasesCduClearKeysInOrderOnTheTickAfterTheirPressesAreSent) {
      sender_->writeToBuffer({ Qcode::Qh78, RotaryDelta{16, 16} });
      sender_->writeToBuffer({ Qcode::Qh78, RotaryDelta{5, 16} });
      sender_->writeToBuffer({ Qcode::Qh401, 39, QcodeValueData::AfterSend::ReleaseCduClear });
      sender_->writeToBuffer({ Qcode::Qh403, 39, QcodeValueData::AfterSend::ReleaseCduClear });
      sender_->writeToBuffer({ Qcode::Qh78, RotaryDelta{4, 16} });

      sender_->sendCduClearReleases();
      sender_->flushBuffer();
      EXPECT_TRUE(sender_->hasBufferedUpdates());

      sender_->sendCduClearReleases();
      sender_->flushBuffer();
      EXPECT_TRUE(sender_->hasBufferedUpdates());

      sender_->sendCduClearReleases();
      sender_->flushBuffer();
      EXPECT_FALSE(sender_->hasBufferedUpdates());
      EXPECT_EQ(finishWire(), "Qh78=16\r\nQh78=5\r\nQh401=39\r\nQh403=39\r\n"
        "Qh401=-1\r\nQh403=-1\r\nQh78=4\r\nexit\r\n");
    }

    TEST_F(ToPsxClientTest, SendsDemandRequestsForQiAndQsOnly) {
      sender_->demandFor(Qcode::Qi33);
      sender_->demandFor(Qcode::Qs458);
      EXPECT_THROW(sender_->demandFor(Qcode::Qh78), std::invalid_argument);
      EXPECT_THROW(sender_->demandFor(Qcode::QsSIZE), std::invalid_argument);
      EXPECT_THROW(sender_->demandFor(Qcode::QiSIZE), std::invalid_argument);

      EXPECT_EQ(finishWire(), "demand=Qi33\r\ndemand=Qs458\r\nexit\r\n");
    }

    TEST_F(ToPsxClientTest, RejectsExpandedVariablesInTheOutgoingQueue) {
      sender_->writeToBuffer({ Qcode::RcpLa, 1 });

      EXPECT_THROW(sender_->flushBuffer(), std::runtime_error);
      EXPECT_EQ(finishWire(), "exit\r\n");
    }

    TEST_F(ToPsxClientTest, SendsLargeBatchesWithoutLosingOrReorderingMessages) {
      std::string expected;
      for (int32_t value = 0; value <= 500; ++value) {
        sender_->writeToBuffer({ Qcode::Qi35, value });
        expected += "Qi35=" + std::to_string(value) + "\r\n";
      }
      sender_->flushBuffer();

      EXPECT_EQ(finishWire(), expected + "exit\r\n");
    }
  }
}
