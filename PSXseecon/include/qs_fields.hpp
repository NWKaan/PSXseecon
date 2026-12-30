#pragma once

// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include <algorithm>
#include <string_view>
#include <vector>

namespace nwk {
  inline auto splitQsFields(std::string_view payload) -> std::vector<std::string_view> {
    constexpr std::string_view whitespace{" \t"};
    std::vector<std::string_view> fields;
    // Match getline: keep empty fields between separators, but not after the last separator.
    while (!payload.empty()) {
      const auto separator = payload.find(';');
      auto field = payload.substr(0, separator);
      field.remove_prefix((std::min)(field.find_first_not_of(whitespace), field.size()));
      if (const auto last = field.find_last_not_of(whitespace); last != std::string_view::npos) {
        field.remove_suffix(field.size() - last - 1);
      }
      fields.push_back(field);
      if (separator == std::string_view::npos) {
        break;
      }
      payload.remove_prefix(separator + 1);
    }
    return fields;
  }
}
