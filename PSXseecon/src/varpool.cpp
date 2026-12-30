//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"
#include "varpool_impl.hpp"

namespace nwk {
	using namespace std::literals;

	VarPool::Impl::~Impl() {
		terminals_by_controller_.clear();
		varnumbers_.clear();
		pool_.clear();
		inicio_.clear();
		inicio_psx_.clear();
	}

	auto VarPool::Impl::configuredRcpModes() -> RcpModes {
		return {*g_CfgDualRCPLeft, *g_CfgDualRCPCenter, *g_CfgDualRCPRight};
	}

	auto VarPool::Impl::isInternalQhVar(Qcode q) const -> bool {
		return q >= Qcode::Qh0 && q < Qcode::QhSIZE && terminals_by_controller_.contains(q);
	}

	auto VarPool::Impl::storeVarPtr(std::unique_ptr<Var> ptr) -> Qcode {
		if (!ptr) {
			throw std::runtime_error("VarPoolImpl::storeVarPtr is null"s);
		}
		const auto q = ptr->getQcode();
		if (!pool_.try_emplace(q, std::move(ptr)).second) {
			throw std::runtime_error("VarPoolImpl::storeVarPtr var already exists, var "s + gf_Qcode2Str(q) + " already exists"s);
		}
		return q;
	}

	auto VarPool::Impl::storeTerminal(Qcode controller, std::unique_ptr<Var> terminal) -> void {
		const auto q = storeVarPtr(std::move(terminal));
		terminals_by_controller_[controller].push_back(q);
	}

	auto VarPool::Impl::getVarPtr(Qcode q) const -> Var* {
		if (const auto it = pool_.find(q); it != pool_.end()) {
			return it->second.get();
		}
		return nullptr;
	}

	auto VarPool::Impl::eraseInactives(QcodeSet const& actives) -> void {
		std::erase_if(pool_, [&actives](auto const& entry) { return !actives.contains(entry.first); });
	}

	static auto lf_addSp(std::string const& s, uint32_t num) -> std::string	{
		std::string q{ s };
		while (q.size() < num) {
			q += ' ';
		}
		return q;
	}

	auto VarPool::Impl::logVarnumbers() -> void {
		constexpr auto variables_per_line = 5;
		std::string line;
		auto variables_on_line = 0;
		for (auto const& [qcode, var] : pool_) {
			line += gf_Qcode2Str(qcode) + " \"" + lf_addSp(var->getName() + "\"", 20);
			if (++variables_on_line == variables_per_line) {
				varnumbers_.push_back(line);
				line.clear();
				variables_on_line = 0;
			}
		}
		if (!line.empty()) {
			varnumbers_.push_back(std::move(line));
		}
	}

	auto VarPool::Impl::appendSiocListRows(std::vector<SiocListRow>& rows) const -> void {
		for (auto const& [q, var] : pool_) {
			if (q < Qcode::Qh0 || isInternalQhVar(q)) {
				continue;
			}
			auto qcode = gf_var2Qcode(q);
			if (qcode.empty()) {
				qcode = var->getExpandedQcode();
			}

			// Sort by the numeric part within each Qcode family, then by the original columns.
			auto sort_code = qcode;
			if (sort_code.size() >= 3 && sort_code.size() < 5) {
				sort_code.insert(2, 5 - sort_code.size(), '0');
			}
			const auto type = var->getType();
			const auto info = var->isInfoVar();
			rows.push_back({lf_addSp(sort_code, 5U),
				lf_addSp(qcode, 5U) + ", " + lf_addSp(var->getName(), 20U) + ", " + lf_addSp(gf_Qcode2Str(q), 4U) + ", " +
				lf_addSp(info ? "" : type, 11U) + ", " + (info ? type : "")});
		}
	}

	auto VarPool::Impl::createInicioVars() -> void {
    std::ranges::for_each(std::as_const(pool_), [this](auto const& sp) -> auto {	
			if (!(*(sp.second)).isInfoVar()) {  // is it a ControlVar?
				inicio_.insert(sp.first);
			};});
	}

