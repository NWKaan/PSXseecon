#include "display_test_fixture.hpp"
#include "readcfg.hpp"
#include "vars.hpp"

#include <stdexcept>

namespace nwk {
  namespace {
    using test::Output;

    // The test executable supplies the wiring normally owned by WinMain.
    class RecordingClient final : public Client {
    public:
      explicit RecordingClient(std::string name) : Client(std::move(name)) {}

      auto takeCommands() -> std::vector<QcodeValueData> {
        flushBuffer();
        return std::exchange(output_, {});
      }

      auto takeNumericOutput() -> std::vector<Output> {
        const auto commands = takeCommands();
        std::vector<Output> values;
        values.reserve(commands.size());
        for (const auto& command : commands) {
          values.emplace_back(command.qcode, command.numericValue());
        }
        return values;
      }

    protected:
      auto flushElement(const QcodeValueData& update) -> void override {
        output_.push_back(update);
      }

    private:
      std::vector<QcodeValueData> output_;
    };

    RecordingClient testSioc{ "Test SIOC" };
    RecordingClient testPsx{ "Test PSX" };
  }

  Client& InfoVar::toSIOC_{ testSioc };
  Client& ControlVar::toPSX_{ testPsx };
  constinit bool ControlVar::syncPhase_{ true };

  auto gf_sendCDUClearDelayed(const Qcode) -> void {
    throw std::logic_error("Unexpected CDU command during a display integration test");
  }

  void test::DisplayReceiveFixture::startReceiver(const QcodeSet& configuredDisplays) {
    gf_initReadCfg();
    g_dbp.fill(0);
    pool_.configurePool(configuredDisplays);
    pool_.preInitAllVars();
    receiver_.initInicio(pool_.getInicioPsx(), pool_);
    for (const auto code : configuredDisplays) {
      auto* display = pool_.getVarPtr(code);
      ASSERT_NE(display, nullptr);
      displays_.push_back(display);
    }
  }

  void test::DisplayReceiveFixture::TearDown() {
    g_dbp = savedValues_;
    EXPECT_TRUE(takePsxCommands().empty());
    takeSiocOutput();
  }

  void test::DisplayReceiveFixture::receive(std::initializer_list<std::string_view> messages) {
    for (const auto message : messages) {
      receiver_.decodeMessage(message);
    }
    receiver_.decodeBufferedMessages();
  }

  auto test::DisplayReceiveFixture::flushAndCheckDisplays() -> std::vector<Output> {
    receiver_.flushBuffer();
    for (const auto& display : displays_) {
      display->check();
    }
    return takeSiocOutput();
  }

  auto test::DisplayReceiveFixture::takePsxOutput() -> std::vector<Output> {
    return testPsx.takeNumericOutput();
  }

  auto test::DisplayReceiveFixture::takePsxCommands() -> std::vector<QcodeValueData> {
    return testPsx.takeCommands();
  }

  auto test::DisplayReceiveFixture::takeSiocOutput() -> std::vector<Output> {
    return testSioc.takeNumericOutput();
  }

  auto test::DisplayReceiveFixture::pool() const -> const VarPool& {
    return pool_;
  }

  void test::DisplayReceiveFixture::expectDisplays(std::span<const std::int32_t> expected) const {
    ASSERT_EQ(displays_.size(), expected.size());
    for (std::size_t i = 0; i < displays_.size(); ++i) {
      EXPECT_EQ(displays_[i]->getValue(), expected[i]) << displays_[i]->getName();
    }
  }
}
