//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"
#include "TCPIPclients.hpp"
#include "constants.hpp"
#include "exceptions.hpp"
#include "main.hpp"
#include "support.hpp"

#include <utility>

#include <gsl/util>

namespace nwk {
	using namespace std::literals;

	QcodeValueData::QcodeValueData(Qcode q, int32_t value, AfterSend afterSend) noexcept
		: qcode{q}, value_{value}, afterSend_{afterSend} {
	}

	QcodeValueData::QcodeValueData(Qcode q, std::string text) noexcept
		: qcode{q}, value_{std::move(text)} {
	}

	QcodeValueData::QcodeValueData(Qcode q, RotaryDelta delta) noexcept
		: qcode{q}, value_{delta} {
	}

	auto QcodeValueData::numericValue() const -> int32_t {
		if (const auto* delta = rotaryDelta()) {
			return delta->value;
		}
		return std::get<int32_t>(value_);
	}

	auto QcodeValueData::textSize() const noexcept -> std::size_t {
		const auto* text = std::get_if<std::string>(&value_);
		return text ? text->size() : 0;
	}

	auto QcodeValueData::mergeRotaryDelta(const QcodeValueData& next) noexcept -> bool {
		auto* current = std::get_if<RotaryDelta>(&value_);
		const auto* incoming = next.rotaryDelta();
		if (!current || !incoming || qcode != next.qcode || current->rcpField != incoming->rcpField ||
		    current->limit != incoming->limit || (current->value < 0) != (incoming->value < 0)) {
			return false;
		}
		const auto total = static_cast<int64_t>(current->value) + incoming->value;
		if (total < -static_cast<int64_t>(current->limit) || total > current->limit) {
			return false;
		}
		current->value = static_cast<int32_t>(total);
		return true;
	}

	auto Client::writeToBuffer(const Qcode q) -> void {
		writeToBuffer({q, 0});
	}

	auto Client::writeToBuffer(QcodeValueData e) -> void {
		const std::lock_guard queueLock(queue_mutex_);
		// Only adjacent steps may merge. All intervening commands keep their place.
		if (!queue_.empty() && queue_.back().mergeRotaryDelta(e)) {
			return;
		}
		if (bufferedUpdates_ == kMaxBufferedUpdates) {
			throw std::runtime_error(std::format("{} update queue reached its {} entry limit", clientName_, kMaxBufferedUpdates));
		}
		const auto textBytes = e.textSize();
		if (textBytes > kMaxBufferedTextBytes - bufferedTextBytes_) {
			throw std::runtime_error(std::format("{} update queue exceeds its {} byte text limit", clientName_, kMaxBufferedTextBytes));
		}
		queue_.push_back(std::move(e));
		++bufferedUpdates_;
		bufferedTextBytes_ += textBytes;
	}

	auto Client::hasBufferedUpdates() -> bool {
		const std::lock_guard flushLock(flush_mutex_);
		const std::lock_guard queueLock(queue_mutex_);
		return !flush_queue_.empty() || !queue_.empty();
	}

	auto Client::hasBufferedUpdate(Qcode q) -> bool {
		const std::lock_guard flushLock(flush_mutex_);
		const std::lock_guard queueLock(queue_mutex_);
		return std::ranges::find(flush_queue_, q, &QcodeValueData::qcode) != flush_queue_.end()
			|| std::ranges::find(queue_, q, &QcodeValueData::qcode) != queue_.end();
	}

	auto Client::flushBuffer() -> void {
		const std::lock_guard flushLock(flush_mutex_);
		if (flush_queue_.empty()) {
			const std::lock_guard queueLock(queue_mutex_);
			flush_queue_.swap(queue_);
		}
		if (flush_queue_.empty()) {
			return;
		}
		// If processing throws, the remaining batch stays ahead of new arrivals.
		// The production loop flushes encoder deltas once per 50 ms tick.
		bool sentQhDelta = false;
		bool sentRcpDelta = false;
		while (!flush_queue_.empty()) {
			const auto& update = flush_queue_.front();
			if (const auto* delta = update.rotaryDelta()) {
				auto& sentDelta = delta->rcpField ? sentRcpDelta : sentQhDelta;
				if (sentDelta) {
					break;
				}
				sentDelta = true;
			}
			flushElement(update);
			const std::lock_guard queueLock(queue_mutex_);
			bufferedTextBytes_ -= update.textSize();
			--bufferedUpdates_;
			flush_queue_.pop_front();
		}
		endOfFlush();
	}

	auto Client::endOfFlush() -> void {
	}

	Client::Client(std::string clientName)
		:
		clientName_{ std::move(clientName) } {
	}






	// ToTCPIPClient

	// using a Non-blocking and Asynchronous Socket
	// windows message MSG_IOCP_WINSOCK will show up in main window if there is activity at the socket.