	auto VarPool::Impl::createInicioPsxVars() -> void {
    std::ranges::for_each(std::as_const(pool_), [this](auto const& sp) -> auto {	inicio_psx_.insert(sp.first); });
	}

	auto VarPool::Impl::preInitAllVars(const VarPool& pool) const -> void {
		for (const auto& entry : pool_) {
			entry.second->preInitialise(pool);
		}
	}

	auto VarPool::Impl::preparePool(QcodeSet& vars_found_in_configfile) -> void {
		createPsxseeconVars(configuredRcpModes());
		std::erase_if(vars_found_in_configfile, [this](Qcode q) { return isInternalQhVar(q); });
	}

	auto VarPool::Impl::configurePool(QcodeSet const& vars_found_in_configfile) -> void {
		const auto rcp = configuredRcpModes();
		if (pool_.empty()) {
			createPsxseeconVars(rcp);
		}
		eraseInactives(vars_found_in_configfile);
		if (pool_.empty()) {
			throw UserErrorException(1, "No variables found in your CONFIG_FILE"s);
		}
		createInicioVars();
		total_vars_ = static_cast<uint32_t>(pool_.size());
		logVarnumbers();

		createInternalVars(rcp);
		QcodeSet actives(vars_found_in_configfile);
		for (auto const& [controller, terminals] : terminals_by_controller_) {
			if (std::ranges::any_of(terminals, [&vars_found_in_configfile](Qcode terminal) {
				return vars_found_in_configfile.contains(terminal);
			})) {
				actives.insert(controller);
			}
		}
		eraseInactives(actives);
		createInicioPsxVars();
	}

	VarPool::VarPool()
		:
		pImpl_(std::make_unique<Impl>()) {
	}

	VarPool::~VarPool() = default;

	auto VarPool::generateSIOCVarsList() -> void {
		std::vector<Impl::SiocListRow> rows;
		for (const bool dual : {true, false}) {
			Impl catalog;
			catalog.createPsxseeconVars({dual, dual, dual});
			catalog.appendSiocListRows(rows);
		}
		std::ranges::sort(rows);
		rows.erase(std::unique(rows.begin(), rows.end()), rows.end());

		const auto file = std::filesystem::path("SIOC_variables_by_Qcode.txt"s);
		TxtFileWriter w;
		if (!w.openFile(file)) {
			throw std::runtime_error(std::format("Could not write {}", file.string()));
		}
		w.line(std::format("[{} SIOC variables for PSX, by Qcode, version {}]", rows.size(), VER_FILEVERSION_STR));
		for (auto const& row : rows) {
			w.line(row.text);
		}
		g_log.line(std::format("{} written, with {} SIOC variables.", file.string(), rows.size()));
	}


	auto VarPool::preparePool(QcodeSet& vars_found_in_configfile) -> void {
		pImpl_->preparePool(vars_found_in_configfile);
	}

	auto VarPool::configurePool(QcodeSet const& vars_found_in_configfile) -> void {
		pImpl_->configurePool(vars_found_in_configfile);
	}

	auto VarPool::getVarPtr(Qcode q) const -> Var* {
		return (*pImpl_).getVarPtr(q);
	}

	auto VarPool::getInicio() const noexcept -> QcodeSet const& {
		return (*pImpl_).inicio_;
	}

	auto VarPool::getInicioPsx() const noexcept -> QcodeSet const& {
		return (*pImpl_).inicio_psx_;
	}

	auto VarPool::getNumberOfVars() const noexcept -> uint32_t {
		return (*pImpl_).total_vars_;
	}

	auto VarPool::preInitAllVars() const -> void {
		pImpl_->preInitAllVars(*this);
	}

	auto VarPool::getVarNumbersForLog() const noexcept -> const std::list<std::string>& {
		return (*pImpl_).varnumbers_;
	}

}  
