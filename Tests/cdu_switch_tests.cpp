#include "cdu_selection.hpp"

#include <gtest/gtest.h>

namespace nwk::cdu {
  namespace {
    enum Panel : std::size_t { left, center, right };
    constexpr std::uint32_t kFirstRow = 0;
    constexpr std::uint32_t kLastRow = kScreenRows - 1;

    class CduSwitchTest : public testing::Test {
    protected:
      void SetUp() override {
        setText(Qcode::Qs62, "LEFT FIRST");
        setText(Qcode::Qs75, "LEFT LAST");
        setText(Qcode::Qs76, "CENTER FIRST");
        setText(Qcode::Qs89, "CENTER LAST");
        setText(Qcode::Qs90, "RIGHT FIRST");
        setText(Qcode::Qs103, "RIGHT LAST");
        setColor(Qcode::Qs500, "r");
        setColor(Qcode::Qs513, "m");
        setColor(Qcode::Qs514, "c");
        setColor(Qcode::Qs527, "b");
        setColor(Qcode::Qs528, "g");
        setColor(Qcode::Qs541, "y");
        setBlanked(left, false);
        setBlanked(center, false);
        setBlanked(right, false);
      }

      void setText(const Qcode code, const std::string_view value) {
        selection_.setLine(code, value, true);
      }

      void setColor(const Qcode code, const std::string_view value) {
        selection_.setLine(code, value, true);
      }

      void setBlanked(const Panel panel, const bool blank) {
        selection_.setBlanked(panel, blank);
      }

      void switchTo(const Panel panel) {
        selection_.select(panel);
        EXPECT_TRUE(selection_.takeRepaintRequest());
      }

      auto screen() const -> const Screen& {
        return selection_.selectedScreen();
      }

      void expectLine(const std::uint32_t row, const std::string_view text, const std::string_view color) {
        EXPECT_EQ(screen().line(row).text, composeScreenLine(text, row));
        EXPECT_EQ(screen().line(row).color, composeColorLine(color));
      }

      Selection selection_;
    };

    TEST_F(CduSwitchTest, UsesFirstAndLastTextAndColorRowsOfEachSelectedPanel) {
      switchTo(left);
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "LEFT FIRST", "r");
      expectLine(kLastRow, "LEFT LAST", "m");

      switchTo(center);
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "CENTER FIRST", "c");
      expectLine(kLastRow, "CENTER LAST", "b");

