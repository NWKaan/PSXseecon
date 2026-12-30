#pragma once

// Provide the headers needed by the production files compiled by this test project.
// The application's stdafx.hpp also instantiates its process-wide GUI and logger.
#include "condcomp.hpp"

#include <array>
#include <atomic>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <forward_list>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "BCDfies.hpp"
#include "exceptions.hpp"
#include "qcode.hpp"
#include "ssifilereader.hpp"
#include "support.hpp"
