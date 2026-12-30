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
	class VarPoolImpl;

	class VarPool final {
	public:
		VarPool();
		~VarPool();
		VarPool(const VarPool& v) = delete;
		auto operator=(const VarPool& v) -> VarPool& = delete;

		auto preparePool(QcodeSet& vars_found_in_configfile) const -> void;
		auto configurePool(QcodeSet const& vars_found_in_configfile) const -> void;
		auto preInitAllVars() const -> void;
		auto getInicio() const noexcept -> QcodeSet const&;
		auto getInicioPsx() const noexcept -> QcodeSet const&;
		// A returned pointer is valid until the entry is erased or the pool is destroyed.
		[[nodiscard]] auto getVarPtr(Qcode q) const -> Var*;
		auto getNumberOfVars() const noexcept -> uint32_t;
		auto getVarNumbersForLog() const noexcept -> const std::list<std::string>&;

#ifdef LIST_SIOC_VARS
    auto generateSIOCVarsList() -> void;
#endif

	private:
		const std::unique_ptr<VarPoolImpl> pImpl_;
	};
}
