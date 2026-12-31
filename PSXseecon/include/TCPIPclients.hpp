#pragma once

#include "targetver.hpp"
#include "qcode.hpp"

#include <winsock2.h>
#include <windows.h>

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <variant>

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

namespace nwk {

  struct RotaryDelta final {
    int32_t value;
    int32_t limit;
    std::optional<uint32_t> rcpField{};
  };

  struct QcodeValueData final {
    enum class AfterSend { None, ReleaseCduClear };

    Qcode qcode;
    QcodeValueData(Qcode q, int32_t value, AfterSend afterSend = AfterSend::None) noexcept;
    QcodeValueData(Qcode q, std::string text) noexcept;
    QcodeValueData(Qcode q, RotaryDelta delta) noexcept;

    [[nodiscard]] auto numericValue() const -> int32_t;
    [[nodiscard]] auto textValue() const -> const std::string& { return std::get<std::string>(value_); }
    [[nodiscard]] auto rotaryDelta() const noexcept -> const RotaryDelta* { return std::get_if<RotaryDelta>(&value_); }
    [[nodiscard]] auto releasesCduClear() const noexcept -> bool { return afterSend_ == AfterSend::ReleaseCduClear; }

  private:
    friend class Client;
    [[nodiscard]] auto textSize() const noexcept -> std::size_t;
    [[nodiscard]] auto mergeRotaryDelta(const QcodeValueData& next) noexcept -> bool;
    std::variant<int32_t, std::string, RotaryDelta> value_;
    AfterSend afterSend_{ AfterSend::None };
  };

  //
  // Client 
  // provides thread safe buffering of QcodeValues for all its subclasses
  //
  class Client {
  public:
    static constexpr std::size_t kMaxBufferedUpdates = 8'192;
    static constexpr std::size_t kMaxBufferedTextBytes = 4 * 1024 * 1024;

    virtual ~Client() = default;

    Client(Client const& v) = delete;
    auto operator=(Client const& v) -> Client& = delete;
    Client(Client && v) = delete;
    auto operator=(Client && v) -> Client& = delete;

    auto writeToBuffer(const Qcode q) -> void;
    auto writeToBuffer(QcodeValueData e) -> void;
    [[nodiscard]] auto hasBufferedUpdates() -> bool;
    [[nodiscard]] auto hasBufferedUpdate(Qcode q) -> bool;
    auto flushBuffer() -> void;  // Process in FIFO order with at most one Qh and one RCP encoder delta.

  protected:
    explicit Client(std::string clientName);  // Client cannot be instantiated, only subclasses...
    virtual auto flushElement(QcodeValueData const& e) -> void = 0;
    virtual auto endOfFlush() -> void;
    const std::string clientName_;
    const std::string kexitStr = "exit";
    const std::string kSendS = "            > ";
    const std::string kRecvS = "               < ";
    const std::string kSend = "> ";
    const std::string kRecv = "   < ";

  private:
    std::deque<QcodeValueData> queue_;
    std::mutex queue_mutex_;
    // Both queues count towards the limits, including work in progress in flush_queue_.
    std::size_t bufferedUpdates_{ 0 };
    std::size_t bufferedTextBytes_{ 0 };
    std::deque<QcodeValueData> flush_queue_;
    std::mutex flush_mutex_;
  };




  class FromTCPIPClient;

  //
  // ToTCPIPClient 
  // provides functionality for connecting to an IOCP server in SIOC and to send data to 
  // the IOCP server. It also 'manages/initiates' the receive of data via the IOCP protocol, 
  // but this is finally handled by the FromTCPIPClient.
  //
  //    Note: this separation of concern is to let ToTCPIPClient buffer the data to be send, while the data received is
  //    buffered by the FromTCPIPClient (both clients inherit this buffering capability from the Client class). 
  //
  // ToTCPIPClient uses windows socket communication (WINSOCK2), for more info http://tangentsoft.net/wskfaq/
  // The connection is non blocking with asynchronous messages.
  //
  //   Events (messages) by the network, such as FD_CONNECT ('SIOC connected'), FD_WRITE ('socket ready for write'), 
  //   FD_READ ('data received at socket') and FD_CLOSE ('socket closed by server'), will be received in the 
  //   main window of the application (using ToTCPIPClient); see my IOCPClient for an example how that can be done.
  //
  class ToTCPIPClient : public Client {
  public:
    static constexpr std::size_t kMaxReceivedLineBytes = 256 * 1024; // Includes LF and any CR.
    static constexpr std::size_t kMaxPendingSendBytes = 4 * 1024 * 1024;

    ~ToTCPIPClient();

    ToTCPIPClient(ToTCPIPClient const& v) = delete;
    auto operator=(ToTCPIPClient const& v) -> ToTCPIPClient& = delete;
    ToTCPIPClient(ToTCPIPClient && v) = delete;
    auto operator=(ToTCPIPClient && v) -> ToTCPIPClient& = delete;


    auto connectToServer(const HWND mainwindow,            // HANDLE to main window of the application using ToTCPIPClient.
                         std::string const& hostaddress,   // IOCP_HOSTADDRESS (IP address of PC running SIOC)
                         const uint16_t port,               // IOCP_Port number
                         const unsigned int windows_msg) -> void; // WINSOCK windows message code
    auto sendData(std::string const& str) const -> void;
    auto retrySendPending() const -> void;
    [[nodiscard]] auto hasPendingSend() const -> bool;
    auto receive(FromTCPIPClient& decoder) -> void; // Call when data is available on the socket.
    auto stopSending() noexcept -> void;
    auto closeConnection() noexcept -> void;
    virtual auto exit() -> void = 0;
    [[nodiscard]] auto shouldHandleEvent(SOCKET source, int event, int error) const -> bool;

  protected:
    explicit ToTCPIPClient(std::string const& clientName);
    enum class SendTracking { None, Completion };
    auto sendData(std::string const& str, SendTracking tracking) const -> void;
    [[nodiscard]] auto waitForTrackedSend(std::stop_token stop, std::chrono::steady_clock::time_point deadline) const
      -> std::optional<std::chrono::steady_clock::time_point>;
    using RecvBuffer = char[65'536];
    RecvBuffer recv_buffer_;

  private:
    [[nodiscard]] auto flushPendingSendLocked() const -> bool;  // Returns true on WSAEWOULDBLOCK.
    mutable std::mutex send_mutex_;
    mutable std::string pending_send_;
    mutable std::condition_variable_any send_progress_;
    mutable size_t tracked_send_bytes_{ 0 };
    mutable std::optional<std::chrono::steady_clock::time_point> tracked_send_time_;
    std::string pending_receive_;
    bool sending_{ false };
    int32_t WSAStart_error_num_{ 0 };
    SOCKET socket_{ INVALID_SOCKET };
  };


  

  //
  // FromTCPIPClient 
  // provides functionality for decoding the data received by the ToTCPIPClient from the IOCP server.
  //

  class FromTCPIPClient : public Client {
  public:
    ~FromTCPIPClient() = default;

    FromTCPIPClient(FromTCPIPClient const& v) = delete;
    auto operator=(FromTCPIPClient const& v) -> FromTCPIPClient& = delete;
    FromTCPIPClient(FromTCPIPClient && v) = delete;
    auto operator=(FromTCPIPClient && v) -> FromTCPIPClient& = delete;

    // The line is valid only for the duration of this call.
    virtual auto decodeMessage(std::string_view line) -> void = 0;

  protected:
    explicit FromTCPIPClient(std::string const& clientName);
  };

} // namespace nwk
