#include "display_test_fixture.hpp"
#include "exceptions.hpp"
#include "siocclients.hpp"
#include "tcp_loopback_fixture.hpp"
#include "vars.hpp"

#include <chrono>
#include <format>
#include <memory>
#include <sstream>
#include <stdexcept>

namespace nwk {
  namespace {
    using test::Output;

    auto takeRotaryUpdates() -> std::vector<Output> {
      std::vector<Output> updates;
      while (const auto delta = gf_getIFRData()) {
        updates.emplace_back(delta->qcode, delta->numericValue());
      }
      return updates;
    }

    class FromSiocClientTest : public test::DisplayReceiveFixture {
    protected:
      void SetUp() override {
        const QcodeSet controls{ Qcode::Qh77, Qcode::Qh78 };
        ASSERT_NO_FATAL_FAILURE(startReceiver(controls));
        fromSioc_.initInicio(controls, pool());
      }

      void TearDown() override {
        takeRotaryUpdates();
        DisplayReceiveFixture::TearDown();
      }

      void expectRejected(std::string_view message, std::string_view reason) {
        try {
          fromSioc_.decodeMessage(message);
          ADD_FAILURE() << "Expected an error for " << message;
        } catch (const std::runtime_error& exception) {
          const std::string_view details{ exception.what() };
          EXPECT_TRUE(details.starts_with("From SIOC: ")) << details;
          EXPECT_NE(details.find(reason), std::string_view::npos) << details;
        }
        EXPECT_FALSE(fromSioc_.hasBufferedUpdates());
      }

      FromSiocClient fromSioc_;
    };

    TEST_F(FromSiocClientTest, BuffersSignedUpdatesAndFlushesThemInWireOrder) {
      fromSioc_.decodeMessage("Arn.Resp:1078=-2:1077=3:1078=1:\r\n");
      fromSioc_.decodeMessage("\t1077=-4:\r\n");

      EXPECT_TRUE(fromSioc_.hasBufferedUpdate(Qcode::Qh77));
      EXPECT_TRUE(fromSioc_.hasBufferedUpdate(Qcode::Qh78));
      EXPECT_TRUE(takeRotaryUpdates().empty());

      fromSioc_.flushBuffer();
      const std::vector<Output> expected{
        { Qcode::Qh78, 2 }, { Qcode::Qh77, -3 }, { Qcode::Qh78, -1 }, { Qcode::Qh77, 4 },
      };
      EXPECT_EQ(takeRotaryUpdates(), expected);
      EXPECT_FALSE(fromSioc_.hasBufferedUpdates());
    }

    TEST_F(FromSiocClientTest, AcceptsInt32BoundaryValues) {
      fromSioc_.decodeMessage("Arn.Resp:1078=-2147483648:1077=2147483647:\r\n");
      fromSioc_.flushBuffer();

      const std::vector<Output> expected{ { Qcode::Qh78, 16 }, { Qcode::Qh77, -16 } };
      EXPECT_EQ(takeRotaryUpdates(), expected);
    }

    TEST_F(FromSiocClientTest, EmptyMessagesAndKeepaliveWithoutASenderLeaveTheQueueEmpty) {
      fromSioc_.decodeMessage("");
      fromSioc_.decodeMessage(" \t\r\n");
      fromSioc_.decodeMessage("Arn.Resp:\r\n");
      fromSioc_.decodeMessage("Arn.Vivo:\r\n");

      EXPECT_FALSE(fromSioc_.hasBufferedUpdates());
    }

    TEST_F(FromSiocClientTest, FinSignalsDisconnectWithItsSpecificException) {
      EXPECT_THROW(fromSioc_.decodeMessage("Arn.Fin:\r\n"), FinReceivedException);
      EXPECT_FALSE(fromSioc_.hasBufferedUpdates());
    }

    TEST_F(FromSiocClientTest, RejectsInvalidAndOutOfRangeVariableNumbers) {
      for (const auto token : { "-1", "invalid", "4294967296" }) {
        SCOPED_TRACE(token);
        expectRejected(std::format("Arn.Resp:{}=1:\r\n", token), "invalid SIOC variable number");
      }
      expectRejected(std::format("Arn.Resp:{}=1:\r\n", gf_qcodeIndex(Qcode::QCODE_DUMMY_END)),
        "invalid SIOC variable number");
    }

    TEST_F(FromSiocClientTest, RejectsInvalidAndOutOfRangeValues) {
      for (const auto token : { "invalid", "1x", "2147483648", "-2147483649" }) {
        SCOPED_TRACE(token);
        expectRejected(std::format("Arn.Resp:1078={}:\r\n", token), "invalid integer input");
      }
    }

    TEST_F(FromSiocClientTest, RejectsUnregisteredVariablesBeforeFlushing) {
      expectRejected("Arn.Resp:1079=1:\r\n", "unregistered SIOC variable 1079");
      EXPECT_THROW(fromSioc_.initInicio({ Qcode::Qh79 }, pool()), std::runtime_error);
    }

    TEST_F(FromSiocClientTest, RejectsAValueMissingAtTheEndOfAMessage) {
      expectRejected("Arn.Resp:1078=:\r\n", "missing SIOC value for variable 1078");
      fromSioc_.decodeMessage("Arn.Resp:1078=-1:\r\n");
      fromSioc_.flushBuffer();

      const std::vector<Output> expected{ { Qcode::Qh78, 1 } };
      EXPECT_EQ(takeRotaryUpdates(), expected);
    }

