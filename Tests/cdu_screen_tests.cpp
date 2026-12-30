#include "cdu_screen.hpp"

#include <gtest/gtest.h>

namespace nwk::cdu {
  namespace {
    constexpr std::uint32_t kRow = 2;
    const auto kApproach = composeScreenLine("APPROACH", kRow);
    const auto kLanding = composeScreenLine("LANDING", kRow);
    const auto kRed = composeColorLine("r");
    const auto kGreen = composeColorLine("g");
    const auto kBlankText = blankScreenLine();

    class CduScreenTest : public testing::Test {
    protected:
      auto setBlanked(const bool blanked) -> Redraw {
        return screen_.apply({ blanked ? kBlankScreen : kWriteScreen, {}, {} }, true).redraw;
      }

      auto setText(const std::uint32_t row, const std::string& text) -> ScreenChange {
        return screen_.apply({ row, text, {} }, true);
      }

      auto setColor(const std::uint32_t row, const std::string& color) -> ScreenChange {
        return screen_.apply({ row + kScreenRows, {}, color }, true);
      }

      void expectLine(const std::uint32_t row, const std::string& text, const std::string& color) {
        const auto& line = screen_.line(row);
        EXPECT_EQ(line.text, text);
        EXPECT_EQ(line.color, color);
      }

      Screen screen_;
    };

    TEST_F(CduScreenTest, CombinesTextThenColorWhileVisible) {
      ASSERT_EQ(setBlanked(false), Redraw::full);
      EXPECT_EQ(setText(kRow, kApproach).redraw, Redraw::line);
      expectLine(kRow, kApproach, {});

      const auto change = setColor(kRow, kRed);
      EXPECT_EQ(change.redraw, Redraw::line);
      EXPECT_EQ(change.row, kRow);
      expectLine(kRow, kApproach, kRed);
    }

    TEST_F(CduScreenTest, CombinesColorThenFirstTextWhileVisible) {
      ASSERT_EQ(setBlanked(false), Redraw::full);
      EXPECT_EQ(setColor(kRow, kGreen).redraw, Redraw::line);
      expectLine(kRow, kBlankText, kGreen);

      EXPECT_EQ(setText(kRow, kLanding).redraw, Redraw::line);
      expectLine(kRow, kLanding, kGreen);
    }

    TEST_F(CduScreenTest, RestoresLatestTextThenColorReceivedWhileBlanked) {
      ASSERT_EQ(setBlanked(false), Redraw::full);
      setText(kRow, kApproach);
      setColor(kRow, kRed);
      ASSERT_EQ(setBlanked(true), Redraw::blank);

      EXPECT_EQ(setText(kRow, kLanding).redraw, Redraw::none);
      EXPECT_EQ(setColor(kRow, kGreen).redraw, Redraw::none);
      EXPECT_TRUE(screen_.blanked());

      EXPECT_EQ(setBlanked(false), Redraw::full);
      EXPECT_FALSE(screen_.blanked());
      expectLine(kRow, kLanding, kGreen);
    }

    TEST_F(CduScreenTest, RestoresLatestColorThenTextReceivedWhileBlanked) {
      ASSERT_TRUE(screen_.blanked());
      EXPECT_EQ(setColor(kRow, kRed).redraw, Redraw::none);
      EXPECT_EQ(setColor(kRow, kGreen).redraw, Redraw::none);
      EXPECT_EQ(setText(kRow, kLanding).redraw, Redraw::none);
      EXPECT_TRUE(screen_.blanked());

      EXPECT_EQ(setBlanked(false), Redraw::full);
      expectLine(kRow, kLanding, kGreen);
    }

    TEST_F(CduScreenTest, CanUnblankAfterColorArrivesAndBeforeTextArrives) {
      EXPECT_EQ(setColor(kRow, kRed).redraw, Redraw::none);
      EXPECT_EQ(setBlanked(false), Redraw::full);
      expectLine(kRow, kBlankText, kRed);

      EXPECT_EQ(setText(kRow, kApproach).redraw, Redraw::line);
      expectLine(kRow, kApproach, kRed);
    }

    TEST_F(CduScreenTest, KeepsInterleavedUpdatesForDifferentRowsSeparate) {
      const auto lastRow = kScreenRows - 1;
      ASSERT_EQ(setBlanked(false), Redraw::full);
      setText(kRow, kApproach);
      EXPECT_EQ(setColor(lastRow, kGreen).row, lastRow);
      setColor(kRow, kRed);
      setText(lastRow, kLanding);

      expectLine(kRow, kApproach, kRed);
      expectLine(lastRow, kLanding, kGreen);
    }
  }
}
