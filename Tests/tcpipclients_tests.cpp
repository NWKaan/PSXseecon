#include "tcp_loopback_fixture.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace nwk {
  namespace {
    using namespace std::chrono;
    using BufferedValue = std::pair<Qcode, int32_t>;

    template<typename Operation>
    void expectTcpLimitError(Operation operation, std::string_view expected) {
      try {
        operation();
        ADD_FAILURE() << "Expected a TCP buffer limit error";
      } catch (const std::runtime_error& error) {
        EXPECT_TRUE(std::string_view(error.what()).starts_with(expected)) << error.what();
      }
    }

    class RecordingQueue final : public Client {
    public:
      RecordingQueue() : Client("Test queue") {}

      std::vector<BufferedValue> values;
      std::optional<Qcode> failOn;
      int completedBatches = 0;

    protected:
      auto flushElement(const QcodeValueData& update) -> void override {
        if (update.qcode == failOn) {
          throw std::runtime_error("test flush failure");
        }
        values.emplace_back(update.qcode, update.numericValue());
      }

      auto endOfFlush() -> void override {
        ++completedBatches;
      }
    };

    TEST(TcpClientQueueTest, BuffersValuesInOrderAndFlushesOnlyNonemptyBatches) {
      RecordingQueue queue;
      queue.flushBuffer();
      EXPECT_EQ(queue.completedBatches, 0);

      queue.writeToBuffer(Qcode::Qi33);
      queue.writeToBuffer({ Qcode::Qi34, -42 });
      queue.writeToBuffer({ Qcode::Qi33, 180 });
      EXPECT_TRUE(queue.hasBufferedUpdates());
      EXPECT_TRUE(queue.hasBufferedUpdate(Qcode::Qi33));
      EXPECT_TRUE(queue.hasBufferedUpdate(Qcode::Qi34));
      EXPECT_FALSE(queue.hasBufferedUpdate(Qcode::Qi35));
      EXPECT_TRUE(queue.values.empty());

      queue.flushBuffer();
      const std::vector<BufferedValue> expected{ { Qcode::Qi33, 0 }, { Qcode::Qi34, -42 }, { Qcode::Qi33, 180 } };
      EXPECT_EQ(queue.values, expected);
      EXPECT_EQ(queue.completedBatches, 1);
      EXPECT_FALSE(queue.hasBufferedUpdates());
    }

    TEST(TcpClientQueueTest, RetriesTheUnflushedBatchBeforeNewlyBufferedValues) {
      RecordingQueue queue;
      queue.writeToBuffer({ Qcode::Qi32, 250 });
      queue.writeToBuffer({ Qcode::Qi33, 180 });
      queue.writeToBuffer({ Qcode::Qi34, -42 });
      queue.failOn = Qcode::Qi33;

      EXPECT_THROW(queue.flushBuffer(), std::runtime_error);
      const std::vector<BufferedValue> prefix{ { Qcode::Qi32, 250 } };
      EXPECT_EQ(queue.values, prefix);
      EXPECT_FALSE(queue.hasBufferedUpdate(Qcode::Qi32));
      EXPECT_TRUE(queue.hasBufferedUpdate(Qcode::Qi33));
      EXPECT_EQ(queue.completedBatches, 0);

      queue.writeToBuffer({ Qcode::Qi35, 100 });
      queue.failOn.reset();
      queue.flushBuffer();
      const std::vector<BufferedValue> firstBatch{ { Qcode::Qi32, 250 }, { Qcode::Qi33, 180 }, { Qcode::Qi34, -42 } };
      EXPECT_EQ(queue.values, firstBatch);
      EXPECT_TRUE(queue.hasBufferedUpdate(Qcode::Qi35));
      EXPECT_EQ(queue.completedBatches, 1);

      queue.flushBuffer();
      const std::vector<BufferedValue> allValues{
        { Qcode::Qi32, 250 }, { Qcode::Qi33, 180 }, { Qcode::Qi34, -42 }, { Qcode::Qi35, 100 },
      };
      EXPECT_EQ(queue.values, allValues);
      EXPECT_FALSE(queue.hasBufferedUpdates());
      EXPECT_EQ(queue.completedBatches, 2);
    }

    TEST(TcpClientQueueTest, CombinesAdjacentRotaryDeltasWithinTheirLimitAndKeepsSwitchOrder) {
      RecordingQueue queue;
      queue.writeToBuffer({ Qcode::Qh78, RotaryDelta{8, 16} });
      queue.writeToBuffer({ Qcode::Qh78, RotaryDelta{7, 16} });
      queue.writeToBuffer({ Qcode::Qh78, RotaryDelta{2, 16} });
      queue.writeToBuffer({ Qcode::Qh6, 1 });
      queue.writeToBuffer({ Qcode::Qh78, RotaryDelta{3, 16} });
      queue.writeToBuffer({ Qcode::Qh6, 0 });
      queue.writeToBuffer({ Qcode::Qh78, RotaryDelta{-2, 16} });
      queue.writeToBuffer({ Qcode::Qh78, RotaryDelta{1, 16} });

      queue.flushBuffer();
      const std::vector<BufferedValue> firstTick{ { Qcode::Qh78, 15 } };
      EXPECT_EQ(queue.values, firstTick);
      queue.flushBuffer();
      const std::vector<BufferedValue> secondTick{
        { Qcode::Qh78, 15 }, { Qcode::Qh78, 2 }, { Qcode::Qh6, 1 },
      };
      EXPECT_EQ(queue.values, secondTick);
      queue.flushBuffer();
      const std::vector<BufferedValue> thirdTick{
        { Qcode::Qh78, 15 }, { Qcode::Qh78, 2 }, { Qcode::Qh6, 1 },
        { Qcode::Qh78, 3 }, { Qcode::Qh6, 0 },
      };
      EXPECT_EQ(queue.values, thirdTick);
      queue.flushBuffer();
      queue.flushBuffer();
      EXPECT_FALSE(queue.hasBufferedUpdates());
      EXPECT_EQ(queue.values.size(), 7U);
      EXPECT_EQ(queue.values.at(5), (BufferedValue{ Qcode::Qh78, -2 }));
      EXPECT_EQ(queue.values.at(6), (BufferedValue{ Qcode::Qh78, 1 }));
    }

    TEST(TcpClientQueueTest, CountsUnflushedUpdatesTowardsTheLimitAndKeepsTheirOrder) {
      RecordingQueue queue;
      std::vector<BufferedValue> expected{ { Qcode::Qh6, 1 } };
      queue.writeToBuffer({ Qcode::Qh6, 1 });
      for (std::size_t i = 1; i < Client::kMaxBufferedUpdates; ++i) {
        const auto value = static_cast<int32_t>(i % 2);
        queue.writeToBuffer({ Qcode::Qh7, value });
        expected.emplace_back(Qcode::Qh7, value);
      }
      queue.failOn = Qcode::Qh7;
      ASSERT_THROW(queue.flushBuffer(), std::runtime_error);
      queue.writeToBuffer({ Qcode::Qh8, 1 });
      EXPECT_THROW(queue.writeToBuffer({ Qcode::Qh9, 1 }), std::runtime_error);
      queue.failOn.reset();

      queue.flushBuffer();
      EXPECT_EQ(queue.values, expected);
      EXPECT_TRUE(queue.hasBufferedUpdates());
      queue.flushBuffer();
      expected.emplace_back(Qcode::Qh8, 1);
      EXPECT_EQ(queue.values, expected);
      EXPECT_FALSE(queue.hasBufferedUpdates());
    }

    TEST(TcpClientQueueTest, RejectsExcessTextAndReleasesCapacityAfterFlush) {
      class TextQueue final : public Client {
      public:
        TextQueue() : Client("Test text queue") {}
        std::size_t writtenBytes = 0;

      private:
        auto flushElement(const QcodeValueData& update) -> void override {
          writtenBytes += update.textValue().size();
        }
      };
      TextQueue queue;
      queue.writeToBuffer({ Qcode::Qs120, std::string(Client::kMaxBufferedTextBytes, 'x') });
      EXPECT_THROW(queue.writeToBuffer({ Qcode::Qs120, "y" }), std::runtime_error);
      queue.flushBuffer();
      EXPECT_EQ(queue.writtenBytes, Client::kMaxBufferedTextBytes);
      queue.writeToBuffer({ Qcode::Qs120, "z" });
      queue.flushBuffer();
      EXPECT_EQ(queue.writtenBytes, Client::kMaxBufferedTextBytes + 1);
    }

    class RecordingReceiver final : public FromTCPIPClient {
    public:
      RecordingReceiver() : FromTCPIPClient("Test receiver") {}

      std::vector<std::string> lines;

      auto decodeMessage(std::string_view line) -> void override {
        lines.emplace_back(line);
      }

    protected:
      auto flushElement(const QcodeValueData&) -> void override {
        throw std::logic_error("Test receiver does not buffer Qcodes");
      }
    };

    class TestTcpSender final : public ToTCPIPClient {
    public:
      TestTcpSender() : ToTCPIPClient("Test TCP sender") {}

      auto sendTracked(const std::string& data) const -> void {
        sendData(data, SendTracking::Completion);
      }

      auto trackedSendCompletedBy(steady_clock::time_point deadline) const -> bool {
        return waitForTrackedSend({}, deadline).has_value();
      }

      auto exit() -> void override {
        stopSending();
      }

    protected:
      auto flushElement(const QcodeValueData&) -> void override {
        throw std::logic_error("Test sender does not buffer Qcodes");
      }
    };

    class TcpIpClientTest : public testing::Test {
    protected:
      void SetUp() override {
        sender_ = std::make_unique<TestTcpSender>();
        ASSERT_NO_FATAL_FAILURE(connection_.connect(*sender_));

        const auto deadline = steady_clock::now() + seconds{ 2 };
        while (steady_clock::now() < deadline) {
          MSG message{};
          if (PeekMessageW(&message, connection_.clientWindow(), MSG_IOCP_WINSOCK, MSG_IOCP_WINSOCK, PM_REMOVE)) {
            ASSERT_EQ(WSAGETSELECTERROR(message.lParam), 0);
            clientSocket_ = static_cast<SOCKET>(message.wParam);
            ASSERT_NE(clientSocket_, INVALID_SOCKET);
            return;
          }
          std::this_thread::sleep_for(milliseconds{ 1 });
        }
        FAIL() << "The TCP client did not report a socket event";
      }

      void sendFromPeerAndReceive(std::string_view bytes) {
        auto remaining = bytes;
        while (!remaining.empty()) {
          const auto count = send(connection_.peerSocket(), remaining.data(), static_cast<int>(remaining.size()), 0);
          ASSERT_GT(count, 0) << WSAGetLastError();
          remaining.remove_prefix(static_cast<std::size_t>(count));
        }

        // Wait for this write before calling receive, then drain it before the next write.
        const auto deadline = steady_clock::now() + seconds{ 2 };
        u_long available = 0;
        while (steady_clock::now() < deadline) {
          ASSERT_EQ(ioctlsocket(clientSocket_, FIONREAD, &available), 0) << WSAGetLastError();
          if (available >= bytes.size()) {
            break;
          }
          std::this_thread::sleep_for(milliseconds{ 1 });
        }
        ASSERT_GE(available, bytes.size());

        while (available != 0 && steady_clock::now() < deadline) {
          sender_->receive(receiver_);
          ASSERT_EQ(ioctlsocket(clientSocket_, FIONREAD, &available), 0) << WSAGetLastError();
        }
        EXPECT_EQ(available, 0U);
      }

      void sendLinePrefix(std::size_t length) {
        const std::string chunk(16'384, 'x');
        while (length != 0) {
          const auto count = (std::min)(length, chunk.size());
          ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive(std::string_view(chunk).substr(0, count)));
          length -= count;
        }
      }

      auto drainOutbound(std::size_t length) -> std::string {
        const auto deadline = steady_clock::now() + seconds{ 10 };
        const auto peer = connection_.peerSocket();
        std::string wire;
        wire.reserve(length);
        std::array<char, 16'384> chunk{};

        while (wire.size() < length && steady_clock::now() < deadline) {
          sender_->retrySendPending();
          fd_set readable{};
          FD_SET(peer, &readable);
          timeval timeout{ 0, 10'000 };
          const auto ready = select(0, &readable, nullptr, nullptr, &timeout);
          if (ready == SOCKET_ERROR) {
            ADD_FAILURE() << "Waiting for outbound TCP data failed: " << WSAGetLastError();
            break;
          }
          if (ready == 0) {
            continue;
          }
          const auto capacity = (std::min)(chunk.size(), length - wire.size());
          const auto count = recv(peer, chunk.data(), static_cast<int>(capacity), 0);
          if (count <= 0) {
            ADD_FAILURE() << "Peer stopped receiving outbound TCP data: " << WSAGetLastError();
            break;
          }
          wire.append(chunk.data(), static_cast<std::size_t>(count));
        }
        return wire;
      }

      test::TcpLoopbackConnection connection_;
      RecordingReceiver receiver_;
      std::unique_ptr<TestTcpSender> sender_;
      SOCKET clientSocket_ = INVALID_SOCKET;
    };

    TEST_F(TcpIpClientTest, ReassemblesACrlfLineAcrossSeparateReads) {
      sender_->receive(receiver_);
      EXPECT_TRUE(receiver_.lines.empty());

      ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive("Arn.Resp:1078="));
      EXPECT_TRUE(receiver_.lines.empty());
      ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive("-1:\r"));
      EXPECT_TRUE(receiver_.lines.empty());
      ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive("\n"));

      const std::vector<std::string> expected{ "Arn.Resp:1078=-1:\r\n" };
      EXPECT_EQ(receiver_.lines, expected);
    }

    TEST_F(TcpIpClientTest, DeliversCompleteLinesAndKeepsTheTrailingFragment) {
      ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive("first\r\nsecond\npart"));
      const std::vector<std::string> complete{ "first\r\n", "second\n" };
      EXPECT_EQ(receiver_.lines, complete);

      ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive("ial\n\n"));
      const std::vector<std::string> expected{ "first\r\n", "second\n", "partial\n", "\n" };
      EXPECT_EQ(receiver_.lines, expected);
    }

    TEST_F(TcpIpClientTest, ReassemblesALineLargerThanTheReceiveBuffer) {
      const std::string first(32'768, 'a');
      const std::string second(32'768, 'b');
      ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive(first));
      ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive(second));
      EXPECT_TRUE(receiver_.lines.empty());

      ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive("tail\r\n"));
      ASSERT_EQ(receiver_.lines.size(), 1U);
      EXPECT_EQ(receiver_.lines.front().size(), first.size() + second.size() + 6);
      EXPECT_TRUE(receiver_.lines.front() == first + second + "tail\r\n");
    }

    TEST_F(TcpIpClientTest, AcceptsALineAtTheLimitFollowedByAnotherLine) {
      constexpr auto limit = ToTCPIPClient::kMaxReceivedLineBytes;
      ASSERT_NO_FATAL_FAILURE(sendLinePrefix(limit - 2));
      ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive("\r"));
      EXPECT_TRUE(receiver_.lines.empty());

      ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive("\nnext\n"));
      ASSERT_EQ(receiver_.lines.size(), 2U);
      EXPECT_TRUE(receiver_.lines.front() == std::string(limit - 2, 'x') + "\r\n");
      EXPECT_EQ(receiver_.lines.back(), "next\n");
    }

    TEST_F(TcpIpClientTest, RejectsAnUnterminatedLineWhenThereIsNoRoomForItsNewline) {
      constexpr auto limit = ToTCPIPClient::kMaxReceivedLineBytes;
      ASSERT_NO_FATAL_FAILURE(sendLinePrefix(limit - 1));
      EXPECT_TRUE(receiver_.lines.empty());

      expectTcpLimitError([&] { sendFromPeerAndReceive("x"); },
        std::format("Test TCP sender TCP receive line exceeds the {} byte limit", limit));
      EXPECT_TRUE(receiver_.lines.empty());
    }

    TEST_F(TcpIpClientTest, RejectsAnOversizedTerminatedLineBeforeDeliveringIt) {
      constexpr auto limit = ToTCPIPClient::kMaxReceivedLineBytes;
      ASSERT_NO_FATAL_FAILURE(sendFromPeerAndReceive("ok\n"));
      ASSERT_NO_FATAL_FAILURE(sendLinePrefix(limit - 1));

      expectTcpLimitError([&] { sendFromPeerAndReceive("\r\n"); },
        std::format("Test TCP sender TCP receive line exceeds the {} byte limit", limit));
      ASSERT_EQ(receiver_.lines.size(), 1U);
      EXPECT_EQ(receiver_.lines.front(), "ok\n");
    }

    TEST_F(TcpIpClientTest, SendsMessagesInOrderAndStopsAcceptingWritesAfterStopSending) {
      sender_->sendData("first\r\n");
      sender_->sendData("second\r\n");
      EXPECT_FALSE(sender_->hasPendingSend());

      sender_->stopSending();
      sender_->sendData("ignored\r\n");
      sender_->retrySendPending();
      EXPECT_FALSE(sender_->hasPendingSend());
      sender_.reset();

      EXPECT_EQ(connection_.readUntilClosed(), "first\r\nsecond\r\n");
    }

    TEST_F(TcpIpClientTest, RejectsABatchThatWouldOverflowTheSendBacklogAndKeepsAcceptedBytes) {
      const int sendBufferSize = 4096;
      ASSERT_EQ(setsockopt(clientSocket_, SOL_SOCKET, SO_SNDBUF,
        reinterpret_cast<const char*>(&sendBufferSize), sizeof(sendBufferSize)), 0) << WSAGetLastError();

      constexpr auto limit = ToTCPIPClient::kMaxPendingSendBytes;
      std::string accepted(limit, 'a');
      sender_->sendTracked(accepted);
      std::string batch(limit, 'b');
      std::string diagnostic;
      // Loopback can accept several batches into the socket before applying backpressure.
      for (int attempt = 0; attempt < 8; ++attempt) {
        batch.front() = static_cast<char>('B' + attempt);
        try {
          sender_->sendTracked(batch);
        } catch (const std::runtime_error& error) {
          diagnostic = error.what();
          break;
        }
        accepted += batch;
      }

      ASSERT_FALSE(diagnostic.empty()) << "Loopback accepted " << accepted.size() << " bytes without exceeding the backlog";
      EXPECT_TRUE(diagnostic.starts_with(
        std::format("Test TCP sender TCP send backlog exceeds the {} byte limit", limit))) << diagnostic;
      EXPECT_TRUE(sender_->hasPendingSend());

      EXPECT_TRUE(drainOutbound(accepted.size()) == accepted);
      EXPECT_FALSE(sender_->hasPendingSend());
      EXPECT_TRUE(sender_->trackedSendCompletedBy(steady_clock::now()));

      sender_->sendData("next\r\n");
      sender_.reset();
      EXPECT_EQ(connection_.readUntilClosed(), "next\r\n");
    }

    TEST_F(TcpIpClientTest, RetriesBufferedBytesInOrderAndTracksSendCompletion) {
      const int sendBufferSize = 4096;
      ASSERT_EQ(setsockopt(clientSocket_, SOL_SOCKET, SO_SNDBUF,
        reinterpret_cast<const char*>(&sendBufferSize), sizeof(sendBufferSize)), 0) << WSAGetLastError();

      std::string initial;
      std::string chunk(1U << 20, 'x');
      for (int sequence = 0; sequence < 16 && !sender_->hasPendingSend(); ++sequence) {
        chunk.front() = static_cast<char>('A' + sequence);
        sender_->sendData(chunk);
        initial += chunk;
      }
      ASSERT_TRUE(sender_->hasPendingSend()) << "Loopback accepted " << initial.size() << " bytes without backpressure";

      const std::string tracked{ "tracked\r\n" };
      const std::string tail{ "tail\r\n" };
      sender_->sendTracked(tracked);
      EXPECT_FALSE(sender_->trackedSendCompletedBy(steady_clock::now()));
      sender_->sendData(tail);

      const auto expected = initial + tracked + tail;
      const auto actual = drainOutbound(expected.size());
      ASSERT_EQ(actual.size(), expected.size());
      const auto mismatch = std::mismatch(actual.begin(), actual.end(), expected.begin());
      EXPECT_EQ(static_cast<std::size_t>(std::distance(actual.begin(), mismatch.first)), expected.size());
      EXPECT_FALSE(sender_->hasPendingSend());
      EXPECT_TRUE(sender_->trackedSendCompletedBy(steady_clock::now()));
      sender_.reset();
      EXPECT_TRUE(connection_.readUntilClosed().empty());
    }
  }
}
