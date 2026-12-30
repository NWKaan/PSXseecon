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

	auto gf_setPSXTfcExternal(const bool on) -> void;
	auto gf_sendCDUClearDelayed(const Qcode var) -> void;

	inline TxtFileWriter g_log;
	inline Gui g_gui;

	inline constinit SiocParametersPtr g_siocparameters{ nullptr };

	inline constexpr auto g_ProductName{ "PSXseecon" };

}

