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

	QcodeValueData::QcodeValueData(Qcode q, int32_t value) noexcept
		: qcode{q}, value_{value} {
	}

	QcodeValueData::QcodeValueData(Qcode q, std::string text) noexcept
		: qcode{q}, value_{std::move(text)} {
	}

	auto Client::writeToBuffer(const Qcode q) -> void {
		writeToBuffer({q, 0});
	}

	auto Client::writeToBuffer(QcodeValueData e) -> void {
		const std::lock_guard queueLock(queue_mutex_);
		queue_.push_back(std::move(e));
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
		while (!flush_queue_.empty()) {
			flushElement(flush_queue_.front());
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

	ToTCPIPClient::ToTCPIPClient(std::string const& clientName)
		:
		Client(clientName) {
		WSADATA data{};
		WSAStart_error_num_ = WSAStartup(gkSocketVersion22, &data);
		if (WSAStart_error_num_ == 0) {
			socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
		}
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
		// test what happened in the constructor first:
		if (0 != WSAStart_error_num_) {
			throw std::runtime_error(__func__ + " "s + clientName_ + std::format(" WSA startup error: {}", WSAStart_error_num_));
		}
		if (socket_ == INVALID_SOCKET) {
			throw std::runtime_error(__func__ + " "s + clientName_ + " failed to create the socket"s);
		}
		// ready with testing

		// Connect Client to the IOCP server:
		// Connects to a given address, on a given port, both of which must be in network byte order.

		// The WSAAsyncSelect function requests Windows message-based notification of network events for a socket.
		if (WSAAsyncSelect(socket_, mainwindow, windows_msg, static_cast<long>(FD_READ | FD_WRITE | FD_CONNECT | FD_CLOSE)) == SOCKET_ERROR) {  //lint !e960 NOLINT
																																																																							 // Mark our socket non-blocking, and ask for async messages.
			throw std::runtime_error(__func__ + " "s + clientName_ + " WSAAyncSelect failed"s);
		}
		sockaddr_in sinRemote{};
		sinRemote.sin_family = static_cast<short>(AF_INET);
		sinRemote.sin_addr.s_addr = inet_addr(hostaddress.c_str());
		sinRemote.sin_port = htons(port);
		// The connect function establishes a connection to a specified socket.
		const std::lock_guard lck(send_mutex_);
		if (connect(socket_, reinterpret_cast<sockaddr*>(&sinRemote), static_cast<int>(sizeof(sockaddr_in))) == SOCKET_ERROR) {
			if (const auto error_num = WSAGetLastError(); error_num != WSAEWOULDBLOCK) {
				throw UserErrorException(17, "connect to TCP/IP failure: "s + hostaddress + std::format(", {}, ", port) + gf_errornum2String(error_num));
			}
		}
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

	auto ToTCPIPClient::receive(FromTCPIPClient& decoder) -> void {
		const auto newbytes = recv(socket_, recv_buffer_, static_cast<int>(sizeof(recv_buffer_)), 0);
		if (newbytes == SOCKET_ERROR) {
			const auto error = WSAGetLastError();
			if (error == WSAEWOULDBLOCK) {
				return;
			}
			throw std::runtime_error(clientName_ + " receive: " + gf_errornum2String(error));
		}
		if (newbytes == 0) {
			return;
		}

		pending_receive_.append(recv_buffer_, static_cast<size_t>(newbytes));
		const std::string_view received{pending_receive_};
		size_t consumed = 0;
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
		}
	}

	auto ToTCPIPClient::shouldHandleEvent(int event, int error) const -> bool {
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
		case WSAETIMEDOUT:
			throw UserErrorException(18, "Connection attempt to "s + clientName_ + " timed out"s);
		case WSAECONNREFUSED:
			throw UserErrorException(19, clientName_ + " not detected (connection refused)"s);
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
