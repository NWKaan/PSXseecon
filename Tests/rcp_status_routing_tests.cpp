#include "rcp_display.hpp"

#include <gtest/gtest.h>

namespace nwk::rcp {
  namespace {
    constexpr int kVhfLeft = 1 << 0;
    constexpr int kVhfRight = 1 << 2;
    constexpr int kHfLeft = 1 << 3;
    constexpr int kFail = 1 << 7;
    constexpr int kBlankLcd = 1 << 12;
    constexpr int kLampTest = 1 << 13;
    constexpr auto kBlankDisplay = 0xAA'AAAAU;
    constexpr auto kFailDisplay = 0xBB'BBBBU;
    constexpr auto kLampTestDisplay = 0x0388'8888U;
    constexpr std::array kWindows{ Qcode::RcpLa, Qcode::RcpLs, Qcode::RcpCa, Qcode::RcpCs, Qcode::RcpRa, Qcode::RcpRs };
    using Displays = std::array<std::uint32_t, kWindows.size()>;
    constexpr Displays kNormalDisplays{ 0x0111'8025U, 0x0112'3450U, 0x02AA'2850U, 0x02A1'8700U, 0x0113'6975U, 0x0112'1500U };

    class RcpStatusRoutingTest : public testing::Test {
    protected:
      void SetUp() override {
        setValue(Qcode::gR7737d, 1);
        setValue(Qcode::gDivAislePnlT144, 1);
        setValue(Qcode::Qi92, kVhfLeft);
        setValue(Qcode::Qi93, kHfLeft);
        setValue(Qcode::Qi94, kVhfRight);
        setFrequencies(Qcode::Qs458, "118.025" "123.450" ";");
        setFrequencies(Qcode::Qs459, "02.850 " "18.700 " ";");
        setFrequencies(Qcode::Qs460, "136.975" "121.500" ";");
        ASSERT_EQ(renderAll(), kNormalDisplays);
      }

      void setValue(const Qcode code, const std::int32_t value) {
        values_.at(gf_qcodeIndex(code)) = value;
      }

      void setFrequencies(const Qcode code, std::string_view payload) {
        decodeDisplayFrequencies(code, payload, [this](Qcode display, std::int32_t frequencyKhz) {
          setValue(display, frequencyKhz);
        });
      }

      auto renderAll() const -> Displays {
        Displays displays{};
        for (std::size_t i = 0; i < displays.size(); ++i) {
          displays[i] = formatDisplay(kWindows[i], [this](Qcode code) { return values_.at(gf_qcodeIndex(code)); });
        }
        return displays;
      }

    private:
      std::array<std::int32_t, gf_qcodeIndex(Qcode::QCODE_DUMMY_END)> values_{};
    };

    TEST_F(RcpStatusRoutingTest, Qi92BlanksOnlyTheLeftActiveAndStandbyDisplays) {
      setValue(Qcode::Qi92, kVhfLeft | kBlankLcd);
      auto expected = kNormalDisplays;
      expected[0] = expected[1] = kBlankDisplay;
      EXPECT_EQ(renderAll(), expected);

      setValue(Qcode::Qi92, kVhfLeft);
      EXPECT_EQ(renderAll(), kNormalDisplays);
    }

    TEST_F(RcpStatusRoutingTest, Qi93ShowsFailOnlyOnTheCenterActiveAndStandbyDisplays) {
      setValue(Qcode::Qi93, kHfLeft | kFail);
      auto expected = kNormalDisplays;
      expected[2] = expected[3] = kFailDisplay;
      EXPECT_EQ(renderAll(), expected);

      setValue(Qcode::Qi93, kHfLeft);
      EXPECT_EQ(renderAll(), kNormalDisplays);
    }

    TEST_F(RcpStatusRoutingTest, Qi94RunsLampTestOnlyOnTheRightActiveAndStandbyDisplays) {
      setValue(Qcode::Qi94, kVhfRight | kLampTest);
      auto expected = kNormalDisplays;
      expected[4] = expected[5] = kLampTestDisplay;
      EXPECT_EQ(renderAll(), expected);

      setValue(Qcode::Qi94, kVhfRight);
      EXPECT_EQ(renderAll(), kNormalDisplays);
    }

    TEST(RcpStatusRouting, NeedsOnlyTheQiStatusOfRegisteredDisplayPanels) {
      EXPECT_TRUE(displayNeedsStatus(Qcode::Qi92, { true, false, false }));
      EXPECT_FALSE(displayNeedsStatus(Qcode::Qi93, { true, false, false }));
      EXPECT_FALSE(displayNeedsStatus(Qcode::Qi94, { true, false, false }));
      EXPECT_FALSE(displayNeedsStatus(Qcode::Qi92, { false, true, false }));
      EXPECT_TRUE(displayNeedsStatus(Qcode::Qi93, { false, true, false }));
      EXPECT_FALSE(displayNeedsStatus(Qcode::Qi94, { false, true, false }));
      EXPECT_FALSE(displayNeedsStatus(Qcode::Qi92, { false, false, true }));
      EXPECT_FALSE(displayNeedsStatus(Qcode::Qi93, { false, false, true }));
      EXPECT_TRUE(displayNeedsStatus(Qcode::Qi94, { false, false, true }));
      EXPECT_FALSE(displayNeedsStatus(Qcode::Qi91, { true, true, true }));
      EXPECT_FALSE(displayNeedsStatus(Qcode::Qi95, { true, true, true }));
    }
  }
}
