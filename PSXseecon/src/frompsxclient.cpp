//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
//
#include "stdafx.hpp"

namespace nwk {
  using namespace std::literals;
 
namespace {
  constexpr std::array cduScreens{&g_CfgCduLScreen, &g_CfgCduCScreen, &g_CfgCduRScreen};
  constinit auto l_dominanceInterrupted{false};

  struct RcpDisplaySources {
    Qcode status;
    Qcode frequencies;
    Qcode active;
    Qcode standby;
  };

  // Both the Qi status and Qs frequency codes run consecutively in panel order.
  constexpr std::array kRcpDisplaySources{
    RcpDisplaySources{Qcode::Qi92, Qcode::Qs458, Qcode::RcpLa, Qcode::RcpLs},
    RcpDisplaySources{Qcode::Qi93, Qcode::Qs459, Qcode::RcpCa, Qcode::RcpCs},
    RcpDisplaySources{Qcode::Qi94, Qcode::Qs460, Qcode::RcpRa, Qcode::RcpRs}
  };

  constexpr auto virtualQhTargets = [] {
    std::array<std::optional<Qcode>, gf_qcodeNumber(Qcode::QhSIZE, Qcode::Qh0)> targets{};
    const auto map = [&targets](Qcode source, Qcode target) {
      targets[gf_qcodeNumber(source, Qcode::Qh0)] = target;
    };
    map(Qcode::Qh134, Qcode::AutobrVirtual);
    map(Qcode::Qh169, Qcode::GearLockOvrdVirtual);
    map(Qcode::Qh183, Qcode::LtIndTestVirtual);
    map(Qcode::Qh267, Qcode::EngStartSw1Virtual);
    map(Qcode::Qh268, Qcode::EngStartSw2Virtual);
    map(Qcode::Qh269, Qcode::EngStartSw3Virtual);
    map(Qcode::Qh270, Qcode::EngStartSw4Virtual);
    map(Qcode::Qh275, Qcode::FireEng1Virtual);
    map(Qcode::Qh276, Qcode::FireEng2Virtual);
    map(Qcode::Qh277, Qcode::FireEng3Virtual);
    map(Qcode::Qh278, Qcode::FireEng4Virtual);
    map(Qcode::Qh279, Qcode::FireApuVirtual);
    map(Qcode::Qh397, Qcode::ParkBrkLevVirtual);
    map(Qcode::Qh413, Qcode::CallPanelVirtual);
    return targets;
  }();

  auto splitQsFields(std::string_view payload) -> std::vector<std::string_view> {
    constexpr std::string_view whitespace{" \t"};
    std::vector<std::string_view> fields;
    // Match getline: keep empty fields between separators, but not after the last separator.
    while (!payload.empty()) {
      const auto separator = payload.find(';');
      auto field = payload.substr(0, separator);
      field.remove_prefix((std::min)(field.find_first_not_of(whitespace), field.size()));
      if (const auto last = field.find_last_not_of(whitespace); last != std::string_view::npos) {
        field.remove_suffix(field.size() - last - 1);
      }
      fields.push_back(field);
      if (separator == std::string_view::npos) {
        break;
      }
      payload.remove_prefix(separator + 1);
    }
    return fields;
  }

} // unnamed space

  //	constexpr auto kDefaultTL{6'000};

  FromPSXClient::FromPSXClient()
    :
    FromTCPIPClient("FromPSX"s) {
  }

  auto FromPSXClient::canBeSkipped(std::string_view s) -> bool {
    if (s.size() <= 100U) {
      return false;
    }

    return s.starts_with("Qs375=") || s.starts_with("Qs376=") ||
           s.starts_with("Qs377=") || s.starts_with("Qs407=") ||
           s.starts_with("Qs408=") || s.starts_with("Qs409=") ||
           s.starts_with("Qs410=") || s.starts_with("Qs411=") ||
           s.starts_with("Qs412=");
  }

  auto FromPSXClient::decodeMessage(std::string_view line) -> void {
    if (canBeSkipped(line) || !line.ends_with('\n')) {
      return;
    }

    const auto terminatorLength{line.ends_with("\r\n") ? 2U : 1U};
    const auto messageLength{line.size() - terminatorLength};
    if (messageLength == 0) {
      return;
    }

    try {
      decodeOneMessage(line.substr(0, messageLength));
    }
    catch (const ExitPSXReceivedException&) {
      throw;
    }
    catch (const std::exception& e) {
      g_log.line(std::format("? {} {} {}\n", __func__, line, e.what()));
      throw;
    }
  }

