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

namespace nwk::cdu {
  inline constexpr std::size_t kScreenColumns{ 24 };

  inline auto blankScreenLine() -> std::string {
    return std::string(kScreenColumns, ' ') + std::string(kScreenColumns, '+');
  }

  inline auto composeScreenLine(std::string line, const std::uint32_t row) -> std::string {
    if (line.empty()) {
      return blankScreenLine();
    }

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

  inline auto composeColorLine(std::string line) -> std::string {
    if (!line.empty() && line.size() < kScreenColumns) {
      line.resize(kScreenColumns, line.back());
    }
    return line;
  }
}
