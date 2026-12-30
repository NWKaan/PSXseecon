//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"
#include "constants.hpp"
#include "exceptions.hpp"
#include "siocparameters.hpp"
#include "support.hpp"
#include "txtfileio.hpp"
#include "utf8win.hpp"
#include "winapi.hpp"

#include <list>
#include <set>

namespace nwk {
  using namespace std::literals;  

  namespace {
    constexpr auto kSiociniStr{ "sioc.ini"s };
    constexpr auto kSsiExt{ ".ssi"s };
    constexpr auto kLstExt{ ".lst"s };
    const std::filesystem::path kQuestionMarkDrive{ "?:/"s };
    const std::filesystem::path kSIOCPath{ "SIOC"s };
    const std::filesystem::path kIOCardsPath{ "IOCards"s };
    std::set<char> l_valid_driveletters;
    std::filesystem::path l_pathToSIOCFolder;

    auto lf_readIocpPort(TxtFileReader& reader, Uint16Par& port) -> void {
      if (const auto value{ gt_fromChars<uint16_t>(reader.findArgNumber(port.text_)) }; value && *value != 0) {
        port.value_ = *value;
        port.isSet_ = true;
      }
    }

    [[nodiscard]] auto lf_findSIOCFolderRecursive(
        std::filesystem::path const& directory, std::filesystem::path& result, std::stop_token stop) {
      for (auto const& entry : std::filesystem::recursive_directory_iterator(directory)) {
        if (stop.stop_requested()) {
          return false;
        }
        auto const& file{entry.path()};
        if (file.filename() == kSIOCPath && std::filesystem::is_directory(file)) {
          result = file;
          return true;
        }
      }
      return false;
    }

    [[nodiscard]] auto lf_tryDrives(std::filesystem::path const& pathtosiocfolder) {
      auto b{ false };
      for (auto const& c : l_valid_driveletters) {
        auto p{ pathtosiocfolder.string() };
        p[0] = c;  // replace question mark by a valid drive letter !
        if (TxtFileReader r; r.openFile(std::filesystem::path(p) / std::filesystem::path(kSiociniStr))) {
          l_pathToSIOCFolder = std::filesystem::path(p);
          b = true;
          break;
        }
      }
      return b;
    }

    [[nodiscard]] auto lf_getSIOCFolderQuick() {
      // check present and valid drives first, skip CD ROM, RAMDISK, REMOVABLE, REMOTE ...
      // loop over possible drives:
      const auto driveletters{ "CDEFGHIJKLMNOPQRSTUVWXYZ"s };
      for (const auto c : driveletters) {
        std::string d{ R"(?:\)" };
        d.erase(0, 1);
        d.insert(0, 1, c);
        if (GetDriveType(utf8_to_wide(d).c_str()) == static_cast<UINT>(DRIVE_FIXED)) {
          l_valid_driveletters.insert(c);
        }
      }
      std::vector<std::filesystem::path> paths;
      paths.emplace_back(kQuestionMarkDrive / kIOCardsPath / kSIOCPath);
      paths.emplace_back(kQuestionMarkDrive / kSIOCPath);
      if (const auto pf(gf_myProgramFilesPath()); !pf.empty()) {
        paths.emplace_back(pf / kIOCardsPath / kSIOCPath);
        paths.emplace_back(pf / kSIOCPath);
      }
      if (const auto pfx86(gf_myProgramFilesX86Path()); !pfx86.empty()) {
        paths.emplace_back(pfx86 / kIOCardsPath / kSIOCPath);
        paths.emplace_back(pfx86 / kSIOCPath);
      }
#pragma warning(push)
#pragma warning(push)
#pragma warning(disable:4834)
#pragma warning(disable:6031)
      std::ranges::find_if(std::as_const(paths), [](auto const& p) -> auto { return lf_tryDrives(p); });
#pragma warning(pop)
#pragma warning(pop)
      paths.clear();
      l_valid_driveletters.clear();
      auto t{ l_pathToSIOCFolder };
      l_pathToSIOCFolder.clear();
      return t;
    }

