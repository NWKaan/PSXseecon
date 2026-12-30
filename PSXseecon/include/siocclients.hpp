#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

namespace nwk {
	class ToSiocClient final : public ToTCPIPClient {
	public:
		ToSiocClient();
		~ToSiocClient() = default;

		ToSiocClient(ToSiocClient const& v) = delete;
		auto operator=(ToSiocClient const& v) -> ToSiocClient& = delete;
		ToSiocClient(ToSiocClient && v) = delete;
		auto operator=(ToSiocClient && v) -> ToSiocClient& = delete;

		auto sendInicio(QcodeSet const& registeredvars) -> void;    // registers registeredvars at the IOCP server
		[[nodiscard]] auto waitForInicioSent(std::stop_token stop, std::chrono::steady_clock::time_point deadline) const
			-> std::optional<std::chrono::steady_clock::time_point>;
		auto exit() -> void override;

	protected:
		auto flushElement(QcodeValueData const& e) -> void override;        // sends Var-Value to SIOC server
		auto endOfFlush() -> void override;

	private:
		auto sendBatch(const std::string& prefix, std::string& payload, SendTracking tracking = SendTracking::None) -> void;
		std::string flushbuf_;
	};

	class FromSiocClient final : public FromTCPIPClient {
	public:
		FromSiocClient();
		explicit FromSiocClient(ToSiocClient& sender); // The sender must outlive this client.
		~FromSiocClient() = default;

		FromSiocClient(FromSiocClient const& v) = delete;
		auto operator=(FromSiocClient const& v) -> FromSiocClient& = delete;
		FromSiocClient(FromSiocClient && v) = delete;
		auto operator=(FromSiocClient && v) -> FromSiocClient& = delete;

		auto decodeMessage(std::string_view line) -> void override;
		auto initInicio(QcodeSet const& registeredvars) -> void;

	protected:
		auto flushElement(QcodeValueData const& e) -> void override;        // sends Var-Value to SIOC server

	private:
		const ToSiocClient* const sender_ = nullptr;
		static const RefToSharedVarPtrFunctionWithQcodePar varptrfie_;
		std::array<SharedVarPtr, static_cast<uint32_t>(Qcode::QCODE_DUMMY_END)> varpool_;
	};
}
