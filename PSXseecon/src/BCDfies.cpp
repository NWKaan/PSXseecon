//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"

namespace nwk {
	// signed

	auto gf_i2BCD3bn(const int32_t i) -> bcd {
		if (i >= 0) {
			return gf_ui2BCD3b(static_cast<uint32_t>(i));
		}
		const auto ii{ static_cast<uint32_t>(-i) };
		const auto d0{ ii % 10U };
		auto d1{ (ii % 100U) / 10U };
		auto d2{ (ii % 1'000U) / 100U };
		if (0 != d2) {
			throw std::runtime_error(std::format("gf_i2BCD3bn: negative var to big: {}", i));
		}
		if (0 == d1) {  // shift minus to middle digit
			d1 = gkBcdMinusDigit;
			d2 = gkBcdBlankDigit;
		} else {
			d2 = gkBcdMinusDigit;
		}
		return d0 + (d1 * 0x10) + (d2 * 0x100);
	}
}
