#pragma once

// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace nwk::cdu {
  inline constexpr std::size_t kScreenColumns{ 24 };

  inline auto blankScreenLine() -> std::string {
    return std::string(kScreenColumns, ' ') + std::string(kScreenColumns, '+');
  }

  inline auto composeScreenLine(const std::string_view text, const std::uint32_t row) -> std::string {
    if (text.empty()) {
      return blankScreenLine();
    }

    std::string line(text.substr(0, 2 * kScreenColumns));
    if (line.size() < kScreenColumns) {
      // A short scratchpad line uses the large font at every position.
      line.resize(kScreenColumns, ' ');
      line.append(kScreenColumns, '+');
    } else if (line.size() == kScreenColumns) {
      const bool largeFont = row % 2 == 0 || row == 13;
      line.append(kScreenColumns, largeFont ? '+' : '-');
    } else if (line.size() < 2 * kScreenColumns) {
      // Continue the last supplied font marker to the end of the line.
      line.resize(2 * kScreenColumns, line.back());
    }

    for (std::size_t column = 0; column < kScreenColumns; ++column) {
      auto& character = line[column];
      switch (character) {
        case '_': character = ' '; break;
        case 'b': character = 'c'; break;  // box
        case 't': character = 'n'; break;  // triangle
        case 'u': character = '^'; break;  // up arrow
        case 'l': character = '_'; break;  // left arrow
        case 'r': character = 'e'; break;  // right arrow
        case 'o': character = 'b'; break;  // degree
        default: break;
      }
    }
    return line;
  }

  inline auto composeColorLine(const std::string_view colors) -> std::string {
    std::string line(colors.substr(0, kScreenColumns));
    if (!line.empty() && line.size() < kScreenColumns) {
      line.resize(kScreenColumns, line.back());
    }
    return line;
  }
}
