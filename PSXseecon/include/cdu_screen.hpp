#pragma once

// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "cdu_lines.hpp"

#include <array>

namespace nwk::cdu {
  inline constexpr std::uint32_t kScreenRows{ 14 };

  struct ScreenLine {
    std::string text;
    std::string color;
  };

  class Screen {
  public:
    Screen() {
      lines_.fill({ blankScreenLine(), {} });
    }

    auto setBlanked(const bool blanked) noexcept -> void {
      blanked_ = blanked;
    }

    auto setText(const std::uint32_t row, const std::string_view text) -> void {
      lines_.at(row).text = composeScreenLine(text, row);
    }

    auto setColor(const std::uint32_t row, const std::string_view colors) -> void {
      lines_.at(row).color = composeColorLine(colors);
    }

    [[nodiscard]] auto blanked() const noexcept -> bool {
      return blanked_;
    }

    [[nodiscard]] auto line(const std::uint32_t row) const -> const ScreenLine& {
      return lines_.at(row);
    }

  private:
    std::array<ScreenLine, kScreenRows> lines_;
    bool blanked_{ true };
  };
}