    [[nodiscard]] auto lf_getSIOCFolderSlow(std::stop_token stop) {
      std::filesystem::path res;
      std::list<std::string> drives;
      const auto driveletters{ "CDEFGHIJKLMNOPQRSTUVWXYZ"s };
      for (const auto c : driveletters) {
        if (stop.stop_requested()) {
          return std::filesystem::path{};
        }
        std::string d{ R"(?:\)" };
        d.erase(0, 1);
        d.insert(0, 1, c);
        if (GetDriveType(utf8_to_wide(d).c_str()) == static_cast<UINT>(DRIVE_FIXED)) {
          std::string ds{ R"(?:\)" };
          ds.erase(0, 1);
          ds.insert(0, 1, c);
          drives.push_back(ds);
        }
      }
      for (auto const& drive : drives) {
        if (stop.stop_requested()) {
          return std::filesystem::path{};
        }
        if (lf_findSIOCFolderRecursive(std::filesystem::path(drive), res, stop)
            && exists(res / kSiociniStr)) {
          break;
        }
      }
      return res;
    }

  } // namespace unnamed


  class IniFileReaders : public TxtFileReader {
  public:
    ~IniFileReaders() = default;
    virtual auto readParameters() -> SiocParameters const& = 0;

  protected:
    IniFileReaders() = default;
  };





  class SiocIniFileReader final : public IniFileReaders {
  public:
    explicit SiocIniFileReader(std::filesystem::path pathtosiocfolder)
      :
      pathtosiocfolder_{ std::move(pathtosiocfolder) } {
    }
    virtual ~SiocIniFileReader() = default;

    SiocIniFileReader(SiocIniFileReader const& v) = delete;
    auto operator=(SiocIniFileReader const& v) -> SiocIniFileReader& = delete;
    SiocIniFileReader(SiocIniFileReader && v) = delete;
    auto operator=(SiocIniFileReader && v) -> SiocIniFileReader& = delete;

    auto readParameters() -> SiocParameters const& override;

  private:
    const std::filesystem::path pathtosiocfolder_;
    SiocParameters siocpars_;
  };



  auto SiocIniFileReader::readParameters() -> SiocParameters const& {
    siocpars_.hostaddress.value_ = "127.0.0.1"s;  // by default, if sioc found at same pc as your program
    siocpars_.hostaddress.isSet_ = true;

    lf_readIocpPort(*this, siocpars_.port);

    if (const auto value{ findArgString(siocpars_.configfile.text_) }; !value.empty()) {
      auto configfile{ std::filesystem::path(value) };
      if (configfile.is_relative()) {
        configfile = (pathtosiocfolder_ / configfile).lexically_normal();
      }
      siocpars_.configfile.value_ = configfile.string();
      siocpars_.configfile.isSet_ = true;
    }
    return siocpars_;
  }







  class PSXseeconCfgFileReader final : public IniFileReaders {
  public:
    PSXseeconCfgFileReader() = default;
    virtual ~PSXseeconCfgFileReader() = default;

    PSXseeconCfgFileReader(PSXseeconCfgFileReader const& v) = delete;
    auto operator=(PSXseeconCfgFileReader const& v) -> PSXseeconCfgFileReader& = delete;
    PSXseeconCfgFileReader(PSXseeconCfgFileReader && v) = delete;
    auto operator=(PSXseeconCfgFileReader && v) -> PSXseeconCfgFileReader& = delete;

    auto readParameters() -> SiocParameters const& override;

  private:
    SiocParameters siocpars_;
  };

  [[nodiscard]] auto PSXseeconCfgFileReader::readParameters() -> SiocParameters const& {
    if (const auto h{ findArgIPaddress(siocpars_.hostaddress.text_) };
        !h.empty() && inet_addr(h.c_str()) != INADDR_NONE) {
      siocpars_.hostaddress.value_ = h;
      siocpars_.hostaddress.isSet_ = true;
    }
    lf_readIocpPort(*this, siocpars_.port);
    if (const auto s{ findArgString(siocpars_.configfile.text_) }; !s.empty()) {
      siocpars_.configfile.value_ = s;
      siocpars_.configfile.isSet_ = true;
    }
    return siocpars_;
  }

  namespace {

    auto lf_InfoIsMissing(std::string const& file) {
      return " information is missing in "s + file;
    }