  auto FromPSXClient::initInicio(QcodeSet const& registeredvars) -> void {
    for (const auto q : registeredvars) {
      auto ptr{varptrfie_(q)};
      if (!ptr) {
        throw std::runtime_error(std::string(__func__));
      }
      varpool_[gf_qcodeIndex(q)] = std::move(ptr);
    }

    const auto isRegistered = [this](Qcode q) {
      return varpool_[gf_qcodeIndex(q)] != nullptr;
    };
    const auto anyRegistered = [&isRegistered](std::initializer_list<Qcode> codes) {
      return std::ranges::any_of(codes, isRegistered);
    };

    const auto anyRegisteredInRange = [&registeredvars](Qcode first, Qcode last) {
      const auto it = registeredvars.lower_bound(first);
      return it != registeredvars.end() && *it <= last;
    };

    // The RCP indicator lights also use the AM flags from these messages.
    Qs106_ = isRegistered(Qcode::Qi92) || anyRegisteredInRange(Qcode::L_ActVHFL, Qcode::L_AMActHFR);
    Qs107_ = isRegistered(Qcode::Qi93) || anyRegisteredInRange(Qcode::C_ActVHFL, Qcode::C_AMActHFR);
    Qs108_ = isRegistered(Qcode::Qi94) || anyRegisteredInRange(Qcode::R_ActVHFL, Qcode::R_AMActHFR);

    decodeQs118Enabled_ = anyRegistered({Qcode::SquawkDispl, Qcode::XpdrFail});

    Qs121_ = anyRegistered({
      Qcode::PitchRad, Qcode::BankRad, Qcode::Altitude, Qcode::TrueHeading,
      Qcode::TAS, Qcode::Latitude, Qcode::Longitude
    });
    Qs124_ = anyRegistered({Qcode::TimeClockL, Qcode::TimeClockL2, Qcode::TimeClockL3});
    Qs125_ = anyRegistered({Qcode::TimeClockR, Qcode::TimeClockR2, Qcode::TimeClockR3});
    Qs126_ = isRegistered(Qcode::ElapMinsL);
    Qs127_ = isRegistered(Qcode::ElapMinsR);
    Qs128_ = Qs126_ || isRegistered(Qcode::ChroSecsL);
    Qs129_ = Qs127_ || isRegistered(Qcode::ChroSecsR);

    Qs321_ = anyRegistered({Qcode::pitchErrAdd, Qcode::bankErrAdd, Qcode::gyroRpm});

    for (size_t i = 0; i < kWeatherZones.size(); ++i) {
      const auto& zone = kWeatherZones[i];
      weatherZoneRegistered_[i] = anyRegisteredInRange(zone.first, zone.last);
    }

    Qs428_ = anyRegistered({Qcode::BldAirDuctL, Qcode::BldAirDuctC, Qcode::BldAirDuctR});
    Qs429_ = anyRegistered({
      Qcode::IceWingL, Qcode::IceWingR,
      Qcode::IceNac1, Qcode::IceNac2, Qcode::IceNac3, Qcode::IceNac4,
      Qcode::Iced
    });
    Qs431_ = anyRegistered({Qcode::OutFloValveL, Qcode::OutFloValveR, Qcode::CabinAltitude});
    Qs432_ = anyRegistered({
      Qcode::CabTempTarFD, Qcode::CabTempActFD,
      Qcode::CabTempTarUD, Qcode::CabTempActUD,
      Qcode::CabTempTarCR, Qcode::CabTempActCR,
      Qcode::CabTempTarMdCarFWD, Qcode::CabTempActMdCarFWD,
      Qcode::CabTempTarMdCarAFT, Qcode::CabTempActMdCarAFT,
      Qcode::CabTempTarLdCarFWD, Qcode::CabTempActLdCarFWD,
      Qcode::CabTempTarLdCarAFT, Qcode::CabTempActLdCarAFT,
      Qcode::CabTempTarA, Qcode::CabTempActA,
      Qcode::CabTempTarB, Qcode::CabTempActB,
      Qcode::CabTempTarC, Qcode::CabTempActC,
      Qcode::CabTempTarD, Qcode::CabTempActD,
      Qcode::CabTempTarE, Qcode::CabTempActE,
      Qcode::CabTempTarLdCarB, Qcode::CabTempActLdCarB,
      Qcode::CabTempMasterSet
    });
    Qs434_ = isRegistered(Qcode::ATActive);
    Qs436_ = isRegistered(Qcode::Qs436);

    Qs438_ = anyRegistered({
      Qcode::TankMain1, Qcode::TankMain2, Qcode::TankMain3, Qcode::TankMain4,
      Qcode::TankReserve2, Qcode::TankReserve3, Qcode::TankCenter, Qcode::TankStab,
      Qcode::TankAux, Qcode::RefgPres, Qcode::FuelTemp
    });

    Qs448_ = anyRegistered({Qcode::EfisActLhPa, Qcode::EfisActLBaro});

    Qs449_ = anyRegistered({Qcode::EfisActRhPa, Qcode::EfisActRBaro});

    Qs457_ = isRegistered(Qcode::CallPanelDisp);
    for (size_t panel = 0; panel < kRcpDisplaySources.size(); ++panel) {
      const auto& sources = kRcpDisplaySources[panel];
      rcpDisplayRegistered_[panel] = anyRegistered({sources.active, sources.standby});
    }

    // Each panel's CALL codes follow the order of the sources Qi98 through Qi104.
    constexpr std::array firstCallPerPanel{Qcode::CallFrVhfL_L, Qcode::CallFrVhfL_C, Qcode::CallFrVhfL_R};
    callSourceNeeded_.fill(false);
    bool anyCallLightRegistered = false;
    for (size_t panel = 0; panel < firstCallPerPanel.size(); ++panel) {
      const auto firstCallIndex = gf_qcodeIndex(firstCallPerPanel[panel]);
      bool callLightRegistered = false;
      for (size_t source = 0; source < callSourceNeeded_.size(); ++source) {
        const bool registered = isRegistered(static_cast<Qcode>(firstCallIndex + source));
        callSourceNeeded_[source] |= registered;
        callLightRegistered |= registered;
      }
      const auto mic = static_cast<Qcode>(gf_qcodeIndex(Qcode::Qi109) + panel);
      receiverSelectionNeeded_[panel] = callLightRegistered || isRegistered(mic);
      anyCallLightRegistered |= callLightRegistered;
    }
    Qi175Needed_ = anyCallLightRegistered || anyRegisteredInRange(Qcode::Qi106, Qcode::Qi108);
    mcpDisplayRegistered_ = anyRegisteredInRange(Qcode::Qi32, Qcode::Qi35);

    Tla1Virtual_ = isRegistered(Qcode::Tla1Virtual);
    Tla2Virtual_ = isRegistered(Qcode::Tla2Virtual);
    Tla3Virtual_ = isRegistered(Qcode::Tla3Virtual);
    Tla4Virtual_ = isRegistered(Qcode::Tla4Virtual);
    Qs436Virtual_ = Tla1Virtual_ || Tla2Virtual_ || Tla3Virtual_ || Tla4Virtual_;
    TlaMotor_ = isRegistered(Qcode::TlaMotor);
    TlaMotorOrQs436Virtual_ = TlaMotor_ || Qs436Virtual_;
    TlaMotorOrQs434OrQs436_ = TlaMotor_ || Qs434_ || Qs436_;
    AileronsVirtual_ = isRegistered(Qcode::AileronsVirtual);
    ElevatorVirtual_ = isRegistered(Qcode::ElevatorVirtual);
    RudderVirtual_ = isRegistered(Qcode::RudderVirtual);
    ToeBrakeLeftVirtual_ = isRegistered(Qcode::ToeBrakeLeftVirtual);
    ToeBrakeRightVirtual_ = isRegistered(Qcode::ToeBrakeRightVirtual);

    Qs120T_ = isRegistered(Qcode::Qs120) || AileronsVirtual_ || ElevatorVirtual_ || RudderVirtual_;
    Qs357T_ = isRegistered(Qcode::Qs357) || ToeBrakeLeftVirtual_ || ToeBrakeRightVirtual_;

    demandCodes_.clear();
    for (auto q : {Qcode::Qi211, Qcode::Qi214, Qcode::Qi271, Qcode::Qi273, Qcode::Qi274}) {
      if (isRegistered(q)) {
        demandCodes_.push_back(q);
      }
    }
    if (anyRegistered({
      Qcode::AilOutbLeft, Qcode::AilInbLeft, Qcode::AilInbRight, Qcode::AilOutbRight,
      Qcode::ElevOutbLeft, Qcode::ElevInbLeft, Qcode::ElevInbRight, Qcode::ElevOutbRight,
      Qcode::RudderUp, Qcode::RudderLow
    })) {
      demandCodes_.push_back(Qcode::Qs480);
    }

    if (anyRegistered({
      Qcode::PhysIAS, Qcode::PhysOAT, Qcode::PhysTAT,
      Qcode::CompWndDir, Qcode::CompWndSpd, Qcode::MagVar
    })) {
      demandCodes_.push_back(Qcode::Qs483);
    }

    g_dbp[static_cast<uint32_t>(Qcode::TlaMotor)] = 0;

    l_dominanceInterrupted = !(*g_cfgPTTSwitchesDominant && *g_cfgAutobrakesDominant && *g_cfgParkBrkLevDominant &&
                               *g_cfgGearLockOverrideDominant && *g_cfgFireEng1Dominant && *g_cfgFireEng2Dominant &&
                               *g_cfgFireEng3Dominant && *g_cfgFireEng4Dominant && *g_cfgFireApuDominant && *g_cfgEngStartersDominant);

  }

