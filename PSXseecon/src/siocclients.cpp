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

namespace nwk {
	using namespace std::literals;

	namespace {
#pragma warning(push)
		constexpr auto kVivo{ "Vivo"s };
		constexpr auto kArn{ "Arn"s };
		constexpr auto kResp{ "Resp"s };
		constexpr auto kFin{ "Fin"s };
		constexpr auto kArnkVivo{ "Arn.Vivo:"s };
		constexpr auto kArnInicio{ "Arn.Inicio:"s };
		constexpr auto kArnResp{ "Arn.Resp:"s };
		constexpr auto kArnFin{ "Arn.Fin:"s };
		constexpr size_t kMaxBytesToSIOC = 4'000U;
#pragma warning(pop)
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
		try {
			std::optional<Qcode> pendingVar;
			constexpr std::string_view separators{".:= \t\r\n"};
			auto start = line.find_first_not_of(separators);
			while (start != std::string_view::npos) {
				const auto end = line.find_first_of(separators, start);
				const auto token = line.substr(start, end - start);
				start = line.find_first_not_of(separators, end);

				if (token == kFin) {
					throw FinReceivedException();
				}
				if (token == kVivo) {
					if (sender_) {
						sender_->sendData(kArnkVivo + "\r\n");
					}
					continue;
				}
				if (token == kArn || token == kResp) {
					continue;
				}

				if (!pendingVar) {
					const auto number = gt_fromChars<uint32_t>(token);
					if (!number || *number >= varpool_.size()) {
						throw std::invalid_argument(std::format("invalid SIOC variable number {}", token));
					}
					pendingVar = static_cast<Qcode>(*number);
				} else {
					const auto value = str2int32(token);
					const auto index = gf_qcodeIndex(*pendingVar);
					if (!varpool_[index]) {
						throw std::runtime_error(std::format("unregistered SIOC variable {}", index));
					}
					writeToBuffer({*pendingVar, value});
					pendingVar.reset();
				}
			}
			if (pendingVar) {
				throw std::invalid_argument(std::format("missing SIOC value for variable {}", gf_qcodeIndex(*pendingVar)));
			}
		} catch (const FinReceivedException&) {
			throw;  // re-throw,  main will handle this
		} catch (const std::exception& e) {
			throw std::runtime_error(std::format("From SIOC: {}, {}\n", line, e.what()));  // re-throw, main will handle this
		}
	}
} // namespace nwk
