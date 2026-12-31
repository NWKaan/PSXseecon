//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"
#include "rcp_display.hpp"
#include "BCDfies.hpp"
#include "exceptions.hpp"
#include "support.hpp"

namespace nwk::rcp {
  auto HfAmState::applyMemory(const Qcode code, std::span<const std::string_view> fields) -> Qcode {
    constexpr std::size_t kHfLeftAmField{ 12 };
    constexpr std::size_t kHfRightAmField{ 13 };
    constexpr std::array kFirstOutputCodes{ Qcode::L_ActVHFL, Qcode::C_ActVHFL, Qcode::R_ActVHFL };
    const auto panel = gf_qcodeNumber(code, Qcode::Qs106);
    const auto firstOutput = kFirstOutputCodes.at(panel);
    if (fields.size() <= kHfRightAmField) {
      throw std::out_of_range{ "Missing AM fields in RCP memory" };
    }
    const HfAmModes amModes{ str2int32(fields[kHfLeftAmField]) != 0, str2int32(fields[kHfRightAmField]) != 0 };
    modes_.at(panel).store(amModes, std::memory_order_relaxed);
    return firstOutput;
  }

  auto HfAmState::forIndicator(const Qcode code) const -> HfAmModes {
    const auto panel = gf_qcodeNumber(code, Qcode::Qi92);
    return modes_.at(panel).load(std::memory_order_relaxed);
  }

  auto formatIndicators(const std::int32_t status, const bool powered, const HfAmModes amModes) noexcept -> std::int32_t {
    constexpr std::int32_t kVhfHfOtlLampTestMask{ 0b11'1111 << 14 };  // SIOC bits 14–19
    if (mdtLampTestActive(status)) {
      return status | kVhfHfOtlLampTestMask;
    }
    if (!powered) {
      return status;
    }

    constexpr std::int32_t kAmLampMask{ 1 << 20 };
    constexpr std::int32_t kVhfAndHfLeftContactMask{ kVhfContactMask | kHfLeftContactMask };
    constexpr std::int32_t kHfRightAndOtlContactMask{ kHfRightContactMask | (1 << 6) };
    constexpr int kVhfAndHfLeftShift{ 14 };
    constexpr int kHfRightAndOtlShift{ 13 };
    // Input bit 4 has no lamp output, so bits 5 and 6 shift one place less.
    const auto vhfAndHfLeft = (status & kVhfAndHfLeftContactMask) << kVhfAndHfLeftShift;
    const auto hfRightAndOtl = (status & kHfRightAndOtlContactMask) << kHfRightAndOtlShift;
    const bool am = ((status & kHfLeftContactMask) != 0 && amModes.left) ||
                    ((status & kHfRightContactMask) != 0 && amModes.right);
    return status | vhfAndHfLeft | hfRightAndOtl | (am ? kAmLampMask : 0);
  }

  auto displaySourcesForWindow(const Qcode window) -> const DisplaySources& {
    for (const auto& sources : kDisplaySources) {
      if (window == sources.active || window == sources.standby) {
        return sources;
      }
    }
    throw std::invalid_argument{ "Not an RCP frequency display Qcode" };
  }

  auto decodeFrequency(std::string_view field) -> std::int32_t {
    constexpr std::size_t kVhfDecimalPointPosition{ 3 };
    constexpr std::size_t kHfDecimalPointPosition{ 2 };
    constexpr std::size_t kFractionalDigits{ 3 };
    constexpr std::int32_t kFrequencyScale{ 1'000 };
    if (field.size() < 7) {
      throw InvalidPsxUpdate("incomplete RCP display field");
    }
    auto decimalPoint = kVhfDecimalPointPosition;
    if (field.at(decimalPoint) != '.') {
      decimalPoint = kHfDecimalPointPosition;
      if (field.at(decimalPoint) != '.') {
        if (field.front() >= '0' && field.front() <= '9') {
          throw InvalidPsxUpdate("missing decimal point in RCP frequency");
        }
        return 0;
      }
    }
    const auto wholePart = gt_fromChars<std::uint32_t>(field.substr(0, decimalPoint));
    const auto fractionalPart = gt_fromChars<std::uint32_t>(field.substr(decimalPoint + 1, kFractionalDigits));
    if (!wholePart || !fractionalPart) {
      throw InvalidPsxUpdate("invalid numeric field in RCP frequency");
    }
    return static_cast<std::int32_t>(*wholePart * kFrequencyScale + *fractionalPart);
  }

  auto formatFrequency(const std::uint32_t frequencyKhz, const std::int32_t status, const bool powered) noexcept -> std::uint32_t {
    constexpr std::int32_t kLcdBlankStatusMask{ 1 << 12 };
    constexpr std::int32_t kLcdFailStatusMask{ 1 << 7 };
    constexpr std::int32_t kLcdInopStatusMask{ 1 << 8 };
    constexpr std::int32_t kHfContactMask{ kHfLeftContactMask | kHfRightContactMask };
    constexpr std::uint32_t kVhfDecimalPointMask{ 1U << 24 };
    constexpr std::uint32_t kHfDecimalPointMask{ 1U << 25 };
    constexpr std::uint32_t kBlankPattern{ 0xAA'AAAA };
    constexpr std::uint32_t kMdtTestPattern{ 0x388'8888 };  // "888888"
    constexpr std::uint32_t kFailOrInopPattern{ 0xBB'BBBB };

    if (!powered || (status & kLcdBlankStatusMask) != 0) {
      return kBlankPattern;
    }
    if (mdtLampTestActive(status)) {
      return kMdtTestPattern;
    }
    if ((status & (kLcdFailStatusMask | kLcdInopStatusMask)) != 0) {
      return kFailOrInopPattern;
    }
    if (frequencyKhz != 0 && (status & kVhfContactMask) != 0) {
      return gf_ui2BCD6(frequencyKhz) + kVhfDecimalPointMask;
    }
    if (frequencyKhz != 0 && (status & kHfContactMask) != 0) {
      return gf_ui2BCD6b(frequencyKhz) + kHfDecimalPointMask;
    }
    return kBlankPattern;
  }
}
