#include "display_test_fixture.hpp"
#include "siocclients.hpp"
#include "vars.hpp"

#include <format>

namespace nwk {
  namespace {
    using test::Output;

    constexpr std::int32_t kThreeDigitBlank = 0xAAA;
    constexpr std::int32_t kFiveDigitBlank = 0xA'AAAA;
    const std::vector<Output> kBlankDisplays{
      { Qcode::Qi32, kThreeDigitBlank }, { Qcode::Qi33, kThreeDigitBlank },
      { Qcode::Qi34, kFiveDigitBlank }, { Qcode::Qi35, kFiveDigitBlank },
    };
    const std::vector<Output> kSegmentTestDisplays{
      { Qcode::Qi32, 0x1888 }, { Qcode::Qi33, 0x888 },
      { Qcode::Qi34, 0x8'8888 }, { Qcode::Qi35, 0x8'8888 },
    };
    const std::vector<Output> kInitialDisplays{
      { Qcode::Qi32, 0x250 }, { Qcode::Qi33, 0x005 },
      { Qcode::Qi34, 0xA'B900 }, { Qcode::Qi35, 0xA'3500 },
    };

    class McpDisplayTest : public test::DisplayReceiveFixture {
    protected:
      void receiveInitialValues() {
        receive({ "Qi35=35\r\n", "Qi32=250\r\n", "Qh69=8\r\n", "Qi34=-9\r\n", "Qi33=5\r\n" });
      }

      void expectBufferedDisplayUpdates(const QcodeSet& windows) {
        for (const auto& display : kInitialDisplays) {
          const auto code = display.first;
          EXPECT_EQ(receiver_.hasBufferedUpdate(code), windows.contains(code)) << "Qi" << gf_qcodeNumber(code, Qcode::Qi0);
        }
        EXPECT_EQ(receiver_.hasBufferedUpdate(Qcode::Qi12), !windows.empty());
        EXPECT_EQ(receiver_.hasBufferedUpdate(Qcode::Qi36), !windows.empty());
        EXPECT_EQ(receiver_.hasBufferedUpdate(Qcode::Qh69), windows.contains(Qcode::Qi34));
      }

      void expectEncoderDeltas(const Qcode encoder, const Qcode display) {
        ASSERT_NO_FATAL_FAILURE(startReceiver({ encoder, display }));
        FromSiocClient fromSioc;
        fromSioc.initInicio({ encoder }, pool());
        ASSERT_FALSE(gf_getIFRData().has_value());

        for (const int update : { 0, -1, 0, 1 }) {
          fromSioc.decodeMessage(std::format("Arn.Resp:{}={}:\r\n", gf_qcodeIndex(encoder), update));
        }
        fromSioc.flushBuffer();

        std::vector<Output> deltas;
        while (const auto delta = gf_getIFRData()) {
          deltas.emplace_back(delta->qcode, delta->numericValue());
        }
        const std::vector<Output> expected{ { encoder, 1 }, { encoder, -1 } };
        EXPECT_EQ(deltas, expected);
      }

      void expectOutput(const std::vector<Output>& expected) {
        EXPECT_EQ(flushAndCheckDisplays(), expected);
      }
    };

