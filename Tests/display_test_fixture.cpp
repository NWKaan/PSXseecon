#include "display_test_fixture.hpp"

namespace nwk {
  namespace {
    using test::Output;

    // The test executable supplies the wiring normally owned by WinMain.
    class RecordingSiocClient final : public Client {
    public:
      RecordingSiocClient() : Client("Test SIOC") {}

      auto takeOutput() -> std::vector<Output> {
        flushBuffer();
        return std::exchange(output_, {});
      }

    protected:
      auto flushElement(const QcodeValueData& update) -> void override {
        output_.emplace_back(update.qcode, update.value);
      }

    private:
      std::vector<Output> output_;
    };

    const auto testSioc = std::make_shared<RecordingSiocClient>();
    const VarPool* testVarPool = nullptr;

    auto findTestVar(const Qcode code) -> SharedVarPtr {
      return testVarPool ? testVarPool->getVarPtr(code) : nullptr;
    }
  }

  const RefToSharedVarPtrFunctionWithQcodePar FromPSXClient::varptrfie_{ &findTestVar };
  const RefToSharedVarPtrFunctionWithQcodePar FromSiocClient::varptrfie_{ &findTestVar };
  const RefToSharedVarPtrFunctionWithQcodePar ControlVar::varptrfie_{ &findTestVar };
  const RefToSharedVarPtrFunctionWithQcodePar InfoVar::varptrfie_{ &findTestVar };
  const std::shared_ptr<Client> InfoVar::tosiocptr_{ testSioc };
  const std::shared_ptr<Client> ControlVar::toPSXPtr_{};
  constinit bool ControlVar::syncPhase_{ true };

  auto gf_sendCDUClearDelayed(const Qcode) -> void {
    throw std::logic_error("Unexpected CDU command during a display integration test");
  }

  void test::DisplayReceiveFixture::startReceiver(const QcodeSet& configuredDisplays) {
    gf_initReadCfg();
    g_dbp.fill(0);
    pool_.configurePool(configuredDisplays);
    testVarPool = &pool_;
    pool_.preInitAllVars();
    receiver_.initInicio(pool_.getInicioPsx());
    for (const auto code : configuredDisplays) {
      auto display = pool_.getVarPtr(code);
      ASSERT_NE(display, nullptr);
      displays_.push_back(std::move(display));
    }
  }

  void test::DisplayReceiveFixture::TearDown() {
    testVarPool = nullptr;
    g_dbp = savedValues_;
    testSioc->takeOutput();
  }

  void test::DisplayReceiveFixture::receive(std::initializer_list<std::string_view> messages) {
    for (const auto message : messages) {
      receiver_.decodeMessage(message);
    }
  }

  auto test::DisplayReceiveFixture::flushAndCheckDisplays() -> std::vector<Output> {
    receiver_.flushBuffer();
    for (const auto& display : displays_) {
      display->check();
    }
    return testSioc->takeOutput();
  }

  void test::DisplayReceiveFixture::expectDisplays(std::span<const std::int32_t> expected) const {
    ASSERT_EQ(displays_.size(), expected.size());
    for (std::size_t i = 0; i < displays_.size(); ++i) {
      EXPECT_EQ(displays_[i]->getValue(), expected[i]) << displays_[i]->getName();
    }
  }
}
