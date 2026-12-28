#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "stdafx.hpp"

namespace nwk {
	class ToPSXClient final : public ToTCPIPClient {
	public:
		ToPSXClient();
		~ToPSXClient() = default;
		auto demandForQi(uint32_t num) const -> void;
		auto demandForQs(uint32_t num) const -> void;
		auto exit() -> void override;

	protected:
		auto flushElement(QcodeValueData const& e) -> void override;
		auto endOfFlush() -> void override;

	private:
		template<typename T>
		auto appendQMessage(char type, uint32_t num, const T& value) -> void;
		std::string flushbuf_;
	};
}
