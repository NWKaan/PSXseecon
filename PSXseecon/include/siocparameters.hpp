#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "mypar.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>

namespace nwk {
	//
	// SiocParameters
	// is a class containg the parameters to connect to the IOCP server
	// and to the .ssi or .lst file that is run by SIOC.
	//
	class SiocParameters final {
	public:
		SiocParameters() = default;
		~SiocParameters() = default;

		SiocParameters(SiocParameters const& v) = default;
		auto operator=(SiocParameters const& v) -> SiocParameters& = default;

		auto toString() const -> std::string;

		StringPar hostaddress = { {}, "IOCP_HOSTADDRESS" };
		Uint16Par port = { 0, "IOCP_port" };
		StringPar configfile = { {"?"}, "CONFIG_FILE" };
	};

	using SiocParametersPtr = std::unique_ptr<SiocParameters>;

	// Returns the first readable sioc.ini under root, or an empty path if the search finds none or is cancelled.
	[[nodiscard]] auto gf_findSiocIni(const std::filesystem::path& root, std::stop_token stop) -> std::filesystem::path;

	// Valid PSXseecon.cfg settings take precedence over sioc.ini.
	// An explicitly supplied SIOC folder replaces automatic folder discovery.
	// Returns an empty pointer when the search is cancelled.
	auto gf_determineSiocParameters(std::stop_token stop,
		std::optional<std::filesystem::path> siocFolder = std::nullopt) -> SiocParametersPtr;
} // namespace nwk