  auto FromPSXClient::demandCodes() const noexcept -> const QcodeVector& {
    return demandCodes_;
  }

  auto FromPSXClient::leadingQiControl(Qcode q) const -> Var* {
    if ((q >= Qcode::Qi0 && q <= Qcode::Qi31) || q == Qcode::Qi38 ||
        (q >= Qcode::Qi179 && q <= Qcode::Qi181)) {
      return varpool_[gf_qcodeIndex(Qcode::CfgVariantCtrl) + gf_qcodeNumber(q, Qcode::Qi0)].get();
    }
    return nullptr;
  }

  auto FromPSXClient::decodeOneMessage(std::string_view msg) -> void {
    // decodeMessage only passes non-empty lines.
    if (!msg.starts_with('Q')) {
      decodeNonQcode(msg);
      return;
    }

    if (msg.size() < 4) {
      return;
    }

    const auto type{msg[1]};
    if (type != 's' && type != 'h' && type != 'i') {
      return;
    }

    // The digits in the Q-code must be followed by '='.
    const auto separator{msg.find_first_not_of("0123456789", 2)};
    if (separator == std::string_view::npos || separator == 2 ||
        msg[separator] != '=') {
      return;
    }

    const auto valueStart{separator + 1};
    if (msg.find_first_of("\r\n", valueStart) != std::string_view::npos) {
      return;
    }

    const auto num = gt_fromChars<uint32_t>(msg.substr(2, separator - 2));
    if (!num) {
      return;
    }
    const auto value = msg.substr(valueStart);
    if (type == 's') {
      if (*num >= gf_qcodeNumber(Qcode::QsSIZE, Qcode::Qs0)) {
        return;
      }
      if (*g_CfgMONITOR_PSX_IN_Qs && gf_isQsvarlist(*num)) {
        g_log.line(std::format("{}{}", kRecv, msg));
      }
      decodeQs(static_cast<Qcode>(*num), std::string(value));
    } else if (type == 'h') {
      if (*num >= gf_qcodeNumber(Qcode::QhSIZE, Qcode::Qh0)) {
        return;
      }
      if (*g_CfgMONITOR_PSX_IN_Qh && gf_isQhvarlist(*num)) {
        g_log.line(std::format("{}{}", kRecv, msg));
      }
      const auto q = static_cast<Qcode>(gf_qcodeIndex(Qcode::Qh0) + *num);
      decodeQh(q, value);
    } else {
      if (*num >= gf_qcodeNumber(Qcode::QiSIZE, Qcode::Qi0)) {
        return;
      }
      if (*g_CfgMONITOR_PSX_IN_Qi && gf_isQivarlist(*num)) {
        g_log.line(std::format("{}{}", kRecv, msg));
      }
      const auto q = static_cast<Qcode>(gf_qcodeIndex(Qcode::Qi0) + *num);
      decodeQi(q, str2int32(value));
    }
  }

  auto FromPSXClient::decodeQh(Qcode q, std::string_view value) -> void {
    const auto num = gf_qcodeNumber(q, Qcode::Qh0);
    const bool shouldStore = varpool_[gf_qcodeIndex(q)] || virtualQhTargets[num].has_value() ||
                             varpool_[gf_qcodeIndex(Qcode::Qexpanded) + num] || q == Qcode::Qh424 ||
                             (q == Qcode::Qh69 && varpool_[gf_qcodeIndex(Qcode::Qi34)]);
    if (shouldStore) {
      writeToBuffer({q, str2int32(value)});
    }
  }

  auto FromPSXClient::decodeQi(Qcode q, int32_t value) -> void {
    if (q >= Qcode::Qi89 && q <= Qcode::Qi91) {
      const auto screen = gf_qcodeNumber(q, Qcode::Qi89);
      if (**cduScreens[screen]) {
        g_gui.setCduBlankWrite(static_cast<LCR>(screen), value > 0);
      }
    }

    const bool neededReceiverSelection = q >= Qcode::Qi106 && q <= Qcode::Qi108 &&
                                         receiverSelectionNeeded_[gf_qcodeNumber(q, Qcode::Qi106)];
    const bool neededCallSource = q >= Qcode::Qi98 && q <= Qcode::Qi104 &&
                                  callSourceNeeded_[gf_qcodeNumber(q, Qcode::Qi98)];
    const auto firstRcpStatus = kRcpDisplaySources.front().status;
    const bool neededForRcpDisplay = q >= firstRcpStatus && q <= kRcpDisplaySources.back().status &&
                                     rcpDisplayRegistered_[gf_qcodeNumber(q, firstRcpStatus)];
    const bool neededForEtChrono = (q == Qcode::Qi124 && Qs126_) || (q == Qcode::Qi125 && Qs127_);
    const bool shouldStore = varpool_[gf_qcodeIndex(q)] || leadingQiControl(q) ||
                             neededReceiverSelection || neededCallSource || neededForRcpDisplay || neededForEtChrono ||
                             (Qi175Needed_ && q == Qcode::Qi175) ||
                             (mcpDisplayRegistered_ && (q == Qcode::Qi12 || q == Qcode::Qi36));
    if (shouldStore) {
      writeToBuffer({q, value});
    }
  }

