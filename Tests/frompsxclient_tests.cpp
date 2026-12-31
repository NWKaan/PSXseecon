#include "display_test_fixture.hpp"
#include "exceptions.hpp"

#include <gsl/util>

#include <format>
#include <stdexcept>

namespace nwk {
  namespace {
    using test::Output;

    class FromPsxClientTest : public test::DisplayReceiveFixture {
    protected:
      auto psxValue(Qcode code) const -> int32_t {
        return g_dbp.at(gf_qcodeIndex(code));
      }

      void expectOutput(const std::vector<Output>& expected) {
        EXPECT_EQ(flushAndCheckDisplays(), expected);
      }
    };

    TEST_F(FromPsxClientTest, RoutesInterleavedQhQiAndQsUpdatesToRegisteredOutputs) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({
        Qcode::AutobrVirtual, Qcode::Qi219, Qcode::BldAirDuctL, Qcode::BldAirDuctR,
      }));
      receive({ "Qi219=-45\n", "Qh134=2\r\n", "Qs428= \t22 ; 33;44 ;\r\n" });

      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qi219));
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qh134));
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::BldAirDuctL));
      EXPECT_EQ(psxValue(Qcode::Qi219), 0);
      EXPECT_EQ(psxValue(Qcode::Qh134), 0);

      expectOutput({
        { Qcode::Qi219, -45 }, { Qcode::AutobrVirtual, 2 },
        { Qcode::BldAirDuctL, 22 }, { Qcode::BldAirDuctR, 44 },
      });
      EXPECT_EQ(psxValue(Qcode::Qh134), 2);
      EXPECT_EQ(psxValue(Qcode::Qi219), -45);
      EXPECT_EQ(psxValue(Qcode::BldAirDuctC), 33);
    }

    TEST_F(FromPsxClientTest, BuffersRegisteredQhValuesAndIgnoresUnregisteredQhQiAndQs) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qh78, Qcode::Qi219 }));
      receive({ "Qh79=9\r\n", "Qi218=8\r\n", "Qs428=22;33;44;\r\n", "Qh78=-2\r\n" });

      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qh78));
      EXPECT_FALSE(receiver_.hasBufferedUpdate(Qcode::Qh79));
      EXPECT_FALSE(receiver_.hasBufferedUpdate(Qcode::Qi218));
      EXPECT_FALSE(receiver_.hasBufferedUpdate(Qcode::BldAirDuctL));
      expectOutput({});

      EXPECT_EQ(psxValue(Qcode::Qh78), -2);
      EXPECT_EQ(psxValue(Qcode::Qh79), 0);
      EXPECT_EQ(psxValue(Qcode::Qi218), 0);
      EXPECT_EQ(psxValue(Qcode::BldAirDuctL), 0);
    }

    TEST_F(FromPsxClientTest, KeepsTheRawQsPayloadForRegisteredSettings) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::MfAilLockout }));
      auto& registered = g_str.at(gf_qcodeIndex(Qcode::Qs137));
      auto& unregistered = g_str.at(gf_qcodeIndex(Qcode::Qs138));
      auto oldRegistered = registered;
      auto oldUnregistered = unregistered;
      const auto restore = gsl::finally([&] {
        registered = std::move(oldRegistered);
        unregistered = std::move(oldUnregistered);
      });
      unregistered = "previous";

      receive({ "Qs137=1;6; note=value  \r\n", "Qs138=0;6;0\r\n" });
      EXPECT_EQ(registered, "1;6; note=value  ");
      EXPECT_EQ(unregistered, "previous");
      expectOutput({});
    }

    TEST_F(FromPsxClientTest, RequestsDemandSourcesAndDecodesFixedWidthAndDelimitedQs) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({
        Qcode::Qi211, Qcode::Qi274, Qcode::AilOutbLeft, Qcode::RudderLow,
        Qcode::PhysOAT, Qcode::CompWndDir, Qcode::Qi219,
      }));
      const QcodeVector expectedDemand{ Qcode::Qi211, Qcode::Qi274, Qcode::Qs480, Qcode::Qs483 };
      EXPECT_EQ(receiver_.demandCodes(), expectedDemand);

      receive({ "Qs480=15221815151717153232\r\n", "Qs483=315; -71; -40; 309; 10; -14;\n" });
      expectOutput({
        { Qcode::AilOutbLeft, 15 }, { Qcode::RudderLow, 32 },
        { Qcode::PhysOAT, -71 }, { Qcode::CompWndDir, 309 },
      });
      EXPECT_EQ(psxValue(Qcode::AilInbLeft), 22);
      EXPECT_EQ(psxValue(Qcode::MagVar), -14);
    }

    TEST_F(FromPsxClientTest, IgnoresMalformedHeadersOutOfRangeCodesAndIncompleteLines) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qh78, Qcode::Qi219, Qcode::BldAirDuctL }));
      receive({
        "", "\r\n", "\n", "Q\r\n", "Qx219=1\r\n", "Qi=1\r\n", "Qh-78=1\r\n",
        "Qi219x=1\r\n", "Qs428:22;33;44;\r\n", "Qi219=1\rQi219=2\r\n",
        "Qh431=bad\r\n", "Qi275=bad\r\n", "Qs562=bad\r\n", "Qi4294967296=bad\r\n",
        "Qi219=-45",
      });

      EXPECT_FALSE(receiver_.hasBufferedUpdates());
      expectOutput({});
      EXPECT_EQ(psxValue(Qcode::Qi219), 0);
      EXPECT_EQ(psxValue(Qcode::Qh78), 0);
      EXPECT_EQ(psxValue(Qcode::BldAirDuctL), 0);
    }

    TEST_F(FromPsxClientTest, SkipsInvalidNumericQhAndQiValuesAndContinuesInTheSameBatch) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qh78, Qcode::Qi219 }));
      for (const auto line : {
        "Qh78=\r\n", "Qh78=12x\r\n", "Qh78=2147483648\r\n",
        "Qi219=bad\r\n", "Qi219=3.0\r\n", "Qi219=-2147483649\r\n",
      }) {
        SCOPED_TRACE(line);
        EXPECT_NO_THROW(receive({ line }));
        EXPECT_FALSE(receiver_.hasBufferedUpdates());
      }

      receive({ "Qi219=31\r\n", "Qh78=bad\r\n", "Qi219=invalid\r\n", "Qh78=-1\r\n", "Qi219=32\r\n" });
      expectOutput({ { Qcode::Qi219, 31 }, { Qcode::Qi219, 32 } });
      EXPECT_EQ(psxValue(Qcode::Qh78), -1);
    }

    TEST_F(FromPsxClientTest, IgnoresQsRowsWithWrongFieldCountsOrPlaceholderData) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::BldAirDuctL, Qcode::AilOutbLeft, Qcode::PhysIAS }));
      receive({
        "Qs428=22;33;\r\n", "Qs428=22;33;44;55;\r\n",
        "Qs480=1522181515171715\r\n", "Qs480=#5221815151717153232\r\n",
        "Qs483=315;-71;-40;309;10;\r\n",
      });

      EXPECT_FALSE(receiver_.hasBufferedUpdates());
      expectOutput({});
    }

    TEST_F(FromPsxClientTest, RejectsMalformedNumericQsRowsWithoutApplyingAnyFields) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::BldAirDuctL, Qcode::AilOutbLeft, Qcode::PhysIAS }));
      receive({ "Qs428=22;33;44;\r\n", "Qs480=15221815151717153232\r\n", "Qs483=315;-71;-40;309;10;-14;\r\n" });
      expectOutput({ { Qcode::BldAirDuctL, 22 }, { Qcode::AilOutbLeft, 15 }, { Qcode::PhysIAS, 315 } });

      receive({
        "Qs428=99;bad;11;\r\n",
        "Qs480=24xx1815151717153232\r\n",
        "Qs483=400;-71;-40;309;10;2147483648;\r\n",
      });

      EXPECT_FALSE(receiver_.hasBufferedUpdates());
      expectOutput({});
      EXPECT_EQ(psxValue(Qcode::BldAirDuctL), 22);
      EXPECT_EQ(psxValue(Qcode::AilOutbLeft), 15);
      EXPECT_EQ(psxValue(Qcode::PhysIAS), 315);
    }

    TEST_F(FromPsxClientTest, KeepsPreviousEfisPressureIfTheModeIsInvalid) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::EfisActLhPa, Qcode::EfisActLBaro }));
      receive({ "Qs448=R-1;-101;0;101325;2;-1;-1;2600110000110c\r\n" });
      expectOutput({ { Qcode::EfisActLhPa, 101325 }, { Qcode::EfisActLBaro, 2 } });

      receive({ "Qs448=R-1;-101;0;99800;bad;-1;-1;2600110000110c\r\n" });
      expectOutput({});
      EXPECT_EQ(psxValue(Qcode::EfisActLhPa), 101325);
      EXPECT_EQ(psxValue(Qcode::EfisActLBaro), 2);
    }

    TEST_F(FromPsxClientTest, KeepsBothRcpFrequenciesIfEitherFieldIsMalformedOrMissing) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::RcpLa, Qcode::RcpLs, Qcode::Qi219 }));
      receive({ "Qs458=118.000123.450;\r\n" });
      receiver_.flushBuffer();
      EXPECT_EQ(psxValue(Qcode::RcpLa), 118'000);
      EXPECT_EQ(psxValue(Qcode::RcpLs), 123'450);

      receive({ "Qs458=119.00012x.450;\r\n", "Qs458=120.000\r\n", "Qi219=32\r\n" });
      receiver_.flushBuffer();
      EXPECT_EQ(takeSiocOutput(), (std::vector<Output>{ { Qcode::Qi219, 32 } }));
      EXPECT_EQ(psxValue(Qcode::RcpLa), 118'000);
      EXPECT_EQ(psxValue(Qcode::RcpLs), 123'450);
    }

    TEST_F(FromPsxClientTest, KeepsPreviousFlightDataWhenALaterFieldIsInvalid) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::PitchRad, Qcode::Qi219 }));
      receive({ "Qs121=6619;0;0.1047695;35670084;481795;-0.51714;-1.78785\r\n" });
      expectOutput({ { Qcode::PitchRad, 6619 } });

      receive({ "Qs121=1234;0;0.1;35000000;481795;-0.5;bad\r\n", "Qs121=4321;0\r\n", "Qi219=32\r\n" });
      expectOutput({ { Qcode::Qi219, 32 } });
      EXPECT_EQ(psxValue(Qcode::PitchRad), 6619);
    }

    TEST_F(FromPsxClientTest, AcceptsCommaSeparatedCabinTemperaturePairsAndSkipsAnInvalidPair) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::CabTempTarFD, Qcode::CabTempActFD }));
      receive({ "Qs432=73,74;78,78;75,75;62,62;62,62;72,38;72,72;77,77;76,76;73,73;73,73;73,73;72,72;75;\r\n" });
      expectOutput({ { Qcode::CabTempTarFD, 73 }, { Qcode::CabTempActFD, 74 } });

      receive({ "Qs432=81,82;78,78;75,75;62,62;62,62;72,38;72,72;77,77;76,76;73,73;73,73;73,73;72,bad;75;\r\n" });
      expectOutput({});
      EXPECT_EQ(psxValue(Qcode::CabTempTarFD), 73);
      EXPECT_EQ(psxValue(Qcode::CabTempActFD), 74);
    }

    TEST_F(FromPsxClientTest, PropagatesTheDecodedQueueLimitForAValidNumericRow) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::BldAirDuctL }));
      for (std::size_t i = 0; i < Client::kMaxBufferedUpdates; ++i) {
        receiver_.writeToBuffer({ Qcode::BldAirDuctL, 22 });
      }
      receiver_.decodeMessage("Qs428=22;33;44;\r\n");
      EXPECT_THROW(receiver_.decodeBufferedMessages(), std::runtime_error);
    }

    TEST_F(FromPsxClientTest, IgnoresAnEmptyFuelQuantityRowAndAcceptsTheNextUpdate) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::TankMain1 }));
      EXPECT_NO_THROW(receive({ "Qs438=\r\n" }));
      EXPECT_FALSE(receiver_.hasBufferedUpdates());
      expectOutput({});

      receive({ "Qs438=d300272;493261;493261;300272;88296;88296;0;0;0;359413;2127;\r\n" });
      expectOutput({ { Qcode::TankMain1, 300272 } });
    }

    TEST_F(FromPsxClientTest, RejectsExcessPendingMessagesAndAppliesAcceptedRowsInOrder) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qh78 }));
      for (std::size_t i = 1; i < FromPSXClient::kMaxBufferedMessages; ++i) {
        receiver_.decodeMessage("Qh78=1\r\n");
      }
      receiver_.decodeMessage("Qh78=2\r\n");
      EXPECT_THROW(receiver_.decodeMessage("Qh78=3\r\n"), std::runtime_error);
      while (receiver_.decodeBufferedMessages() != 0) {
        receiver_.flushBuffer();
      }
      receiver_.flushBuffer();
      EXPECT_EQ(psxValue(Qcode::Qh78), 2);

      receive({ "Qh78=4\r\n" });
      receiver_.flushBuffer();
      EXPECT_EQ(psxValue(Qcode::Qh78), 4);
    }

    TEST_F(FromPsxClientTest, KeepsNewArrivalsBehindEarlierBatches) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi219 }));
      constexpr auto batchSize = FromPSXClient::kMaxMessagesPerBatch;
      constexpr auto initialCount = 2 * batchSize + 1;
      std::vector<Output> expected;
      for (std::size_t i = 0; i < initialCount; ++i) {
        const auto value = static_cast<std::int32_t>(i + 1);
        receiver_.decodeMessage(std::format("Qi219={}\r\n", value));
        expected.emplace_back(Qcode::Qi219, value);
      }

      EXPECT_EQ(receiver_.decodeBufferedMessages(), initialCount - batchSize);
      receiver_.flushBuffer();
      auto output = takeSiocOutput();
      EXPECT_EQ(output.size(), batchSize);

      receiver_.decodeMessage("Qi219=9000\r\n");
      expected.emplace_back(Qcode::Qi219, 9000);
      EXPECT_EQ(receiver_.decodeBufferedMessages(), 2U);
      receiver_.flushBuffer();
      const auto second = takeSiocOutput();
      EXPECT_EQ(second.size(), batchSize);
      output.insert(output.end(), second.begin(), second.end());

      EXPECT_EQ(receiver_.decodeBufferedMessages(), 0U);
      receiver_.flushBuffer();
      const auto tail = takeSiocOutput();
      EXPECT_EQ(tail.size(), 2U);
      output.insert(output.end(), tail.begin(), tail.end());
      EXPECT_EQ(output, expected);
    }

    TEST_F(FromPsxClientTest, BoundsPendingMessageBytesAndReusesCapacityAfterDecoding) {
      std::string message(ToTCPIPClient::kMaxReceivedLineBytes, 'x');
      message.front() = 'Q';
      message.back() = '\n';
      const auto bytesPerMessage = message.size() - 1;
      const auto count = FromPSXClient::kMaxBufferedMessageBytes / bytesPerMessage;
      for (std::size_t i = 0; i < count; ++i) {
        receiver_.decodeMessage(message);
      }
      EXPECT_THROW(receiver_.decodeMessage(message), std::runtime_error);
      EXPECT_NO_THROW(receiver_.decodeBufferedMessages());
      EXPECT_NO_THROW(receiver_.decodeMessage(message));
      EXPECT_NO_THROW(receiver_.decodeBufferedMessages());
    }

    TEST_F(FromPsxClientTest, SignalsPsxExitWithoutQueuingAValue) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi219 }));
      EXPECT_THROW(receiver_.decodeMessage("exit\r\n"), ExitPSXReceivedException);
      EXPECT_FALSE(receiver_.hasBufferedUpdates());
    }
  }
}
