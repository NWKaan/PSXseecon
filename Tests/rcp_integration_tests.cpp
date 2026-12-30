#include "display_test_fixture.hpp"

namespace nwk {
  namespace {
    using test::Output;

    constexpr std::array kWindows{ Qcode::RcpLa, Qcode::RcpLs, Qcode::RcpCa, Qcode::RcpCs, Qcode::RcpRa, Qcode::RcpRs };
    using Displays = std::array<std::int32_t, kWindows.size()>;
    constexpr Displays kInitialDisplays{ 0x0111'8025, 0x0112'3450, 0x02AA'2850, 0x02A1'8700, 0x0113'6975, 0x0112'1500 };
    constexpr std::int32_t kBlankDisplay = 0xAA'AAAA;
    constexpr std::int32_t kFailDisplay = 0xBB'BBBB;
    constexpr std::int32_t kLampTestDisplay = 0x0388'8888;

    class RcpReceiveFixture : public test::DisplayReceiveFixture {
    protected:
      void startReceiver(const QcodeSet& configuredDisplays) {
        ASSERT_NO_FATAL_FAILURE(DisplayReceiveFixture::startReceiver(configuredDisplays));
        g_dbp.at(gf_qcodeIndex(Qcode::gR7737d)) = 1;
        g_dbp.at(gf_qcodeIndex(Qcode::gDivAislePnlT144)) = 1;
      }

      void receiveInitialFrequencies() {
        receive({
          "Qs458=118.025" "123.450" ";\r\n",
          "Qi93=8\r\n",
          "Qs460=136.975" "121.500" ";\r\n",
          "Qi92=1\r\n",
          "Qs459=02.850 " "18.700 " ";\r\n",
          "Qi94=4\r\n",
        });
      }
    };

    class RcpReceiveTest : public RcpReceiveFixture {
    protected:
      void SetUp() override {
        startReceiver(QcodeSet(kWindows.begin(), kWindows.end()));
      }
    };

