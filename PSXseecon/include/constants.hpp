#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "targetver.hpp"

#include <windows.h>

#include <filesystem>

namespace nwk {

  inline constexpr auto gkSocketVersion22 = MAKEWORD(2, 2);

  inline const std::filesystem::path gkProductNameCfgPath{ "PSXseecon.cfg" };
} 


