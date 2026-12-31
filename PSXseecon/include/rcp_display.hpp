#pragma once

// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "qcode.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <span>
#include <string_view>

namespace nwk {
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
    struct DisplaySources {
      Qcode status;
      Qcode frequencies;
      Qcode active;
      Qcode standby;
      Qcode voltage;
    };

    // Both the Qi status and Qs frequency codes run consecutively in panel order.
    inline constexpr std::array kDisplaySources{
      DisplaySources{ Qcode::Qi92, Qcode::Qs458, Qcode::RcpLa, Qcode::RcpLs, Qcode::gR7737d },
      DisplaySources{ Qcode::Qi93, Qcode::Qs459, Qcode::RcpCa, Qcode::RcpCs, Qcode::gDivAislePnlT144 },
      DisplaySources{ Qcode::Qi94, Qcode::Qs460, Qcode::RcpRa, Qcode::RcpRs, Qcode::gDivAislePnlT144 }
    };

    [[nodiscard]] constexpr auto displayPanel(const Qcode frequencyCode) noexcept -> std::size_t {
      return gf_qcodeNumber(frequencyCode, kDisplaySources.front().frequencies);
    }

    [[nodiscard]] constexpr auto displayNeedsStatus(const Qcode status,
                                                   const std::array<bool, kDisplaySources.size()>& registeredPanels) noexcept -> bool {
      const auto firstStatus = kDisplaySources.front().status;
      return status >= firstStatus && status <= kDisplaySources.back().status &&
             registeredPanels[gf_qcodeNumber(status, firstStatus)];
    }

    [[nodiscard]] auto displaySourcesForWindow(Qcode window) -> const DisplaySources&;

    auto decodeFrequency(std::string_view field) -> std::int32_t;

    template<typename Write>
    auto decodeDisplayFrequencies(const Qcode frequencyCode, std::string_view payload, Write&& write) -> void {
      // Qs458–Qs460 place the 7-character active field before the standby field.
      constexpr std::size_t kFrequencyFieldWidth{ 7 };
      const auto& sources = kDisplaySources.at(displayPanel(frequencyCode));
      const auto active = decodeFrequency(payload.substr(0, kFrequencyFieldWidth));
      const auto standby = decodeFrequency(payload.substr(kFrequencyFieldWidth, kFrequencyFieldWidth));
      write(sources.active, active);
      write(sources.standby, standby);
    }

    auto formatFrequency(std::uint32_t frequencyKhz, std::int32_t status, bool powered) noexcept -> std::uint32_t;

    template<typename Read>
    auto formatDisplay(const Qcode window, Read&& read) -> std::uint32_t {
      const auto& sources = displaySourcesForWindow(window);
      const auto status = read(sources.status);
      const auto frequencyKhz = static_cast<std::uint32_t>(read(window));
      return formatFrequency(frequencyKhz, status, read(sources.voltage) != 0);
    }
  }
}
