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

      void setText(const Qcode code, std::string value) {
        selection_.setLine(code, std::move(value), true, values_, pending_);
      }

      void setColor(const Qcode code, std::string value) {
        selection_.setLine(code, std::move(value), false, values_, pending_);
      }

      void setBlanked(const Panel panel, const bool blank) {
        selection_.setBlanked(panel, blank, pending_);
      }

      void select(const Panel panel, const bool lcd = true) {
        selection_.select(panel, values_, lcd, pending_);
      }

      auto paint(std::vector<LineUpdate>& batch, const bool lcd = true) -> Redraw {
        Redraw redraw = Redraw::none;
        for (auto& update : batch) {
          redraw = screen_.apply(std::move(update), lcd).redraw;
        }
        batch.clear();
        return redraw;
      }

      auto switchTo(const Panel panel, const bool lcd = true) -> Redraw {
        select(panel, lcd);
        return paint(pending_, lcd);
      }

      void expectLine(const std::uint32_t row, const std::string& text, const std::string& color) {
        EXPECT_EQ(screen_.line(row).text, composeScreenLine(text, row));
        EXPECT_EQ(screen_.line(row).color, composeColorLine(color));
      }

      std::array<std::string, gf_qcodeIndex(Qcode::QsSIZE)> values_{};
      std::vector<LineUpdate> pending_;
      Selection selection_;
      Screen screen_;
    };

    TEST_F(CduSwitchTest, UsesFirstAndLastTextAndColorRowsOfEachSelectedPanel) {
      EXPECT_EQ(switchTo(left), Redraw::full);
      expectLine(kFirstRow, "LEFT FIRST", "r");
      expectLine(kLastRow, "LEFT LAST", "m");

      EXPECT_EQ(switchTo(center), Redraw::full);
      expectLine(kFirstRow, "CENTER FIRST", "c");
      expectLine(kLastRow, "CENTER LAST", "b");

      EXPECT_EQ(switchTo(right), Redraw::full);
      expectLine(kFirstRow, "RIGHT FIRST", "g");
      expectLine(kLastRow, "RIGHT LAST", "y");

      EXPECT_EQ(switchTo(left), Redraw::full);
      expectLine(kFirstRow, "LEFT FIRST", "r");
      expectLine(kLastRow, "LEFT LAST", "m");
    }

    TEST_F(CduSwitchTest, RemembersBlankingUpdatesForInactivePanels) {
      ASSERT_EQ(switchTo(left), Redraw::full);
      setBlanked(center, true);
      setBlanked(right, true);
      setBlanked(right, false);
      EXPECT_TRUE(pending_.empty());
      EXPECT_FALSE(screen_.blanked());

      EXPECT_EQ(switchTo(center), Redraw::blank);
      EXPECT_TRUE(screen_.blanked());
      expectLine(kLastRow, "CENTER LAST", "b");

      EXPECT_EQ(switchTo(right), Redraw::full);
      EXPECT_FALSE(screen_.blanked());
      expectLine(kLastRow, "RIGHT LAST", "y");

      EXPECT_EQ(switchTo(center), Redraw::blank);
      setBlanked(center, false);
      ASSERT_EQ(pending_.size(), 1U);
      EXPECT_EQ(screen_.apply(std::move(pending_.front()), true).redraw, Redraw::full);
      EXPECT_FALSE(screen_.blanked());
      expectLine(kLastRow, "CENTER LAST", "b");
    }

    TEST_F(CduSwitchTest, ReplacesOldUpdatesAndClearsColorsMissingFromTheNewPanel) {
      ASSERT_EQ(switchTo(left), Redraw::full);
      setText(Qcode::Qs62, "QUEUED LEFT");
      setColor(Qcode::Qs500, "m");
      ASSERT_EQ(pending_.size(), 2U);
      setColor(Qcode::Qs514, "");
      setText(Qcode::Qs76, "NEW CENTER");
      EXPECT_EQ(pending_.size(), 2U);

      EXPECT_EQ(switchTo(center), Redraw::full);
      expectLine(kFirstRow, "NEW CENTER", "");
      expectLine(kLastRow, "CENTER LAST", "b");

      EXPECT_EQ(switchTo(left), Redraw::full);
      expectLine(kFirstRow, "QUEUED LEFT", "m");
    }

    TEST_F(CduSwitchTest, RoutesUpdatesByPanelAcrossSeveralSelectionsBeforePainting) {
      ASSERT_EQ(switchTo(left), Redraw::full);
      setText(Qcode::Qs62, "LEFT QUEUED");
      setColor(Qcode::Qs500, "a");
      setBlanked(left, true);

      select(center);
      setColor(Qcode::Qs500, "m");
      setText(Qcode::Qs76, "CENTER QUEUED");
      setColor(Qcode::Qs514, "b");
      setBlanked(center, true);

      select(right);
      setText(Qcode::Qs76, "CENTER LATE");
      setColor(Qcode::Qs514, "c");
      setText(Qcode::Qs90, "RIGHT NEW");
      setColor(Qcode::Qs528, "w");
      setBlanked(right, true);
      setText(Qcode::Qs62, "LEFT LATE");
      setBlanked(left, false);

      EXPECT_EQ(paint(pending_), Redraw::blank);
      EXPECT_TRUE(screen_.blanked());
      expectLine(kFirstRow, "RIGHT NEW", "w");

      EXPECT_EQ(switchTo(center), Redraw::blank);
      expectLine(kFirstRow, "CENTER LATE", "c");
      EXPECT_EQ(switchTo(left), Redraw::full);
      expectLine(kFirstRow, "LEFT LATE", "m");

      ASSERT_EQ(switchTo(right), Redraw::blank);
      setBlanked(right, false);
      EXPECT_EQ(paint(pending_), Redraw::full);
      expectLine(kFirstRow, "RIGHT NEW", "w");
    }

    TEST_F(CduSwitchTest, KeepsNewUpdatesSeparateFromABatchWaitingToBePainted) {
      ASSERT_EQ(switchTo(left), Redraw::full);
      select(center);
      setText(Qcode::Qs76, "CENTER SNAPSHOT");
      setColor(Qcode::Qs514, "c");
      setBlanked(center, true);

      // Simulate the handoff to the painter before the next messages arrive.
      std::vector<LineUpdate> handedOff;
      handedOff.swap(pending_);

      setText(Qcode::Qs62, "LEFT LATE");
      setColor(Qcode::Qs500, "m");
      setBlanked(left, true);
      setText(Qcode::Qs90, "RIGHT LATE");
      setColor(Qcode::Qs528, "y");
      setBlanked(right, false);
      EXPECT_TRUE(pending_.empty());

      setColor(Qcode::Qs514, "g");
      setText(Qcode::Qs76, "CENTER LATE");
      setBlanked(center, false);
      ASSERT_EQ(pending_.size(), 3U);
      EXPECT_EQ(paint(handedOff), Redraw::blank);
      EXPECT_TRUE(screen_.blanked());
      expectLine(kFirstRow, "CENTER SNAPSHOT", "c");

      EXPECT_EQ(switchTo(right), Redraw::full);
      expectLine(kFirstRow, "RIGHT LATE", "y");
      EXPECT_EQ(switchTo(left), Redraw::blank);
      expectLine(kFirstRow, "LEFT LATE", "m");
      EXPECT_EQ(switchTo(center), Redraw::full);
      expectLine(kFirstRow, "CENTER LATE", "g");
    }

    TEST_F(CduSwitchTest, UsesTextWithoutLcdColorsForTheLegacyGreenDisplay) {
      EXPECT_EQ(switchTo(left, false), Redraw::full);
      expectLine(kFirstRow, "LEFT FIRST", "");
      EXPECT_EQ(switchTo(right, false), Redraw::full);
      expectLine(kLastRow, "RIGHT LAST", "");
    }
  }
}
