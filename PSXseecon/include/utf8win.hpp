#pragma once

// utf8win.hpp - header-only helpers to "work fully in UTF-8" on Windows.
// - Keep all app strings as UTF-8 (std::string).
// - Convert to wide ONLY at the OS boundary (paths, Win32 APIs).
// MSVC: compile with /utf-8 so UTF-8 literals in source files are read correctly.

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "targetver.hpp"

#include <windows.h>

#include <stdexcept>
#include <string>
#include <string_view>

namespace nwk {

// UTF-8 to UTF-16
inline auto utf8_to_wide(std::string_view s) -> std::wstring {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), nullptr, 0);
    if (n <= 0) throw std::runtime_error("utf8_to_wide: invalid UTF-8");
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), w.data(), n);
    return w;
}

} // namespace nwk
