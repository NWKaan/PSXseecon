#pragma once

// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include <array>
#include <atomic>
#include <cstdint>
#include <span>
#include <string_view>

namespace nwk {
  enum class Qcode : std::uint32_t;

  constexpr auto mdtLampTestActive(std::int32_t status) noexcept -> bool {
    constexpr std::uint32_t kMdtLampTestMask{ 1U << 13 };
    return (status & kMdtLampTestMask) != 0;
  }

  namespace rcp {
    inline constexpr std::int32_t kVhfContactMask{ 0b111 };
    inline constexpr std::int32_t kHfLeftContactMask{ 1 << 3 };
    inline constexpr std::int32_t kHfRightContactMask{ 1 << 5 };

    struct HfAmModes {
      bool left{};
      bool right{};
    };

    class HfAmState {
    public:
      auto applyMemory(Qcode code, std::span<const std::string_view> fields) -> Qcode;
      [[nodiscard]] auto forIndicator(Qcode code) const -> HfAmModes;

    private:
      std::array<std::atomic<HfAmModes>, 3> modes_{};
    };

    auto formatIndicators(std::int32_t status, bool powered, HfAmModes amModes) noexcept -> std::int32_t;
    auto decodeFrequency(std::string_view field) -> std::int32_t;
    auto formatFrequency(std::uint32_t frequencyKhz, std::int32_t status, bool powered) noexcept -> std::uint32_t;
  }
}
