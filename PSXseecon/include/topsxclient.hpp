#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "TCPIPclients.hpp"
#include "qcode.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace nwk {
	[[nodiscard]] auto gf_qhInfoMask(Qcode q) noexcept -> int32_t;

	class ToPSXClient final : public ToTCPIPClient {
	public:
		ToPSXClient();
		~ToPSXClient() = default;
		auto sendClientName(std::string_view id, std::string_view description) const -> void;
		auto demandFor(Qcode q) const -> void;
		auto sendCduClearReleases() -> void;
		auto exit() -> void override;

	protected:
		auto flushElement(QcodeValueData const& e) -> void override;
		auto endOfFlush() -> void override;

	private:
		template<typename T>
		auto appendQMessage(char type, uint32_t num, const T& value) -> void;
		std::string flushbuf_;
		QcodeVector pendingCduClearReleases_;
	};
}
