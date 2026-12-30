#pragma once

// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "cdu_screen.hpp"

#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <vector>

#include "qcode.hpp"

namespace nwk::cdu {
  class Selection {
  public:
    auto select(const std::size_t panel, std::span<const std::string> values, const bool lcd,
                std::vector<LineUpdate>& pending) -> void {
      const auto textStart = gf_qcodeIndex(textCodes_.at(panel));
      const auto colorStart = gf_qcodeIndex(colorCodes_.at(panel));
      std::vector<LineUpdate> replacement;
      replacement.reserve(2 + (lcd ? 2 : 1) * kScreenRows);
      replacement.push_back({ kBlankScreen, {}, {} });
      for (std::uint32_t row = 0; row < kScreenRows; ++row) {
        replacement.push_back({ row, composeScreenLine(values[textStart + row], row), {} });
        if (lcd) {
          replacement.push_back({ row + kScreenRows, {}, composeColorLine(values[colorStart + row]) });
        }
      }
      replacement.push_back({ blanked_.at(panel) ? kBlankScreen : kWriteScreen, {}, {} });
      pending.swap(replacement);
      selected_ = panel;
    }

    auto setBlanked(const std::size_t panel, const bool blank, std::vector<LineUpdate>& pending) -> void {
      blanked_.at(panel) = blank;
      if (selected_ == panel) {
        pending.push_back({ blank ? kBlankScreen : kWriteScreen, {}, {} });
      }
    }

    auto setLine(const Qcode code, std::string value, const bool isTextLine, std::span<std::string> values,
                 std::vector<LineUpdate>& pending) const -> void {
      auto& cached = values[gf_qcodeIndex(code)];
      cached = std::move(value);
      const auto offset = gf_qcodeNumber(code, isTextLine ? textCodes_.front() : colorCodes_.front());
      if (selected_ == offset / kScreenRows) {
        const auto row = offset % kScreenRows;
        if (isTextLine) {
          pending.push_back({ row, composeScreenLine(cached, row), {} });
        } else {
          pending.push_back({ row + kScreenRows, {}, composeColorLine(cached) });
        }
      }
    }

  private:
    static constexpr std::array textCodes_{ Qcode::Qs62, Qcode::Qs76, Qcode::Qs90 };
    static constexpr std::array colorCodes_{ Qcode::Qs500, Qcode::Qs514, Qcode::Qs528 };
    std::array<bool, textCodes_.size()> blanked_{ true, true, true };
    std::optional<std::size_t> selected_;
  };
}
