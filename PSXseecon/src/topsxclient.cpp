//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"

namespace nwk {
	using namespace std::literals;

	namespace {
		constexpr auto kMaxBytesToPSX = 4'000U;
		constexpr int32_t kSwitchInfoMask = ~1;
		constexpr int32_t kFireSwActionMask = (1 << 1) | (1 << 2) | (1 << 3) | (1 << 4) | (1 << 6);
		constexpr int32_t kELTMask = (1 << 3) | (1 << 13);
		constexpr int32_t kEvacMask = (1 << 1) | (1 << 2);

		constexpr auto qhInfoMasks = [] {
			std::array<int32_t, gf_qcodeNumber(Qcode::QhSIZE, Qcode::Qh0)> masks{};
			const auto setRange = [&masks](Qcode first, Qcode last, int32_t mask) {
				std::fill_n(masks.begin() + gf_qcodeNumber(first, Qcode::Qh0), gf_qcodeNumber(last, first) + 1, mask);
			};
			setRange(Qcode::Qh63, Qcode::Qh75, kSwitchInfoMask);
			setRange(Qcode::Qh114, Qcode::Qh115, kSwitchInfoMask);
			setRange(Qcode::Qh162, Qcode::Qh168, kSwitchInfoMask);
			setRange(Qcode::Qh188, Qcode::Qh191, kSwitchInfoMask);
			setRange(Qcode::Qh194, Qcode::Qh212, kSwitchInfoMask);
			setRange(Qcode::Qh216, Qcode::Qh219, kSwitchInfoMask);
			setRange(Qcode::Qh225, Qcode::Qh228, kSwitchInfoMask);
			masks[gf_qcodeNumber(Qcode::Qh233, Qcode::Qh0)] = kSwitchInfoMask;
			setRange(Qcode::Qh239, Qcode::Qh262, kSwitchInfoMask);
			masks[gf_qcodeNumber(Qcode::Qh264, Qcode::Qh0)] = kSwitchInfoMask;
			setRange(Qcode::Qh266, Qcode::Qh272, kSwitchInfoMask);
			setRange(Qcode::Qh280, Qcode::Qh283, kSwitchInfoMask);
			masks[gf_qcodeNumber(Qcode::Qh291, Qcode::Qh0)] = kSwitchInfoMask;
			setRange(Qcode::Qh294, Qcode::Qh295, kSwitchInfoMask);
			setRange(Qcode::Qh298, Qcode::Qh299, kSwitchInfoMask);
			setRange(Qcode::Qh309, Qcode::Qh318, kSwitchInfoMask);
			setRange(Qcode::Qh323, Qcode::Qh329, kSwitchInfoMask);
			setRange(Qcode::Qh365, Qcode::Qh382, kSwitchInfoMask);
			setRange(Qcode::Qh392, Qcode::Qh395, kSwitchInfoMask);
			masks[gf_qcodeNumber(Qcode::Qh417, Qcode::Qh0)] = kSwitchInfoMask;
			setRange(Qcode::Qh275, Qcode::Qh279, kFireSwActionMask);
			masks[gf_qcodeNumber(Qcode::Qh224, Qcode::Qh0)] = kELTMask;
			masks[gf_qcodeNumber(Qcode::Qh424, Qcode::Qh0)] = kEvacMask;
			return masks;
		}();

		constexpr bool isWireQi(Qcode q) {
			return q >= Qcode::Qi0 && q < Qcode::QiSIZE;
		}
	}

	ToPSXClient::ToPSXClient() : ToTCPIPClient("ToPSX"s) {
	}

	auto ToPSXClient::sendQh(const uint32_t var, const int32_t value) -> void {
		flushbuf_ += std::format("Qh{}={}\r\n", var, value);
		if (flushbuf_.size() > kMaxBytesToPSX) {
			endOfFlush();
		}
	}

	auto ToPSXClient::sendQi(const uint32_t var, const int32_t value) -> void {
		flushbuf_ += std::format("Qi{}={}\r\n", var, value);
		if (flushbuf_.size() > kMaxBytesToPSX) {
			endOfFlush();
		}
	}

	auto ToPSXClient::sendQs(const uint32_t var) -> void {
		flushbuf_ += std::format("Qs{}={}\r\n", var, g_str.at(var));
		if (flushbuf_.size() > kMaxBytesToPSX) {
			ToPSXClient::endOfFlush();
		}
	}

	auto ToPSXClient::exit() -> void {
		sendData(kexitStr + "\r\n");
	}

	auto ToPSXClient::endOfFlush() -> void {
		if (!flushbuf_.empty()) {
			sendData(flushbuf_);
			if (*g_CfgMONITOR_PSX_OUT) {
				g_log.writeString(kSend + flushbuf_);
			}
			flushbuf_.clear();
		}
	};

	auto ToPSXClient::flushElement(QcodeValueData const& e) -> void {
		const auto q = e.qcode;
		if (q == Qcode::Qh998) {  // Local CDU screen selector
			g_CfgCduLScreen.value_ = (e.value == 0);
			g_CfgCduCScreen.value_ = (e.value == 1);
			g_CfgCduRScreen.value_ = (e.value == 2);
			g_gui.changeCdu();
		} else if (q < Qcode::QsSIZE) {
			const auto num = gf_qcodeNumber(q, Qcode::Qs0);
			sendQs(num);
		} else if (q >= Qcode::Qh0 && q < Qcode::QhSIZE) {
			const auto num = gf_qcodeNumber(q, Qcode::Qh0);
			auto value = e.value;
			if (const auto mask = qhInfoMasks[num]; mask != 0) {
				auto& current = g_dbp.at(gf_qcodeIndex(q));
				value = (current & mask) + e.value;
				current = value;
			}
			sendQh(num, value);
		} else if (isWireQi(q)) {
			sendQi(gf_qcodeNumber(q, Qcode::Qi0), e.value);
		} else if (q >= Qcode::Qexpanded) {
			throw std::runtime_error(std::format("unexpected flushing of {} to PSX?", gf_qcodeIndex(q)));
		}
	}

	auto ToPSXClient::demandForQi(uint32_t num) const -> void {
		sendData(std::format("demand=Qi{}\r\n", num));
	}

	auto ToPSXClient::demandForQs(uint32_t num) const -> void {
		sendData(std::format("demand=Qs{}\r\n", num));
	}
}
