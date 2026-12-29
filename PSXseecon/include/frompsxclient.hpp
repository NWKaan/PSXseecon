#pragma once

#include <span>

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "stdafx.hpp"

namespace nwk {
	class FromPSXClient final : public FromTCPIPClient {
	public:
		FromPSXClient();
		~FromPSXClient() = default;
		auto initInicio(QcodeSet const& registeredvars) -> void;
		[[nodiscard]] auto demandCodes() const noexcept -> const QcodeVector&;
		auto decodeMessage(std::string_view line) -> void override;

	protected:
		auto flushElement(QcodeValueData const& e) -> void override;

	private:
		const static RefToSharedVarPtrFunctionWithQcodePar varptrfie_;
		auto decodeOneMessage(std::string_view msg) -> void;

		static auto canBeSkipped(std::string_view s) -> bool;
		[[nodiscard]] auto leadingQiControl(Qcode q) const -> Var*;
		auto decodeQh(Qcode q, std::string_view value) -> void;
		auto decodeQi(Qcode q, int32_t value) -> void;
		auto decodeQs(const Qcode q, std::string s) -> void;
		auto decodeNonQcode(std::string_view line) -> void;
		auto decodeQsn(std::string const& s, const Qcode q, const uint32_t n) -> void;
		auto decodeQsnSv(std::span<const std::string_view> fields, const Qcode q) -> void;
		auto decodeQsEfisAct(std::string const& s, Qcode hPa, Qcode baroMode) -> void;
		auto decodeQs106_108(std::string const& s, LCR panel, Qcode firstOutputCode) -> void;
		auto decodeQs118(std::string const& s) -> void;
		auto decodeQs120(std::string const& s) -> void;
		auto decodeQs121(std::string const& s) -> void;
		auto decodeQs357(std::string const& s) -> void;
		auto decodeQs434(std::string const& s) -> void;
		auto decodeQs436(std::string const& s) -> void;
    auto decodeQs457(std::string const& s) -> void;
    auto decodeQs458_460(std::string const& s, Qcode activeCode, Qcode standbyCode) -> void;
    auto decodeQs480(std::string const& s) -> void;
		static auto decodeRcpDisp(std::string_view field) -> int32_t;
		auto handleVirtualVar(QcodeValueData const& e) -> void;
		bool Qs106_ = false;
		bool Qs107_ = false;
		bool Qs108_ = false;
		bool decodeQs118Enabled_ = false;
		bool Qs121_ = false;
		bool Qs124_ = false;
		bool Qs125_ = false;
		bool Qs126_ = false;
		bool Qs127_ = false;
		bool Qs128_ = false;
		bool Qs129_ = false;
    bool Qs321_ = false;
		std::array<bool, kWeatherZones.size()> weatherZoneRegistered_{};
		bool Qs428_ = false;
		bool Qs429_ = false;
		bool Qs431_ = false;
		bool Qs432_ = false;
		bool Qs434_ = false;
		bool Qs436_ = false;
		bool Qs436Virtual_ = false;
		bool Qs438_ = false;
		bool Qs448_ = false;
		bool Qs449_ = false;
    bool Qs457_ = false;
		std::array<bool, gf_qcodeNumber(Qcode::Qi94, Qcode::Qi92) + 1> rcpDisplayRegistered_{};
		std::array<bool, gf_qcodeNumber(Qcode::Qi104, Qcode::Qi98) + 1> callSourceNeeded_{};
		std::array<bool, gf_qcodeNumber(Qcode::Qi108, Qcode::Qi106) + 1> receiverSelectionNeeded_{};
		bool Qi175Needed_ = false;
		bool mcpDisplayRegistered_ = false;
		bool Tla1Virtual_ = false;
		bool Tla2Virtual_ = false;
		bool Tla3Virtual_ = false;
		bool Tla4Virtual_ = false;
		bool TlaMotor_ = false;
		bool TlaMotorOrQs436Virtual_ = false;
		bool TlaMotorOrQs434OrQs436_ = false;

		bool AileronsVirtual_ = false;
		bool ElevatorVirtual_ = false;
		bool RudderVirtual_ = false;
		bool ToeBrakeLeftVirtual_ = false;
    bool ToeBrakeRightVirtual_ = false;
		bool Qs120T_ = false;
		bool Qs357T_ = false;

		int32_t ATActive_ = 0;
		QcodeVector demandCodes_;
		std::array<SharedVarPtr, static_cast<uint32_t>(Qcode::QCODE_DUMMY_END)> varpool_;
	};

  inline std::array<int32_t, static_cast<uint32_t>(Qcode::QCODE_DUMMY_END)> g_dbp;
  inline std::array<std::string, static_cast<uint32_t>(Qcode::QsSIZE)> g_str;

  inline constinit bool g_TcasMdtActive{ false };
  inline constinit bool g_TcasDisplayBlank{ false };
  inline constinit bool g_TcasDisplayPass{ false };
  inline constinit bool g_TcasTransponderFailReported{ false };
  inline constinit int32_t g_TcasEnteredDigitCount{ 0 };
  inline constinit bool g_EtCpBlank{ true };
  inline constinit bool g_EtFoBlank{ true };
  inline constinit bool g_gearUp{ false };
  // Indexed by LCR panel, separately for the two HF radios.
  inline constinit std::array<bool, 3> g_RcpHfLeftAmActive{};
  inline constinit std::array<bool, 3> g_RcpHfRightAmActive{};

}  // namespace nwk
