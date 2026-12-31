//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"
#include "siocclients.hpp"
#include "exceptions.hpp"
#include "main.hpp"
#include "readcfg.hpp"
#include "support.hpp"
#include "varpool.hpp"
#include "vars.hpp"

#include <ranges>

namespace nwk {
	using namespace std::literals;

	namespace {
#pragma warning(push)
		constexpr auto kArnkVivo{ "Arn.Vivo:"s };
		constexpr auto kArnInicio{ "Arn.Inicio:"s };
		constexpr auto kArnResp{ "Arn.Resp:"s };
		constexpr auto kArnFin{ "Arn.Fin:"s };
		constexpr size_t kMaxBytesToSIOC = 4'000U;
#pragma warning(pop)

		auto lf_trimSiocField(std::string_view field) noexcept -> std::string_view {
			constexpr std::string_view whitespace{" \t\r\n"};
			const auto first = field.find_first_not_of(whitespace);
			if (first == std::string_view::npos) {
				return {};
			}
			return field.substr(first, field.find_last_not_of(whitespace) - first + 1);
		}

		auto lf_logInvalidSiocUpdate(std::string_view field, std::string_view reason) -> void {
			g_log.line(std::format("Ignoring invalid SIOC update {:?}: {}", field.substr(0, 120), reason));
		}
	} // namespace unnamed

#pragma warning(push)
#pragma warning(disable:26455)
	ToSiocClient::ToSiocClient()
		:
		ToTCPIPClient("ToSIOC"s) {
	}
#pragma warning(pop)

	auto ToSiocClient::flushElement(QcodeValueData const& e) -> void {
		if (e.qcode >= Qcode::QCODE_DUMMY_END) {
			return;
		}
		std::format_to(std::back_inserter(flushbuf_), "{}={}:", gf_qcodeIndex(e.qcode), e.numericValue());
		if (flushbuf_.size() > kMaxBytesToSIOC) {
			endOfFlush();
		}
	}

	auto ToSiocClient::sendInicio(QcodeSet const& registeredvars) -> void {
		std::string inicio;
		for (auto q : registeredvars) {
			if (q >= Qcode::QCODE_DUMMY_END) {
				continue;
			}
			if (inicio.size() > kMaxBytesToSIOC) {
				sendBatch(kArnInicio, inicio);
			}
			std::format_to(std::back_inserter(inicio), "{}:", gf_qcodeIndex(q));
		}
		sendBatch(kArnInicio, inicio, SendTracking::Completion);
	}

	auto ToSiocClient::waitForInicioSent(std::stop_token stop, std::chrono::steady_clock::time_point deadline) const
		-> std::optional<std::chrono::steady_clock::time_point> {
		return waitForTrackedSend(stop, deadline);
	}

	auto ToSiocClient::endOfFlush() -> void {
		sendBatch(kArnResp, flushbuf_);
	}

	auto ToSiocClient::sendBatch(const std::string& prefix, std::string& payload, SendTracking tracking) -> void {
		if (payload.empty()) {
			return;
		}
		sendData(prefix + payload + "\r\n", tracking);
		if (*g_CfgMONITOR_SIOC_OUT) {
			g_log.line(kSendS + prefix + payload);
		}
		payload.clear();
	}

	auto ToSiocClient::exit() -> void {
		sendData(kArnFin + "\r\n");
		if (*g_CfgMONITOR_SIOC_OUT) {
			g_log.line("Fin sent to SIOC"s);
		}
	}





	// FromSiocClient
#pragma warning(push)
#pragma warning(disable:26455)
	FromSiocClient::FromSiocClient()
		:
		FromTCPIPClient("FromSIOC"s) {
	}

	FromSiocClient::FromSiocClient(ToSiocClient& sender)
		:
		FromTCPIPClient("FromSIOC"s), sender_(&sender) {
	}
#pragma warning(pop)

	auto FromSiocClient::initInicio(QcodeSet const& registeredvars, const VarPool& pool) -> void {
		// Get the pointers to the Vars for which we may receive Value changes
		for (auto q : registeredvars) {
			auto* ptr = pool.getVarPtr(q);
			if (!ptr) {  // not necessary but defensive programming
				throw std::runtime_error(std::string(__func__));
			}
			varpool_.at(gf_qcodeIndex(q)) = ptr;
		};
	}

	auto FromSiocClient::flushElement(QcodeValueData const& e) -> void {
		auto* ptr = varpool_.at(gf_qcodeIndex(e.qcode));
		if (!ptr) {  // not necessary but defensive programming
			throw std::runtime_error(std::string(__func__));
		}
		ptr->setValue(e.numericValue());
	}

	auto FromSiocClient::decodeMessage(std::string_view line) -> void {
		if (*g_CfgMONITOR_SIOC_IN) {
			g_log.writeString(std::format("{}{}", kRecvS, line));
		}
		// Each variable=value field has its own boundary, so it can be skipped independently.
		for (const auto part : line | std::views::split(':')) {
			const auto field = lf_trimSiocField(std::string_view{part.begin(), part.end()});
			if (field.empty() || field == "Arn.Resp" || field == "Arn" || field == "Resp") {
				continue;
			}
			if (field == "Arn.Fin" || field == "Fin") {
				throw FinReceivedException();
			}
			if (field == "Arn.Vivo" || field == "Vivo") {
				if (sender_) {
					sender_->sendData(kArnkVivo + "\r\n");
				}
				continue;
			}

			const auto separator = field.find('=');
			if (separator == std::string_view::npos) {
				lf_logInvalidSiocUpdate(field, "expected variable=value");
				continue;
			}
			const auto number = gt_fromChars<uint32_t>(lf_trimSiocField(field.substr(0, separator)));
			if (!number || *number >= varpool_.size()) {
				lf_logInvalidSiocUpdate(field, "invalid variable number");
				continue;
			}
			const auto text = lf_trimSiocField(field.substr(separator + 1));
			if (text.empty()) {
				lf_logInvalidSiocUpdate(field, "missing value");
				continue;
			}
			const auto value = gt_fromChars<int32_t>(text);
			if (!value) {
				lf_logInvalidSiocUpdate(field, "invalid integer value");
				continue;
			}
			if (!varpool_[*number]) {
				lf_logInvalidSiocUpdate(field, "variable is not registered");
				continue;
			}
			writeToBuffer({static_cast<Qcode>(*number), *value});
		}
	}
} // namespace nwk
