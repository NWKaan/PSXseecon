#include "cdu_screen.hpp"

#include <gtest/gtest.h>

namespace nwk::cdu {
  namespace {
    constexpr std::uint32_t kRow = 2;
    class CduScreenTest : public testing::Test {
    protected:
      void expectLine(const std::uint32_t row, const std::string_view text, const std::string_view color) {
        const auto& line = screen_.line(row);
        EXPECT_EQ(line.text, composeScreenLine(text, row));
        EXPECT_EQ(line.color, composeColorLine(color));
      }

      Screen screen_;
    };

    TEST_F(CduScreenTest, CombinesTextThenColorWhileVisible) {
      screen_.setBlanked(false);
      screen_.setText(kRow, "APPROACH");
      expectLine(kRow, "APPROACH", "");

      screen_.setColor(kRow, "r");
      expectLine(kRow, "APPROACH", "r");
    }

    TEST_F(CduScreenTest, CombinesColorThenFirstTextWhileVisible) {
      screen_.setBlanked(false);
      screen_.setColor(kRow, "g");
      expectLine(kRow, "", "g");

      screen_.setText(kRow, "LANDING");
      expectLine(kRow, "LANDING", "g");
    }

    TEST_F(CduScreenTest, RestoresLatestTextThenColorReceivedWhileBlanked) {
      screen_.setBlanked(false);
      screen_.setText(kRow, "APPROACH");
      screen_.setColor(kRow, "r");
      screen_.setBlanked(true);

      screen_.setText(kRow, "LANDING");
      screen_.setColor(kRow, "g");
      EXPECT_TRUE(screen_.blanked());

      screen_.setBlanked(false);
      EXPECT_FALSE(screen_.blanked());
      expectLine(kRow, "LANDING", "g");
    }

    TEST_F(CduScreenTest, RestoresLatestColorThenTextReceivedWhileBlanked) {
      ASSERT_TRUE(screen_.blanked());
      screen_.setColor(kRow, "r");
      screen_.setColor(kRow, "g");
      screen_.setText(kRow, "LANDING");
      EXPECT_TRUE(screen_.blanked());

      screen_.setBlanked(false);
      EXPECT_FALSE(screen_.blanked());
      expectLine(kRow, "LANDING", "g");
    }

    TEST_F(CduScreenTest, CanUnblankAfterColorArrivesAndBeforeTextArrives) {
      screen_.setColor(kRow, "r");
      screen_.setBlanked(false);
      expectLine(kRow, "", "r");

      screen_.setText(kRow, "APPROACH");
      expectLine(kRow, "APPROACH", "r");
    }

    TEST_F(CduScreenTest, KeepsInterleavedUpdatesForDifferentRowsSeparate) {
      const auto lastRow = kScreenRows - 1;
      screen_.setBlanked(false);
      screen_.setText(kRow, "APPROACH");
      screen_.setColor(lastRow, "g");
      screen_.setColor(kRow, "r");
      screen_.setText(lastRow, "LANDING");

      expectLine(kRow, "APPROACH", "r");
      expectLine(lastRow, "LANDING", "g");
    }
  }
}