	namespace {
		auto checkRetryableConnectError(int error, const std::string& clientName) -> void {
			if (error == WSAECONNREFUSED) {
				throw RetryableConnectException(19, clientName + " not detected (connection refused)");
			}
			if (error == WSAETIMEDOUT) {
				throw RetryableConnectException(18, "Connection attempt to " + clientName + " timed out");
			}
		}
	}

	ToTCPIPClient::ToTCPIPClient(std::string const& clientName)
		:
		Client(clientName) {
		WSADATA data{};
		WSAStart_error_num_ = WSAStartup(gkSocketVersion22, &data);
	}

	ToTCPIPClient::~ToTCPIPClient() {
		if (socket_ != INVALID_SOCKET) {
			closesocket(socket_);
		}
		if (WSAStart_error_num_ == 0) {
			WSACleanup();
		}
	}


	auto ToTCPIPClient::connectToServer(HWND mainwindow, std::string const& hostaddress, const uint16_t port, const unsigned int windows_msg) -> void {
		if (0 != WSAStart_error_num_) {
			throw std::runtime_error(__func__ + " "s + clientName_ + std::format(" WSA startup error: {}", WSAStart_error_num_));
		}
		const std::lock_guard lock(send_mutex_);
		if (socket_ != INVALID_SOCKET) {
			throw std::logic_error(clientName_ + " connection already started");
		}
		auto attempt = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (attempt == INVALID_SOCKET) {
			throw std::runtime_error(clientName_ + " failed to create the socket: " + gf_errornum2String(WSAGetLastError()));
		}
		const auto closeAttempt = gsl::finally([&] {
			if (attempt != INVALID_SOCKET) {
				closesocket(attempt);
			}
		});
		if (WSAAsyncSelect(attempt, mainwindow, windows_msg, FD_READ | FD_WRITE | FD_CONNECT | FD_CLOSE) == SOCKET_ERROR) {
			throw std::runtime_error(clientName_ + " WSAAsyncSelect failed: " + gf_errornum2String(WSAGetLastError()));
		}
		sockaddr_in sinRemote{};
		sinRemote.sin_family = static_cast<short>(AF_INET);
		sinRemote.sin_addr.s_addr = inet_addr(hostaddress.c_str());
		sinRemote.sin_port = htons(port);
		if (connect(attempt, reinterpret_cast<sockaddr*>(&sinRemote), static_cast<int>(sizeof(sockaddr_in))) == SOCKET_ERROR) {
			if (const auto error_num = WSAGetLastError(); error_num != WSAEWOULDBLOCK) {
				checkRetryableConnectError(error_num, clientName_);
				throw UserErrorException(17, "connect to TCP/IP failure: "s + hostaddress + std::format(", {}, ", port) + gf_errornum2String(error_num));
			}
		}
		socket_ = std::exchange(attempt, INVALID_SOCKET);
		sending_ = true;
	}

	auto ToTCPIPClient::sendData(std::string const& str) const -> void {
		sendData(str, SendTracking::None);
	}

	auto ToTCPIPClient::sendData(std::string const& str, SendTracking tracking) const -> void {
		std::unique_lock lock(send_mutex_);
		if (!sending_) {
			return;
		}
		if (str.size() > kMaxPendingSendBytes - pending_send_.size()) {
			// The peer may have started reading before we receive its next FD_WRITE.
			if (str.size() <= kMaxPendingSendBytes) {
				static_cast<void>(flushPendingSendLocked());
			}
			if (str.size() > kMaxPendingSendBytes - pending_send_.size()) {
				throw std::runtime_error(std::format(
					"{} TCP send backlog exceeds the {} byte limit ({} queued, {} requested)",
					clientName_, kMaxPendingSendBytes, pending_send_.size(), str.size()));
			}
		}
		pending_send_ += str;
		if (tracking == SendTracking::Completion) {
			tracked_send_bytes_ = pending_send_.size();
			tracked_send_time_.reset();
		}
		if (flushPendingSendLocked()) {
			lock.unlock();
			g_log.line("Trace: " + clientName_ + " sendData, Operation would block"s);
		}
	}

	auto ToTCPIPClient::retrySendPending() const -> void {
		std::unique_lock lock(send_mutex_);
		if (sending_ && flushPendingSendLocked()) {
			lock.unlock();
			g_log.line("Trace: " + clientName_ + " sendData, Operation would block"s);
		}
	}

	auto ToTCPIPClient::hasPendingSend() const -> bool {
		const std::lock_guard lck(send_mutex_);
		return sending_ && !pending_send_.empty();
	}

	auto ToTCPIPClient::waitForTrackedSend(std::stop_token stop, std::chrono::steady_clock::time_point deadline) const
		-> std::optional<std::chrono::steady_clock::time_point> {
		std::unique_lock lock(send_mutex_);
		send_progress_.wait_until(lock, stop, deadline, [this] { return tracked_send_time_.has_value(); });
		return tracked_send_time_;
	}

