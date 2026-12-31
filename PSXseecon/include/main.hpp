#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "gui.hpp"
#include "qcode.hpp"
#include "siocparameters.hpp"
#include "txtfileio.hpp"

namespace nwk {

	inline TxtFileWriter g_log;
	inline Gui g_gui;

	inline constinit SiocParametersPtr g_siocparameters{ nullptr };

	inline constexpr auto g_ProductName{ "PSXseecon" };

}

