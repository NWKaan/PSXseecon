FturnS//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"
#include <algorithm>
#include <iterator>

namespace nwk {
	using namespace std::literals;

	static constexpr uint32_t kMdtLampTestMask{ 1U << 13 };
	static constexpr int kFirstTwoBulbLightBit{14};

	static auto psxValue(Qcode q) -> int32_t {
		return g_dbp.at(gf_qcodeIndex(q));
	}

	static constexpr auto mdtLampTestActive(int32_t status) noexcept -> bool {
		return (status & kMdtLampTestMask) != 0;
	}

	static auto lightContactClosedAndPowered(int32_t value, int32_t contact_mask, Qcode supply) -> bool {
		return (value & contact_mask) != 0 && psxValue(supply) > 0;
	}

	static auto lampTestOrPoweredContact(int32_t value, int32_t normal_contact_mask, Qcode supply) -> bool {
		return mdtLampTestActive(value) || lightContactClosedAndPowered(value, normal_contact_mask, supply);
	}

	static constexpr auto twoBulbLightBits(bool first_lit, bool second_lit) noexcept -> int32_t {
		constexpr int32_t kFirstBulbMask{1 << 0};
		constexpr int32_t kSecondBulbMask{1 << 1};
		constexpr int32_t kAnyBulbLitMask{1 << 2};
		const auto bulbs = (first_lit ? kFirstBulbMask : 0) | (second_lit ? kSecondBulbMask : 0);
		return bulbs | (bulbs != 0 ? kAnyBulbLitMask : 0);
	}

	static auto switchValueWithSingleBulbState(int32_t value, Qcode supply) -> int32_t {
		constexpr int32_t kBrokenBulbMask{1 << 1};
		constexpr int32_t kLightContactMask{1 << 2};
		constexpr int32_t kLitBulbMask{1 << 3};
		if (lightContactClosedAndPowered(value, kLightContactMask, supply) && (value & kBrokenBulbMask) == 0) {
			value += kLitBulbMask;
		}
		return value;
	}

	Var::Var(const Qcode var, std::string name)
		:
		name_(std::move(name)),
		qcode_(var) {
	}

	auto Var::getName() const noexcept -> std::string const& {
		return name_;
	}

	auto Var::getQcode() const noexcept -> Qcode {
		return qcode_;
	}

	auto Var::getValue() const noexcept -> int32_t {
		return val_;
	}

	auto Var::getType() const -> std::string {
		return "";
	}

	auto Var::getExpandedQcode() const -> std::string {
		return "";
	}

	auto gf_var2Qcode(Qcode q) -> std::string {
		const auto qui{static_cast<uint32_t>(q)};
		std::string s;
		if (q < Qcode::Qh0) {
			s = std::format("Qs{}", qui - static_cast<uint32_t>(Qcode::Qs0));
		} else if (q < Qcode::Qi0) {
			s = std::format("Qh{}", qui - static_cast<uint32_t>(Qcode::Qh0));
		} else {
			if (q < Qcode::Qexpanded) {
				s = std::format("Qi{}", qui - static_cast<uint32_t>(Qcode::Qi0));
			}
		}
		return s;
	}

	auto gf_Qcode2Str(const Qcode qcode) -> std::string {
		return std::format("{}", static_cast<uint32_t>(qcode));
	}

	CDUArray l_OCCdu_keys{ // codes for USB-Keys in Opencockpits CDU , assembled or kit
		70, 39, 38, 37, 36, 35, 68, 0, 67, 34, 33, 32, 31, 30, 9, 8, 7, 29, 28, 27, 26, 25, 6, 5, 4, 24, 23, 22, 21, 20, 3, 2, 1,
		70, 70, 70, 70, 70, 70, 70, 70, 70, 70, 70, 70,70, 70, 70, 70, 19,18, 17, 16, 15, 50, 49, 41, 14, 13, 12, 11, 10,
		48, 47, 42, 70, 40, 66, 65, 64, 63, 62, 43, 70, 56, 61, 60, 59, 58, 57, 44, 70, 55, 54, 53, 52, 51, 46, 45
	};

	std::queue<QcodeValueData> l_InfiniteRotaryQueue_;
	std::queue<DeltaColVal> l_DeltaCollectionQueue_;
	std::mutex if_mutex;
	std::mutex dc_mutex;

	MinMax::MinMax(const int32_t min, const int32_t max) noexcept
		:
		min{min},
		max{max} {
		static_assert(sizeof(MinMax) == 8);
	}

	MinMax::MinMax(const int32_t max) noexcept
		:
		min{0},
		max{max} {
		static_assert(sizeof(MinMax) == 8);
	}

	auto lf_putIFRInQueue(QcodeValueData&& e) {
		const std::lock_guard mut(if_mutex);
		l_InfiniteRotaryQueue_.push(std::move(e));
	}

	auto gf_getIFRData() -> std::optional<QcodeValueData> {
		const std::lock_guard mut(if_mutex);
		if (l_InfiniteRotaryQueue_.empty()) {
			return std::nullopt;
		}
		auto update = l_InfiniteRotaryQueue_.front();
		l_InfiniteRotaryQueue_.pop();
		return update;
	}

	auto lf_putDCVInQueue(DeltaColVal e) {
		const std::lock_guard mut(dc_mutex);
		l_DeltaCollectionQueue_.push(std::move(e));
	}

	auto gf_getDCVData() -> std::optional<DeltaColVal> {
		const std::lock_guard mut(dc_mutex);
		if (l_DeltaCollectionQueue_.empty()) {
			return std::nullopt;
		}
		auto update = std::move(l_DeltaCollectionQueue_.front());
		l_DeltaCollectionQueue_.pop();
		return update;
	}

	auto updateOCCduKeys(const CDUArray& codes) noexcept -> void {
		l_OCCdu_keys = codes;
	}

	ControlVar::ControlVar(const Qcode q, std::string const& name)
		:
		Var(q, name) {
	}

	auto ControlVar::preInitialise() -> void {
	}

	auto ControlVar::check() -> void {
		// by default a control var needs no polling
	}

	auto ControlVar::act() -> void {
		ControlVar::sendToPSX(val_);
	}

	auto ControlVar::setValue(const int32_t v) -> void {
		val_ = v;
		act();
	}

	auto ControlVar::isInfoVar() const noexcept -> bool {
		return false;
	}

	auto ControlVar::needsCheck() const noexcept -> bool {
		return false;
	}

	auto ControlVar::sendToPSX() const -> void {
		(*toPSXPtr_).writeToBuffer(qcode_);
	}

	auto ControlVar::sendToPSX(const int32_t value) const -> void {
		(*toPSXPtr_).writeToBuffer(QcodeValueData(qcode_, value));
	}

	auto ControlVar::getControllingCollection(Qcode q) -> std::shared_ptr<CollectionVar> {
		auto collection = std::static_pointer_cast<CollectionVar>(varptrfie_(q));
		if (!collection) {
			throw UserErrorException(100, "Controlling_object "s + gf_Qcode2Str(q) + " is not present"s);
		}
		return collection;
	}







	ValueControlVar::ValueControlVar(const Qcode q, std::string const& name, const MinMax minmax)
		:
		ControlVar(q, name),
		minmax_{minmax} {
	}

	auto ValueControlVar::setValue(const int32_t v) -> void {
		ControlVar::setValue(std::clamp(v, minmax_.min, minmax_.max));
	}

	auto ValueControlVar::getType() const -> std::string {
		return std::format("[{}..{}]", minmax_.min, minmax_.max);
	}



	ContinuousValueControlVar::ContinuousValueControlVar(const Qcode q, std::string const& name, const MinMax minmax)
		:
		ControlVar(q, name),
		minmax_{minmax},
		jitterThreshold_{(minmax_.max - minmax_.min) / 100} {
		val_ = minmax_.max + jitterThreshold_;
	}

	auto ContinuousValueControlVar::setValue(const int32_t v) -> void {
		const auto clampedValue{std::clamp(v, minmax_.min, minmax_.max)};
		if (abs(clampedValue - val_) >= jitterThreshold_) {
			ControlVar::setValue(clampedValue);
		}
	}

	auto ContinuousValueControlVar::getType() const -> std::string {
		return std::format("[{}.%.{}]", minmax_.min, minmax_.max);
	}

	Potentiometer270ControlVar::Potentiometer270ControlVar(const Qcode q, std::string const& name)
		:
		ControlVar(q, name) {
		val_ = kMax_ + kJitterThreshold_;
	}

	auto Potentiometer270ControlVar::setValue(const int32_t v) -> void {
		const auto clampedValue{std::clamp(v, kMin_, kMax_)};
		if (abs(clampedValue - val_) >= kJitterThreshold_) {
			ControlVar::setValue(clampedValue);
		}
	}

	auto Potentiometer270ControlVar::getType() const -> std::string {
		return "P270"s;
	}




	MomentaryActionSwitch::MomentaryActionSwitch(const Qcode q, std::string const& name)
		:
		ControlVar(q, name) {
	}

	auto MomentaryActionSwitch::setValue(const int32_t v) -> void {
		if (!syncPhase_ && (v == 0 || v == 1)) {
			ControlVar::setValue(1);
		}
	}

	auto MomentaryActionSwitch::act() -> void {
		ControlVar::act();
		val_ = 0;
	}

	auto MomentaryActionSwitch::getType() const -> std::string {
		return "M";
	}








	AlternateActionSwitch::AlternateActionSwitch(const Qcode q, std::string const& name)
		:
		ControlVar(q, name) {
	}

	auto AlternateActionSwitch::setValue(const int32_t v) -> void {
		if (v == 0 || v == 1) {
			ControlVar::setValue(v);
		}
	}

	auto AlternateActionSwitch::getType() const -> std::string {
		return "A";
	}





