#pragma once

#include "TCPIPclients.hpp"
#include "configuration.hpp"
#include "constants.hpp"

#include <winsock2.h>
#include <windows.h>

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <string>

namespace nwk::test {
  class TcpLoopbackConnection {
  public:
    TcpLoopbackConnection() = default;
    TcpLoopbackConnection(const TcpLoopbackConnection&) = delete;
    auto operator=(const TcpLoopbackConnection&) -> TcpLoopbackConnection& = delete;

    ~TcpLoopbackConnection() {
      if (peer_ != INVALID_SOCKET) {
        closesocket(peer_);
      }
      if (listener_ != INVALID_SOCKET) {
        closesocket(listener_);
      }
      if (window_) {
        DestroyWindow(window_);
      }
      if (winsockStarted_) {
        WSACleanup();
      }
    }

    void connect(ToTCPIPClient& client) {
      WSADATA winsock{};
      ASSERT_EQ(WSAStartup(gkSocketVersion22, &winsock), 0);
      winsockStarted_ = true;

      window_ = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
      ASSERT_NE(window_, nullptr);
      listener_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
      ASSERT_NE(listener_, INVALID_SOCKET) << WSAGetLastError();
      const int receiveBufferSize = 32'768;
      ASSERT_EQ(setsockopt(listener_, SOL_SOCKET, SO_RCVBUF,
        reinterpret_cast<const char*>(&receiveBufferSize), sizeof(receiveBufferSize)), 0) << WSAGetLastError();

      sockaddr_in address{};
      address.sin_family = AF_INET;
      address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
      ASSERT_EQ(bind(listener_, reinterpret_cast<const sockaddr*>(&address), sizeof(address)), 0) << WSAGetLastError();
      ASSERT_EQ(listen(listener_, 1), 0) << WSAGetLastError();

      int addressSize = sizeof(address);
      ASSERT_EQ(getsockname(listener_, reinterpret_cast<sockaddr*>(&address), &addressSize), 0) << WSAGetLastError();
      client.connectToServer(window_, "127.0.0.1", ntohs(address.sin_port), MSG_IOCP_WINSOCK);

      fd_set readable{};
      FD_SET(listener_, &readable);
      timeval timeout{ 2, 0 };
      ASSERT_EQ(select(0, &readable, nullptr, nullptr, &timeout), 1) << WSAGetLastError();
      peer_ = accept(listener_, nullptr, nullptr);
      ASSERT_NE(peer_, INVALID_SOCKET) << WSAGetLastError();
      const DWORD timeoutMs = 2000;
      ASSERT_EQ(setsockopt(peer_, SOL_SOCKET, SO_RCVTIMEO,
        reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs)), 0) << WSAGetLastError();
      ASSERT_EQ(setsockopt(peer_, SOL_SOCKET, SO_SNDTIMEO,
        reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs)), 0) << WSAGetLastError();
    }

    auto peerSocket() const noexcept -> SOCKET {
      return peer_;
    }

    auto clientWindow() const noexcept -> HWND {
      return window_;
    }

    auto readUntilClosed() const -> std::string {
      std::string wire;
      std::array<char, 4096> chunk{};
      for (;;) {
        const auto count = recv(peer_, chunk.data(), static_cast<int>(chunk.size()), 0);
        if (count == 0) {
          return wire;
        }
        if (count == SOCKET_ERROR) {
          ADD_FAILURE() << "Reading the loopback socket failed: " << WSAGetLastError();
          return wire;
        }
        wire.append(chunk.data(), static_cast<std::size_t>(count));
      }
    }

  private:
    SOCKET listener_ = INVALID_SOCKET;
    SOCKET peer_ = INVALID_SOCKET;
    HWND window_ = nullptr;
    bool winsockStarted_ = false;
  };
}
