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
#include "main.hpp"
#include "siocparameters.hpp"
#include "support.hpp"
#include "txtfileio.hpp"
#include "utf8win.hpp"
#include "winapi.hpp"

#include <set>
#include <system_error>
#include <utility>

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

    [[nodiscard]] auto lf_isReadableIni(const std::filesystem::path& file) -> bool {
      std::error_code error;
      if (!std::filesystem::is_regular_file(file, error)) {
        return false;
      }
      try {
        TxtFileReader reader;
        return reader.openFile(file);
      } catch (const std::filesystem::filesystem_error&) {
        return false;
      }
    }

    [[nodiscard]] auto lf_tryDrives(std::filesystem::path const& pathtosiocfolder) {
      auto b{ false };
      for (auto const& c : l_valid_driveletters) {
        auto p{ pathtosiocfolder.string() };
        p[0] = c;  // replace question mark by a valid drive letter !
        if (lf_isReadableIni(std::filesystem::path(p) / kSiociniStr)) {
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

    [[nodiscard]] auto lf_findSiocIniOnFixedDrives(std::stop_token stop) -> std::filesystem::path {
      for (wchar_t drive = L'C'; drive <= L'Z' && !stop.stop_requested(); ++drive) {
        const wchar_t root[]{drive, L':', L'\\', L'\0'};
        if (GetDriveTypeW(root) == DRIVE_FIXED) {
          if (auto file = gf_findSiocIni(root, stop); !file.empty()) {
            return file;
          }
        }
      }
      return {};
    }

  } // namespace unnamed

  auto gf_findSiocIni(const std::filesystem::path& root, std::stop_token stop) -> std::filesystem::path {
    namespace fs = std::filesystem;
    std::vector<fs::path> pending{root};
    while (!pending.empty() && !stop.stop_requested()) {
      auto directory = std::move(pending.back());
      pending.pop_back();
      // Open directories independently so an error in one leaves its siblings available.
      std::error_code iterationError;
      for (fs::directory_iterator entry(directory, fs::directory_options::skip_permission_denied, iterationError), end;
           entry != end && !iterationError && !stop.stop_requested(); entry.increment(iterationError)) {
        std::error_code statusError;
        const auto& file = entry->path();
        // Inspect the entry itself so directory links and junctions are not followed.
        if (fs::is_directory(entry->symlink_status(statusError))) {
          pending.push_back(file);
        } else if (CompareStringOrdinal(file.filename().c_str(), -1, L"sioc.ini", -1, TRUE) == CSTR_EQUAL
                   && lf_isReadableIni(file)) {
          return file;
        }
      }
    }
    return {};
  }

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
    if (const auto h{ findArgIPaddress(siocpars_.hostaddress.text_) }; !h.empty()) {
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
      std::filesystem::path iniFile;
      if (siocFolder) {
        iniFile = *siocFolder / kSiociniStr;
      } else if (const auto folder = lf_getSIOCFolderQuick(); !folder.empty()) {
        iniFile = folder / kSiociniStr;
      } else {
        iniFile = lf_findSiocIniOnFixedDrives(stop);
        if (iniFile.empty()) {
          iniFile = kSiociniStr;
        }
      }
      if (stop.stop_requested()) {
        return {};
      }
      SiocIniFileReader sio(iniFile.parent_path());
      auto sioptr{ lf_get(sio, iniFile) };
      if (sioptr) {
        const auto fullPath = std::filesystem::absolute(iniFile).lexically_normal().make_preferred().u8string();
        g_log.line("Using SIOC configuration file "s + std::string(fullPath.begin(), fullPath.end()));
      }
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