	auto ToTCPIPClient::flushPendingSendLocked() const -> bool {
		size_t consumed = 0;
		const auto discardConsumed = gsl::finally([&] { pending_send_.erase(0, consumed); });
		while (consumed < pending_send_.size()) {
			const auto length = static_cast<int>(std::min<size_t>(pending_send_.size() - consumed, INT_MAX));
			const auto num_sent = send(socket_, pending_send_.data() + consumed, length, 0);
			if (num_sent == SOCKET_ERROR) {
				const auto error = WSAGetLastError();
				if (error == WSAEWOULDBLOCK) {
					return true;
				}
				throw std::runtime_error(clientName_ + " sendData " + gf_errornum2String(error));
			}
			if (num_sent == 0) {
				break;
			}
			const auto sent = static_cast<size_t>(num_sent);
			consumed += sent;
			// Count through the recorded batch, even when later messages are still pending.
			if (tracked_send_bytes_ != 0) {
				tracked_send_bytes_ -= (std::min)(tracked_send_bytes_, sent);
				if (tracked_send_bytes_ == 0) {
					tracked_send_time_ = std::chrono::steady_clock::now();
					send_progress_.notify_all();
				}
			}
		}
		return false;
	}

	auto ToTCPIPClient::stopSending() noexcept -> void {
		const std::lock_guard lck(send_mutex_);
		sending_ = false;
	}

	auto ToTCPIPClient::closeConnection() noexcept -> void {
		const std::lock_guard lock(send_mutex_);
		sending_ = false;
		if (socket_ != INVALID_SOCKET) {
			closesocket(std::exchange(socket_, INVALID_SOCKET));
		}
		pending_receive_.clear();
		pending_send_.clear();
		tracked_send_bytes_ = 0;
		tracked_send_time_.reset();
	}

	auto ToTCPIPClient::receive(FromTCPIPClient& decoder) -> bool {
		const auto newbytes = recv(socket_, recv_buffer_, static_cast<int>(sizeof(recv_buffer_)), 0);
		if (newbytes == SOCKET_ERROR) {
			const auto error = WSAGetLastError();
			if (error == WSAEWOULDBLOCK) {
				return false;
			}
			throw std::runtime_error(clientName_ + " receive: " + gf_errornum2String(error));
		}
		if (newbytes == 0) {
			return false;
		}

		pending_receive_.append(recv_buffer_, static_cast<size_t>(newbytes));
		const std::string_view received{pending_receive_};
		size_t consumed = 0;
		bool receivedLine = false;
		const auto discardConsumed = gsl::finally([&] { pending_receive_.erase(0, consumed); });
		for (;;) {
			const auto end = received.find('\n', consumed);
			const bool complete = end != std::string_view::npos;
			const auto length = (complete ? end + 1 : received.size()) - consumed;
			if (length > kMaxReceivedLineBytes || (!complete && length == kMaxReceivedLineBytes)) {
				consumed = received.size();
				throw std::runtime_error(std::format(
					"{} TCP receive line exceeds the {} byte limit (including the newline)",
					clientName_, kMaxReceivedLineBytes));
			}
			if (!complete) {
				break;
			}
			const auto message = received.substr(consumed, length);
			consumed += length;  // A decoder exception also consumes the delivered line.
			decoder.decodeMessage(message);
			receivedLine |= message != "\n" && message != "\r\n";
		}
		return receivedLine;
	}

	auto ToTCPIPClient::shouldHandleEvent(SOCKET source, int event, int error) const -> bool {
		// Winsock notifications can still be queued after closing their socket.
		if (socket_ == INVALID_SOCKET || source != socket_) {
			return false;
		}
		if (event == FD_CONNECT) {
			checkRetryableConnectError(error, clientName_);
		}
		switch (error) {
		case 0:
			return true;
		case WSAECONNRESET:
		case WSAECONNABORTED:
			if (event == FD_CLOSE) {
				g_log.line(clientName_ + " FD_CLOSE: " + gf_errornum2String(error));
				return true;
			}
			return false;
		case WSAEADDRNOTAVAIL:
			throw UserIPAddressErrorException("Can't assign requested address");
		case WSAEADDRINUSE:
			throw UserIPAddressErrorException("Address already in use");
		case WSAEAFNOSUPPORT:
			throw UserIPAddressErrorException("Address family not supported");
		default:
			throw std::runtime_error(clientName_ + " connection failure - "s + gf_errornum2String(error));
		}
	}



	// FromTCPIPClient

	FromTCPIPClient::FromTCPIPClient(std::string const& clientName)
		:
		Client(clientName) {
	}
} // namespace nwk
