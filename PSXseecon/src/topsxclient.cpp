//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"
#include "topsxclient.hpp"
#include "frompsxclient.hpp"
#include "main.hpp"
#include "readcfg.hpp"
#include "vars.hpp"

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

	auto gf_qhInfoMask(Qcode q) noexcept -> int32_t {
		return qhInfoMasks[gf_qcodeNumber(q, Qcode::Qh0)];
	}

	ToPSXClient::ToPSXClient() : ToTCPIPClient("ToPSX"s) {
	}

	auto ToPSXClient::sendClientName(std::string_view id, std::string_view description) const -> void {
		if (id.empty() && description.empty()) {
			return;
		}
		const auto message = description.empty() ? std::format("clientName={}\r\n", id)
			: std::format("clientName={}:{}\r\n", id, description);
		sendData(message);
		if (*g_CfgMONITOR_PSX_OUT) {
			g_log.writeString(kSend + message);
		}
	}

	template<typename T>
	auto ToPSXClient::appendQMessage(char type, uint32_t num, const T& value) -> void {
		std::format_to(std::back_inserter(flushbuf_), "Q{}{}={}\r\n", type, num, value);
		if (flushbuf_.size() > kMaxBytesToPSX) {
			endOfFlush();
		}
	}

	auto ToPSXClient::exit() -> void {
		sendData(kexitStr + "\r\n");
	}

	auto ToPSXClient::sendCduClearReleases() -> void {
		for (const auto q : pendingCduClearReleases_) {
			appendQMessage('h', gf_qcodeNumber(q, Qcode::Qh0), -1);
		}
		pendingCduClearReleases_.clear();
		endOfFlush();
	}

	auto ToPSXClient::endOfFlush() -> void {
		if (!flushbuf_.empty()) {
			sendData(flushbuf_);
			if (*g_CfgMONITOR_PSX_OUT) {
				g_log.writeString(kSend + flushbuf_);
			}
			flushbuf_.clear();
		}
	}

	auto ToPSXClient::flushElement(QcodeValueData const& e) -> void {
		const auto q = e.qcode;
		if (q == Qcode::Qh998) {  // Local CDU screen selector
			const auto panel = e.numericValue();
			g_CfgCduLScreen.value_ = (panel == 0);
			g_CfgCduCScreen.value_ = (panel == 1);
			g_CfgCduRScreen.value_ = (panel == 2);
			g_gui.changeCdu();
		} else if (q < Qcode::QsSIZE) {
			const auto num = gf_qcodeNumber(q, Qcode::Qs0);
			if (const auto* delta = e.rotaryDelta(); delta && delta->rcpField) {
				const auto field = *delta->rcpField;
				appendQMessage('s', num, std::format("{};{};{}",
					field == 0 ? delta->value : 0, field == 1 ? delta->value : 0, field == 2 ? delta->value : 0));
			} else {
				appendQMessage('s', num, e.textValue());
			}
		} else if (q >= Qcode::Qh0 && q < Qcode::QhSIZE) {
			const auto num = gf_qcodeNumber(q, Qcode::Qh0);
			auto value = e.numericValue();
			if (const auto mask = gf_qhInfoMask(q); mask != 0) {
				auto& current = g_dbp.at(gf_qcodeIndex(q));
				value = (current & mask) + value;
				current = value;
			}
			appendQMessage('h', num, value);
			// Start the delay when the key press is sent, even if encoders deferred it.
			if (e.releasesCduClear()) {
				pendingCduClearReleases_.push_back(q);
			}
		} else if (isWireQi(q)) {
			appendQMessage('i', gf_qcodeNumber(q, Qcode::Qi0), e.numericValue());
		} else if (q >= Qcode::Qexpanded) {
			throw std::runtime_error(std::format("unexpected flushing of {} to PSX?", gf_qcodeIndex(q)));
		}
	}

	auto ToPSXClient::demandFor(Qcode q) const -> void {
		if (q >= Qcode::QsSIZE && !isWireQi(q)) {
			throw std::invalid_argument(std::format("invalid demand Qcode {}", gf_qcodeIndex(q)));
		}
		sendData(std::format("demand={}\r\n", gf_var2Qcode(q)));
	}
}
