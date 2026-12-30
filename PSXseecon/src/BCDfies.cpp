//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"
#include "BCDfies.hpp"

namespace nwk {
	// signed

	auto gf_i2BCD3bn(const int32_t i) -> bcd {
		if (i >= 0) {
			return gf_ui2BCD3b(static_cast<uint32_t>(i));
		}
		if (i < -99) {  // A minus sign leaves room for two digits.
			throw std::runtime_error(std::format("gf_i2BCD3bn: negative var to big: {}", i));
		}
		const auto magnitude{ static_cast<uint32_t>(-i) };
		const auto units{ magnitude % 10U };
		const auto tens{ magnitude / 10U };
		if (tens == 0) {
			return units + gkBcdMinusDigit * 0x10U + gkBcdBlankDigit * 0x100U;
		}
		return units + tens * 0x10U + gkBcdMinusDigit * 0x100U;
	}
}
