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
	class Var {
	public:
		Var() = delete;
		virtual ~Var() = default;
		Var(const Var& v) = delete;
		Var(Var&& v) = delete;
		auto operator=(const Var& v) -> Var& = delete;   // prevent assignments 
		auto operator=(Var&& v) -> Var& = delete;  //  ,,

		virtual auto preInitialise() -> void = 0;

		// Is called at the time all the objects have been created.
		// This gives us an opportunity to set links to other objects
		// (such as Internal Objects)

		virtual auto check() -> void = 0;

		// Is called regularly (in the polling process),
		// this is as well the case for infovars as for leading control vars.


		virtual auto act() -> void = 0;

		// acts upon receiving a new value, either to the PSX (control vars) or to SIOC.


		virtual auto setValue(const int32_t v) -> void = 0;

		// Sets  the new value.
		// This method is virtual because subclasses may overrule to add range checking (for instance).
		// A Var can get a new value with method setValue, either in the
		// check method, or upon receival of a SIOC var-value change, then the
		// Setvalue method is called from the FromSiocClient object.

		virtual auto isInfoVar() const noexcept -> bool = 0;
		// or controlvar if false,  Note: Infovar needs checking at 5Hz (polling)
		virtual auto needsCheck() const noexcept -> bool = 0;   // not all Infovars need checking ...

		auto getName() const noexcept -> std::string const&;
		virtual auto getType() const -> std::string;
		virtual auto getExpandedQcode() const -> std::string;
		auto getQcode() const noexcept -> Qcode;
		auto getValue() const noexcept -> int32_t;

	protected:
		Var(const Qcode var, std::string name);
		const std::string name_;
		const Qcode qcode_;
		int32_t val_{ 0 };
	};

	auto gf_var2Qcode(Qcode q) -> std::string;

	using SharedVarPtr = std::shared_ptr<Var>;
	using SharedVarPtrVector = std::vector<SharedVarPtr>;
	using RefToSharedVarPtrFunctionWithQcodePar = std::function<SharedVarPtr(Qcode)>;

	using CDUArray = std::array<uint32_t, 89>;

	auto updateOCCduKeys(const CDUArray& codes) noexcept -> void;

	auto gf_getIFRData() -> std::optional<QcodeValueData>;

	enum class LCR : uint32_t {
		left, center, right
	};

	struct MinMax final {
		int32_t min;
		int32_t max;
		MinMax(const int32_t min, const int32_t max) noexcept;
		MinMax(const int32_t max) noexcept;  // min = 0
	};

	struct DeltaColVal {
		nwk::Qcode qcode;
		std::string val;
	};

	auto gf_getDCVData() -> std::optional<DeltaColVal>;

	class CollectionVar;

	class ControlVar : public Var {
	public:
		~ControlVar() = default;

		auto preInitialise() -> void override;
		auto setValue(const int32_t v) -> void override;
		auto check() -> void override;
		auto act() -> void override;
		auto isInfoVar() const noexcept -> bool final;
		auto needsCheck() const noexcept -> bool final;
		virtual auto sendToPSX() const -> void;
		virtual auto sendToPSX(const int32_t value) const -> void;
		static bool syncPhase_;

	protected:
		ControlVar(const Qcode q, std::string const& name);
		static auto getControllingCollection(Qcode q) -> std::shared_ptr<CollectionVar>;
		static const RefToSharedVarPtrFunctionWithQcodePar varptrfie_;
		static const std::shared_ptr<Client> toPSXPtr_;
	};

	class MomentaryActionSwitch : public ControlVar {
	public:
		MomentaryActionSwitch(const Qcode q, std::string const& name);
		~MomentaryActionSwitch() = default;

		auto act() -> void override;
		auto setValue(const int32_t v) -> void override;
		auto getType() const -> std::string override;
	};

	class AlternateActionSwitch : public ControlVar {
	public:
		AlternateActionSwitch(const Qcode q, std::string const& name);
		~AlternateActionSwitch() = default;

		auto setValue(const int32_t v) -> void override;
		auto getType() const -> std::string override;
	};

	class ValueControlVar : public ControlVar {
	public:
		ValueControlVar(const Qcode q, std::string const& name, const MinMax minmax);
		~ValueControlVar() = default;

		auto setValue(const int32_t v) -> void override;
		auto getType() const -> std::string override;

	private:
		const MinMax minmax_;
	};

	class ContinuousValueControlVar : public ControlVar {
	public:
		ContinuousValueControlVar(const Qcode q, std::string const& name, const MinMax minmax);
		~ContinuousValueControlVar() = default;

		auto setValue(const int32_t v) -> void override;
		auto getType() const -> std::string override;

	private:
		const MinMax minmax_;
		const int32_t delta_;
	};

	class Potentiometer270ControlVar : public ControlVar {
	public:
		Potentiometer270ControlVar(const Qcode q, std::string const& name);
		~Potentiometer270ControlVar() = default;

		auto setValue(const int32_t v) -> void override;
		auto getType() const -> std::string override;

	private:
		static constexpr int32_t kMax_ = 4713;
		static constexpr int32_t kMin_ = 0;
		static constexpr int32_t kDelta_ = 47;
	};

	class ExpControlVar : public ControlVar {
	public:
		~ExpControlVar() = default;

		auto act() -> void override;
		auto getExpandedQcode() const -> std::string override;
		auto sendToPSX(const int32_t value) const -> void override;

	protected:
		ExpControlVar(const Qcode q, std::string const& name, const Qcode expqcode);
		const Qcode expqcode_;
	};

	class MalFunctionControlVar final : public ExpControlVar {
	public:
		MalFunctionControlVar(const Qcode q, std::string const& name, const Qcode expqcode);
		~MalFunctionControlVar() = default;

		auto getType() const -> std::string override;
		auto act() -> void override;
	};

	class QiControlVar : public ExpControlVar {
	public:
		QiControlVar(const Qcode q, std::string const& name, const Qcode expqcode);
		~QiControlVar() = default;

		auto getType() const -> std::string override;
	};

	class QiValueControlVar : public QiControlVar {
	public:
		QiValueControlVar(const Qcode q, std::string const& name, const Qcode expqcode, const MinMax minmax);
		~QiValueControlVar() = default;

		auto getType() const -> std::string override;
		auto setValue(const int32_t v) -> void override;

	private:
		const MinMax minmax_;
	};

	class QiMomentaryActionSwitch : public QiControlVar {
	public:
		QiMomentaryActionSwitch(const Qcode q, std::string const& name, const Qcode expqcode);
		~QiMomentaryActionSwitch() = default;

		auto setValue(const int32_t v) -> void override;
		auto act() -> void override;
		auto getType() const -> std::string override;
	};

	class QiAlternateActionSwitch : public QiControlVar {
	public:
		QiAlternateActionSwitch(const Qcode q, std::string const& name, const Qcode expqcode);
		~QiAlternateActionSwitch() = default;

		auto setValue(const int32_t v) -> void override;
		auto getType() const -> std::string override;
	};

	class QiDeltaControlVar final : public QiMomentaryActionSwitch {
	public:
		QiDeltaControlVar(const Qcode q, std::string const& name, const Qcode expqcode);
		~QiDeltaControlVar() = default;

		auto setValue(const int32_t v) -> void override;
	};

	class CduKeyboardVar final : public ExpControlVar {  // ! can only be used for Qh controls that do not need to be re-sent, such as Keyboard values -1 .. 68
	public:
		CduKeyboardVar(const Qcode q, std::string const& name, const Qcode expqcode);
		~CduKeyboardVar() = default;

		auto setValue(const int32_t v) -> void override;
		auto getType() const -> std::string override;
	};

	class GuaMonToggleType2 final : public AlternateActionSwitch {
	public:
		GuaMonToggleType2(const Qcode q, std::string const& name);
		~GuaMonToggleType2() = default;

		auto act() -> void override;
	};

	class InfiniteRotarySelector : public ControlVar {
	public:
		InfiniteRotarySelector(const Qcode q, std::string const& name, const int32_t range, const bool direction);
		~InfiniteRotarySelector() = default;

		auto act() -> void override;
		auto getType() const -> std::string override;

	protected:
		[[nodiscard]] auto boundedDelta() const noexcept -> int32_t;

	private:
		const int32_t max_delta_low_;
		const int32_t max_delta_high_;
		const bool direction_;
	};

	class AutoStart1234Var final : public AlternateActionSwitch {
	public:
		AutoStart1234Var(const Qcode q, std::string const& name);
		~AutoStart1234Var() = default;

		auto act() -> void override;
	};

	class CollectionVar : public ControlVar {
	public:
		CollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements);
		~CollectionVar() = default;

		auto preInitialise() -> void override;
		virtual auto registerElement(uint32_t) -> void {}
		virtual auto setElementValue(const uint32_t element_number, const int32_t value) -> void;
		auto getType() const -> std::string override;

	protected:
		const uint32_t num_elements_;
		std::vector<int32_t> elements_;
	};

	class QsECONCollectionVar : public CollectionVar {
	public:
		QsECONCollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements);
		~QsECONCollectionVar() = default;

		auto act() -> void override;
	};

	class Qs120Var final : public QsECONCollectionVar {
	public:
		Qs120Var(const Qcode q, std::string const& name, const uint32_t num_elements);
		~Qs120Var() = default;

		auto act() -> void override;
	};

	class Qs357Var final : public QsECONCollectionVar {
	public:
		Qs357Var(const Qcode q, std::string const& name, const uint32_t num_elements);
		~Qs357Var() = default;

		auto act() -> void override;
	};

	class QsCBLineVar final : public CollectionVar {
	public:
		QsCBLineVar(const Qcode q, std::string const& name, const uint32_t num_elements);
		~QsCBLineVar() = default;

		auto registerElement(uint32_t element_number) -> void override;
		auto act() -> void override;

	private:
		std::vector<bool> registered_elements_;
	};

	class QsDeltaCollectionVar final : public CollectionVar {
	public:
		QsDeltaCollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements);
		~QsDeltaCollectionVar() = default;

		auto act() -> void override;
	};

  class QsDeltaCollectionVar2 final : public CollectionVar {
  public:
    QsDeltaCollectionVar2(const Qcode q, std::string const& name);
    ~QsDeltaCollectionVar2() = default;

    auto act() -> void override;
  };



	class WxRdrPanelPushVar final : public CollectionVar {
	public:
		WxRdrPanelPushVar(const Qcode q, std::string const& name, const uint32_t num_elements);
		~WxRdrPanelPushVar() = default;

		auto act() -> void override;

	private:
		static auto sw2Str(const int32_t i) -> std::string;
	};

	class WxRdrPanelTurnVar final : public CollectionVar {
	public:
		WxRdrPanelTurnVar(const Qcode q, std::string const& name, const uint32_t num_elements);
		~WxRdrPanelTurnVar() = default;

		auto act() -> void override;
	};

	class QhMomActionCollectionVar final : public CollectionVar {
	public:
		QhMomActionCollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements);
		~QhMomActionCollectionVar() = default;

		auto act() -> void override;
	};

	class QhEVACPshButtonsCollectionVar final : public CollectionVar {
	public:
		QhEVACPshButtonsCollectionVar(const Qcode q, std::string const& name);
		~QhEVACPshButtonsCollectionVar() = default;

		auto act() -> void override;
	};

	class QhEVACSignalCmndsCollectionVar final : public CollectionVar {
	public:
		QhEVACSignalCmndsCollectionVar(const Qcode q, std::string const& name);
		~QhEVACSignalCmndsCollectionVar() = default;

		auto act() -> void override;
	};

	class QhRotSwitchCollectionVar final : public CollectionVar {
	public:
		QhRotSwitchCollectionVar(const Qcode q, std::string const& name);
		~QhRotSwitchCollectionVar() = default;

		auto act() -> void override;
	};

	class QhFireSwitchVar final : public CollectionVar {
	public:
		QhFireSwitchVar(const Qcode q, std::string const& name);
		~QhFireSwitchVar() = default;

		auto act() -> void override;
	};

	class QhOnOffOnSwitchCollectionVar final : public CollectionVar {
	public:
		QhOnOffOnSwitchCollectionVar(const Qcode q, std::string const& name);
		~QhOnOffOnSwitchCollectionVar() = default;

		auto act() -> void override;
	};

	class GuaOnOffOnVar final : public CollectionVar {
	public:
		GuaOnOffOnVar(const Qcode q, std::string const& name);
		~GuaOnOffOnVar() = default;

		auto act() -> void override;
	};

	class CollRotSwitchTerminal : public AlternateActionSwitch {
	public:
		CollRotSwitchTerminal(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number, const uint32_t terminal_number);
		~CollRotSwitchTerminal() = default;

		auto preInitialise() -> void override;
		auto act() -> void override;
		auto getType() const -> std::string override;
		auto getExpandedQcode() const -> std::string override;

	protected:
		const uint32_t terminal_number_;
		const Qcode controlling_var_;
		const uint32_t element_number_;
		std::shared_ptr<CollectionVar> collection_object_ = nullptr;
	};

	class CollRotSwitchTerminal1 final : public CollRotSwitchTerminal {
	public:
		CollRotSwitchTerminal1(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t terminal_number);
		~CollRotSwitchTerminal1() = default;

	};

	class CollOnOffSwitch : public CollRotSwitchTerminal {
	public:
		CollOnOffSwitch(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number);
		~CollOnOffSwitch() = default;

		auto act() -> void override;
		auto getType() const -> std::string override;
	};

	class OnOffOnSwitch : public CollOnOffSwitch {
	public:
		OnOffOnSwitch(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number);

		auto getType() const -> std::string override;
	};

	class CollInfiniteRotarySelector final : public InfiniteRotarySelector {
	public:
		CollInfiniteRotarySelector(const Qcode q, std::string const& name, const int32_t range, const Qcode controlling_var, const uint32_t element_number, const bool direction); // direction 1 or -1
		~CollInfiniteRotarySelector() = default;

		auto preInitialise() -> void override;
		auto act() -> void override;
		auto getExpandedQcode() const -> std::string override;

	private:
		const Qcode controlling_var_;
		const uint32_t element_number_;
		std::shared_ptr<CollectionVar> collection_object_ = nullptr;
	};

	class CollValueControlVar final : public ValueControlVar {
	public:
		CollValueControlVar(const Qcode q, std::string const& name, const MinMax minmax, const Qcode controlling_var, const uint32_t element_number);
		~CollValueControlVar() = default;

		auto preInitialise() -> void override;
		auto act() -> void override;
		auto getExpandedQcode() const -> std::string override;

	private:
		const Qcode controlling_var_;
		const uint32_t element_number_;
		std::shared_ptr<CollectionVar> collection_object_ = nullptr;
	};

	class CollContinuousValueControlVar final : public ContinuousValueControlVar {
	public:
		CollContinuousValueControlVar(const Qcode q, std::string const& name, const MinMax minmax, const Qcode controlling_var, const uint32_t element_number);
		~CollContinuousValueControlVar() = default;

		auto preInitialise() -> void override;
		auto act() -> void override;
		auto getExpandedQcode() const -> std::string override;

	private:
		const Qcode controlling_var_;
		const uint32_t element_number_;
		std::shared_ptr<CollectionVar> collection_object_ = nullptr;
	};

	class CollPotentiometer270ControlVar final : public Potentiometer270ControlVar {
	public:
		CollPotentiometer270ControlVar(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number);
		~CollPotentiometer270ControlVar() = default;

		auto preInitialise() -> void override;
		auto act() -> void override;
		auto getExpandedQcode() const -> std::string override;

	private:
		const Qcode controlling_var_;
		const uint32_t element_number_;
		std::shared_ptr<CollectionVar> collection_object_ = nullptr;
	};

	class CollMomActionSwitch final : public MomentaryActionSwitch {
	public:
		CollMomActionSwitch(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number);
		~CollMomActionSwitch() = default;

		auto preInitialise() -> void override;
		auto act() -> void override;
		auto getExpandedQcode() const -> std::string override;

	private:
		const Qcode controlling_var_;
		const uint32_t element_number_;
		std::shared_ptr<CollectionVar> collection_object_ = nullptr;
	};

	class ExpPshButton : public ExpControlVar {
	public:
		~ExpPshButton() = default;

		auto setValue(const int32_t v) -> void final;
		auto getType() const -> std::string override;

	protected:
		ExpPshButton(const Qcode q, std::string const& name, const uint32_t key_number, const Qcode expqcode);
		const uint32_t key_number_;
	};

	class TransponderKey final : public ExpPshButton {
	public:
		TransponderKey(const Qcode q, std::string const& name, const uint32_t key_number, const Qcode expqcode);
		~TransponderKey() = default;

		auto act() -> void override;
		auto getType() const -> std::string override;
	};

	class RcpPushbutton final : public ExpPshButton {
	public:
		RcpPushbutton(const Qcode q, std::string const& name, const uint32_t key_number, const Qcode expqcode);
		~RcpPushbutton() = default;

		auto act() -> void override;
		auto getType() const -> std::string override;
	};

	class AcpPushbutton final : public ExpPshButton {
	public:
		AcpPushbutton(const Qcode q, std::string const& name, uint32_t key_number, const Qcode expqcode);
		~AcpPushbutton() = default;

		auto act() -> void override;
		auto getType() const -> std::string override;
	};

	class OCKeyboard final : public ControlVar {
	public:
		OCKeyboard(const Qcode q, std::string const& name);
		~OCKeyboard() = default;

		auto act() -> void override;
		auto getType() const -> std::string override;

	private:
		bool atc_sent_{ false };
	};





	// INFO VARS

	class InfoVar : public Var {
	public:
		~InfoVar() = default;

		auto preInitialise() -> void final;
		auto setValue(const int32_t v) -> void override;
		auto act() -> void final;
		auto isInfoVar() const noexcept -> bool final;
		auto needsCheck() const noexcept -> bool override;

	protected:
		InfoVar(const Qcode q, std::string const& name);
		auto checkAct(const int32_t panelVal) -> void;
		auto sendToSioc() -> void;   // and thereby to your home cockpit
		const static RefToSharedVarPtrFunctionWithQcodePar varptrfie_;
		const static std::shared_ptr<Client> tosiocptr_;
	};

	class IndicatorLightNotIntegrated : public InfoVar {
	public:
		IndicatorLightNotIntegrated(const Qcode q, std::string const& name, const Qcode volt);
		~IndicatorLightNotIntegrated() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	protected:
		const Qcode volt_;
	};

	class CduIndicatorLights final : public InfoVar {
	public:
		CduIndicatorLights(const Qcode q, std::string const& name, const Qcode volt);
		~CduIndicatorLights() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const Qcode volt_;
	};

	class AcpMICLights final : public InfoVar {
	public:
		AcpMICLights(const Qcode q, std::string const& name, const LCR lcr);
		~AcpMICLights() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const LCR lcr_;
	};

	class ACPgreenLEDs final : public InfoVar {
	public:
		ACPgreenLEDs(const Qcode q, std::string const& name, const LCR lcr);
		~ACPgreenLEDs() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const LCR lcr_;
	};

	class QcodeInfo : public InfoVar {
	public:
		QcodeInfo(const Qcode q, std::string const& name);
		~QcodeInfo() = default;

		auto setValue(const int32_t v) -> void override;
		auto check() -> void override;
		auto needsCheck() const noexcept -> bool override;
		auto getType() const -> std::string override;
	};

	class StbyCompass final : public QcodeInfo {
	public:
		StbyCompass(const Qcode q, std::string const& name);
		~StbyCompass() = default;

		auto setValue(const int32_t v) -> void override;
	};

	class ExpQscodeInfo : public QcodeInfo {
	public:
		ExpQscodeInfo(const Qcode q, std::string const& name, const Qcode expqcode);
		~ExpQscodeInfo() = default;

		auto getExpandedQcode() const -> std::string override;

	protected:
		const Qcode expqcode_;
	};

	class QhcodeInfo final : public ExpQscodeInfo {
	public:
		QhcodeInfo(const Qcode q, std::string const& name, const Qcode expqcode);
		~QhcodeInfo() = default;

		auto getType() const -> std::string override;
	};


	class ExpQscodeInfoVar : public InfoVar {
	public:
		ExpQscodeInfoVar(const Qcode q, std::string const& name, const Qcode expqcode);
		~ExpQscodeInfoVar() = default;

		auto getExpandedQcode() const -> std::string override;

	protected:
		const Qcode expqcode_;
	};

	class RCPIndicatorLights final : public InfoVar {
	public:
		RCPIndicatorLights(const Qcode q, std::string const& name, const Qcode volt);
		~RCPIndicatorLights() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const Qcode volt_;
	};

	class IndicatorLightMcpIntegrated final : public ExpQscodeInfoVar {
	public:
		IndicatorLightMcpIntegrated(const Qcode q, std::string const& name, const Qcode expqcode);
		~IndicatorLightMcpIntegrated() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;
	};

	class IndicatorLightBigActionSwitch final : public ExpQscodeInfoVar {  // Big Mom Action or Big Alternate Action
	public:
		IndicatorLightBigActionSwitch(const Qcode q, std::string const& name, const Qcode volt_up, const Qcode volt_down, const Qcode expqcode);
		~IndicatorLightBigActionSwitch() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const Qcode volt_up_;
		const Qcode volt_down_;
	};

	class IndicatorLightFuelCutoffSwitch final : public ExpQscodeInfoVar {
	public:
		IndicatorLightFuelCutoffSwitch(const Qcode q, std::string const& name, const Qcode volt, const Qcode expqcode);
		~IndicatorLightFuelCutoffSwitch() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const Qcode volt_;
	};

	class WhiteLightEngStartSwitch final : public ExpQscodeInfoVar {
	public:
		WhiteLightEngStartSwitch(const Qcode q, std::string const& name, const Qcode volt, const Qcode expqcode);
		~WhiteLightEngStartSwitch() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const Qcode volt_;
	};

	class IndicatorLightFireSwitch final : public ExpQscodeInfoVar {
	public:
		IndicatorLightFireSwitch(const Qcode q, std::string const& name, const Qcode volt, const Qcode expqcode);
		~IndicatorLightFireSwitch() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const Qcode volt_;
	};

	class IndicatorLightSquibButton final : public ExpQscodeInfoVar {
	public:
		IndicatorLightSquibButton(const Qcode q, std::string const& name, const Qcode expqcode);
		~IndicatorLightSquibButton() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;
	};

	class IndicatorLightELT final : public ExpQscodeInfoVar {
	public:
		IndicatorLightELT(const Qcode q, std::string const& name, const Qcode expqcode);
		~IndicatorLightELT() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;
	};

	class EvacLight final : public ExpQscodeInfoVar {
	public:
		EvacLight(const Qcode q, std::string const& name, const Qcode expqcode);
		~EvacLight() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;
	};

	class EtChrVar final : public ExpQscodeInfoVar {
	public:
		EtChrVar(const Qcode q, std::string const& name, const Qcode volt, const Qcode expqcode);
		~EtChrVar() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const Qcode volt_;
	};

	class ClockVar final : public ExpQscodeInfoVar {
	public:
		ClockVar(const Qcode q, std::string const& name, const Qcode volt, const Qcode expqcode);
		~ClockVar() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const Qcode volt_;
		uint32_t hrt100pmin_ = 123456U;
	};

	class ClockVar2 final : public ExpQscodeInfoVar {
	public:
		ClockVar2(const Qcode q, std::string const& name, const Qcode volt, const Qcode expqcode);
		~ClockVar2() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const Qcode volt_;
		uint32_t montht100pday_ = 123456U;
	};

	class ClockVar3 final : public ExpQscodeInfoVar {
	public:
		ClockVar3(const Qcode q, std::string const& name, const Qcode volt, const Qcode expqcode);
		~ClockVar3() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const Qcode volt_;
		uint32_t year_ = 123456U;
	};

	class RcpDispl final : public ExpQscodeInfoVar {
	public:
		RcpDispl(const Qcode q, std::string const& name, const Qcode expqcode, const Qcode indicatorlightvar, const Qcode volt);
		~RcpDispl() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const Qcode indicatorlightvar_;
		const Qcode volt_;
	};

  class SquawkDispl final : public ExpQscodeInfoVar {
  public:
    SquawkDispl(const Qcode q, std::string const& name, const Qcode expqcode);
    ~SquawkDispl() = default;

    auto check() -> void override;
    auto getType() const -> std::string override;
  };

  class XpdrFail final : public ExpQscodeInfoVar {
  public:
		XpdrFail(const Qcode q, std::string const& name, const Qcode expqcode);
    ~XpdrFail() = default;

    auto check() -> void override;
    auto getType() const -> std::string override;
  };

	class CallFrLight final : public ExpQscodeInfoVar {
	public:
		CallFrLight(const Qcode q, std::string const& name, const LCR lcr, const Qcode expqcode);
		~CallFrLight() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		const LCR lcr_;
	};

	class McpHdgWin final : public InfoVar {
	public:
		McpHdgWin(const Qcode q, std::string const& name);
		~McpHdgWin() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		uint32_t hdg_ = 123456U;
	};

	class McpSpdWin final : public InfoVar {
	public:
		McpSpdWin(const Qcode q, std::string const& name);
		~McpSpdWin() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		uint32_t spd_ = 123456U;
	};

	class McpVsWin final : public InfoVar {
	public:
		McpVsWin(const Qcode q, std::string const& name);
		~McpVsWin() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		int32_t vs_ = 123456;
	};

	class McpAltWin final : public InfoVar {
	public:
		McpAltWin(const Qcode q, std::string const& name);
		~McpAltWin() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;

	private:
		uint32_t alt_ = 123456U;
	};

	class SquawkIdent final : public InfoVar {
	public:
		SquawkIdent(const Qcode q, std::string const& name);
		~SquawkIdent() = default;

		auto check() -> void override;
		auto getType() const -> std::string override;
	};



}  // namespace nwk
