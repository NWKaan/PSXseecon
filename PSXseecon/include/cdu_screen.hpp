#pragma once

// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "cdu_lines.hpp"

#include <array>
#include <utility>

namespace nwk::cdu {
  inline constexpr std::uint32_t kScreenRows{ 14 };
  inline constexpr std::uint32_t kBlankScreen{ 98 };
  inline constexpr std::uint32_t kWriteScreen{ 99 };

  struct LineUpdate {
    std::uint32_t num;
    std::string text;
    std::string color;
  };

  struct ScreenLine {
    std::string text;
    std::string color;
  };

  enum class Redraw { none, blank, full, line };

  struct ScreenChange {
    Redraw redraw;
    std::uint32_t row{ 0 };
  };

  class Screen {
  public:
    Screen() {
      // A color update can arrive before the first text update for a row.
      previous_.fill(blankLine_);
      resetDisplay(true);
    }

    auto resetDisplay(const bool lcd) -> void {
      for (auto& line : lines_) {
        line.text = blankLine_.text;
        if (lcd) {
          line.color.clear();
        }
      }
    }

    [[nodiscard]] auto blanked() const noexcept -> bool {
      return blanked_;
    }

    [[nodiscard]] auto blankLine() const noexcept -> const ScreenLine& {
      return blankLine_;
    }

    [[nodiscard]] auto line(const std::uint32_t row) const -> const ScreenLine& {
      return lines_.at(row);
    }

    auto apply(LineUpdate&& update, const bool lcd) -> ScreenChange {
      if (update.num == kBlankScreen) {
        blanked_ = true;
        return { Redraw::blank };
      }
      if (update.num == kWriteScreen) {
        blanked_ = false;
        return { Redraw::full };
      }

      const bool textUpdate = update.num < kScreenRows;
      const auto row = textUpdate ? update.num : update.num - kScreenRows;
      auto& line = lines_.at(row);
      auto& previous = previous_.at(row);
      if (textUpdate) {
        line.text = std::move(update.text);
        if (lcd) {
          previous.text = line.text;
          line.color = previous.color;
        }
      } else {
        line.color = std::move(update.color);
        previous.color = line.color;
        line.text = previous.text;
      }
      return { blanked_ ? Redraw::none : Redraw::line, row };
    }

  private:
    const ScreenLine blankLine_{ blankScreenLine(), {} };
    std::array<ScreenLine, kScreenRows> lines_;
    std::array<ScreenLine, kScreenRows> previous_;
    bool blanked_{ true };
  };
}