      switchTo(right);
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "RIGHT FIRST", "g");
      expectLine(kLastRow, "RIGHT LAST", "y");

      switchTo(left);
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "LEFT FIRST", "r");
      expectLine(kLastRow, "LEFT LAST", "m");
    }

    TEST_F(CduSwitchTest, RemembersBlankingUpdatesForInactivePanels) {
      switchTo(left);
      setBlanked(center, true);
      setBlanked(right, true);
      setBlanked(right, false);
      EXPECT_FALSE(selection_.takeRepaintRequest());
      EXPECT_FALSE(screen().blanked());

      switchTo(center);
      EXPECT_TRUE(screen().blanked());
      expectLine(kLastRow, "CENTER LAST", "b");

      switchTo(right);
      EXPECT_FALSE(screen().blanked());
      expectLine(kLastRow, "RIGHT LAST", "y");

      switchTo(center);
      EXPECT_TRUE(screen().blanked());
      setBlanked(center, false);
      EXPECT_TRUE(selection_.takeRepaintRequest());
      EXPECT_FALSE(screen().blanked());
      expectLine(kLastRow, "CENTER LAST", "b");
    }

    TEST_F(CduSwitchTest, ClearsColorsMissingFromTheNewPanel) {
      switchTo(left);
      setText(Qcode::Qs62, "QUEUED LEFT");
      setColor(Qcode::Qs500, "m");
      ASSERT_TRUE(selection_.takeRepaintRequest());
      setColor(Qcode::Qs514, "");
      setText(Qcode::Qs76, "NEW CENTER");
      EXPECT_FALSE(selection_.takeRepaintRequest());

      switchTo(center);
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "NEW CENTER", "");
      expectLine(kLastRow, "CENTER LAST", "b");

      switchTo(left);
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "QUEUED LEFT", "m");
    }

    TEST_F(CduSwitchTest, RoutesUpdatesByPanelAcrossSeveralSelectionsBeforePainting) {
      switchTo(left);
      setText(Qcode::Qs62, "LEFT QUEUED");
      setColor(Qcode::Qs500, "a");
      setBlanked(left, true);

      switchTo(center);
      setColor(Qcode::Qs500, "m");
      setText(Qcode::Qs76, "CENTER QUEUED");
      setColor(Qcode::Qs514, "b");
      setBlanked(center, true);

      switchTo(right);
      setText(Qcode::Qs76, "CENTER LATE");
      setColor(Qcode::Qs514, "c");
      setText(Qcode::Qs90, "RIGHT NEW");
      setColor(Qcode::Qs528, "w");
      setBlanked(right, true);
      setText(Qcode::Qs62, "LEFT LATE");
      setBlanked(left, false);

      EXPECT_TRUE(selection_.takeRepaintRequest());
      EXPECT_TRUE(screen().blanked());
      expectLine(kFirstRow, "RIGHT NEW", "w");

      switchTo(center);
      EXPECT_TRUE(screen().blanked());
      expectLine(kFirstRow, "CENTER LATE", "c");
      switchTo(left);
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "LEFT LATE", "m");

      switchTo(right);
      ASSERT_TRUE(screen().blanked());
      setBlanked(right, false);
      EXPECT_TRUE(selection_.takeRepaintRequest());
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "RIGHT NEW", "w");
    }

    TEST_F(CduSwitchTest, KeepsThePaintSnapshotStableWhenNewUpdatesArrive) {
      switchTo(center);
      setText(Qcode::Qs76, "CENTER SNAPSHOT");
      setColor(Qcode::Qs514, "c");
      setBlanked(center, true);

      // WM_PAINT takes a copy before drawing outside the mutex.
      ASSERT_TRUE(selection_.takeRepaintRequest());
      const Screen painting = selection_.selectedScreen();

      setText(Qcode::Qs62, "LEFT LATE");
      setColor(Qcode::Qs500, "m");
      setBlanked(left, true);
      setText(Qcode::Qs90, "RIGHT LATE");
      setColor(Qcode::Qs528, "y");
      setBlanked(right, false);
      EXPECT_FALSE(selection_.takeRepaintRequest());

      setColor(Qcode::Qs514, "g");
      setText(Qcode::Qs76, "CENTER LATE");
      setBlanked(center, false);
      ASSERT_TRUE(selection_.takeRepaintRequest());
      EXPECT_TRUE(painting.blanked());
      EXPECT_EQ(painting.line(kFirstRow).text, composeScreenLine("CENTER SNAPSHOT", kFirstRow));
      EXPECT_EQ(painting.line(kFirstRow).color, composeColorLine("c"));
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "CENTER LATE", "g");

      switchTo(right);
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "RIGHT LATE", "y");
      switchTo(left);
      EXPECT_TRUE(screen().blanked());
      expectLine(kFirstRow, "LEFT LATE", "m");
      switchTo(center);
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "CENTER LATE", "g");
    }

    TEST_F(CduSwitchTest, PaintsOnlyTheLatestStateAfterManyRepaintRequests) {
      switchTo(left);
      for (int tick = 0; tick < 2000; ++tick) {
        setText(Qcode::Qs62, "OLDER TEXT");
        setColor(Qcode::Qs500, "r");
        setBlanked(left, tick % 2 == 0);
        ASSERT_TRUE(selection_.takeRepaintRequest());
        ASSERT_FALSE(selection_.takeRepaintRequest());
      }

      setBlanked(left, true);
      setColor(Qcode::Qs500, "c");
      setText(Qcode::Qs62, "NEW TEXT");
      setText(Qcode::Qs75, "UPDATED LAST LINE");
      ASSERT_TRUE(selection_.takeRepaintRequest());
      const Screen firstPaint = selection_.selectedScreen();
      EXPECT_TRUE(firstPaint.blanked());
      EXPECT_EQ(firstPaint.line(kFirstRow).text, composeScreenLine("NEW TEXT", kFirstRow));
      EXPECT_EQ(firstPaint.line(kFirstRow).color, composeColorLine("c"));
      EXPECT_EQ(firstPaint.line(kLastRow).text, composeScreenLine("UPDATED LAST LINE", kLastRow));
      EXPECT_EQ(firstPaint.line(kLastRow).color, composeColorLine("m"));

      setBlanked(left, false);
      EXPECT_TRUE(selection_.takeRepaintRequest());
      EXPECT_FALSE(screen().blanked());
      expectLine(kFirstRow, "NEW TEXT", "c");
    }

    TEST(CduSelectionTest, IgnoresLcdColorsForTheLegacyGreenDisplay) {
      Selection selection;
      selection.select(right);
      selection.setLine(Qcode::Qs103, "RIGHT LAST", false);
      selection.setBlanked(right, false);
      EXPECT_TRUE(selection.takeRepaintRequest());
      selection.setLine(Qcode::Qs541, "g", false);
      EXPECT_FALSE(selection.takeRepaintRequest());
      const auto& screen = selection.selectedScreen();
      EXPECT_FALSE(screen.blanked());
      EXPECT_EQ(screen.line(kLastRow).text, composeScreenLine("RIGHT LAST", kLastRow));
      EXPECT_TRUE(screen.line(kLastRow).color.empty());
    }
  }
}