    TEST_F(McpDisplayTest, SpeedSetsMachPointAndBlanksAtTheThresholds) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi32 }));
      receive({ "Qi12=1\r\n", "Qi36=1\r\n", "Qi32=400\r\n" });
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qi12));
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qi36));
      expectOutput({ { Qcode::Qi32, 0x400 } });

      receive({ "Qi32=401\r\n" });
      expectOutput({ { Qcode::Qi32, 0x1401 } });

      receive({ "Qi32=950\r\n" });
      expectOutput({ { Qcode::Qi32, 0x1950 } });

      receive({ "Qi32=951\r\n" });
      expectOutput({ { Qcode::Qi32, kThreeDigitBlank } });

      receive({ "Qi32=250\r\n" });
      expectOutput({ { Qcode::Qi32, 0x250 } });
    }

    TEST_F(McpDisplayTest, HeadingAndAltitudeKeepTheirOwnDigitFormats) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi33, Qcode::Qi35 }));
      receive({ "Qi12=1\r\n", "Qi36=1\r\n", "Qi33=0\r\n", "Qi35=0\r\n" });
      expectOutput({ { Qcode::Qi33, 0x000 }, { Qcode::Qi35, 0x0'0000 } });

      receive({ "Qi35=1\r\n", "Qi33=5\r\n" });
      expectOutput({ { Qcode::Qi33, 0x005 }, { Qcode::Qi35, 0xA'A100 } });

      receive({ "Qi33=359\r\n", "Qi35=35\r\n" });
      expectOutput({ { Qcode::Qi33, 0x359 }, { Qcode::Qi35, 0xA'3500 } });

      receive({ "Qi35=500\r\n" });
      expectOutput({ { Qcode::Qi35, 0x5'0000 } });
    }

    TEST_F(McpDisplayTest, SpeedEncoderQueuesOneDeltaPerNonzeroSiocUpdate) {
      expectEncoderDeltas(Qcode::Qh77, Qcode::Qi32);
    }

    TEST_F(McpDisplayTest, HeadingEncoderQueuesOneDeltaPerNonzeroSiocUpdate) {
      expectEncoderDeltas(Qcode::Qh78, Qcode::Qi33);
    }

    TEST_F(McpDisplayTest, VerticalSpeedEncoderQueuesOneDeltaPerNonzeroSiocUpdate) {
      expectEncoderDeltas(Qcode::Qh79, Qcode::Qi34);
    }

    TEST_F(McpDisplayTest, AltitudeEncoderQueuesOneDeltaPerNonzeroSiocUpdate) {
      expectEncoderDeltas(Qcode::Qh80, Qcode::Qi35);
    }

    TEST_F(McpDisplayTest, VerticalSpeedFormatsSignedValuesAndUsesOnlyTheEngagedBit) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi34 }));
      receive({ "Qi12=1\r\n", "Qi36=1\r\n", "Qh69=1\r\n", "Qi34=-9\r\n" });
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qh69));
      expectOutput({ { Qcode::Qi34, kFiveDigitBlank } });

      receive({ "Qh69=9\r\n" });
      expectOutput({ { Qcode::Qi34, 0xA'B900 } });

      receive({ "Qi34=-10\r\n" });
      expectOutput({ { Qcode::Qi34, 0xB'1000 } });

      receive({ "Qi34=-80\r\n" });
      expectOutput({ { Qcode::Qi34, 0xB'8000 } });

      receive({ "Qi34=0\r\n" });
      expectOutput({ { Qcode::Qi34, 0xA'0000 } });

      receive({ "Qi34=60\r\n" });
      expectOutput({ { Qcode::Qi34, 0xA'6000 } });

      receive({ "Qh69=1\r\n" });
      expectOutput({ { Qcode::Qi34, kFiveDigitBlank } });

      receive({ "Qi34=15\r\n" });
      expectOutput({});

      receive({ "Qh69=8\r\n" });
      expectOutput({ { Qcode::Qi34, 0xA'1500 } });
    }

    TEST_F(McpDisplayTest, LcdBlankingAndSegmentTestPreserveTheLatestValues) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi32, Qcode::Qi33, Qcode::Qi34, Qcode::Qi35 }));
      receive({ "Qi12=1\r\n", "Qi36=1\r\n" });
      receiveInitialValues();
      expectOutput(kInitialDisplays);

      receive({ "Qi36=0\r\n" });
      expectOutput(kBlankDisplays);

      receive({ "Qi35=500\r\n", "Qi32=485\r\n", "Qh69=0\r\n", "Qi34=-15\r\n", "Qi33=90\r\n" });
      expectOutput({});

      receive({ "Qi36=2\r\n" });
      expectOutput(kSegmentTestDisplays);

      receive({ "Qi36=1\r\n" });
      expectOutput({
        { Qcode::Qi32, 0x1485 }, { Qcode::Qi33, 0x090 },
        { Qcode::Qi34, kFiveDigitBlank }, { Qcode::Qi35, 0x5'0000 },
      });

      receive({ "Qh69=8\r\n" });
      expectOutput({ { Qcode::Qi34, 0xB'1500 } });

      receive({ "Qi36=0\r\n" });
      expectOutput(kBlankDisplays);

      receive({ "Qi36=1\r\n" });
      expectOutput({
        { Qcode::Qi32, 0x1485 }, { Qcode::Qi33, 0x090 },
        { Qcode::Qi34, 0xB'1500 }, { Qcode::Qi35, 0x5'0000 },
      });
    }

    TEST_F(McpDisplayTest, NormalLcdValuesAreIndependentOfMessageOrderWithinAFlush) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi32, Qcode::Qi33, Qcode::Qi34, Qcode::Qi35 }));
      const std::initializer_list<std::string_view> messageOrders[]{
        { "Qi12=1\r\n", "Qi36=1\r\n", "Qh69=8\r\n", "Qi32=485\r\n", "Qi33=90\r\n", "Qi34=-15\r\n", "Qi35=500\r\n" },
        { "Qi35=500\r\n", "Qi34=-15\r\n", "Qi33=90\r\n", "Qi32=485\r\n", "Qh69=8\r\n", "Qi36=1\r\n", "Qi12=1\r\n" },
        { "Qi32=485\r\n", "Qh69=8\r\n", "Qi35=500\r\n", "Qi12=1\r\n", "Qi34=-15\r\n", "Qi36=1\r\n", "Qi33=90\r\n" },
      };

      for (const auto& messages : messageOrders) {
        SCOPED_TRACE(testing::PrintToString(messages));

        receive({ "Qi12=0\r\n", "Qi36=2\r\n" });
        receiveInitialValues();
        receive({ "Qh69=0\r\n" });
        expectOutput({
          { Qcode::Qi32, 0x250 }, { Qcode::Qi33, 0x005 },
          { Qcode::Qi34, kFiveDigitBlank }, { Qcode::Qi35, 0xA'3500 },
        });

        receive(messages);
        expectOutput({
          { Qcode::Qi32, 0x1485 }, { Qcode::Qi33, 0x090 },
          { Qcode::Qi34, 0xB'1500 }, { Qcode::Qi35, 0x5'0000 },
        });
      }
    }

    TEST_F(McpDisplayTest, BlankingKeepsTheLatestValuesAcrossInterleavedFlushes) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi32, Qcode::Qi33, Qcode::Qi34, Qcode::Qi35 }));
      receive({ "Qi12=1\r\n", "Qi36=1\r\n" });
      receiveInitialValues();
      expectOutput(kInitialDisplays);

      receive({ "Qi32=485\r\n", "Qh69=0\r\n", "Qi36=0\r\n", "Qi34=-15\r\n" });
      expectOutput(kBlankDisplays);

      receive({ "Qi35=185\r\n", "Qi34=6\r\n", "Qh69=8\r\n", "Qi33=90\r\n" });
      expectOutput({});

      receive({ "Qh69=0\r\n", "Qi32=310\r\n", "Qi36=0\r\n", "Qi34=-24\r\n", "Qi35=275\r\n" });
      expectOutput({});

      receive({ "Qi36=1\r\n", "Qi33=278\r\n", "Qi35=350\r\n" });
      expectOutput({
        { Qcode::Qi32, 0x310 }, { Qcode::Qi33, 0x278 },
        { Qcode::Qi35, 0x3'5000 },
      });
      expectDisplays(std::array{ 0x310, 0x278, kFiveDigitBlank, 0x3'5000 });

      receive({ "Qh69=8\r\n" });
      expectOutput({ { Qcode::Qi34, 0xB'2400 } });
    }

    TEST_F(McpDisplayTest, SegmentTestKeepsTheLatestValuesAcrossInterleavedFlushes) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi32, Qcode::Qi33, Qcode::Qi34, Qcode::Qi35 }));
      receive({ "Qi12=1\r\n", "Qi36=1\r\n" });
      receiveInitialValues();
      expectOutput(kInitialDisplays);

      receive({ "Qi36=0\r\n", "Qi33=42\r\n", "Qi36=2\r\n", "Qh69=0\r\n", "Qi35=175\r\n" });
      expectOutput(kSegmentTestDisplays);

      receive({ "Qh69=8\r\n", "Qi34=-12\r\n", "Qi32=435\r\n", "Qi36=2\r\n" });
      expectOutput({});

      receive({ "Qi32=528\r\n", "Qi34=-18\r\n", "Qh69=0\r\n", "Qi33=307\r\n", "Qi35=325\r\n" });
      expectOutput({});

      receive({ "Qi35=280\r\n", "Qi34=21\r\n", "Qh69=8\r\n", "Qi36=1\r\n" });
      expectOutput({
        { Qcode::Qi32, 0x1528 }, { Qcode::Qi33, 0x307 },
        { Qcode::Qi34, 0xA'2100 }, { Qcode::Qi35, 0x2'8000 },
      });
    }

    TEST_F(McpDisplayTest, LedWindowsKeepShowingValuesInLcdBlankingAndSegmentTestModes) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi32, Qcode::Qi33, Qcode::Qi34, Qcode::Qi35 }));
      receive({ "Qi12=0\r\n", "Qi36=0\r\n" });
      receiveInitialValues();
      expectOutput(kInitialDisplays);

      receive({ "Qi36=2\r\n" });
      expectOutput({});

      receive({ "Qi12=1\r\n" });
      expectOutput(kSegmentTestDisplays);

      receive({ "Qi12=0\r\n" });
      expectOutput(kInitialDisplays);
    }

    TEST_F(McpDisplayTest, NoSiocDisplayOutputWithoutRegisteredMcpWindows) {
      // Keep an unrelated variable registered so the real configuration and SIOC path stay active.
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi37 }));

      receive({ "Qi12=1\r\n", "Qi36=1\r\n" });
      receiveInitialValues();
      expectBufferedDisplayUpdates({});
      expectOutput({});

      receive({ "Qi35=275\r\n", "Qi36=0\r\n", "Qi32=485\r\n", "Qh69=0\r\n", "Qi34=-24\r\n", "Qi33=278\r\n" });
      expectBufferedDisplayUpdates({});
      expectOutput({});

      receive({ "Qi36=2\r\n", "Qi34=21\r\n", "Qi37=1\r\n", "Qi33=307\r\n", "Qh69=8\r\n", "Qi32=310\r\n", "Qi35=325\r\n" });
      expectBufferedDisplayUpdates({});
      expectOutput({ { Qcode::Qi37, 1 } });
    }

    class McpSingleWindowReceiveTest : public McpDisplayTest {
    protected:
      void expectSingleWindowUpdates(const Qcode window, const std::int32_t latestValue) {
        ASSERT_NO_FATAL_FAILURE(startReceiver({ window }));
        const auto index = gf_qcodeNumber(window, Qcode::Qi32);

        receive({ "Qi12=1\r\n", "Qi36=1\r\n" });
        receiveInitialValues();
        expectBufferedDisplayUpdates({ window });
        expectOutput({ kInitialDisplays.at(index) });

        receive({ "Qi34=-15\r\n", "Qh69=0\r\n", "Qi35=185\r\n", "Qi36=0\r\n", "Qi32=485\r\n", "Qi33=90\r\n" });
        expectOutput({ kBlankDisplays.at(index) });

        receive({ "Qi36=2\r\n" });
        expectOutput({ kSegmentTestDisplays.at(index) });

        receive({ "Qi35=275\r\n", "Qi32=310\r\n", "Qh69=8\r\n", "Qi34=-24\r\n", "Qi33=278\r\n" });
        expectOutput({});

        receive({ "Qi12=0\r\n" });
        expectOutput({ { window, latestValue } });

        receive({ "Qi12=1\r\n" });
        expectOutput({ kSegmentTestDisplays.at(index) });

        receive({ "Qi36=1\r\n" });
        expectOutput({ { window, latestValue } });
      }
    };

    TEST_F(McpSingleWindowReceiveTest, SpeedOnly) {
      expectSingleWindowUpdates(Qcode::Qi32, 0x310);
    }

    TEST_F(McpSingleWindowReceiveTest, HeadingOnly) {
      expectSingleWindowUpdates(Qcode::Qi33, 0x278);
    }

    TEST_F(McpSingleWindowReceiveTest, VerticalSpeedOnly) {
      ASSERT_NO_FATAL_FAILURE(expectSingleWindowUpdates(Qcode::Qi34, 0xB'2400));

      receive({ "Qh69=0\r\n", "Qi34=21\r\n" });
      expectOutput({ { Qcode::Qi34, kFiveDigitBlank } });

      receive({ "Qh69=8\r\n" });
      expectOutput({ { Qcode::Qi34, 0xA'2100 } });
    }

    TEST_F(McpSingleWindowReceiveTest, AltitudeOnly) {
      expectSingleWindowUpdates(Qcode::Qi35, 0x2'7500);
    }

    class McpMultipleWindowReceiveTest : public McpDisplayTest {
    protected:
      void expectUpdatesFor(const QcodeSet& windows) {
        ASSERT_NO_FATAL_FAILURE(startReceiver(windows));

        receive({ "Qi12=1\r\n", "Qi36=1\r\n" });
        receiveInitialValues();
        expectBufferedDisplayUpdates(windows);
        expectRegisteredOutput(windows, kInitialDisplays);

        receive({ "Qi35=275\r\n" });
        expectRegisteredOutput(windows, { { Qcode::Qi35, 0x2'7500 } });

        receive({ "Qi32=485\r\n" });
        expectRegisteredOutput(windows, { { Qcode::Qi32, 0x1485 } });

        receive({ "Qi34=-15\r\n" });
        expectRegisteredOutput(windows, { { Qcode::Qi34, 0xB'1500 } });

        receive({ "Qi33=278\r\n" });
        expectRegisteredOutput(windows, { { Qcode::Qi33, 0x278 } });

        receive({ "Qh69=0\r\n" });
        expectRegisteredOutput(windows, { { Qcode::Qi34, kFiveDigitBlank } });

        receive({ "Qi34=-24\r\n" });
        expectOutput({});

        receive({ "Qh69=8\r\n" });
        expectRegisteredOutput(windows, { { Qcode::Qi34, 0xB'2400 } });

        receive({ "Qi36=0\r\n" });
        expectRegisteredOutput(windows, kBlankDisplays);

        receive({ "Qi34=21\r\n", "Qi33=307\r\n", "Qi32=310\r\n", "Qi35=325\r\n" });
        expectOutput({});

        receive({ "Qi36=2\r\n" });
        expectRegisteredOutput(windows, kSegmentTestDisplays);

        const std::vector<Output> latestValues{
          { Qcode::Qi32, 0x310 }, { Qcode::Qi33, 0x307 },
          { Qcode::Qi34, 0xA'2100 }, { Qcode::Qi35, 0x3'2500 },
        };
        receive({ "Qi12=0\r\n" });
        expectRegisteredOutput(windows, latestValues);

        receive({ "Qi12=1\r\n" });
        expectRegisteredOutput(windows, kSegmentTestDisplays);

        receive({ "Qi36=1\r\n" });
        expectRegisteredOutput(windows, latestValues);
      }

    private:
      void expectRegisteredOutput(const QcodeSet& windows, const std::vector<Output>& outputs) {
        std::vector<Output> expected;
        for (const auto& output : outputs) {
          if (windows.contains(output.first)) {
            expected.push_back(output);
          }
        }
        expectOutput(expected);
      }
    };

    TEST_F(McpMultipleWindowReceiveTest, SpeedAndHeading) {
      expectUpdatesFor({ Qcode::Qi32, Qcode::Qi33 });
    }

    TEST_F(McpMultipleWindowReceiveTest, SpeedAndVerticalSpeed) {
      expectUpdatesFor({ Qcode::Qi32, Qcode::Qi34 });
    }

    TEST_F(McpMultipleWindowReceiveTest, SpeedAndAltitude) {
      expectUpdatesFor({ Qcode::Qi32, Qcode::Qi35 });
    }

    TEST_F(McpMultipleWindowReceiveTest, HeadingAndVerticalSpeed) {
      expectUpdatesFor({ Qcode::Qi33, Qcode::Qi34 });
    }

    TEST_F(McpMultipleWindowReceiveTest, HeadingAndAltitude) {
      expectUpdatesFor({ Qcode::Qi33, Qcode::Qi35 });
    }

    TEST_F(McpMultipleWindowReceiveTest, VerticalSpeedAndAltitude) {
      expectUpdatesFor({ Qcode::Qi34, Qcode::Qi35 });
    }

    TEST_F(McpMultipleWindowReceiveTest, SpeedHeadingAndVerticalSpeed) {
      expectUpdatesFor({ Qcode::Qi32, Qcode::Qi33, Qcode::Qi34 });
    }

    TEST_F(McpMultipleWindowReceiveTest, SpeedHeadingAndAltitude) {
      expectUpdatesFor({ Qcode::Qi32, Qcode::Qi33, Qcode::Qi35 });
    }

    TEST_F(McpMultipleWindowReceiveTest, SpeedVerticalSpeedAndAltitude) {
      expectUpdatesFor({ Qcode::Qi32, Qcode::Qi34, Qcode::Qi35 });
    }

    TEST_F(McpMultipleWindowReceiveTest, HeadingVerticalSpeedAndAltitude) {
      expectUpdatesFor({ Qcode::Qi33, Qcode::Qi34, Qcode::Qi35 });
    }
  }
}