    auto lf_WrongExtension() {
      return " has no "s + kSsiExt + " or "s + kLstExt + " extension"s;
    }

    auto lf_normalizeConfigFile(StringPar& configfile) -> bool {
      if (!configfile.isSet_) {
        return false;
      }
      auto path{ std::filesystem::path(configfile.value_) };
      const auto extension{ path.extension() };
      if (extension == kSsiExt) {
        return true;
      }
      if (extension != kLstExt) {
        return false;
      }
      configfile.value_ = path.replace_extension(kSsiExt).string();
      return true;
    }

    auto lf_complete(SiocParameters& p, std::string const& file) {
      if (!p.hostaddress.isSet_) {
        throw UserErrorException(14, p.hostaddress.text_ + lf_InfoIsMissing(file));
      }
      if (!p.port.isSet_) {
        throw UserErrorException(15, p.port.text_ + lf_InfoIsMissing(file));
      }
      if (!p.configfile.isSet_) {
        throw UserErrorException(16, p.configfile.text_ + lf_InfoIsMissing(file));
      }
      if (!lf_normalizeConfigFile(p.configfile)) {
        throw UserErrorException(17, p.configfile.value_ + lf_WrongExtension());
      }
    }

    [[nodiscard]] auto lf_fullAndFineCfg(SiocParameters& s) {
      return s.hostaddress.isSet_ && s.port.isSet_ && lf_normalizeConfigFile(s.configfile);
    }

    auto lf_merge(SiocParameters& cfgpar, SiocParameters& siocpar) {
      // Valid values from PSXseecon.cfg take precedence over sioc.ini.
      if (!cfgpar.hostaddress.isSet_) {
        cfgpar.hostaddress = siocpar.hostaddress;
      }
      if (siocpar.port.isSet_ && !cfgpar.port.isSet_) {
        cfgpar.port = siocpar.port;
      }
      if (!lf_normalizeConfigFile(cfgpar.configfile) && lf_normalizeConfigFile(siocpar.configfile)) {
        cfgpar.configfile = siocpar.configfile;
      }
    }

    [[nodiscard]] auto lf_get(IniFileReaders& ir, std::filesystem::path const& file) {
      if (ir.openFile(file)) {
        return std::make_unique<SiocParameters>(ir.readParameters());
      }
      return SiocParametersPtr{};
    }
  } // namespace unnamed

  [[nodiscard]] auto gf_determineSiocParameters(std::stop_token stop,
      std::optional<std::filesystem::path> siocFolder) -> SiocParametersPtr {
    if (stop.stop_requested()) {
      return {};
    }
    SiocParametersPtr result = nullptr;
    PSXseeconCfgFileReader cfg;
    auto cfgptr{ lf_get(cfg, gkProductNameCfgPath) };
    if (cfgptr && lf_fullAndFineCfg(*cfgptr)) {
      result = std::move(cfgptr); // don't look further for sioc.ini, because cfg has priority over sioc.ini
    } else {
      if (!siocFolder) {
        siocFolder = lf_getSIOCFolderQuick();
        if (siocFolder->empty() && !stop.stop_requested()) {
          siocFolder = lf_getSIOCFolderSlow(stop);
        }
      }
      if (stop.stop_requested()) {
        return {};
      }
      SiocIniFileReader sio(*siocFolder);
      auto sioptr{ lf_get(sio, *siocFolder / std::filesystem::path(kSiociniStr)) };
      if ((!cfgptr) && (!sioptr)) {
        throw UserErrorException(11, kSiociniStr + " and "s + gkProductNameCfgPath.string() + " not found"s);
      }
      if (!cfgptr) {
        lf_complete(*sioptr, kSiociniStr);
        result = std::move(sioptr);
      } else if (!sioptr) {
        lf_complete(*cfgptr, gkProductNameCfgPath.string());
        result = std::move(cfgptr);
      } else {
        lf_merge(*cfgptr, *sioptr);
        const std::string mergestring{ "merge of "s + kSiociniStr + " and  "s + gkProductNameCfgPath.string() };
        lf_complete(*cfgptr, mergestring);
        result = std::move(cfgptr);
      }
    }
    return result;
  }
}  // namespace nwk