    class ToSiocClientTest : public test::DisplayReceiveFixture {
    protected:
      void SetUp() override {
        ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qh78 }));
        sender_ = std::make_unique<ToSiocClient>();
        ASSERT_NO_FATAL_FAILURE(connection_.connect(*sender_));
      }

      void TearDown() override {
        sender_.reset();
        takeRotaryUpdates();
        DisplayReceiveFixture::TearDown();
      }

      auto finishWire() -> std::string {
        sender_->exit();
        EXPECT_FALSE(sender_->hasPendingSend());
        sender_.reset();
        return connection_.readUntilClosed();
      }

      void expectSplitBatch(std::string_view prefix, std::string_view expectedPayload) {
        std::istringstream input(finishWire());
        std::string payload;
        std::size_t batches = 0;
        for (std::string line; std::getline(input, line);) {
          if (line == "Arn.Fin:\r") {
            EXPECT_EQ(input.peek(), std::char_traits<char>::eof());
            EXPECT_GT(batches, 1U);
            EXPECT_EQ(payload, expectedPayload);
            return;
          }
          ASSERT_TRUE(line.starts_with(prefix)) << line;
          ASSERT_TRUE(line.ends_with(":\r")) << line;
          payload += std::string_view{ line }.substr(prefix.size(), line.size() - prefix.size() - 1);
          ++batches;
        }
        ADD_FAILURE() << "Missing Arn.Fin";
      }

      std::unique_ptr<ToSiocClient> sender_;

    private:
      test::TcpLoopbackConnection connection_;
    };

    TEST_F(ToSiocClientTest, SendsRegistrationAndTracksCompletion) {
      sender_->sendInicio({ Qcode::Qh78, Qcode::Qh77, Qcode::QCODE_DUMMY_END });
      const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{ 2 };
      EXPECT_TRUE(sender_->waitForInicioSent({}, deadline).has_value());

      EXPECT_EQ(finishWire(), "Arn.Inicio:1077:1078:\r\nArn.Fin:\r\n");
    }

    TEST_F(ToSiocClientTest, SendsResponseValuesAndSkipsOutOfRangeQcodes) {
      sender_->writeToBuffer({ Qcode::Qi33, 341 });
      sender_->writeToBuffer({ Qcode::QCODE_DUMMY_END, 99 });
      sender_->writeToBuffer({ Qcode::Qi34, -42 });
      sender_->flushBuffer();
      sender_->writeToBuffer({ Qcode::Qi33, 342 });
      sender_->flushBuffer();

      EXPECT_EQ(finishWire(), "Arn.Resp:2033=341:2034=-42:\r\nArn.Resp:2033=342:\r\nArn.Fin:\r\n");
    }

    TEST_F(ToSiocClientTest, SkipsEmptyRegistrationAndResponseBatches) {
      sender_->sendInicio({});
      sender_->sendInicio({ Qcode::QCODE_DUMMY_END });
      sender_->flushBuffer();
      sender_->writeToBuffer({ Qcode::QCODE_DUMMY_END, 99 });
      sender_->flushBuffer();

      EXPECT_EQ(finishWire(), "Arn.Fin:\r\n");
    }

    TEST_F(ToSiocClientTest, AnswersVivoAndStillDecodesUpdatesInTheSameMessage) {
      {
        FromSiocClient fromSioc{ *sender_ };
        fromSioc.initInicio({ Qcode::Qh78 }, pool());
        fromSioc.decodeMessage("Arn.Vivo:Arn.Resp:1078=-1:\r\n");
        fromSioc.flushBuffer();
      }

      const std::vector<Output> expected{ { Qcode::Qh78, 1 } };
      EXPECT_EQ(takeRotaryUpdates(), expected);
      EXPECT_EQ(finishWire(), "Arn.Vivo:\r\nArn.Fin:\r\n");
    }

    TEST_F(ToSiocClientTest, SplitsLargeRegistrationsWithoutDroppingVariables) {
      QcodeSet registered;
      for (auto number = gf_qcodeIndex(Qcode::Qs0); number < gf_qcodeIndex(Qcode::QsSIZE); ++number) {
        registered.insert(static_cast<Qcode>(number));
      }
      for (auto number = gf_qcodeIndex(Qcode::Qh0); number < gf_qcodeIndex(Qcode::QhSIZE); ++number) {
        registered.insert(static_cast<Qcode>(number));
      }
      sender_->sendInicio(registered);

      std::string expected;
      for (const auto code : registered) {
        expected += std::to_string(gf_qcodeIndex(code));
        expected += ':';
      }
      expectSplitBatch("Arn.Inicio:", expected);
    }

    TEST_F(ToSiocClientTest, SplitsLargeResponsesWithoutReorderingValues) {
      std::string expected;
      for (int32_t value = 0; value < 600; ++value) {
        sender_->writeToBuffer({ Qcode::Qi33, value });
        expected += "2033=" + std::to_string(value) + ":";
      }
      sender_->flushBuffer();

      expectSplitBatch("Arn.Resp:", expected);
    }
  }
}