	ExpControlVar::ExpControlVar(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		ControlVar(q, name),
		expqcode_{expqcode} {
	}

	auto ExpControlVar::sendToPSX(const int32_t value) const -> void {
		(*toPSXPtr_).writeToBuffer(QcodeValueData(expqcode_, value));
	}

	auto ExpControlVar::act() -> void {
		ExpControlVar::sendToPSX(val_);
	}

	auto ExpControlVar::getExpandedQcode() const -> std::string {
		return gf_var2Qcode(expqcode_);
	}




	// MalFunction

	// the first character in the std::string sets the "severe" mode.
	//
	// To repair a malfunction, send this std::string:
	//
	// 1;6;-99
	//
	// Or this std::string:
	//
	// 0;6;-99
	//
	// To activate a malfunction in "severe" mode, send this std::string:
	//
	// 1;6;220812
	//
	// To activate a malfunction in "non-severe" mode, send this std::string:
	//
	// 0;6;220812
	//
	// In this example, 220812 stands for 22h 08m 12sec. That's the time stamp displayed in red on the Instructor. 
	// It shows when the malfunction has occured. This is just a cosmetic function; you can write any
	// time stamp you want (6 digit format). The malfunction is triggered when the second value is 6 and the last value is not -99.
	//
	// The first character just sets the "Severe" checkbox. The "Severe" function is relevant only in the moment when the malfunction is triggered.

	MalFunctionControlVar::MalFunctionControlVar(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		ExpControlVar(q, name, expqcode) {
	}

	auto MalFunctionControlVar::act() -> void {
		const auto eqi{static_cast<uint32_t>(expqcode_)};
		const auto severity{val_ % 4};
		std::string res{"0"};
		if (severity > 0) {
			// severity determined by SIOC
			if (severity == 2) {
				res = "1";
			}
		} else {
			// take severity from instructor 
			if (!g_str[eqi].empty()) {  // defensive programming
				res = g_str[eqi].at(0);
			}
		}
		res += ";6;"s;
		if ((val_ / 4) != 0) {
			res += gf_UTChhmmss();
		} else {
			res += "-99"s;
		}
		g_str[eqi] = res;
		ExpControlVar::sendToPSX(eqi);
		// send Qi130 MfEvent;
		(*toPSXPtr_).writeToBuffer(QcodeValueData(Qcode::Qi130, 1));
	}

	auto MalFunctionControlVar::getType() const -> std::string {
		return "bits 0 & 1: Severity, b 2: Set/Clear MF"s;
	}







	QiControlVar::QiControlVar(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		ExpControlVar(q, name, expqcode) {
	}

	auto QiControlVar::getType() const -> std::string {
		return "Qcode value"s;
	}








	QiValueControlVar::QiValueControlVar(const Qcode q, std::string const& name, const Qcode expqcode, const MinMax minmax)
		:
		QiControlVar(q, name, expqcode),
		minmax_(minmax) {
	}

	auto QiValueControlVar::setValue(const int32_t v) -> void {
		ControlVar::setValue(std::clamp(v, minmax_.min, minmax_.max));
	}

	auto QiValueControlVar::getType() const -> std::string {
		return std::format("[{}..{}]", minmax_.min, minmax_.max);
	}





	QiMomentaryActionSwitch::QiMomentaryActionSwitch(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		QiControlVar(q, name, expqcode) {
	}


	auto QiMomentaryActionSwitch::setValue(const int32_t v) -> void {
		if (!syncPhase_ && (v == 0 || v == 1)) {
			ControlVar::setValue(1);
		}
	}

	auto QiMomentaryActionSwitch::act() -> void {
		ExpControlVar::act();
		val_ = 0;
	}

	auto QiMomentaryActionSwitch::getType() const -> std::string {
		return "M";
	}






	QiAlternateActionSwitch::QiAlternateActionSwitch(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		QiControlVar(q, name, expqcode) {
	}


	auto QiAlternateActionSwitch::setValue(const int32_t v) -> void {
		if (v == 0 || v == 1) {
			ControlVar::setValue(v);
		}
	}

	auto QiAlternateActionSwitch::getType() const -> std::string {
		return "A";
	}










	QiDeltaControlVar::QiDeltaControlVar(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		QiMomentaryActionSwitch(q, name, expqcode) {
	}


	auto QiDeltaControlVar::setValue(const int32_t v) -> void {
		if (!syncPhase_) {
			ControlVar::setValue(v);
		}
	}







	AutoStart1234Var::AutoStart1234Var(const Qcode q, std::string const& name)
		:
		AlternateActionSwitch(q, name) {
	}


	auto AutoStart1234Var::act() -> void {
		if (1 == val_) {
			sendToPSX(2);   // ON and guard open
		} else {
			sendToPSX(1);   // OFF and closed guard
		}
	}







	CduKeyboardVar::CduKeyboardVar(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		ExpControlVar(q, name, expqcode) {
	}

	auto CduKeyboardVar::setValue(const int32_t v) -> void {
		if (v >= -1 && v <= 68) {
			ControlVar::setValue(v);
		}
	}

	auto CduKeyboardVar::getType() const -> std::string {
		return "-1..68"s;
	}





	GuaMonToggleType2::GuaMonToggleType2(const Qcode q, std::string const& name)
		:
		AlternateActionSwitch(q, name) {
	}


	auto GuaMonToggleType2::act() -> void {
		if (1 == val_) {
			sendToPSX(2);
		} else {
			sendToPSX(1);  // plus closed guard
		}
	}























	InfiniteRotarySelector::InfiniteRotarySelector(const Qcode q, std::string const& name, const int32_t deltaLimit, const bool invertFromDefault)
		:
		ControlVar(q, name),
		deltaLimit_{deltaLimit},
		invertFromDefault_{invertFromDefault} {
	}

	auto InfiniteRotarySelector::boundedDelta() const noexcept -> int32_t {
		const auto delta{std::clamp(val_, -deltaLimit_, deltaLimit_)};
		return invertFromDefault_ ? delta : -delta;
	}

	auto InfiniteRotarySelector::act() -> void {
		if (val_ != 0) {
			lf_putIFRInQueue(QcodeValueData{qcode_, boundedDelta()});
			val_ = 0;
		}
	}

	auto InfiniteRotarySelector::getType() const -> std::string {
		return "e";
	}



















	CollectionVar::CollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements)
		:
		ControlVar(q, name),
		num_elements_{num_elements}	{
	}

	auto CollectionVar::preInitialise() -> void {
		for (auto i{ 1U }; i <= num_elements_; ++i) {
			elements_.push_back(0);
		}
	}

	auto CollectionVar::setElementValue(const uint32_t element_number, const int32_t value) -> void {
		elements_.at(element_number) = value;
		act(); // ControlVar::setValue(val_);  // dummy val, only the act is important and the syncphase check
	}

	auto CollectionVar::getType() const -> std::string {
		return std::format("Collection of {}...", num_elements_);
	}





	QsECONCollectionVar::QsECONCollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements)
		:
		CollectionVar(q, name, num_elements) {
	}


	auto QsECONCollectionVar::act() -> void {
		std::string payload;
		for (const auto value : elements_) {
			std::format_to(std::back_inserter(payload), "{};", value);
		}
		if (!payload.empty()) {
			payload.pop_back();
		}
		g_str[static_cast<uint32_t>(qcode_)] = std::move(payload);
		sendToPSX();
	}








	QsControlCollectionVar::QsControlCollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements)
		:
		QsECONCollectionVar(q, name, num_elements),
		registeredElements_(num_elements, false) {
	}

	auto QsControlCollectionVar::registerElement(const uint32_t element_number) -> void {
		registeredElements_.at(element_number) = true;
	}

	auto QsControlCollectionVar::applyPsxRow(std::span<const int32_t> values) -> void {
		if (values.size() != elements_.size()) {
			throw std::invalid_argument("Unexpected PSX control row size");
		}
		// Unregistered controls can still be operated in PSX, for example via USB.
		for (std::size_t position = 0; position < values.size(); ++position) {
			if (!registeredElements_[position]) {
				elements_[position] = values[position];
			}
		}
		psxRowReceived_ = true;
		act();
	}

	auto QsControlCollectionVar::act() -> void {
		// A partially registered collection needs the first PSX row before it can send.
		if (psxRowReceived_ || std::ranges::all_of(registeredElements_, std::identity{})) {
			QsECONCollectionVar::act();
		}
	}





	QsCBLineVar::QsCBLineVar(const Qcode q, std::string const& name, const uint32_t num_elements)
		:
		CollectionVar(q, name, num_elements),
		registered_elements_(num_elements, false) {
	}

	auto QsCBLineVar::registerElement(uint32_t element_number) -> void {
		registered_elements_.at(element_number) = true;
	}

	auto QsCBLineVar::act() -> void {
		auto& panel{ g_str[static_cast<uint32_t>(qcode_)] };
		if (panel.size() < num_elements_) {
			// Keep the SIOC values until PSX supplies a complete row.
			return;
		}
		for (auto position{ 0U }; position < num_elements_; ++position) {
			if (!registered_elements_[position]) {
				continue;
			}
			const auto value = elements_.at(position);
			if (value != 0 && value != 1) {
				continue;
			}
			auto& state = panel.at(position);
			switch (state) {
			case 'n':
			case 'N':
				state = value == 0 ? 'n' : 'N';
				break;
			case 'y':
			case 'Y':
				state = value == 0 ? 'y' : 'Y';
				break;
			case 'b':
			case 'B':
				state = value == 0 ? 'b' : 'B';
				break;
			}
		}
		sendToPSX();
	}





	QsDeltaCollectionVar::QsDeltaCollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements)
		:
		CollectionVar(q, name, num_elements) {
	}


	auto QsDeltaCollectionVar::act() -> void {
		std::string payload;
		for (const auto step : elements_) {
			std::format_to(std::back_inserter(payload), "{};", step);
		}
		if (!payload.empty()) {
			payload.pop_back();
		}
		std::ranges::fill(elements_, 0);
		lf_putDCVInQueue(DeltaColVal{ qcode_, std::move(payload) });
	}


  QsDeltaCollectionVar2::QsDeltaCollectionVar2(const Qcode q, std::string const& name)
    :
    CollectionVar(q, name, 2) {
  }

  auto QsDeltaCollectionVar2::act() -> void {
    const auto step = elements_[0];
    const bool bigStepSelected = elements_[1] != 0;
    auto payload = std::format("0;{};{}", bigStepSelected ? step : 0, bigStepSelected ? 0 : step);
    elements_[0] = 0;
    lf_putDCVInQueue(DeltaColVal{qcode_, std::move(payload)});
  }


	/*
	>>> WXR - weather radar panel pushbuttons

	Code: Qs104
	Name: WxRdrPanelPush
	Mode: ECON
	Length: 13 .. 13
	Add-ons can: Read & write
	Example:
	FWTmGareFWTmG
	Description:

	Each character in the std::string from left to right indicates the "pushed"-status of a certain button. Lower case means "pushed". The order from left to right:

	1 - TFR captain
	2 - WX captain
	3 - WX+T captain
	4 - MAP captain
	5 - GC captain
	6 - AUTO
	7 - L/R
	8 - TEST
	9 - TFR F/O
	10 - WX F/O
	11 - WX+T F/O
	12 - MAP F/O
	13 - GC F/O
	<<<
	*/

	WxRdrPanelPushVar::WxRdrPanelPushVar(const Qcode q, std::string const& name, const uint32_t num_elements)
		:
		CollectionVar(q, name, num_elements) {
	}


	auto WxRdrPanelPushVar::act() -> void {
		const auto buttonState = [this](std::size_t position, char released, char pressed) {
			return elements_.at(position) == 1 ? pressed : released;
		};
		g_str[static_cast<uint32_t>(qcode_)] = std::format("{}{}{}{}{}{}{}",
			modePattern(elements_.at(0)), buttonState(1, 'G', 'g'), buttonState(2, 'A', 'a'),
			buttonState(3, 'R', 'r'), buttonState(4, 'E', 'e'),
			modePattern(elements_.at(5)), buttonState(6, 'G', 'g'));
		sendToPSX();
	}

	auto WxRdrPanelPushVar::modePattern(const int32_t mode) -> std::string_view {
		constexpr std::array patterns{"fWTM"sv, "FwTM"sv, "FWtM"sv, "FWTm"sv};
		const auto index = static_cast<std::size_t>(mode);
		return index < patterns.size() ? patterns[index] : std::string_view{};
	}


	/*
	>>> WXR - weather radar panel rotary selectors

	Code: Qs105
	Name: WxRdrPanelTurn
	Mode: ECON
	Length: 7 .. 15
	Add-ons can: Read & write
	Example:
	4713;3;2197;0
	Description:

	The std::string stores the position values of the two gain rotary selectors and the two tilt potentiometers. All values are separated by semicolons. There must be no semicolon at the end. All values are integer values. The std::string sequence from left to right:

	1 - Tilt captain (range 0 .. 4713)
	2 - Gain captain (range -6 .. 3)
	3 - Tilt F/O (range 0 .. 4713)
	4 - Gain F/O (range -6 .. 3)
	<<<
	*/



	WxRdrPanelTurnVar::WxRdrPanelTurnVar(const Qcode q, std::string const& name, const uint32_t num_elements)
		:
		CollectionVar(q, name, num_elements) {
	}


	auto WxRdrPanelTurnVar::act() -> void {
		constexpr int32_t kNeutralGainIndex{6};
		const auto captainTilt = elements_.at(0);
		const auto captainGain = elements_.at(1) - kNeutralGainIndex;
		const auto firstOfficerTilt = elements_.at(2);
		const auto firstOfficerGain = elements_.at(3) - kNeutralGainIndex;
		g_str[static_cast<uint32_t>(qcode_)] = std::format("{};{};{};{}",
			captainTilt, captainGain, firstOfficerTilt, firstOfficerGain);
		sendToPSX();
	}







	QhMomActionCollectionVar::QhMomActionCollectionVar(const Qcode q, std::string const& name, const uint32_t num_elements)
		:
		CollectionVar(q, name, num_elements) {
	}


	auto QhMomActionCollectionVar::act() -> void {
		auto& leftButton = elements_.at(0);
		auto& rightButton = elements_.at(1);
		const bool leftPressed = leftButton == 1;
		const bool rightPressed = rightButton == 1;
		val_ = (leftPressed ? 1 : 0) | (rightPressed ? (1 << 1) : 0);
		if (leftPressed) {
			leftButton = 0;
		}
		if (rightPressed) {
			rightButton = 0;
		}
		sendToPSX(val_);
		val_ = 0;
	}






	QhEVACPshButtonsCollectionVar::QhEVACPshButtonsCollectionVar(const Qcode q, std::string const& name)
		:
		CollectionVar(q, name, 2) {
	}


	auto QhEVACPshButtonsCollectionVar::act() -> void {
		auto& hornButton = elements_.at(0);
		const bool hornPressed = hornButton == 1;
		const bool testPressed = elements_.at(1) == 1;
		val_ = (hornPressed ? 1 : 0) | (testPressed ? (1 << 1) : 0);
		if (hornPressed) {
			hornButton = 0;
		}
		sendToPSX(val_);
	}







	QhEVACSignalCmndsCollectionVar::QhEVACSignalCmndsCollectionVar(const Qcode q, std::string const& name)
		:
		CollectionVar(q, name, 2) {
	}


	auto QhEVACSignalCmndsCollectionVar::act() -> void {
		const auto pilotSignal = elements_.at(0);
		const auto flightAttendantSignal = elements_.at(1) == 1 ? (1 << 3) : 0;
		val_ = pilotSignal + flightAttendantSignal;
		sendToPSX(val_);
	}





	QhRotSwitchCollectionVar::QhRotSwitchCollectionVar(const Qcode q, std::string const& name)
		:
		CollectionVar(q, name, 1) {
	}

	auto QhRotSwitchCollectionVar::act() -> void {
		sendToPSX(elements_.at(0));
	}






	QhFireSwitchVar::QhFireSwitchVar(const Qcode q, std::string const& name)
		:
		CollectionVar(q, name, 11) {
	}

	auto QhFireSwitchVar::act() -> void {
		const auto pullMask = elements_.at(0) == 1 ? 1 : 0;
		const auto overrideMask = elements_.at(5) == 1 ? (1 << 5) : 0;
		val_ = pullMask | overrideMask;
		// The lowest active angle bit has priority when contacts overlap.
		for (auto angleBit = 7U; angleBit <= 10U; ++angleBit) {
			if (elements_.at(angleBit) == 1) {
				val_ |= (1 << angleBit);
				break;
			}
		}
		sendToPSX(val_);
	}






	QhOnOffOnSwitchCollectionVar::QhOnOffOnSwitchCollectionVar(const Qcode q, std::string const& name)
		:
		CollectionVar(q, name, 2) {
	}

	auto QhOnOffOnSwitchCollectionVar::act() -> void {
		if (1 == elements_.at(0)) {
			val_ = -1;
		} else if (1 == elements_.at(1)) {
			val_ = 1;
		} else {
			val_ = 0;
		}
		sendToPSX(val_);
	}





	GuaOnOffOnVar::GuaOnOffOnVar(const Qcode q, std::string const& name)
		:
		CollectionVar(q, name, 2) {
	}

	auto GuaOnOffOnVar::act() -> void {
		constexpr int32_t kGuardOpenFirstPosition{1 << 1};
		constexpr int32_t kGuardOpenSecondPosition{0};
		constexpr int32_t kGuardClosedCenter{(1 << 2) | 1};
		if (1 == elements_.at(0)) {
			val_ = kGuardOpenFirstPosition;
		} else if (1 == elements_.at(1)) {
			val_ = kGuardOpenSecondPosition;
		} else {
			val_ = kGuardClosedCenter;
		}
		sendToPSX(val_);
	}






	CollRotSwitchTerminal::CollRotSwitchTerminal(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number, const uint32_t terminal_number)
		:
		AlternateActionSwitch(q, name),
		terminal_number_{ terminal_number },
		controlling_var_{ controlling_var },
		element_number_{ element_number }	{
	}

	auto CollRotSwitchTerminal::preInitialise() -> void {
		collection_object_ = getControllingCollection(controlling_var_);
		collection_object_->registerElement(element_number_);
	}

	auto CollRotSwitchTerminal::act() -> void {
		if (collection_object_ && 1 == val_) {
			// give controlling var a new value only if terminal goes to 1
			(*collection_object_).setElementValue(element_number_, terminal_number_);
		}
	}

	auto CollRotSwitchTerminal::getType() const -> std::string {
		return "R";
	}


	auto CollRotSwitchTerminal::getExpandedQcode() const -> std::string {
		return gf_var2Qcode(controlling_var_);
	}






	CollOnOffSwitch::CollOnOffSwitch(const Qcode q, std::string const& name, const Qcode controlling_var, uint32_t element_number, const Type type)
		:
		CollRotSwitchTerminal(q, name, controlling_var, element_number, 0),
		type_{type} {
	}

	auto CollOnOffSwitch::act() -> void {
		if (collection_object_) {
			(*collection_object_).setElementValue(element_number_, val_);
		}
	}

	auto CollOnOffSwitch::getType() const -> std::string {
		return type_ == Type::OnOff ? "A" : "O";
	}



	CollInfiniteRotarySelector::CollInfiniteRotarySelector(const Qcode q, std::string const& name, const int32_t deltaLimit, const Qcode controlling_var, const uint32_t element_number, const bool invertFromDefault)
		:
		InfiniteRotarySelector(q, name, deltaLimit, invertFromDefault),
		controlling_var_{ controlling_var },
		element_number_{ element_number } {
	}

	auto CollInfiniteRotarySelector::preInitialise() -> void {
		collection_object_ = getControllingCollection(controlling_var_);
	}

	auto CollInfiniteRotarySelector::act() -> void {
		if (val_ != 0) {
			(*collection_object_).setElementValue(element_number_, boundedDelta());
			val_ = 0;
		}
	}

	auto CollInfiniteRotarySelector::getExpandedQcode() const -> std::string {
		return gf_var2Qcode(controlling_var_);
	}









	CollValueControlVar::CollValueControlVar(const Qcode q, std::string const& name, const MinMax minmax, const Qcode controlling_var, const uint32_t element_number)
		:
		ValueControlVar(q, name, minmax),
		controlling_var_{ controlling_var },
		element_number_{ element_number } {
	}

	auto CollValueControlVar::preInitialise() -> void {
		collection_object_ = getControllingCollection(controlling_var_);
	}

	auto CollValueControlVar::act() -> void {
		(*collection_object_).setElementValue(element_number_, val_);
	}

	auto CollValueControlVar::getExpandedQcode() const -> std::string {
		return gf_var2Qcode(controlling_var_);
	}




	CollContinuousValueControlVar::CollContinuousValueControlVar(const Qcode q, std::string const& name, const MinMax minmax, const Qcode controlling_var, const uint32_t element_number)
		:
		ContinuousValueControlVar(q, name, minmax),
		controlling_var_{ controlling_var },
		element_number_{ element_number } {
	}

	auto CollContinuousValueControlVar::preInitialise() -> void {
		collection_object_ = getControllingCollection(controlling_var_);
		collection_object_->registerElement(element_number_);
	}

	auto CollContinuousValueControlVar::act() -> void {
		(*collection_object_).setElementValue(element_number_, val_);
	}

	auto CollContinuousValueControlVar::getExpandedQcode() const -> std::string {
		return gf_var2Qcode(controlling_var_);
	}



	CollPotentiometer270ControlVar::CollPotentiometer270ControlVar(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number)
		:
		Potentiometer270ControlVar(q, name),
		controlling_var_{ controlling_var },
		element_number_{ element_number } {
	}

	auto CollPotentiometer270ControlVar::preInitialise() -> void {
		collection_object_ = getControllingCollection(controlling_var_);
	}

	auto CollPotentiometer270ControlVar::act() -> void {
		(*collection_object_).setElementValue(element_number_, val_);
	}

	auto CollPotentiometer270ControlVar::getExpandedQcode() const -> std::string {
		return gf_var2Qcode(controlling_var_);
	}









	CollMomActionSwitch::CollMomActionSwitch(const Qcode q, std::string const& name, const Qcode controlling_var, const uint32_t element_number)
		:
		MomentaryActionSwitch(q, name),
		controlling_var_{ controlling_var },
		element_number_{ element_number } {
	}

	auto CollMomActionSwitch::preInitialise() -> void {
		collection_object_ = getControllingCollection(controlling_var_);
	}

	auto CollMomActionSwitch::act() -> void {
		(*collection_object_).setElementValue(element_number_, 1);
	}

	auto CollMomActionSwitch::getExpandedQcode() const -> std::string {
		return gf_var2Qcode(controlling_var_);
	}











	ExpPshButton::ExpPshButton(const Qcode q, std::string const& name, const uint32_t key_number, const Qcode expqcode, const Type type)
		:
		ExpControlVar(q, name, expqcode),
		key_number_{ key_number },
		type_{type} {
	}

	auto ExpPshButton::setValue(const int32_t v) -> void {
		if (v == 0 || v == 1) {
			ControlVar::setValue(v);
		}
	}

	auto ExpPshButton::act() -> void {
		const auto code = type_ == Type::Hold && val_ != 1 ? -1 : static_cast<int32_t>(key_number_);
		ExpControlVar::sendToPSX(code);
	}

	auto ExpPshButton::getType() const -> std::string {
		return type_ == Type::Hold ? "H" : "M";
	}




	OCKeyboard::OCKeyboard(const Qcode q, std::string const& name)
		:
		ControlVar(q, name) {
	}


	auto OCKeyboard::act() -> void {
		const auto index = static_cast<std::size_t>(val_);
		if (val_ <= 0 || index >= l_OCCdu_keys.size()) {
			return;
		}
		const auto keyCode = l_OCCdu_keys.at(index);
		if (keyCode > 68) {
			return;
		}

		constexpr int32_t kAtcKey{60};
		constexpr int32_t kClrKey{39};
		const auto key = static_cast<int32_t>(keyCode);
		if (key == kAtcKey) {
			sendToPSX(atc_sent_ ? -1 : key);
			atc_sent_ = !atc_sent_;
			return;
		}

		sendToPSX(key);
		if (key == kClrKey) {
			gf_sendCDUClearDelayed(qcode_);
		}
	}

	auto OCKeyboard::getType() const -> std::string {
		return "K";
	}














	////////////////////////////////////////////
	// InfoVars



	InfoVar::InfoVar(const Qcode q, std::string const& name)
		:
		Var(q, name) {
		val_ = 373737;   // an unlikely start value  as 'undefined'
	}

	auto InfoVar::preInitialise() -> void {
	}

	auto InfoVar::setValue(const int32_t v) -> void {
		val_ = v;
		tosiocptr_->writeToBuffer(QcodeValueData{qcode_, val_});
	}

	auto InfoVar::act() -> void {
	}

	auto InfoVar::checkAct(const int32_t panelVal) -> void {
		if (val_ != panelVal) {
			InfoVar::setValue(panelVal);
		}
	}

	auto InfoVar::psxValueForOwnCode() const -> int32_t {
		return psxValue(qcode_);
	}

	auto InfoVar::isInfoVar() const noexcept -> bool {
		return true;
	}

	auto InfoVar::needsCheck() const noexcept -> bool {
		return true;
	}



	//  Name : IndicatorsRcpL, IndicatorsRcpC, IndicatorsRcpR.
	//  Mode : ECON
	//  Range : 0 .. 62463
	//  Add - ons can : Read only
	//  Description :
	//
	//      Each IndicatorsRcp variable is a bitmask :
	//        bit 0 : VHF L light contact closed
	//        bit 1 : VHF C light contact closed
	//        bit 2 : VHF R light contact closed
	//        bit 3 : HF L light contact closed
	//        bit 5 : HF R light contact closed
	//        bit 6 : Offside tuning light contact closed
	//        bit 7 : FAIL displayed on the LCDs *
	//        bit 8 : INOP displayed on the LCDs *
	//        bit 9 : Panel is on
	//        bit 12 : LCDs are blank *
	//        bit 13 : MD&T test is on(all light contacts closed, all LCD segments on *)

	//  amL and amR are in Qs106 .. Qs108, see FromPSXClient

	//  The AM light contact is closed if ...
	//  ... the HF L light is contact closed and amL is not zero
	//  ... or ...
	//  ... the HF R light is contact closed and amR is not zero

	static constexpr int32_t kRcpVhfContactMask{0b111};
	static constexpr int32_t kRcpHfLeftContactMask{1 << 3};
	static constexpr int32_t kRcpHfRightContactMask{1 << 5};

	RCPIndicatorLights::RCPIndicatorLights(const Qcode q, std::string const& name, const Qcode volt)
		:
		InfoVar(q, name),
		volt_{ volt } {
	}

	auto RCPIndicatorLights::check() -> void {
		static_assert(gf_qcodeNumber(Qcode::Qi92, Qcode::Qi92) == static_cast<uint32_t>(LCR::left));
		static_assert(gf_qcodeNumber(Qcode::Qi93, Qcode::Qi92) == static_cast<uint32_t>(LCR::center));
		static_assert(gf_qcodeNumber(Qcode::Qi94, Qcode::Qi92) == static_cast<uint32_t>(LCR::right));
		auto v = psxValueForOwnCode();
		if (mdtLampTestActive(v)) {
			constexpr int32_t kVhfHfOtlLampTestMask{ 0b11'1111 << 14 };  // SIOC bits 14–19
			v += kVhfHfOtlLampTestMask;
		} else if (psxValue(volt_) > 0) {
			constexpr int32_t kAmLampMask{1 << 20};
			constexpr int32_t kVhfAndHfLeftContactMask{kRcpVhfContactMask | kRcpHfLeftContactMask};
			constexpr int32_t kHfRightAndOtlContactMask{kRcpHfRightContactMask | (1 << 6)};
			constexpr int kVhfAndHfLeftShift{14};
			constexpr int kHfRightAndOtlShift{13};
			// Input bit 4 has no lamp output, so bits 5 and 6 shift one place less.
			const auto vhf_and_hf_left = (v & kVhfAndHfLeftContactMask) << kVhfAndHfLeftShift;
			const auto hf_right_and_otl = (v & kHfRightAndOtlContactMask) << kHfRightAndOtlShift;
			const bool hf_left_contact_closed = (v & kRcpHfLeftContactMask) != 0;
			const bool hf_right_contact_closed = (v & kRcpHfRightContactMask) != 0;
			v += vhf_and_hf_left | hf_right_and_otl;
			const auto panel_index = gf_qcodeNumber(qcode_, Qcode::Qi92);
			if ((hf_left_contact_closed && g_RcpHfLeftAmActive.at(panel_index)) ||
				(hf_right_contact_closed && g_RcpHfRightAmActive.at(panel_index))) {
				v += kAmLampMask;
			}
		}
		checkAct(v);
	}

	auto RCPIndicatorLights::getType() const -> std::string {
		return "b 14(VHFL) 15(VHFC) 16(VHFR) 17(HFL) 18(HFR) 19(OTL) 20 (AM)"s;  // OTL and AM  added June 6, 2016, version 3.1/3.2
	}


	//  Indicator lights not integrated in switches
	//  Code : For Qi indices, refer to Variables.txt.
	//  Name : HydValveLtTail1, HydValveLtTail2, HydValveLtTail3, HydValveLtTail4, HydValveLtWing1, HydValveLtWing2, HydValveLtWing3, 
	//         HydValveLtWing4, FieldLtGen1, FieldLtGen2, FieldLtGen3, FieldLtGen4, FieldLtApu1, FieldLtApu2, SsbOpenLt, TowOnBatLt, 
	//         IrsOnBatLt, HydSysFaultLt1, HydSysFaultLt2, HydSysFaultLt3, HydSysFaultLt4, HydDemPressLt1, HydDemPressLt2,
	//         HydDemPressLt3, HydDemPressLt4, EngBleedSysFaultLt1, EngBleedSysFaultLt2, EngBleedSysFaultLt3, EngBleedSysFaultLt4.
	//  Mode : ECON
	//  Range : 0 .. 8199
	//  Add - ons can : Read only(but may write bulb - broken bits)
	//  Description :

	//  Every Qi indicator light variable is a bitmask :
	//  bit 0 : light contact closed by system other than MD & T
	//  bit 1 : first light bulb broken
	//  bit 2 : second light bulb broken
	//  bit 13 : light contact closed by MD & T

	IndicatorLightNotIntegrated::IndicatorLightNotIntegrated(const Qcode q, std::string const& name, const Qcode volt)
		:
		InfoVar(q, name),
		volt_{ volt } {
	}


	auto IndicatorLightNotIntegrated::check() -> void {
		constexpr int32_t kNormalLightContactMask{1 << 0};
		constexpr int32_t kFirstBulbBrokenMask{1 << 1};
		constexpr int32_t kSecondBulbBrokenMask{1 << 2};
		const auto v = psxValueForOwnCode();
		const auto light_bits = lampTestOrPoweredContact(v, kNormalLightContactMask, volt_)
			? twoBulbLightBits((v & kFirstBulbBrokenMask) == 0,
				(v & kSecondBulbBrokenMask) == 0) << kFirstTwoBulbLightBit
			: 0;
		checkAct(v + light_bits);
	}


	auto IndicatorLightNotIntegrated::getType() const -> std::string {
		return "b 14 15 16"s;
		//  return "Indicator light: bit0=first bulb, bit1=second bulb";
	}



	// CDU indicator lights :
	//  Q Variables :
	//  Each CDU keyboard has a dedicated Qi bitmask for its five lights :
	//  LightsCduL(Qi86)
	//  LightsCduC(Qi87)
	//  LightsCduR(Qi88)

	//  bit 0 : EXEC light contact closed by CDU
	//  bit 1 : DSPY light contact closed by CDU
	//  bit 2 : FAIL light contact closed by CDU
	//  bit 3 : MSG light contact closed by CDU
	//  bit 4 : OFST light contact closed by CDU
	//  bit 13 : all light contacts closed by MD & T

	CduIndicatorLights::CduIndicatorLights(const Qcode q, std::string const& name, const Qcode volt)
		:
		InfoVar(q, name),
		volt_{ volt } {
	}

	auto CduIndicatorLights::check() -> void {
		constexpr int32_t kCduLightContactMask{ 0b1'1111 };
		constexpr int kCduContactToSiocShift{ 14 };
		constexpr int32_t kCduLampTestPattern{ kCduLightContactMask << kCduContactToSiocShift };
		auto v = psxValueForOwnCode();
		if (mdtLampTestActive(v)) {
			v = kCduLampTestPattern;
		} else if (psxValue(volt_) > 0) {
			v += (v & kCduLightContactMask) << kCduContactToSiocShift;
		}
		checkAct(v);
	}


	auto CduIndicatorLights::getType() const -> std::string {
		return "b 14(EXEC) 15(DSPY) 16(FAIL) 17(MSG) 18(OFST)"s;
	}





	QcodeInfo::QcodeInfo(const Qcode q, std::string const& name)
		:
		InfoVar(q, name) {
	}

	auto QcodeInfo::check() -> void {
		// no check, value is set directly via setvalue in FromPsxClient flushelement
	}

	auto QcodeInfo::needsCheck() const noexcept -> bool {
		return false;
	}

	auto QcodeInfo::getType() const -> std::string {
		return "Qcode value"s;
	}






	StbyCompass::StbyCompass(const Qcode q, std::string const& name)
		:
		QcodeInfo(q, name) {
	}

	auto StbyCompass::setValue(const int32_t v) -> void {
		// v = 0..3600 for 360 degrees
		if (abs(v - val_) > 5) {  // reduce the amount of traffic to SIOC
			InfoVar::setValue(v);
		}
	}




	ExpQscodeInfo::ExpQscodeInfo(const Qcode q, std::string const& name, const Qcode expqcode, const Type type)
		:
		QcodeInfo(q, name),
		expqcode_{ expqcode },
		type_{type} {
	}


	auto ExpQscodeInfo::getExpandedQcode() const -> std::string {
		return gf_var2Qcode(expqcode_);
	}





	auto ExpQscodeInfo::getType() const -> std::string {
		return type_ == Type::VirtualSwitchPosition ? "Qh value (Virtual Switch position)"s : QcodeInfo::getType();
	}











	ExpQscodeInfoVar::ExpQscodeInfoVar(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		InfoVar(q, name),
		expqcode_{ expqcode } {
	}


	auto ExpQscodeInfoVar::getExpandedQcode() const -> std::string {
		return gf_var2Qcode(expqcode_);
	}

	auto ExpQscodeInfoVar::psxSourceValue() const -> int32_t {
		return psxValue(expqcode_);
	}








	//  MCP momentary action switches are similar to big momentary actions switches, they just have less features.

	//  bit 0 : switch pushed(server will internally delete this bit after a short delay)
	//  bit 1 : first light bulb broken
	//  bit 2 : second light bulb broken
	//  bit 3 : light contact closed by AFDS
	//  bit 13 : light contact closed by MD & T

	//  The MD & T bit is necessary because when the test ends, the simulation needs to remember the light status before the test began, 
	//  i.e.the light contact may have been commanded to close by the AFDS which uses bit 3. For a reading add - on, this means :
	//  The light contact is closed if either bit 3 or bit 13 is set.

	IndicatorLightMcpIntegrated::IndicatorLightMcpIntegrated(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		ExpQscodeInfoVar(q, name, expqcode) {
	}

	auto IndicatorLightMcpIntegrated::check() -> void {
		constexpr int32_t kAfdsLightContactMask{1 << 3};
		constexpr int32_t kFirstBulbBrokenMask{1 << 1};
		constexpr int32_t kSecondBulbBrokenMask{1 << 2};
		const auto v = psxSourceValue();
		const bool lamp_test = mdtLampTestActive(v);
		const bool contact_closed = (v & kAfdsLightContactMask) != 0;
		const bool first_enabled = lamp_test || (contact_closed && psxValue(Qcode::dimRelayK4a) > 0);
		const bool second_enabled = lamp_test || (contact_closed && psxValue(Qcode::dimRelayK6b) > 0);
		const auto light_bits = twoBulbLightBits(first_enabled && (v & kFirstBulbBrokenMask) == 0,
			second_enabled && (v & kSecondBulbBrokenMask) == 0) << kFirstTwoBulbLightBit;
		checkAct(v + light_bits);
	}


	auto IndicatorLightMcpIntegrated::getType() const -> std::string {
		return "b 14 15 16"s;
	}







	//  bit 0 : switch pushed
	//  bit 1 : upper(or left) light : first bulb broken
	//  bit 2 : upper(or left) light : second bulb broken
	//  bit 3 : lower(or right) light : first bulb broken
	//  bit 4 : lower(or right) light : second bulb broken
	//  bit 5 : covered
	//  bit 6 : wired
	//  bit 7 : upper(or left) light contact closed by system other than MD & T
	//  bit 8 : lower(or right) light contact closed by system other than MD & T
	//  bit 13 : all light contacts closed by MD & T

	//  The MD & T bit is necessary because when the test ends, the simulation needs to remember the light status before the test began, i.e.the light contact may have been commanded to close by a system other than the MD & T.Systems other than the MD & T use bit 7 or bit 8. For a reading add - on, this means :

	//  The upper (or left) light contact is closed if either bit 7 or bit 13 is set.
	//  The lower (or right) light contact is closed if either bit 8 or bit 13 is set.

	IndicatorLightBigActionSwitch::IndicatorLightBigActionSwitch(const Qcode q, std::string const& name, const Qcode volt_up, const Qcode volt_down, const Qcode expqcode)
		:
		ExpQscodeInfoVar(q, name, expqcode),
		volt_up_{ volt_up },
		volt_down_{ volt_down } {
	}

	auto IndicatorLightBigActionSwitch::check() -> void {
		constexpr int32_t kUpperFirstBulbBrokenMask{1 << 1};
		constexpr int32_t kUpperSecondBulbBrokenMask{1 << 2};
		constexpr int32_t kLowerFirstBulbBrokenMask{1 << 3};
		constexpr int32_t kLowerSecondBulbBrokenMask{1 << 4};
		constexpr int32_t kUpperLightContactMask{1 << 7};
		constexpr int32_t kLowerLightContactMask{1 << 8};
		constexpr int kLowerLightBit{17};
		constexpr int32_t kUpperPressedMask{1 << 20};
		constexpr int32_t kLowerPressedMask{1 << 21};
		const auto v = psxSourceValue();
		const bool lamp_test = mdtLampTestActive(v);
		const bool normal_upper_power = !lamp_test && psxValue(volt_up_) > 0;
		const bool normal_lower_power = !lamp_test && psxValue(volt_down_) > 0;
		const bool upper_enabled = lamp_test || (normal_upper_power && (v & kUpperLightContactMask) != 0);
		const bool lower_enabled = lamp_test || (normal_lower_power && (v & kLowerLightContactMask) != 0);
		const auto upper_light_bits = twoBulbLightBits(upper_enabled && (v & kUpperFirstBulbBrokenMask) == 0,
			upper_enabled && (v & kUpperSecondBulbBrokenMask) == 0) << kFirstTwoBulbLightBit;
		const auto lower_light_bits = twoBulbLightBits(lower_enabled && (v & kLowerFirstBulbBrokenMask) == 0,
			lower_enabled && (v & kLowerSecondBulbBrokenMask) == 0) << kLowerLightBit;
		const bool pushed = (v & 1) != 0;
		const auto pressed_bits = (pushed && normal_upper_power ? kUpperPressedMask : 0) |
			(pushed && normal_lower_power ? kLowerPressedMask : 0);
		checkAct(v + (upper_light_bits | lower_light_bits | pressed_bits));
	}


	auto IndicatorLightBigActionSwitch::getType() const -> std::string {
		return "b 14 15 16 17 18 19 20 21"s;
	}





	//  Name: FuelCutoff1, FuelCutoff2, FuelCutoff3, FuelCutoff4.
	//  Mode : ECON
	//  Range : 0 .. 7
	//  Add - ons can : Read & write
	//  Description :
	//
	//     Each fuel cutoff switch is a bitmask :
	//     bit 0 : Switch set to RUN
	//     bit 1 : Light bulb broken
	//     bit 2 : Light contact closed


	IndicatorLightFuelCutoffSwitch::IndicatorLightFuelCutoffSwitch(const Qcode q, std::string const& name, const Qcode volt, const Qcode expqcode)
		:
		ExpQscodeInfoVar(q, name, expqcode),
		volt_{ volt } {
	}

	auto IndicatorLightFuelCutoffSwitch::check() -> void {
		checkAct(switchValueWithSingleBulbState(psxSourceValue(), volt_));
	}

	auto IndicatorLightFuelCutoffSwitch::getType() const -> std::string {
		return "b 3"s;
	}




	//  Engine start switches
	//  Code : For Qh indices, refer to Variables.txt.
	//  Name : EngStartSw1, EngStartSw2, EngStartSw3, EngStartSw4
	//  Mode : ECON
	//  Range : 0 .. 8199
	//  Add - ons can : Read & write
	//  Description :

	//  Each switch is controlled manually but also by a solenoid.Each switch contains one bulb.Each switch is a Qh bitmask :
	//  bit 0 : Switch pulled
	//  bit 1 : Light bulb broken
	//  bit 2 : Light contact closed by start logic
	//  bit 13 : Light contact closed by MD & T

	WhiteLightEngStartSwitch::WhiteLightEngStartSwitch(const Qcode q, std::string const& name, const Qcode volt, const Qcode expqcode)
		:
		ExpQscodeInfoVar(q, name, expqcode),
		volt_{ volt } {
	}

	auto WhiteLightEngStartSwitch::check() -> void {
		constexpr int32_t kStartLogicContactMask{1 << 2};
		constexpr int32_t kBrokenBulbMask{1 << 1};
		constexpr int32_t kSiocLampMask{1 << 14};
		auto v = psxSourceValue();
		if (lampTestOrPoweredContact(v, kStartLogicContactMask, volt_) && (v & kBrokenBulbMask) == 0) {
			v += kSiocLampMask;
		}
		checkAct(v);
	}

	auto WhiteLightEngStartSwitch::getType() const -> std::string {
		return "b 14"s;
	}





	//  Engine & APU fire switches

	//  Code : For Qh indices, refer to Variables.txt.
	//  Name : FireEng1, FireEng2, FireEng3, FireEng4, FireApu.
	//  Mode : ECON
	//  Range : 0 .. 4095
	//  Add - ons can : Read & write
	//  Description :

	//  Each fire switch is a Qh bitmask :
	//  bit 0 : pulled
	//  bit 1 : first light bulb broken
	//  bit 2 : second light bulb broken
	//  bit 3 : third light bulb broken
	//  bit 4 : fourth light bulb broken
	//  bit 5 : override lock pushed
	//  bit 6 : light contact closed
	//  bit 7 : handle angle - 22 degrees
	//  bit 8 : handle angle - 15 degrees
	//  bit 9 : handle angle + 15 degrees
	//  bit 10 : handle angle + 22 degrees

	IndicatorLightFireSwitch::IndicatorLightFireSwitch(const Qcode q, std::string const& name, Qcode volt, const Qcode expqcode)
		:
		ExpQscodeInfoVar(q, name, expqcode),
		volt_{ volt } {
	}

	auto IndicatorLightFireSwitch::check() -> void {
		constexpr int32_t kLightContactMask{1 << 6};
		auto v = psxSourceValue();
		if (lightContactClosedAndPowered(v, kLightContactMask, volt_)) {
			constexpr int kFirstBrokenBulbBit{1};
			constexpr int kFirstSiocBulbBit{11};
			constexpr int32_t kBrokenBulbsMask{0b1111 << kFirstBrokenBulbBit};
			constexpr int32_t kAnyBulbLitMask{1 << 15};
			const auto lit_bulbs = (~v & kBrokenBulbsMask) << (kFirstSiocBulbBit - kFirstBrokenBulbBit);
			v += lit_bulbs | (lit_bulbs != 0 ? kAnyBulbLitMask : 0);
		}
		checkAct(v);
	}

	auto IndicatorLightFireSwitch::getType() const -> std::string {
		return "b 11 12 13 14 15(T)"s;
	}




	//  Green squib pushbuttons

	//  Code : For Qh indices, refer to Variables.txt.
	//  Name : SquibEng1, SquibEng2, SquibEng3, SquibEng4, SquibApu, SquibA, SquibB, SquibC, SquibD,
	//  SquibE, SquibF, SquibAH, SquibBJ, SquibCK, SquibDL, SquibEM, SquibFN, SquibGP.
	//  Mode : ECON
	//  Range : 0 .. 7
	//  Add - ons can : Read & write
	//  Description :

	//  Squib pushbutton installations are aircraft specific.Each squib pushbutton is a Qh bitmask :
	//  bit 0 : button pushed
	//  bit 1 : light bulb broken
	//  bit 2 : light contact closed

	IndicatorLightSquibButton::IndicatorLightSquibButton(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		ExpQscodeInfoVar(q, name, expqcode) {
	}

	auto IndicatorLightSquibButton::check() -> void {
		checkAct(switchValueWithSingleBulbState(psxSourceValue(), Qcode::dimRelayK2b));
	}

	auto IndicatorLightSquibButton::getType() const -> std::string {
		return "b 3"s;
	}



	//    ELT panel
	//    Code : Qh224
	//    Name : Elt
	//    Mode : ECON
	//    Range : 0 .. 8207
	//    Add - ons can : Read & write
	//    Description :
	//
	//    Qh224 is a bitmask :
	//    bit 0 : guard closed
	//    bit 1 : switch up
	//    bit 2 : switch centered
	//    else : switch down
	//    bit 3 : LED contact closed by system other than MD & T
	//    bit 13 : LED contact closed by MD & T

	IndicatorLightELT::IndicatorLightELT(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		ExpQscodeInfoVar(q, name, expqcode) {
	}

	auto IndicatorLightELT::check() -> void {
		constexpr int32_t kNormalLightContactMask{1 << 3};
		constexpr int32_t kSiocLampMask{1 << 14};
		auto v = psxSourceValue();
		if (lampTestOrPoweredContact(v, kNormalLightContactMask, Qcode::nonDimC614)) {
			v += kSiocLampMask;
		}
		checkAct(v);
	}

	auto IndicatorLightELT::getType() const -> std::string {
		return "b 14"s;
	}



	//  EVAC light
	//  Code : Qh424
	//  Name : EvacLight
	//  Mode : ECON
	//  Range : 0 .. 31
	//  Add - ons can : Read & write
	//  Description :

	//  Qh424 is a bitmask :
	//  bit 0 : EVAC signal commanded on by pilot
	//  bit 1 : Light contact closed by flasher
	//  bit 2 : Light contact closed by test push button
	//  bit 3 : EVAC signal commanded on by flight attendant

	EvacLight::EvacLight(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		ExpQscodeInfoVar(q, name, expqcode) {
	}

	auto EvacLight::check() -> void {
		constexpr int32_t kFlasherContactMask{1 << 1};
		constexpr int32_t kTestButtonContactMask{1 << 2};
		constexpr int32_t kSiocLampMask{1 << 5};
		auto v = psxSourceValue();
		if (lightContactClosedAndPowered(v, kFlasherContactMask | kTestButtonContactMask, Qcode::nonDimC614)) {
			v += kSiocLampMask;
		}
		checkAct(v);
	}

	auto EvacLight::getType() const -> std::string {
		return "b 5"s;
	}







	struct AcpPanelSources {
		int32_t panel_power_mask;
		Qcode receiver_selection_code;
		Qcode mic_supply_relay;

		auto panelPowered() const -> bool {
			return (psxValue(Qcode::Qi175) & panel_power_mask) != 0;
		}

		auto micPowered() const -> bool {
			return psxValue(mic_supply_relay) > 0;
		}

		auto receiverSelectionLampTestActive() const -> bool {
			return mdtLampTestActive(psxValue(receiver_selection_code));
		}
	};

	static auto acpPanelSources(LCR panel) -> const AcpPanelSources& {
		// LCR order: left, center, right.
		static constexpr std::array sources{
			AcpPanelSources{
				.panel_power_mask = 1 << 0,
				.receiver_selection_code = Qcode::Qi106,
				.mic_supply_relay = Qcode::dimRelayK2a
			},
			AcpPanelSources{
				.panel_power_mask = 1 << 2,
				.receiver_selection_code = Qcode::Qi107,
				.mic_supply_relay = Qcode::dimRelayK8b
			},
			AcpPanelSources{
				.panel_power_mask = 1 << 1,
				.receiver_selection_code = Qcode::Qi108,
				.mic_supply_relay = Qcode::dimRelayK2b
			}
		};
		return sources.at(static_cast<size_t>(panel));
	}

	//  ACP MIC 

	//  Code : For Qi indices, refer to Variables.txt.
	//  Name : MicSelectL, MicSelectC, MicSelectR
	//  Mode : ECON
	//  Range : -1 .. 9
	//  Add - ons can : Read only
	//  Description :

	//  This Qi indicates which MIC light contact is closed. 
	//  - 1 means all MIC lights are off. Only one MIC light can illuminate at a time unless the MD & T test 
	//  is running in which case all MIC light contacts are closed(for MD & T status refer to ReceiverSelL, 
	//  ReceiverSelC, ReceiverSelR).The value of each MIC light is :
	//  0 : VHF L
	//  1 : VHF L
	//  2 : VHF L
	//  3 : FLT
	//  4 : CAB
	//  5 : PA
	//  6 : HF L
	//  7 : HF R
	//  8 : SAT L
	//  9 : SAT R

	AcpMICLights::AcpMICLights(const Qcode q, std::string const& name, const LCR lcr)
		:
		InfoVar(q, name),
		lcr_{ lcr } {
	}

	auto AcpMICLights::check() -> void {
		constexpr int32_t kAcpMicLampTestMask{ (1 << 10) - 1 };
		const auto& panel = acpPanelSources(lcr_);
		if (!panel.micPowered()) {
			checkAct(-1);
			return;
		}
		checkAct(panel.receiverSelectionLampTestActive() ? kAcpMicLampTestMask : psxValueForOwnCode());
	}

	auto AcpMICLights::getType() const -> std::string {
    return "-1: ALL OFF, 0: VHF L, 1: VHF L, 2: VHF L, 3: FLT, 4: CAB, 5: PA, 6: HF L, 7: HF R, 8: SAT L, 9: SAT R"s;
	}






	// ACP - green LEDs

	//  Code : For Qi indices, refer to Variables.txt.
	//  Name : ReceiverSelL, ReceiverSelC, ReceiverSelR.
	//  Mode : ECON
	//  Range : 0 .. 16383
	//  Add - ons can : Read only
	//  Description :

	//Every ReceiverSel variable is a bitmask :
	//  bit 0 : VHF L light contact closed by ACP
	//  bit 1 : VHF C light contact closed by ACP
	//  bit 2 : VHF R light contact closed by ACP
	//  bit 3 : FLT light contact closed by ACP
	//  bit 4 : CAB light contact closed by ACP
	//  bit 5 : PA light contact closed by ACP
	//  bit 6 : HF L light contact closed by ACP
	//  bit 7 : HF R light contact closed by ACP
	//  bit 8 : SAT L light contact closed by ACP
	//  bit 9 : SAT R light contact closed by ACP
	//  bit 10 : SPKR light contact closed by ACP
	//  bit 11 : VOR / ADF light contact closed by ACP
	//  bit 12 : APP / MKR light contact closed by ACP
	//  bit 13 : all ACP light contacts closed by MD & T

	//  The LEDs are powered by the respective ACP.During MD & T test, the respective MD & T relay closes 
	//  the contacts for the LED test, but the LEDs are powered by the ACP.


	//>> > Power status of all ACPs

	//  Code : Qi175
	//  Name : AcpPwrBits
	//  Mode : XECON
	//  Range : 0 .. 7
	//  Add - ons can : Read only
	//  Description :

	//  Qi175 is a bitmask :
	//  bit 0 : ACP L is powered
	//  bit 1 : ACP R is powered
	//  bit 2 : ACP C is powered

	//  When an ACP is not powered, its green LEDs cannot illuminate, even when the contacts are closed by the MD & T.
	//  << <

	ACPgreenLEDs::ACPgreenLEDs(const Qcode q, std::string const& name, const LCR lcr)
		:
		InfoVar(q, name),
		lcr_{ lcr } {
	}

	auto ACPgreenLEDs::check() -> void {
		constexpr int32_t kAcpGreenLedLampTestMask{ (1 << 13) - 1 };
		const auto value = psxValueForOwnCode();
		if (!acpPanelSources(lcr_).panelPowered()) {
			checkAct(0);
			return;
		}
		checkAct(mdtLampTestActive(value) ? kAcpGreenLedLampTestMask : value);
	}

	auto ACPgreenLEDs::getType() const -> std::string {
		return "b 0(VHFL) 1(VHFC) 2(VHFR) 3(FLT) 4(CAB) 5(PA) 6(HFL) 7(HFR) 8(SATL) 9(SATR) 10(SPKR) 11(VA) 12(AM)"s;
	}







	EtChrVar::EtChrVar(const Qcode q, std::string const& name, const Qcode volt, const Qcode expqcode)
		:
		ExpQscodeInfoVar(q, name, expqcode),
		volt_{ volt } {
	}

	auto EtChrVar::check() -> void {
		constexpr uint32_t kDecimalPointMask{ 1U << 16 };
		uint32_t display = 0xAAAA;
		if (psxValue(volt_) != 0) {
			const bool captain = expqcode_ == Qcode::Qs126;
			const auto chrono_state = captain ? Qcode::Qi124 : Qcode::Qi125;
			if (psxValue(chrono_state) != 0) {
				const auto chrono = captain ? Qcode::ChroSecsL : Qcode::ChroSecsR;
				const auto total_minutes = static_cast<uint32_t>(psxValue(chrono)) / 60U;
				display = gf_ui2BCD4b(total_minutes);
			} else if (!(captain ? g_EtCpBlank : g_EtFoBlank)) {
				const auto elapsed = captain ? Qcode::ElapMinsL : Qcode::ElapMinsR;
				const auto total_minutes = static_cast<uint32_t>(psxValue(elapsed));
				display = gf_ui2BCD4((total_minutes / 60U) * 100U + total_minutes % 60U) | kDecimalPointMask;
			}
		}
		checkAct(display);
	}

	auto EtChrVar::getType() const -> std::string {
		return "BCD4 (for ET & Chrono) + b 16 (DP)"s;
	}





	ClockVar::ClockVar(Qcode q, std::string const& name, Qcode volt, Qcode expqcode, std::string type)
		:
		ExpQscodeInfoVar(q, name, expqcode),
		volt_{ volt },
		type_{ std::move(type) } {
	}

	auto ClockVar::check() -> void {
		if (psxValue(volt_) == 0) {
			checkAct(0xAAAA);
			last_value_.reset();
		} else if (const auto value = static_cast<uint32_t>(psxValueForOwnCode()); last_value_ != value) {
			last_value_ = value;
			InfoVar::setValue(gf_ui2BCD4(value));
		}
	}

	auto ClockVar::getType() const -> std::string {
		return type_;
	}








	RcpDispl::RcpDispl(const Qcode q, std::string const& name, const Qcode expqcode, const Qcode indicatorlightvar, const Qcode volt)
		:
		ExpQscodeInfoVar(q, name, expqcode),
		indicatorlightvar_{ indicatorlightvar },
		volt_{ volt } {
	}

	auto RcpDispl::check() -> void {
		constexpr int32_t kLcdBlankStatusMask{ 1 << 12 };
		constexpr int32_t kLcdFailStatusMask{ 1 << 7 };
		constexpr int32_t kLcdInopStatusMask{ 1 << 8 };
		constexpr int32_t kHfContactMask{ kRcpHfLeftContactMask | kRcpHfRightContactMask };
		constexpr uint32_t kVhfDecimalPointMask{ 1U << 24 };
		constexpr uint32_t kHfDecimalPointMask{ 1U << 25 };
		constexpr uint32_t kBlankPattern{0xAA'AAAA};
		constexpr uint32_t kMdtTestPattern{0x388'8888};  // "888888"
		constexpr uint32_t kFailOrInopPattern{0xBB'BBBB};
		const auto status = psxValue(indicatorlightvar_);
		const auto frequency_khz = static_cast<uint32_t>(psxValueForOwnCode());
		if (psxValue(volt_) == 0 || (status & kLcdBlankStatusMask) != 0) {
			checkAct(kBlankPattern);
			return;
		}

		uint32_t display = kBlankPattern;
		if (mdtLampTestActive(status)) {
			display = kMdtTestPattern;
		} else if ((status & (kLcdFailStatusMask | kLcdInopStatusMask)) != 0) {
			display = kFailOrInopPattern;
		} else if (frequency_khz != 0 && (status & kRcpVhfContactMask) != 0) {
			const auto vhf_bcd = gf_ui2BCD6(frequency_khz);
			display = vhf_bcd + kVhfDecimalPointMask;
		} else if (frequency_khz != 0 && (status & kHfContactMask) != 0) {
			const auto hf_bcd = gf_ui2BCD6b(frequency_khz);
			display = hf_bcd + kHfDecimalPointMask;
		}
		checkAct(display);
	}

	auto RcpDispl::getType() const -> std::string {
		return "VHF: BCD6 + b 24(DP), HF: BCD6b + b 25(DP)"s;
	}



	static constexpr auto formatSquawkDigits(uint32_t squawk, int32_t entered_digit_count) noexcept -> uint32_t {
		constexpr int32_t kDisplayDigits{4};
		constexpr int kBitsPerBcdDigit{4};
		constexpr std::array kTrailingBlankPatterns{ 0U, gkBcdBlankDigit, 0xAAU, 0xAAAU };
		if (squawk == 0) {
			return entered_digit_count >= 1 && entered_digit_count < kDisplayDigits
				? kTrailingBlankPatterns[kDisplayDigits - entered_digit_count]
				: 0U;
		}

		// For nonzero squawks, only the significant digits are displayed.
		size_t trailing_blank_count = 0;
		if (squawk < 10) {
			trailing_blank_count = 3;
		} else if (squawk < 100) {
			trailing_blank_count = 2;
		} else if (squawk < 1000) {
			trailing_blank_count = 1;
		}
		return (gf_ui2BCD4(squawk) << (kBitsPerBcdDigit * trailing_blank_count)) |
			kTrailingBlankPatterns[trailing_blank_count];
	}

	// Transponder panel - indications

	//  Code : Qs118
	//  Name : TcasPanStat
	//  Mode : ECON
	//  Length : 11
	//  Add - ons can : Read only
	//  Example :
	//  77007700NNN
	//  Description :

	//  There are no semicolons.The digits at position 1 through 4 are the active squawk (but ATC add - ons should read Qi204 instead of Qs118).
	//  The digits at position 5 through 8 are the ones that are displayed on the LCD; those should be used by hardware panel add - ons
	//  The displayed value may be cleared and is not necessarily equal to the the active squawk.

	//  Another example :
	//  77005___NNF
	//  In this example, only the first digit of the tansponder code should be displayed on the LCD, the "5" in this case.The other three digits are blank on the LCD(an underscore indicates a blank digit).

	//  The last three characters refer to certain system modes :

	//  Character at position 9 :
	//  L : MD & T test on(all LCD segments on and XPDR FAIL light on)
	//  N : MD & T test off

	//  Character at position 10 :
	//  B : Blank display
	//  P : PASS displayed
	//  N : Normal display

	//  Character at position 11 (this is not relevant to add - ons) :
	//  F : F / L mode on
	//  N : F / L mode off

	SquawkDispl::SquawkDispl(const Qcode q, std::string const& name, const Qcode expqcode)
		:
		ExpQscodeInfoVar(q, name, expqcode) {
	}

 

	auto SquawkDispl::check() -> void {
		constexpr uint32_t kBlankPattern{0xAAAA};
		constexpr uint32_t kPassPattern{0xBBBB};  // "----"
		constexpr uint32_t kMdtTestPattern{0x8888};
		if (psxValue(Qcode::gDivAislePnlT951) == 0 || g_TcasDisplayBlank) {
			checkAct(kBlankPattern);
			return;
		}

		uint32_t display = kBlankPattern;
		if (g_TcasDisplayPass) {
			display = kPassPattern;
		} else if (g_TcasMdtActive) {
			display = kMdtTestPattern;
		} else if (const auto squawk = psxValueForOwnCode(); squawk >= 0) {
			display = formatSquawkDigits(static_cast<uint32_t>(squawk), g_TcasEnteredDigitCount);
		}
		checkAct(display);
	}

	auto SquawkDispl::getType() const -> std::string {
		return "BCD4 (trailing A's possible, such as 1AAA; ---- means PASS)"s;
	}

  XpdrFail::XpdrFail(const Qcode q, std::string const& name, const Qcode expqcode)
    :
    ExpQscodeInfoVar(q, name, expqcode) {
  }

  auto XpdrFail::check() -> void {
    const bool fail_light_on = g_TcasMdtActive || g_TcasTransponderFailReported;
    checkAct(fail_light_on ? 1 : 0);
  }

  auto XpdrFail::getType() const -> std::string {
    return "integer: 0/1"s;
  }


	// Transponder status
	//  Code : Qi204
	//  Name : Xpndr
	//  Mode : ECON
	//  Range : 10000 .. 317777
	//  Add - ons can : Read only
	//  Description :

	//  1 : Transponder OFF
	//  2 : Transponder ON, and ALT RPTG OFF
	//  3 : Transponder ON, and ALT RPTG ON

	//  The second digit is 1 when the ident is on, else it is 0. Once started, the ident mode remains on for 20 seconds and then deactivates automatically; the ident key need not be held.The last four digits are the active transponder code.

	SquawkIdent::SquawkIdent(const Qcode q, std::string const& name)
		:
		InfoVar(q, name) {
	}

	auto SquawkIdent::check() -> void {
		const auto value = static_cast<uint32_t>(psxValueForOwnCode());
		if (value < 200'000U) {  // Transponder OFF.
			return;
		}

		constexpr uint32_t kSquawkDivisor{ 10'000U };
		constexpr uint32_t kIdentMask{ 1U << 16 };
		const auto squawk = value % kSquawkDivisor;
		auto output = squawk;
		if (!*g_CfgSquawkAsInt) {
			const bool ident = (value / kSquawkDivisor) % 10U == 1U;
			output = gf_ui2BCD4(squawk) | (ident ? kIdentMask : 0U);
		}
		checkAct(output);
	}

	auto SquawkIdent::getType() const -> std::string {
		return "BCD4 + b 16 (ident)"s;
	}





	//  CALL lights
	//  Call lights are activated by other avionic components.
	//  When a call is made, the respective call is indicated on all three ACPs.
	//  The following Qi variables need to be monitored :
	//  CallCargoStat(freighter only)
	//  CallFrVhfL
	//  CallFrVhfC
	//  CallFrVhfR
	//  CallFrIntph
	//  CallFrCabin
	//  CallFrHfL
	//  CallFrHfR

	//  The CAB CALL light contact is closed if any of bits 0, 1, or 2 in CallCargoStat is set.
	//  For all CallFr... variables : if value > 0 then respective CALL light contact is closed.
	//  When the MD & T test is running, all CALL light contacts are closed (for MD & T status refer to ReceiverSelL, ReceiverSelC, ReceiverSelR).

	CallFrLight::CallFrLight(const Qcode q, std::string const& name, const LCR lcr, const Qcode expqcode)
		:
		ExpQscodeInfoVar(q, name, expqcode),
		lcr_{ lcr } {
	}

	auto CallFrLight::check() -> void {
		const auto& panel = acpPanelSources(lcr_);
		if (!panel.panelPowered()) {
			checkAct(0);
			return;
		}
		// Cabin CALL forwards values from 0 to 99.
		checkAct(panel.receiverSelectionLampTestActive() ? 1 : psxSourceValue());
	}

	auto CallFrLight::getType() const -> std::string {
		std::string res;
		if (expqcode_ == Qcode::Qi102) {
			res = "0..99"s;
		} else {
			res = "b 0"s;
		}
		return res;
	}


	McpDisplayVar::McpDisplayVar(Qcode q, std::string const& name, int32_t blank_pattern, int32_t test_pattern)
		:
		InfoVar(q, name),
		blank_pattern_{ blank_pattern },
		test_pattern_{ test_pattern } {
	}

	auto McpDisplayVar::check() -> void {
		constexpr int32_t kLcdBlankMode{0};
		constexpr int32_t kLcdSegmentTestMode{2};
		constexpr int32_t kVsEngagedMask{ 1 << 3 };
		const bool is_lcd = psxValue(Qcode::Qi12) == 1;
		const auto lcd_mode = psxValue(Qcode::Qi36);
		const bool lcd_segment_test_active = is_lcd && lcd_mode == kLcdSegmentTestMode;
		const bool lcd_blanked = is_lcd && lcd_mode == kLcdBlankMode;
		if (lcd_segment_test_active || lcd_blanked ||
			(qcode_ == Qcode::Qi34 && (psxValue(Qcode::Qh69) & kVsEngagedMask) == 0)) {
			checkAct(lcd_segment_test_active ? test_pattern_ : blank_pattern_);
			last_value_.reset();
			return;
		}

		if (const auto value = psxValueForOwnCode(); last_value_ != value) {
			last_value_ = value;
			showValue(value);
		}
	}

	//  MCP HDG window
	//  Code : Qi33
	//  Name : McpWdoHdg
	//  Mode : ECON
	//  Range : 0 .. 359
	//  Add - ons can : Read only
	//  Description :
	//  The HDG window may be blanked by the MD & T test.

	McpHdgWin::McpHdgWin(const Qcode q, std::string const& name)
		:
		McpDisplayVar(q, name, 0xAAA, 0x888) {
	}

	auto McpHdgWin::showValue(int32_t heading_degrees) -> void {
		// The heading window shows three digits, including leading zeroes.
		InfoVar::setValue(gf_ui2BCD3(static_cast<uint32_t>(heading_degrees)));
	}

	auto McpHdgWin::getType() const -> std::string {
		return "BCD3"s;
	}



	//  MCP SPD window
	//  Code : Qi32
	//  Name : McpWdoSpd
	//  Mode : ECON
	//  Range : 0 .. 1950
	//  Add - ons can : Read only
	//  Description :
	//  When the value is greater than 950, the SPD window is blanked by the AFDS.
	//  The SPD window may also be blanked by the MD & T test.
	//  The Mach word and the Mach dot are off when the value is 400 or lower.

	static constexpr int32_t kSpdBlankPattern{0xAAA};

	McpSpdWin::McpSpdWin(const Qcode q, std::string const& name)
		:
		McpDisplayVar(q, name, kSpdBlankPattern, 0x1888) {
	}

	auto McpSpdWin::showValue(int32_t value) -> void {
		constexpr uint32_t kMaxIasCode{400};
		constexpr uint32_t kMaxMachCode{950};
		constexpr uint32_t kMachDecimalPointMask{ 1U << 12 };
		const auto speed_code = static_cast<uint32_t>(value);
		if (speed_code > kMaxMachCode) {
			InfoVar::setValue(kSpdBlankPattern);
		} else {
			const auto decimal_point = speed_code > kMaxIasCode ? kMachDecimalPointMask : 0U;
			InfoVar::setValue(gf_ui2BCD3(speed_code) | decimal_point);
		}
	}

	auto McpSpdWin::getType() const -> std::string {
		return "BCD3 + b 12 (DP)"s;
	}


	//  MCP ALT window
	//  Code : Qi35
	//  Name : McpWdoAlt
	//  Mode : ECON
	//  Range : 0 .. 500
	//  Add - ons can : Read only
	//  Description :

	//  The value represents hundreds of feet. 
	//  When the value is 0, the hardware display should indicate "00000".
	//  In all other cases, leading zeroes should not be indicated on the display.
	//  The ALT window may be blanked by the MD & T test.

	McpAltWin::McpAltWin(const Qcode q, std::string const& name)
		:
		McpDisplayVar(q, name, 0xA'AAAA, 0x8'8888) {
	}


	auto McpAltWin::showValue(int32_t hundreds_of_feet) -> void {
		constexpr int kHundredsToFeetBcdShift{8};
		const auto display = hundreds_of_feet == 0
			? 0U
			: gf_ui2BCD3b(static_cast<uint32_t>(hundreds_of_feet)) << kHundredsToFeetBcdShift;
		InfoVar::setValue(display);
	}

	auto McpAltWin::getType() const -> std::string {
		return "BCD5"s;
	}


	//  MCP V / S window
	//  Code : Qi34
	//  Name : McpWdoVs
	//  Mode : ECON
	//  Range : -80 .. 60
	//  Add - ons can : Read only
	//  Description :

	// The value represents hundreds of feet. When the value is 0, the hardware display should indicate "0000".
	// In all other cases, leading zeroes should not be indicated on the display.
	// Negative values have a minus sign. Positive SIOC values have no explicit plus sign.
	// The V / S window should be blank when the V / S mode is not engaged.
	// Mode engagement can be checked by reading the variable McpPshVs(Qh69).
	// This is the V / S switch with the in - built light.
	// If the light contact is closed by the AFDS, the V / S window is not blank :

	//  The window is blank if bit 3 of McpPshVs is clear.
	//    The V / S window may also be blanked by the MD & T test.

	McpVsWin::McpVsWin(const Qcode q, std::string const& name)
		:
		McpDisplayVar(q, name, 0xA'AAAA, 0x8'8888) {
	}

	auto McpVsWin::showValue(int32_t hundreds_of_feet_per_minute) -> void {
		constexpr int32_t kZeroVsPattern{0xA'0000};
		constexpr int kHundredsToFeetBcdShift{8};
		if (hundreds_of_feet_per_minute == 0) {
			InfoVar::setValue(kZeroVsPattern);
			return;
		}
		try {
			InfoVar::setValue(gf_i2BCD3bn(hundreds_of_feet_per_minute) << kHundredsToFeetBcdShift);
		} catch (...) {
			// Keep the existing display value if the signed conversion fails.
		}
	}

	auto McpVsWin::getType() const -> std::string {
		return "BCD4bn"s;
	}
}  // namespace nwk