    TEST_F(RcpReceiveTest, DeliversInterleavedFrequenciesAndStatusToAllSixDisplays) {
      receiveInitialFrequencies();
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qi92));
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qi93));
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qi94));

      std::vector<Output> expected;
      for (std::size_t i = 0; i < kWindows.size(); ++i) {
        expected.emplace_back(kWindows[i], kInitialDisplays[i]);
      }
      EXPECT_EQ(flushAndCheckDisplays(), expected);
      expectDisplays(kInitialDisplays);
    }

    TEST_F(RcpReceiveTest, KeepsLatestFrequenciesWhileEachPanelHasAnIndependentStatus) {
      receiveInitialFrequencies();
      ASSERT_EQ(flushAndCheckDisplays().size(), kWindows.size());

      receive({
        "Qi92=4097\r\n",  // Left LCD blanking with the left VHF contact still closed.
        "Qs458=119.100" "120.250" ";\r\n",
        "Qs459=03.125 " "09.425 " ";\r\n",
        "Qi94=8196\r\n",  // Right lamp test.
        "Qs460=132.125" "125.700" ";\r\n",
        "Qi93=136\r\n",   // Center FAIL with the left HF contact still closed.
      });
      const std::vector<Output> specialOutputs{
        { Qcode::RcpLa, kBlankDisplay }, { Qcode::RcpLs, kBlankDisplay },
        { Qcode::RcpCa, kFailDisplay }, { Qcode::RcpCs, kFailDisplay },
        { Qcode::RcpRa, kLampTestDisplay }, { Qcode::RcpRs, kLampTestDisplay },
      };
      EXPECT_EQ(flushAndCheckDisplays(), specialOutputs);
      expectDisplays(Displays{ kBlankDisplay, kBlankDisplay, kFailDisplay, kFailDisplay, kLampTestDisplay, kLampTestDisplay });

      receive({
        "Qi94=4\r\n",
        "Qs459=04.300 " "09.875 " ";\r\n",
        "Qi92=1\r\n",
      });
      const std::vector<Output> recoveredVhfOutputs{
        { Qcode::RcpLa, 0x0111'9100 }, { Qcode::RcpLs, 0x0112'0250 },
        { Qcode::RcpRa, 0x0113'2125 }, { Qcode::RcpRs, 0x0112'5700 },
      };
      EXPECT_EQ(flushAndCheckDisplays(), recoveredVhfOutputs);
      expectDisplays(Displays{ 0x0111'9100, 0x0112'0250, kFailDisplay, kFailDisplay, 0x0113'2125, 0x0112'5700 });

      receive({ "Qi93=8\r\n" });
      const std::vector<Output> recoveredHfOutputs{ { Qcode::RcpCa, 0x02AA'4300 }, { Qcode::RcpCs, 0x02AA'9875 } };
      EXPECT_EQ(flushAndCheckDisplays(), recoveredHfOutputs);
      expectDisplays(Displays{ 0x0111'9100, 0x0112'0250, 0x02AA'4300, 0x02AA'9875, 0x0113'2125, 0x0112'5700 });
    }

    class McpRcpReceiveTest : public RcpReceiveFixture {
    protected:
      void SetUp() override {
        QcodeSet windows(kWindows.begin(), kWindows.end());
        windows.insert({ Qcode::Qi32, Qcode::Qi33, Qcode::Qi34, Qcode::Qi35 });
        startReceiver(windows);
      }
    };

    TEST_F(McpRcpReceiveTest, InterleavesValuesAndKeepsDisplayStatusIndependent) {
      receive({
        "Qi12=1\r\n",
        "Qs458=118.025" "123.450" ";\r\n",
        "Qi32=250\r\n",
        "Qi93=8\r\n",
        "Qi34=-9\r\n",
        "Qs460=136.975" "121.500" ";\r\n",
        "Qi36=1\r\n",
        "Qs459=02.850 " "18.700 " ";\r\n",
        "Qi33=5\r\n",
        "Qi92=1\r\n",
        "Qh69=8\r\n",
        "Qi94=4\r\n",
        "Qi35=35\r\n",
      });
      std::vector<Output> initial{
        { Qcode::Qi32, 0x250 }, { Qcode::Qi33, 0x005 },
        { Qcode::Qi34, 0xA'B900 }, { Qcode::Qi35, 0xA'3500 },
      };
      for (std::size_t i = 0; i < kWindows.size(); ++i) {
        initial.emplace_back(kWindows[i], kInitialDisplays[i]);
      }
      EXPECT_EQ(flushAndCheckDisplays(), initial);

      receive({
        "Qi35=500\r\n",
        "Qi92=4097\r\n",  // Left RCP blanking.
        "Qs458=119.100" "120.250" ";\r\n",
        "Qi32=485\r\n",
        "Qi36=0\r\n",    // MCP blanking.
        "Qs459=03.125 " "09.425 " ";\r\n",
        "Qi34=-15\r\n",
        "Qh69=0\r\n",
        "Qi33=90\r\n",
      });
      const std::vector<Output> blankingOutputs{
        { Qcode::Qi32, 0xAAA }, { Qcode::Qi33, 0xAAA },
        { Qcode::Qi34, 0xA'AAAA }, { Qcode::Qi35, 0xA'AAAA },
        { Qcode::RcpLa, kBlankDisplay }, { Qcode::RcpLs, kBlankDisplay },
        { Qcode::RcpCa, 0x02AA'3125 }, { Qcode::RcpCs, 0x02AA'9425 },
      };
      EXPECT_EQ(flushAndCheckDisplays(), blankingOutputs);

      receive({
        "Qi33=278\r\n",
        "Qs459=04.300 " "09.875 " ";\r\n",
        "Qi93=136\r\n",  // Center RCP FAIL.
        "Qi36=2\r\n",    // MCP segment test.
        "Qs460=132.125" "125.700" ";\r\n",
        "Qi35=275\r\n",
        "Qi94=8196\r\n", // Right RCP lamp test.
        "Qs458=121.225" "123.875" ";\r\n",
        "Qi32=528\r\n",
        "Qi92=1\r\n",
        "Qi34=-24\r\n",
      });
      const std::vector<Output> testPatternOutputs{
        { Qcode::Qi32, 0x1888 }, { Qcode::Qi33, 0x888 },
        { Qcode::Qi34, 0x8'8888 }, { Qcode::Qi35, 0x8'8888 },
        { Qcode::RcpLa, 0x0112'1225 }, { Qcode::RcpLs, 0x0112'3875 },
        { Qcode::RcpCa, kFailDisplay }, { Qcode::RcpCs, kFailDisplay },
        { Qcode::RcpRa, kLampTestDisplay }, { Qcode::RcpRs, kLampTestDisplay },
      };
      EXPECT_EQ(flushAndCheckDisplays(), testPatternOutputs);

      receive({
        "Qs460=129.775" "127.050" ";\r\n",
        "Qi34=21\r\n",
        "Qi94=4\r\n",
        "Qi36=1\r\n",
        "Qs459=05.150 " "10.200 " ";\r\n",
        "Qi35=325\r\n",
      });
      const std::vector<Output> recoveredMcpAndRightRcp{
        { Qcode::Qi32, 0x1528 }, { Qcode::Qi33, 0x278 },
        { Qcode::Qi34, 0xA'AAAA }, { Qcode::Qi35, 0x3'2500 },
        { Qcode::RcpRa, 0x0112'9775 }, { Qcode::RcpRs, 0x0112'7050 },
      };
      EXPECT_EQ(flushAndCheckDisplays(), recoveredMcpAndRightRcp);

      receive({ "Qi93=8\r\n", "Qh69=8\r\n" });
      const std::vector<Output> recoveredVsAndCenterRcp{
        { Qcode::Qi34, 0xA'2100 },
        { Qcode::RcpCa, 0x02AA'5150 }, { Qcode::RcpCs, 0x02A1'0200 },
      };
      EXPECT_EQ(flushAndCheckDisplays(), recoveredVsAndCenterRcp);
      expectDisplays(std::array{
        0x1528, 0x278, 0xA'2100, 0x3'2500,
        0x0112'1225, 0x0112'3875, 0x02AA'5150, 0x02A1'0200, 0x0112'9775, 0x0112'7050,
      });
    }

    struct RcpPanelTraffic {
      Qcode status;
      std::string_view blanked;
      std::string_view changedFrequencies;
      std::string_view visible;
      std::array<std::int32_t, 2> changedDisplays;
    };

    constexpr std::array kPanelTraffic{
      RcpPanelTraffic{ Qcode::Qi92, "Qi92=4097\r\n", "Qs458=119.100" "120.250" ";\r\n", "Qi92=1\r\n", { 0x0111'9100, 0x0112'0250 } },
      RcpPanelTraffic{ Qcode::Qi93, "Qi93=4104\r\n", "Qs459=04.300 " "09.875 " ";\r\n", "Qi93=8\r\n", { 0x02AA'4300, 0x02AA'9875 } },
      RcpPanelTraffic{ Qcode::Qi94, "Qi94=4100\r\n", "Qs460=132.125" "125.700" ";\r\n", "Qi94=4\r\n", { 0x0113'2125, 0x0112'5700 } },
    };

    class RcpSingleWindowReceiveTest : public RcpReceiveFixture {
    protected:
      void expectFrequencyAndBlanking(const Qcode window) {
        ASSERT_NO_FATAL_FAILURE(startReceiver({ window }));
        const auto index = gf_qcodeNumber(window, Qcode::RcpLa);
        ASSERT_LT(index, kWindows.size());
        const auto& panel = kPanelTraffic.at(index / 2);

        receiveInitialFrequencies();
        EXPECT_TRUE(receiver_.hasBufferedUpdate(window));
        for (const auto& traffic : kPanelTraffic) {
          EXPECT_EQ(receiver_.hasBufferedUpdate(traffic.status), traffic.status == panel.status);
        }
        const std::vector<Output> initial{ { window, kInitialDisplays.at(index) } };
        EXPECT_EQ(flushAndCheckDisplays(), initial);

        receive({ panel.blanked, panel.changedFrequencies });
        const std::vector<Output> blanked{ { window, kBlankDisplay } };
        EXPECT_EQ(flushAndCheckDisplays(), blanked);

        receive({ panel.visible });
        const std::vector<Output> updated{ { window, panel.changedDisplays.at(index % 2) } };
        EXPECT_EQ(flushAndCheckDisplays(), updated);
      }
    };

    TEST_F(RcpSingleWindowReceiveTest, LeftActiveOnly) {
      expectFrequencyAndBlanking(Qcode::RcpLa);
    }

    TEST_F(RcpSingleWindowReceiveTest, LeftStandbyOnly) {
      expectFrequencyAndBlanking(Qcode::RcpLs);
    }

    TEST_F(RcpSingleWindowReceiveTest, CenterActiveOnly) {
      expectFrequencyAndBlanking(Qcode::RcpCa);
    }

    TEST_F(RcpSingleWindowReceiveTest, CenterStandbyOnly) {
      expectFrequencyAndBlanking(Qcode::RcpCs);
    }

    TEST_F(RcpSingleWindowReceiveTest, RightActiveOnly) {
      expectFrequencyAndBlanking(Qcode::RcpRa);
    }

    TEST_F(RcpSingleWindowReceiveTest, RightStandbyOnly) {
      expectFrequencyAndBlanking(Qcode::RcpRs);
    }
  }
}
