#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "varpool.hpp"

#include <map>

namespace nwk {
	class VarPool::Impl final {
	public:
		struct RcpModes {
			bool left;
			bool center;
			bool right;
		};

#ifdef LIST_SIOC_VARS
		struct SiocListRow {
			std::string sort_code;
			std::string text;

			auto operator<=>(const SiocListRow&) const = default;
		};
#endif

		Impl() = default;
		~Impl();
		Impl(Impl const& v) = delete;
		auto operator=(Impl const& v) -> Impl& = delete;
		Impl(Impl&& v) = delete;
		auto operator=(Impl&& v) -> Impl& = delete;

		auto preparePool(QcodeSet& vars_found_in_configfile) -> void;
		auto configurePool(QcodeSet const& vars_found_in_configfile) -> void;
		auto createPsxseeconVars(RcpModes rcp) -> void;
		auto preInitAllVars(const VarPool& pool) const -> void;
#ifdef LIST_SIOC_VARS
		auto appendSiocListRows(std::vector<SiocListRow>& rows) const -> void;
#endif
		[[nodiscard]] auto getVarPtr(Qcode q) const -> Var*;

		uint32_t total_vars_ = 0;
		std::list<std::string> varnumbers_;
		QcodeSet inicio_;
		QcodeSet inicio_psx_;

	private:
		std::map<Qcode, QcodeVector> terminals_by_controller_;
		std::map<Qcode, std::unique_ptr<Var>> pool_;

		static auto configuredRcpModes() -> RcpModes;
		auto createInternalVars(RcpModes rcp) -> void;
		auto createInternalVarElements(RcpModes rcp) -> void;
		auto logVarnumbers() -> void;
		auto createInicioVars() -> void;
		auto createInicioPsxVars() -> void;
		auto eraseInactives(QcodeSet const& actives) -> void;
		[[nodiscard]] auto isInternalQhVar(Qcode q) const -> bool;
		auto storeVarPtr(std::unique_ptr<Var> ptr) -> Qcode;
		auto storeTerminal(Qcode controller, std::unique_ptr<Var> terminal) -> void;

