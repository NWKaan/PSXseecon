#include "cdu_lines.hpp"

#include <gtest/gtest.h>

namespace nwk::cdu {
  namespace {
    constexpr std::size_t kColumns = 24;
    const std::string kFullWidthText = "ABCDEFGHIJKLMNOPQRSTUVWX";

    TEST(CduTextLine, ShowsAnEmptyLineAsSpacesInLargeFont) {
      EXPECT_EQ(composeScreenLine("", 1), std::string(kColumns, ' ') + std::string(kColumns, '+'));
    }

    TEST(CduTextLine, PadsShortScratchpadTextWithSpacesAndUsesLargeFont) {
      EXPECT_EQ(composeScreenLine("DATA", 1), "DATA" + std::string(20, ' ') + std::string(kColumns, '+'));
    }

    TEST(CduTextLine, ChoosesDefaultFontByRowForFullWidthText) {
      EXPECT_EQ(composeScreenLine(kFullWidthText, 0), kFullWidthText + std::string(kColumns, '+'));
      EXPECT_EQ(composeScreenLine(kFullWidthText, 1), kFullWidthText + std::string(kColumns, '-'));
      EXPECT_EQ(composeScreenLine(kFullWidthText, 13), kFullWidthText + std::string(kColumns, '+'));
    }

    TEST(CduTextLine, ExtendsPartialFontMaskUsingItsLastMarker) {
      EXPECT_EQ(composeScreenLine(kFullWidthText + "+-", 0), kFullWidthText + '+' + std::string(23, '-'));
      EXPECT_EQ(composeScreenLine(kFullWidthText + "-+", 1), kFullWidthText + '-' + std::string(23, '+'));
    }

    TEST(CduTextLine, PreservesAnExplicitFullWidthFontMask) {
      const auto line = kFullWidthText + "+-+-+-+-+-+-+-+-+-+-+-+-";
      EXPECT_EQ(composeScreenLine(line, 1), line);
    }

    TEST(CduTextLine, KeepsOnlyTheTextAndFontMarkersThatFitOnTheScreen) {
      const auto visible = kFullWidthText + std::string(kColumns, '-');
      EXPECT_EQ(composeScreenLine(visible + std::string(4096, '+'), 1), visible);
    }

    TEST(CduTextLine, MapsAerowinxSpecialCharactersToDisplayGlyphs) {
      const auto expected = " cn^_ebd" + std::string(16, ' ') + std::string(kColumns, '+');
      EXPECT_EQ(composeScreenLine("_btulrod", 0), expected);
    }

    TEST(CduColorLine, PreservesAnEmptyLineForDefaultColor) {
      EXPECT_TRUE(composeColorLine("").empty());
    }

    TEST(CduColorLine, ExtendsShortLinesUsingTheLastColorOrSpace) {
      EXPECT_EQ(composeColorLine("gry"), "gr" + std::string(22, 'y'));
      EXPECT_EQ(composeColorLine("r "), "r" + std::string(23, ' '));
    }

    TEST(CduColorLine, PreservesAllCodesInAFullWidthLine) {
      const std::string colors = "rgbwrgbwrgbwrgbwrgbwrgbw";
      EXPECT_EQ(composeColorLine(colors), colors);
    }

    TEST(CduColorLine, KeepsOnlyTheColorsThatFitOnTheScreen) {
      const std::string visible(kColumns, 'g');
      EXPECT_EQ(composeColorLine(visible + std::string(4096, 'r')), visible);
    }
  }
}
