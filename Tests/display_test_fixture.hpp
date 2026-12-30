#pragma once

#include <stdafx.hpp>

#include <gtest/gtest.h>
#include <span>

namespace nwk::test {
  using Output = std::pair<Qcode, std::int32_t>;

  class DisplayReceiveFixture : public testing::Test {
  protected:
    void startReceiver(const QcodeSet& configuredDisplays);
    void TearDown() override;
    void receive(std::initializer_list<std::string_view> messages);
    auto flushAndCheckDisplays() -> std::vector<Output>;
    auto takePsxOutput() -> std::vector<Output>;
    auto takeSiocOutput() -> std::vector<Output>;
    auto pool() const -> const VarPool&;
    void expectDisplays(std::span<const std::int32_t> expected) const;

    FromPSXClient receiver_;

  private:
    const decltype(g_dbp) savedValues_{ g_dbp };
    VarPool pool_;
    std::vector<SharedVarPtr> displays_;
  };
}
