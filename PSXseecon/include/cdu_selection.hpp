#pragma once

// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "cdu_screen.hpp"
#include "qcode.hpp"

#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

namespace nwk::cdu {
  class Selection {
  public:
    auto select(const std::size_t panel) noexcept -> void {
      selected_ = panel;
      repaintPending_ = true;
    }

    auto setBlanked(const std::size_t panel, const bool blank) -> void {
      screens_.at(panel).setBlanked(blank);
      repaintPending_ |= selected_ == panel;
    }

    auto setLine(const Qcode code, const std::string_view value, const bool lcd) -> void {
      const bool isTextLine = code < Qcode::Qs500;
      if (!isTextLine && !lcd) {
        return;
      }

      const auto offset = gf_qcodeNumber(code, isTextLine ? Qcode::Qs62 : Qcode::Qs500);
      const auto panel = offset / kScreenRows;
      const auto row = offset % kScreenRows;
      auto& screen = screens_.at(panel);
      if (isTextLine) {
        screen.setText(row, value);
      } else {
        screen.setColor(row, value);
      }
      repaintPending_ |= selected_ == panel;
    }

    [[nodiscard]] auto selectedScreen() const -> const Screen& {
      return screens_.at(selected_);
    }

    [[nodiscard]] auto takeRepaintRequest() noexcept -> bool {
      return std::exchange(repaintPending_, false);
    }

  private:
    std::array<Screen, 3> screens_;
    std::size_t selected_{ 0 };
    bool repaintPending_{ false };
  };
}