		auto ch_AlternateActionSwitch(const Qcode q, std::string const& name) -> void;
		auto ch_MomentaryActionSwitch(const Qcode q, std::string const& name) -> void;
		auto ch_AutoStart1234Var(const Qcode q, std::string const& name) -> void;
		auto ch_GuaMonToggleType2(const Qcode q, std::string const& name) -> void;
		auto ch_GuaOnOffOnVar(const Qcode q, std::string const& name) -> void;
		auto ch_ValueControlVar(const Qcode q, std::string const& name, const MinMax minmax) -> void;
		auto ch_ContinuousValueControlVar(const Qcode q, std::string const& name, const MinMax minmax) -> void;
		auto ch_Potentiometer270(const Qcode q, std::string const& name) -> void;
		auto ch_OCKeyboard(const Qcode q, std::string const& name) -> void;
		auto ch_InfiniteRotarySelector(const Qcode q, std::string const& name, const int32_t range, const bool direction) -> void;
		auto ch_TransponderKey(const Qcode q, std::string const& name, uint32_t key_number, const Qcode exp_qcode) -> void;
		auto ch_RcpPushButton(const Qcode q, std::string const& name, uint32_t key_number, const Qcode exp_qcode) -> void;
		auto ch_AcpPushButton(const Qcode q, std::string const& name, uint32_t key_number, const Qcode exp_qcode) -> void;
		auto ch_CduKeyboardVar(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto ch_QhMomActionCollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements) -> void;
		auto ch_QhEVACPshButtonsCollectionVar(const Qcode q, std::string const& name) -> void;
		auto ch_QhEVACSignalCmndsCollectionVar(const Qcode q, std::string const& name) -> void;
		auto ch_QhRotSwitchCollectionVar(const Qcode q, std::string const& name) -> void;
		auto ch_QhOnOffOnSwitchCollectionVar(const Qcode q, std::string const& name) -> void;
		auto ch_QhFireSwitchVar(const Qcode q, std::string const& name) -> void;
		auto ch_CollRotSwitchTerminal(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number, const uint32_t terminal_number) -> void;
		auto ch_CollRotSwitchTerminal1(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t terminal_number) -> void;
		auto ch_CollValueControlVar(const Qcode q, std::string const& name, const MinMax minmax, const Qcode controlling_var, const uint32_t element_number) -> void;
		auto ch_CollContinuousValueControlVar(const Qcode q, std::string const& name, const MinMax minmax, const Qcode controlling_var, const uint32_t element_number) -> void;
		auto ch_CollPotentiometer270(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number) -> void;
		auto ch_CollOnOffSwitch(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number,
		                       const CollOnOffSwitch::Type type = CollOnOffSwitch::Type::OnOff) -> void;
		auto ch_OnOffOnSwitch(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number) -> void;
		auto ch_CollMomActionSwitch(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number) -> void;
		auto ch_CollInfiniteRotarySelector(const Qcode q, std::string const& name, const int32_t range, const Qcode controlling_var, const uint32_t element_number, const bool direction) -> void;
		auto ci_QiControlVar(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto ci_QiValueControlVar(const Qcode q, std::string const& name, const Qcode exp_qcode, const MinMax minmax) -> void;
		auto ci_QiMomentaryActionSwitch(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto ci_QiAlternateActionSwitch(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto ci_QiDeltaControlVar(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto cs_QsECONCollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements) -> void;
		auto cs_QsControlCollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements) -> void;
		auto cs_QsCBLineVar(const Qcode q, std::string const& name, const uint32_t num_elements) -> void;
		auto cs_QsDeltaCollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements) -> void;
		auto cs_QsDeltaCollectionVar2(const Qcode q, std::string const& name) -> void;
		auto cs_WxRdrPanelPushVar(const Qcode q, std::string const& name, const uint32_t num_elements) -> void;
		auto cs_WxRdrPanelTurnVar(const Qcode q, std::string const& name, const uint32_t num_elements) -> void;
		auto cs_MalFunctionControlVar(const Qcode q, std::string const& name, Qcode exp_qcode) -> void;
		auto ih_IndicatorLightMcpIntegrated(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto ih_IndicatorLightBigActionSwitch(const Qcode q, std::string const& name, const Qcode volt_up, const Qcode volt_down, const Qcode exp_qcode) -> void;
		auto ih_IndicatorLightFuelCutoffSwitch(const Qcode q, std::string const& name, const Qcode volt, const Qcode exp_qcode) -> void;
		auto ih_IndicatorLightFireSwitch(const Qcode q, std::string const& name, const Qcode volt, const Qcode exp_qcode) -> void;
		auto ii_WhiteLightEngStartSwitch(const Qcode q, std::string const& name, const Qcode volt, const Qcode exp_qcode) -> void;
		auto ih_IndicatorLightSquibButton(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto ih_IndicatorLightELT(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto ih_EvacLight(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto ih_QhcodeInfo(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto ii_RCPIndicatorLights(const Qcode q, std::string const& name, const Qcode volt) -> void;
		auto ii_QcodeInfo(const Qcode q, std::string const& name) -> void;
		auto ii_StbyCompass(const Qcode q, std::string const& name) -> void;
		auto ii_ACPgreenLEDs(const Qcode q, std::string const& name, const LCR lcr) -> void;
		auto ii_AcpMICLights(const Qcode q, std::string const& name, const LCR lcr) -> void;
		auto ii_CallFrLight(const Qcode q, std::string const& name, const LCR lcr, const Qcode exp_qcode) -> void;
		auto ii_CduIndicatorLights(const Qcode q, std::string const& name, const Qcode volt) -> void;
		auto ii_IndicatorLightNotIntegrated(const Qcode q, std::string const& name, const Qcode volt) -> void;
		auto is_ExpQcodeInfo(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto is_RcpDispl(const Qcode q, std::string const& name) -> void;
		auto is_SquawkDispl(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto is_XpdrFail(const Qcode q, std::string const& name, const Qcode exp_qcode) -> void;
		auto is_ClockVar(Qcode q, std::string const& name, Qcode volt, Qcode exp_qcode, std::string type) -> void;
		auto is_TimerVar(const Qcode q, std::string const& name, const Qcode  volt, const Qcode exp_qcode) -> void;
	};
}