  auto FromPSXClient::decodeQs(const Qcode q, std::string s) -> void {
    const auto var{static_cast<uint32_t>(q)};
    if (q >= Qcode::Qs4 && q <= Qcode::Qs61) {
      if (varpool_[var]) {  // are we using this Circuit Breaker var?
        g_str[var] = std::move(s);
        (*varpool_[var]).act();   // yes, let it re-send its value (representing our SIOC variable state), NOTE: tested upon use was already done
      }
    } else if (const bool isTextLine = q >= Qcode::Qs62 && q <= Qcode::Qs103;
               isTextLine || (q >= Qcode::Qs500 && q <= Qcode::Qs541)) {
      if (!isTextLine && !*g_CfgLCDCdu) {
        return;
      }
      constexpr auto linesPerCdu = gf_qcodeNumber(Qcode::Qs76, Qcode::Qs62);
      const auto offset = gf_qcodeNumber(q, isTextLine ? Qcode::Qs62 : Qcode::Qs500);
      const auto& screen = *cduScreens[offset / linesPerCdu];
      if (*screen) {
        g_str[var] = s;
        const auto line = offset % linesPerCdu;
        if (isTextLine) {
          g_gui.setCduTextLine(line, std::move(s));
        } else {
          g_gui.setCduColorLine(line, std::move(s));
        }
      } else {
        g_str[var] = std::move(s);
      }
    } else if (q >= Qcode::Qs137 && q <= Qcode::Qs320) {
      constexpr auto offset{static_cast<uint32_t>(Qcode::MfAilLockout) - static_cast<uint32_t>(Qcode::Qs137)};
      if (varpool_[static_cast<size_t>(var) + static_cast<size_t>(offset)]) {  // are we using this Malfunction var?
        g_str[var] = std::move(s);
      }
    } else if (q >= Qcode::Qs328 && q <= Qcode::Qs335) {
      const auto zone = gf_qcodeNumber(q, Qcode::Qs328);
      if (weatherZoneRegistered_[zone]) {
        const auto& fields = kWeatherZones[zone];
        decodeQsn(s, fields.first, gf_qcodeNumber(fields.last, fields.first) + 1);
      }
    } else {
      switch (q) {
      case Qcode::Qs106:
        if (Qs106_) {
          FromPSXClient::decodeQs106_108(s, LCR::left, Qcode::L_ActVHFL);
        }
        break;
      case Qcode::Qs107:
        if (Qs107_) {
          FromPSXClient::decodeQs106_108(s, LCR::center, Qcode::C_ActVHFL);
        }
        break;
      case Qcode::Qs108:
        if (Qs108_) {
          FromPSXClient::decodeQs106_108(s, LCR::right, Qcode::R_ActVHFL);
        }
        break;
      case Qcode::Qs112:
        decodeQsn(s, Qcode::FreqsAntennaVHF_L, 5U);
        break;
      case Qcode::Qs118:
        if (decodeQs118Enabled_) {
          decodeQs118(s);
        }
        break;
      case Qcode::Qs120:
        if (Qs120T_) {
          decodeQs120(s);
        }
        break;
      case Qcode::Qs121:
        if (Qs121_) {
          decodeQs121(s);
        }
        break;
      case Qcode::Qs124:
      case Qcode::Qs125:
        if (const bool left = q == Qcode::Qs124; left ? Qs124_ : Qs125_) {
          if (const auto millis = gt_fromChars<int64_t>(s)) {
            const auto utc = gf_decode_utc(static_cast<int32_t>(*millis / 1'000));
            writeToBuffer({left ? Qcode::TimeClockL : Qcode::TimeClockR, utc.hour * 100 + utc.min});
            writeToBuffer({left ? Qcode::TimeClockL2 : Qcode::TimeClockR2, utc.month * 100 + utc.day});
            writeToBuffer({left ? Qcode::TimeClockL3 : Qcode::TimeClockR3, utc.year});
          }
        }
        break;

      case Qcode::Qs126:
      case Qcode::Qs127:
        if (const bool left = q == Qcode::Qs126; left ? Qs126_ : Qs127_) {
          auto& blank = left ? g_EtCpBlank : g_EtFoBlank;
          blank = s == "0";
          if (const auto millis = gt_fromChars<int64_t>(s)) {
            writeToBuffer({left ? Qcode::ElapMinsL : Qcode::ElapMinsR, static_cast<int32_t>(*millis / 60'000)});
          }
        }
        break;

      case Qcode::Qs128:
      case Qcode::Qs129:
        if (const bool left = q == Qcode::Qs128; left ? Qs128_ : Qs129_) {
          if (const auto millis = gt_fromChars<int32_t>(s)) {
            writeToBuffer({left ? Qcode::ChroSecsL : Qcode::ChroSecsR, *millis / 1'000});
          }
        }
        break;

      case Qcode::Qs321:
        if (Qs321_) {
          decodeQsn(s, Qcode::Dummy1, 4);
        }
        break;

      case Qcode::Qs323:
        decodeQsn(s, Qcode::nonDimC358, 16);
        break;

      case Qcode::Qs324:
        decodeQsn(s, Qcode::domeLight, 22);
        break;

      case Qcode::Qs357:
        if (Qs357T_) {
          decodeQs357(s);
        }
        break;

      case Qcode::Qs431:
        if (Qs431_) {
          decodeQsn(s, Qcode::OutFloValveL, 3);
        }
        break;
      case Qcode::Qs432:
        if (Qs432_) {
          //   Cabin temperature indications
          //    Code : Qs432
          //    Name : CabTemps
          //    Mode : ECON
          //    Length : 55 .. 95
          //    Add - ons can : Read only
          //    Example :
          //    73, 73;77, 77;70, 70;62, 62;62, 62;60, 38;60, 41;75, 75;75, 75;75, 75;75, 75;75, 75;72, 41;73;
          //    Description:
          //    Values are always in Fahrenheit. Data records are separated by semicolons.
          //    The last record is a single value(master temperature setting); every other record consists of two values separated by a comma, 
          //    whereas the first value is a target temperature and the second value an actual temperature of a specific cabin zone temperature controller.
          //    The sequence of the value pairs(cabin zones) from left to right in the std::string is :
          //    1 - F / D
          //    2 - U / D
          //    3 - C / R
          //    4 - Main deck cargo FWD
          //    5 - Main deck cargo AFT
          //    6 - Lower deck cargo FWD
          //    7 - Lower deck cargo AFT
          //    8 - A
          //    9 - B
          //    10 - C
          //    11 - D
          //    12 - E
          //    13 - Lower deck cargo bulk
          decodeQsn(s, Qcode::CabTempTarFD, 27);
        }
        break;

      case Qcode::Qs428:
        if (Qs428_) {
          decodeQsn(s, Qcode::BldAirDuctL, 3);
        }
        break;

      case Qcode::Qs429:
        if (Qs429_) {
          decodeQsn(s, Qcode::IceWingL, 7);
        }
        break;

      case Qcode::Qs434:
        if (TlaMotorOrQs434OrQs436_) {
          decodeQs434(s);
        }
        break;
      case Qcode::Qs436:
        if (Qs436_) {
          if (0 == ATActive_) { // AT not active
            (*varpool_[var]).act();   // send variables from hardware throttle
          }
        }
        if (1 == ATActive_ && TlaMotorOrQs436Virtual_) {
          decodeQs436(s);
        }
        break;

      case Qcode::Qs438:
        if (Qs438_) {
          s.at(0) = ' ';
          decodeQsn(s, Qcode::TankMain1, 11);
        }
        break;

      case Qcode::Qs448:
        if (Qs448_) {
          decodeQsEfisAct(s, Qcode::EfisActLhPa, Qcode::EfisActLBaro);
        }
        break;

      case Qcode::Qs449:
        if (Qs449_) {
          decodeQsEfisAct(s, Qcode::EfisActRhPa, Qcode::EfisActRBaro);
        }
        break;

      case Qcode::Qs457:
        if (Qs457_) {
          decodeQs457(s);
        }
        break;
      case Qcode::Qs458:
      case Qcode::Qs459:
      case Qcode::Qs460: {
        const auto panel = gf_qcodeNumber(q, kRcpDisplaySources.front().frequencies);
        if (rcpDisplayRegistered_[panel]) {
          const auto& sources = kRcpDisplaySources[panel];
          decodeQs458_460(s, sources.active, sources.standby);
        }
        break;
      }
      case Qcode::Qs480:
        decodeQs480(s);
        break;
      case Qcode::Qs483:
        decodeQsn(s, Qcode::PhysIAS, 6);
        break;
      case Qcode::Qs104:
      case Qcode::Qs105:
      case Qcode::Qs109:
      case Qcode::Qs110:
      case Qcode::Qs111:
      case Qcode::Qs113:
      case Qcode::Qs114:
      case Qcode::Qs115:
      case Qcode::Qs117:
        if (varpool_[var]) {  // are we using this var?
          g_str[var] = std::move(s);
          (*varpool_[var]).act();   // yes, let it resent its value (representing our hardware state)
        }
        break;
      default:
        // do nothing
        break;
      }
    }
  }

  auto FromPSXClient::decodeNonQcode(std::string_view line) -> void {
    if (*g_CfgMONITOR_PSX_IN_NONQ) {
      g_log.line(std::format("{}{}", kRecv, line));
    }
    if (line == kexitStr) {
      throw ExitPSXReceivedException();
    }

    constexpr std::string_view versionPrefix{"version="};
    if (line.starts_with(versionPrefix) &&
        line.size() > versionPrefix.size() &&
        line.find_first_of("\r\n", versionPrefix.size()) == std::string_view::npos) {
      g_gui.setPSXVersion(std::string(line.substr(versionPrefix.size())));
    }
  }

  auto FromPSXClient::decodeQsnSv(std::span<const std::string_view> fields, const Qcode q) -> void {
    const auto var{ static_cast<uint32_t>(q) };
    uint32_t index{ 0 };
    g_log.newLine();   
    try {
      for (const auto field : fields) {
        writeToBuffer({static_cast<Qcode>(var + index), str2int32(field)});
        ++index;
      }
    } catch (...) {
      gf_logUnexpectedAndUnhandledException(__func__);
    }
  }

  auto FromPSXClient::decodeQsn(std::string const& s, const Qcode q, const uint32_t n) -> void {
    if (const auto fields = splitQsFields(s); n == fields.size()) {
      decodeQsnSv(fields, q);
    } else {
      if (*g_CfgMONITOR_PSX_IN_Qs) {
        g_log.line("error: "s + std::string(__func__) + std::format(" var: {}, s: {}, n:{}, sv size:{}", static_cast<uint32_t>(q), s, n, fields.size()));
      }
    }
  }

 /* append(isDhArmed ? 'R' : 'r')
    .append(dh).append(';').append(mda).append(';')
    .append(minsMode).append(';')
    .append(hPa).append(';').append(baroMode).append(';')
    .append(adfL).append(';').append(adfR).append(';')
    .append(ndMode).append(ndRange)
    .append(fpv).append(mtrs).append(ctr).append(tfc)
    .append(mWxr).append(mSta).append(mWpt).append(mArpt)
    .append(mData).append(mPos).append(mTerr)
    .append(cduOn ? 'C' : 'c');

  Qs448 = R-1;3530;1;101693;-1;1;1;2310110000001c
 
    The last section "2310110000001c" is a sequence of single characters where each character indicates a specific mode.For most of them it's just "on" or "off" (1 or 0).
    hPa vierde element
    baroMode vijfde element
*/

  auto FromPSXClient::decodeQsEfisAct(std::string const& s, Qcode hPa, Qcode baroMode) -> void {
    const auto fields = splitQsFields(s);
    if (fields.size() >= 5) {
      writeToBuffer({hPa, str2int32(fields[3])});
      writeToBuffer({baroMode, str2int32(fields[4])});
    }
  }

  // Qs106 = "MemRcpL"; Mode = ECON; Min = 71; Max = 77;
  // Qs107 = "MemRcpC"; Mode = ECON; Min = 71; Max = 77;
  // Qs108 = "MemRcpR"; Mode = ECON; Min = 71; Max = 77;

  //A MemRcp... std::string stores the following variables of the respective RCP memory, separated by semicolons(there must be a semicolon at the end):

  //  actFreqVhfL
  //  stbyFreqVhfL
  //  actFreqVhfC
  //  stbyFreqVhfC
  //  actFreqVhfR
  //  stbyFreqVhfR
  //  actFreqHfL
  //  stbyFreqHfL
  //  actFreqHfR
  //  stbyFreqHfR
  //  hfSenL
  //  hfSenR
  //  amL
  //  amR

  //  If amL is not zero, then HF L is in AM mode.
  //  If amR is not zero, then HF R is in AM mode.

  //  The AM light contact is closed if ...
  //  ... the HF L light is contact closed and amL is not zero
  //  ... or ...
  //  ... the HF R light is contact closed and amR is not zero

  auto FromPSXClient::decodeQs106_108(std::string const& s, LCR panel, Qcode firstOutputCode) -> void {
    constexpr size_t kHfLeftAmField{12};
    constexpr size_t kHfRightAmField{13};
    const auto fields = splitQsFields(s);
    const auto panelIndex = static_cast<size_t>(panel);
    g_RcpHfLeftAmActive.at(panelIndex) = fields.at(kHfLeftAmField) != "0";
    g_RcpHfRightAmActive.at(panelIndex) = fields.at(kHfRightAmField) != "0";
    auto outputIndex = gf_qcodeIndex(firstOutputCode);
    for (const auto field : fields) {
      writeToBuffer({static_cast<Qcode>(outputIndex), str2int32(field)});
      ++outputIndex;
    }
  }

  auto FromPSXClient::decodeQs118(std::string const& s) -> void {
    //  Code : Qs118
    //  Name : TcasPanStat
    //  Mode : ECON
    //  Length : 11
    //  Add - ons can : Read only
    //  Example :
    //  77007700NNN
    //  Description :

    // There are no semicolons.The digits at position 1 through 4 are the active squawk(but ATC add - ons should read Qi204 instead of Qs118).
    // The digits at position 5 through 8 are the ones that are displayed on the LCD; those should be used by hardware panel add - ons.
    // The displayed value may be cleared and is not necessarily equal to the the active squawk.

    //  Another example :
    //  77005___NNF
    //  In this example, only the first digit of the tansponder code should be displayed on the LCD, the "5" in this case.
    //  The other three digits are blank on the LCD(an underscore indicates a blank digit).

    //  The last three characters refer to certain system modes :

    // Character at position 9 :
    //  L : MD & T test on(all LCD segments on and XPDR FAIL light on)
    //  N : MD & T test off

    //  Character at position 10 :
    //  B : Blank display
    //  P : PASS displayed
    //  N : Normal display
    //  E : Transponder fail

    //  Character at position 11 (this is not relevant to add - ons) :
    //  F : F / L mode on
    //  N : F / L mode off

    // May 2023, Frederic:
    // Als ik kijk wat er dan gebeurt(via PSXrouter), zie ik dat de Qs118 verandert naar 56555655NEN(ipv 56555655NNN als de linker
    // unit is geselecteerd).Ik heb dit ook aan Hardy gevraagd of dit juist is, en hij bevestigde mij dat ‘E’ inderdaad de
    // FAIL light aangeeft. Hij zal de network documentatie aanpassen.

    constexpr size_t kMdtStatusOffset{8};
    constexpr size_t kDisplayStatusOffset{9};
    constexpr char kMdtActive{'L'};
    constexpr char kDisplayBlank{'B'};
    constexpr char kDisplayPass{'P'};
    constexpr char kTransponderFail{'E'};
    g_TcasMdtActive = s.at(kMdtStatusOffset) == kMdtActive;
    const auto displayStatus = s.at(kDisplayStatusOffset);
    g_TcasDisplayBlank = displayStatus == kDisplayBlank;
    g_TcasDisplayPass = displayStatus == kDisplayPass;
    g_TcasTransponderFailReported = displayStatus == kTransponderFail;

    constexpr size_t kDisplayedSquawkOffset{4};
    constexpr size_t kDisplayedSquawkWidth{4};
    const auto displayedSquawkField = std::string_view{s}.substr(kDisplayedSquawkOffset, kDisplayedSquawkWidth);
    const auto enteredDigits = displayedSquawkField.substr(0, displayedSquawkField.find('_'));
    g_TcasEnteredDigitCount = static_cast<int32_t>(enteredDigits.size());
    const auto squawk = enteredDigits.empty() ? -1 : str2int32(enteredDigits);
    writeToBuffer({Qcode::SquawkDispl, squawk});
  }

  auto FromPSXClient::decodeQs120(std::string const& s) -> void {
    const auto fields = splitQsFields(s);
    const std::array values{str2int32(fields.at(0)), str2int32(fields.at(1)), str2int32(fields.at(2))};
    const auto& [ele, ail, rud] = values;
    if (ElevatorVirtual_) {
      (*varpool_[static_cast<uint32_t>(Qcode::ElevatorVirtual)]).setValue(ele);
    }
    if (AileronsVirtual_) {
      (*varpool_[static_cast<uint32_t>(Qcode::AileronsVirtual)]).setValue(ail);
    }
    if (RudderVirtual_) {
      (*varpool_[static_cast<uint32_t>(Qcode::RudderVirtual)]).setValue(rud);
    }
    if (const auto& collection = varpool_[gf_qcodeIndex(Qcode::Qs120)]) {
      static_cast<QsControlCollectionVar&>(*collection).applyPsxRow(values);
    }
  }

  auto FromPSXClient::decodeQs121(std::string const& s) -> void {
    //Variable name: PiBaHeAlTas
    //Category: Qs
    //Mode: CONT
    //Min std::string length: 9
    //Max std::string length: 200
    //Read and write
    //
    // This variable is continuously updated at 5 Hz. The name PiBaHeAlTas helps memorizing the sequence 
    // of the variables that this std::string provides: it is pitch, bank, heading, altitude, TAS. 
    // There must be no semicolon at the end. The values are formatted as follows:
    //
    //1. Target pitch in radians * 100000 (32 bit integer)
    //2. Target bank in radians * 100000 (32 bit integer)
    //3. Target true heading in radians (64 bit float)
    //4. Target true altitude of aircraft center above MSL in feet * 1000 (32 bit integer)
    //5. Target TAS * 1000 (32 bit integer)
    //6. Target latitude of aircraft center in radians (64 bit float)
    //7. Target longitude of aircraft center in radians (64 bit float)
    //
    // All values are target values. When a value is injected that it not equal to the aircraft's 
    // current value, the aircraft's current value will be smoothly changed to the new target value.
    const auto fields = splitQsFields(s);
    writeToBuffer({Qcode::PitchRad, str2int32(fields.at(0))});
    writeToBuffer({Qcode::BankRad, str2int32(fields.at(1))});
    if (const auto trueHeading{gt_fromChars<float>(fields.at(2))}) {
      writeToBuffer({Qcode::TrueHeading, std::bit_cast<int32_t>(*trueHeading)});
    }
    writeToBuffer({Qcode::Altitude, str2int32(fields.at(3))});
    writeToBuffer({Qcode::TAS, str2int32(fields.at(4))});
    if (const auto latitude{gt_fromChars<float>(fields.at(5))}) {
      writeToBuffer({Qcode::Latitude, std::bit_cast<int32_t>(*latitude)});
    }
    if (const auto longitude{gt_fromChars<float>(fields.at(6))}) {
      writeToBuffer({Qcode::Longitude, std::bit_cast<int32_t>(*longitude)});
    }
  }

  auto FromPSXClient::decodeQs357(std::string const& s) -> void {
    const auto fields = splitQsFields(s);
    const std::array values{str2int32(fields.at(0)), str2int32(fields.at(1))};
    const auto& [rl, rr] = values;
    if (ToeBrakeLeftVirtual_) {
      (*varpool_[static_cast<uint32_t>(Qcode::ToeBrakeLeftVirtual)]).setValue(rl);
    }
    if (ToeBrakeRightVirtual_) {
      (*varpool_[static_cast<uint32_t>(Qcode::ToeBrakeRightVirtual)]).setValue(rr);
    }
    if (const auto& collection = varpool_[gf_qcodeIndex(Qcode::Qs357)]) {
      static_cast<QsControlCollectionVar&>(*collection).applyPsxRow(values);
    }
  }

  auto FromPSXClient::decodeQs434(std::string const& s) -> void {
    if (const auto found{s.find(';')}; found != std::string::npos) {
      const auto ATMode{str2int32(std::string_view(s).substr(0, found))};
      ATActive_ = ((ATMode == 0) || (ATMode == 21L)) ? 0 : 1;
      const auto curval{g_dbp.at(static_cast<uint32_t>(Qcode::ATActive))};
     writeToBuffer({Qcode::ATActive, ATActive_});
      if (Qs436_ && 1 == curval && 0 == ATActive_) {  // AT Disc
        (*varpool_[static_cast<uint32_t>(Qcode::Qs436)]).act();   // send variables from hardware throttle to align the virtual ones.
      }
    } else {
      g_log.line("! Syserror: "s + std::string(__func__));
    }
  }

  auto FromPSXClient::decodeQs436(std::string const& s) -> void {
    //  Thrust levers
    //  Code : Qs436
    //  Name : Tla
    //  Mode : ECON
    //  Length : 7 .. 23
    //  Add - ons can : Read & write
    //  Example :
    //  5000;5000;4999;5000
    //  Description:

    //  This variable contains data for all four forward thrust lever angles and all four reverser lever angles.
    //  If an engine's value is zero, its forward lever is at idle and its reverser lever is stowed. 
    //  If the value is negative, the forward lever is at idle and the reverser lever is not stowed. 
    //  If the value is positive, the forward lever is out of idle and the reverser lever is stowed. 
    //  The values represent hundredths of a degree; that is, 5000 means 50 degree TLA (thrust lever angle). 
    //  Each value is an integer ranging from 5000 to -8925. The four values are separated by semicolons. 
    //  There must be no semicolon at the end of the std::string.

    //  If you run autothrottle servo hardware, you may do this : When the autothrottle mode annunciation 
    //  is not blank and not HOLD, feed your servo with the TLA values sent by Precision Simulator, and
    //  re - inject your current hardware TLA values into Precision Simulator every 1 second.
    //  Every re - injection must contain the latest TLA(not a value from 1 second ago).
    //  These re - injections allow pilot interventions on the levers.The 1 - second delay is necessary
    //  to allow the autothrottle to move freely between each re - injection.
    //  When the autothrottle mode annunciation is blank or HOLD, just inject your current 
    //  hardware TLA values into Precision Simulator whenever they have changed, 
    //  and do not read the TLA values from Precision Simulator.
    //  The current autothrottle mode can be read from the variable Afds(Qs434).
    const auto fields = splitQsFields(s);
    const auto tla1{str2int32(fields.at(0))};
    const auto tla2{str2int32(fields.at(1))};
    const auto tla3{str2int32(fields.at(2))};
    const auto tla4{str2int32(fields.at(3))};
    if (Tla1Virtual_) {
      (*varpool_[static_cast<uint32_t>(Qcode::Tla1Virtual)]).setValue(tla1);
    }
    if (Tla2Virtual_) {
      (*varpool_[static_cast<uint32_t>(Qcode::Tla2Virtual)]).setValue(tla2);
    }
    if (Tla3Virtual_) {
      (*varpool_[static_cast<uint32_t>(Qcode::Tla3Virtual)]).setValue(tla3);
    }
    if (Tla4Virtual_) {
      (*varpool_[static_cast<uint32_t>(Qcode::Tla4Virtual)]).setValue(tla4);
    }
    if (TlaMotor_) {
      static auto allth_avg_previous{0};
      const auto allth_avg{(max(0, tla1) + max(0, tla2) + max(0, tla3) + max(0, tla4)) / 4};  // 0 .. 5000, negative values mean lever is at idle.
      constexpr auto delta{25}; // try to get rid of noise
      auto motor{0};
      if ((allth_avg - allth_avg_previous) > delta) {
        motor = 1;
      } else  if ((allth_avg - allth_avg_previous) < -delta) {
        motor = -1;
      }
      if (constexpr auto var{static_cast<uint32_t>(Qcode::TlaMotor)}; motor != g_dbp.at(var)) {
        static auto sync{ false };
        if (sync) {
          g_dbp.at(var) = motor;
          (*varpool_[var]).setValue(motor);
        } else {
          sync = true;
        }
      }
      allth_avg_previous = allth_avg;
    }
  }


  //  Call panel display on passenger and combi aircraft
  //   Code : Qs457
  //   Name : CallPanelDisp
  //   Mode : XECON
  //   Length : 1 .. 16
  //   Add - ons can : Read only
  //  Example :
  //     U / D CREW REST P3
  //   Description :

  //  When the display is on, the string is always 16 characters long(including blank spaces).
  //		When the display is off, the string consists of just one underscore character.

  auto FromPSXClient::decodeQs457(std::string const& s) -> void {
    // from Hardy:
    static std::array<std::string, 78 > cabinStation{
     "",                  // 00
     "DIRECTORY"s,        // 01
     "VIDEO IN USE"s,     // 02
     "PA IN USE"s,        // 03
     "CABIN READY"s,      // 04
     "PILOT ALERT"s,      // 05
     "PRIORITY"s,         // 06
     "PARTY LINE"s,       // 07
     ""s,                 // 08
     ""s,                 // 09
     ""s,                 // 10
     "DOOR 1 LEFT"s,      // 11
     "DOOR 2 LEFT"s,      // 12
     "DOOR 3 LEFT"s,      // 13
     "DOOR 4 LEFT"s,      // 14
     "DOOR 5 LEFT"s,      // 15
     "U/D LEFT DOOR"s,    // 16
     ""s,                 // 17
     ""s,                 // 18
     ""s,                 // 19
     ""s,                 // 20
     "DOOR 1 RIGHT"s,     // 21
     "DOOR 2 RIGHT"s,     // 22
     "DOOR 3 RIGHT"s,     // 23
     "DOOR 4 RIGHT"s,     // 24
     "DOOR 5 RIGHT"s,     // 25
     "U/D RGHT DOOR"s,    // 26 LH only
     ""s,                 // 27
     ""s,                 // 28
     ""s,                 // 29
     ""s,                 // 30
     "PILOT"s,            // 31 LH only
     "PRIORITY STA"s,     // 32 LH only
     "PRIORTY PILOT"s,    // 33
     "PURSER"s,           // 34 QF, LH
     ""s,                 // 35
     "U/D STAIR"s,        // 36 UAL only
     ""s,                 // 37
     ""s,                 // 38
     ""s,                 // 39
     ""s,                 // 40
     "PA FIRST CL"s,      // 41
     "PA BUSINESS"s,      // 42
     "PA ECONOMY CL"s,    // 43
     "PA CREW REST"s,     // 44
     ""s,                 // 45
     "PA ALL AREAS"s,     // 46
     "PA PRIORITY"s,      // 47
     ""s,                 // 48
     ""s,                 // 49
     ""s,                 // 50
     "DOOR 2 GALLEY"s,    // 51 QF, UAL
     "M/D GALLEY"s,       // 52
     "DOOR 4 GALLEY"s,    // 53 QF, UAL
     ""s,                 // 54 attendants only
     "ALL CALL"s,         // 55 QF, UAL
     "U/D GALLEY"s,       // 56
     ""s,                 // 57
     ""s,                 // 58
     ""s,                 // 59
     ""s,                 // 60
     "DR5 CREW REST"s,    // 61 Pax only
     "MCR CREW REST"s,    // 62 Combi only
     ""s,                 // 63
     ""s,                 // 64
     ""s,                 // 65
     "CR REST PILOT"s,    // 66 UAL only
     "CABIN READY"s,      // 67 LH only
     ""s,                 // 68
     ""s,                 // 69
     ""s,                 // 70
     "GND CREW CALL"s,    // 71
     "CARGO CALL"s,       // 72 Combi only
     "U/D CREW REST"s,    // 73 LH only
     "M/D CREW REST"s,    // 74 LH only
     ""s,                 // 75
     ""s,                 // 76
     "PILOT ALERT"s,      // 77 LH only
    };
    int32_t index{-1};
    if (s != "_"s) {
      if (auto it{std::ranges::find_if(std::as_const(cabinStation), [&index, &s](auto const& m) noexcept -> auto {
        ++index;
        return !m.empty() && s.find(m) != std::string::npos; })}; it == cend(cabinStation)) {
        index = -1;
      }
    }
    writeToBuffer(QcodeValueData{Qcode::CallPanelDisp, index});
  }


  //  PSX models seven aircraft that can be seen in the windshield and on the TCAS display.
  //  Aircraft that are more than 40 nm away from the windshield are invisible.
  //  Add - ons can read and write the data of the seven aircraft.
  //  When an injecting add - on is in use,  the option "Externally controlled" must be selected 
  //  on Instructor / Situation / Human / Traffic.

  //  There are two kinds of data : Position data and velocity data.

  //  Velocity data should be injected only when an aircraft changes its V / S, track or groundspeed, 
  //  but at an injection rate not higher than ca. 5 Hz.
  //  When injecting accurate and constant velocity data, 
  //  position data can be injected at rates below 1 Hz. If velocity data are not injected, 
  //  PSX will generate velocity data on its own by vectorizing the last two position injections.

  //  Pitch and bank are computed by PSX.


  auto FromPSXClient::decodeQs458_460(std::string const& s, Qcode activeCode, Qcode standbyCode) -> void {
    //    RCP LCD
    //    Code : For Qs indices, refer to Variables.txt.
    //    Name : RcpDispL, RcpDispC, RcpDispR.
    //    Mode : XECON
    //    Length : 15 .. 15
    //    Add - ons can : Read only
    //    Example :
    //    18.700 SEN 85;
    //    Description:
    //    An RcpDisp std::string is always 15 characters long.The last one is a semicolon.
    //    The first 7 characters represent the active display, the next 7 characters are for the standby display.
    constexpr size_t kFrequencyFieldWidth{7};
    const std::string_view payload{s};
    writeToBuffer({activeCode, decodeRcpDisp(payload.substr(0, kFrequencyFieldWidth))});
    writeToBuffer({standbyCode, decodeRcpDisp(payload.substr(kFrequencyFieldWidth, kFrequencyFieldWidth))});
  }

  auto FromPSXClient::decodeQs480(std::string const& s) -> void {
    // True aileron, elevator, and rudder surface positions

    //  Code : Qs480
    //  Name : SurfAilEleRud
    //  Mode : DEMAND
    //  Length : 20
    //  Add - ons can : Read only
    //  Example :
    //  15221815151717153232
    //  Description :

    //  The output service for this variable can be activated by sending the message "demand=Qs480" to the server.One demand message is sufficient; 
    //  the service will remain active until the demander disconnects from the network.If an add - on does not require this service,
    //  the add - on should not demand it(relieve the network).The server will send data whenever any aileron, elevator,
    //  or rudder surface position has changed, but at an update rate not higher than 10 Hz.The std::string incorporates 10 integer values, 
    //  indicating true (EICAS independent) surface position angles in degrees.A value is never negative, and it always consists of a
    //  2 - digit pair, hence it may contain a leading zero.The pairs from left to right are :

    //  1 - Aileron outboard left(neutral at 15)
    //  2 - Aileron inboard left(neutral at 20)
    //  3 - Aileron inboard right(neutral at 20)
    //  4 - Aileron outboard right(neutral at 15)
    //  5 - Elevator outboard left(neutral at 15)
    //  6 - Elevator inboard left(neutral at 17)
    //  7 - Elevator inboard right(neutral at 17)
    //  8 - Elevator outboard right(neutral at 15)
    //  9 - Rudder upper(neutral at 32)
    //  10 - Rudder lower(neutral at 32)

    constexpr size_t fieldWidth = 2;
    std::array<std::string_view, 10> fields;
    if (s.size() != fields.size() * fieldWidth) {
      g_log.line("QS480 not 20 characters?:"s + s);
      return;
    }
    if (s.front() == '#') {
      return;
    }
    const std::string_view payload{s};
    for (size_t index = 0; index < fields.size(); ++index) {
      fields[index] = payload.substr(index * fieldWidth, fieldWidth);
    }
    decodeQsnSv(fields, Qcode::AilOutbLeft);
  }

//  Code: Qs483
//    Name : MiscFltData
//    Mode : DEMAND
//    Length : 12 .. 300
//    Add - ons can : Read only
//    Example :
//    315; -71; -40; 309; 10; -14;
//  Description:
//
//  The output service for this variable can be activated by sending the message "demand=Qs483" to the server.
//   One demand message is sufficient; the service will remain active until the demander disconnects from the network.
//   If an add - on does not require this service, the add - on should not demand it(relieve the network).The server will send data whenever any related value has changed, but at an update rate not higher than 0.3 Hz 1 Hz.The string includes the following integers from left to right, all separated by semicolons :
//
//    1 - Physical IAS x 10 (avionic independent)
//    2 - Physical OAT x 10 (avionic independent)
//    3 - Physical TAT x 10 (avionic independent)
//    4 - Computed wind direction(captain's selected ADC/IRU)
//    5 - Computed wind speed(captain's selected ADC/IRU)
//    6 - Magnetic variation x 10


  auto FromPSXClient::decodeRcpDisp(std::string_view field) -> int32_t {
    constexpr size_t kVhfDecimalPointPosition{3};
    constexpr size_t kHfDecimalPointPosition{2};
    constexpr size_t kFractionalDigits{3};
    constexpr int32_t kFrequencyScale{1'000};
    auto decimalPoint = kVhfDecimalPointPosition;
    if (field.at(decimalPoint) != '.') {
      decimalPoint = kHfDecimalPointPosition;
      if (field.at(decimalPoint) != '.') {
        return 0;
      }
    }
    const auto wholePart = field.substr(0, decimalPoint);
    const auto fractionalPart = field.substr(decimalPoint + 1, kFractionalDigits);
    return str2int32(wholePart) * kFrequencyScale + str2int32(fractionalPart);
  }


  auto FromPSXClient::handleVirtualVar(QcodeValueData const& e) -> void {
    const auto target = virtualQhTargets[gf_qcodeNumber(e.qcode, Qcode::Qh0)];
    if (target) {
      if (const auto& ptr = varpool_[gf_qcodeIndex(*target)]) {
        ptr->setValue(e.value);
      }
    }
  }

  auto lf_dominanceWanted(Qcode q) -> bool {
    if (q >= Qcode::Qh401 && q <= Qcode::Qh403) {
      return false;  // CDU keyboards
    }
    if (!l_dominanceInterrupted) {
      return true;
    }
    switch (q) {
    case Qcode::Qh82:
    case Qcode::Qh93:  return *g_cfgPTTSwitchesDominant;
    case Qcode::Qh134: return *g_cfgAutobrakesDominant;
    case Qcode::Qh169: return *g_cfgGearLockOverrideDominant;
    case Qcode::Qh267:
    case Qcode::Qh268:
    case Qcode::Qh269:
    case Qcode::Qh270: return *g_cfgEngStartersDominant;
    case Qcode::Qh275: return *g_cfgFireEng1Dominant;
    case Qcode::Qh276: return *g_cfgFireEng2Dominant;
    case Qcode::Qh277: return *g_cfgFireEng3Dominant;
    case Qcode::Qh278: return *g_cfgFireEng4Dominant;
    case Qcode::Qh279: return *g_cfgFireApuDominant;
    case Qcode::Qh397: return *g_cfgParkBrkLevDominant;
    default:           return true;
    }
  }

  auto FromPSXClient::flushElement(QcodeValueData const& e) -> void {
    const auto var{static_cast<uint32_t>(e.qcode)};
    g_dbp.at(var) = e.value;  // always update database, you never know.
    const auto ptr{varpool_[var]};
    const auto isQh{e.qcode >= Qcode::Qh0 && e.qcode < Qcode::QhSIZE};
    if (isQh) {
      handleVirtualVar(e);
    }
    if (ptr) {  // are we using this var?
      if (isQh) {
        if (*g_cfgDominance && lf_dominanceWanted(e.qcode)) {
          (*ptr).act();  // re-send, momentary action switches too, except for the keyboard vars above
        }
      } else {  // Qi or Qs exp
        if (!(*ptr).needsCheck()) {
          (*ptr).setValue(e.value);
        } // else: the object will check against the value in g_dbp[e.qcode];
      }
    }
    if (const auto control = leadingQiControl(e.qcode); control && *g_cfgQiDominance) {
      control->act();  // Re-send the SIOC control value after updating the database.
    }
  }
}
