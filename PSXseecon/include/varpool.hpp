#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "qcode.hpp"

#include <cstdint>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nwk {
	class Var;

	class VarPool final {
	public:
		VarPool();
		~VarPool();
		VarPool(const VarPool& v) = delete;
		auto operator=(const VarPool& v) -> VarPool& = delete;

		auto preparePool(QcodeSet& vars_found_in_configfile) -> void;
		auto configurePool(QcodeSet const& vars_found_in_configfile) -> void;
		auto preInitAllVars() const -> void;
		auto getInicio() const noexcept -> QcodeSet const&;
		auto getInicioPsx() const noexcept -> QcodeSet const&;
		// A returned pointer is valid until the entry is erased or the pool is destroyed.
		[[nodiscard]] auto getVarPtr(Qcode q) const -> Var*;
		auto getNumberOfVars() const noexcept -> uint32_t;
		auto getVarNumbersForLog() const noexcept -> const std::list<std::string>&;
		auto generateSIOCVarsList() -> std::string;

	private:
		class CatalogBuilder;
		struct SiocListRow;
		struct RcpModes {
			bool left;
			bool center;
			bool right;
		};

		static auto configuredRcpModes() -> RcpModes;
		auto createPsxseeconVars(RcpModes rcp) -> void;
		auto createInternalVars(RcpModes rcp) -> void;
		auto logVarnumbers() -> void;
		auto appendSiocListRows(std::vector<SiocListRow>& rows) const -> void;
		auto createInicioVars() -> void;
		auto createInicioPsxVars() -> void;
		auto eraseInactives(QcodeSet const& actives) -> void;
		[[nodiscard]] auto isInternalQhVar(Qcode q) const -> bool;
		auto storeVarPtr(std::unique_ptr<Var> ptr) -> Qcode;
		auto storeTerminal(Qcode controller, std::unique_ptr<Var> terminal) -> void;

		uint32_t total_vars_ = 0;
		std::list<std::string> varnumbers_;
		QcodeSet inicio_;
		QcodeSet inicio_psx_;
		std::map<Qcode, QcodeVector> terminals_by_controller_;
		std::map<Qcode, std::unique_ptr<Var>> pool_;
	};
}
