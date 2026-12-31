#pragma once

#include "frompsxclient.hpp"
#include "qcode.hpp"
#include "varpool.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace nwk::test {
  using Output = std::pair<Qcode, std::int32_t>;

  class DisplayReceiveFixture : public testing::Test {
  private:
    const decltype(g_dbp) savedValues_{ g_dbp };
    VarPool pool_;
    std::vector<Var*> displays_;

  protected:
    void startReceiver(const QcodeSet& configuredDisplays);
    void TearDown() override;
    void receive(std::initializer_list<std::string_view> messages);
    auto flushAndCheckDisplays() -> std::vector<Output>;
    auto takePsxOutput() -> std::vector<Output>;
    auto takePsxCommands() -> std::vector<QcodeValueData>;
    auto takeSiocOutput() -> std::vector<Output>;
    auto pool() const -> const VarPool&;
    void expectDisplays(std::span<const std::int32_t> expected) const;

    FromPSXClient receiver_;
  };
}
