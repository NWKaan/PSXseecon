#include "config_test_fixture.hpp"
#include "exceptions.hpp"
#include "siocparameters.hpp"

#include <gsl/util>

namespace nwk {
  namespace {
    class IniFileReadersTest : public test::ConfigFileTest {
    protected:
      void SetUp() override {
        ASSERT_NO_FATAL_FAILURE(ConfigFileTest::SetUp());
        siocFolder_ = std::filesystem::current_path() / "SIOC";
        ASSERT_TRUE(std::filesystem::create_directory(siocFolder_));
      }

      void writeSiocIni(std::string_view contents) const {
        writeIniFile(siocFolder_ / "sioc.ini", contents);
      }

      void writeIniFile(const std::filesystem::path& path, std::string_view contents) const {
        std::ofstream file(path);
        file << contents;
        file.close();
        EXPECT_TRUE(file) << path;
      }

      auto readParameters() const -> SiocParametersPtr {
        return gf_determineSiocParameters({}, siocFolder_);
      }

      void expectParameters(std::string_view host, uint16_t port, const std::filesystem::path& config) const {
        const auto parameters = readParameters();
        ASSERT_NE(parameters, nullptr);
        EXPECT_TRUE(parameters->hostaddress.isSet_);
        EXPECT_TRUE(parameters->port.isSet_);
        EXPECT_TRUE(parameters->configfile.isSet_);
        EXPECT_EQ(*parameters->hostaddress, host);
        EXPECT_EQ(*parameters->port, port);
        EXPECT_EQ(std::filesystem::path{ *parameters->configfile }.make_preferred().string(),
          std::filesystem::path{ config }.make_preferred().string());
      }

      void expectUserError(int code, std::string_view details) const {
        try {
          static_cast<void>(readParameters());
          ADD_FAILURE() << "Expected UserErrorException " << code;
        } catch (const UserErrorException& exception) {
          const std::string_view message{ exception.what() };
          EXPECT_TRUE(message.starts_with(std::format("{}: ", code))) << message;
          EXPECT_NE(message.find(details), std::string_view::npos) << message;
        }
      }

      std::filesystem::path siocFolder_;
    };

    TEST_F(IniFileReadersTest, ReadsSiocIniAndResolvesDotRelativeLstPath) {
      writeSiocIni(" \tIoCp_PoRt = 8092 \t\nCONFIG_FILE=.\\panel.lst\n");

      expectParameters("127.0.0.1", 8092, siocFolder_ / "panel.ssi");
    }

    TEST_F(IniFileReadersTest, FindsAnIniFileUnderAnotherFolderNameAndIgnoresDirectoriesWithThatName) {
      const auto root = std::filesystem::current_path();
      ASSERT_TRUE(std::filesystem::create_directories(siocFolder_ / "sioc.ini"));
      const auto actual = root / "Hardware" / "IOCP profiles" / "SIOC.INI";
      ASSERT_TRUE(std::filesystem::create_directories(actual.parent_path()));
      writeIniFile(actual, "IOCP_port=8092\nCONFIG_FILE=panel.lst\n");

      const auto found = gf_findSiocIni(root, {});
      ASSERT_EQ(found, actual);
      const auto parameters = gf_determineSiocParameters({}, found.parent_path());
      ASSERT_NE(parameters, nullptr);
      EXPECT_EQ(*parameters->port, 8092);
      EXPECT_EQ(std::filesystem::path{ *parameters->configfile }, actual.parent_path() / "panel.ssi");
    }

    TEST_F(IniFileReadersTest, SearchContinuesAfterAnInaccessibleDirectory) {
      const auto root = std::filesystem::current_path();
      const auto blocked = siocFolder_ / "00-blocked";
      ASSERT_TRUE(std::filesystem::create_directory(blocked));
      writeIniFile(blocked / "sioc.ini", "IOCP_port=9000\nCONFIG_FILE=blocked.ssi\n");

      const auto handle = CreateFileW(blocked.c_str(), FILE_LIST_DIRECTORY, 0,
        nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
      ASSERT_NE(handle, INVALID_HANDLE_VALUE) << GetLastError();
      const auto close = gsl::finally([handle] { CloseHandle(handle); });
      std::error_code error;
      const std::filesystem::directory_iterator denied(blocked, error);
      ASSERT_TRUE(error) << "The test directory must be inaccessible";

      EXPECT_TRUE(gf_findSiocIni(root, {}).empty());
      const auto actual = siocFolder_ / "01-readable" / "sioc.ini";
      ASSERT_TRUE(std::filesystem::create_directory(actual.parent_path()));
      writeIniFile(actual, "IOCP_port=8092\nCONFIG_FILE=panel.ssi\n");
      EXPECT_EQ(gf_findSiocIni(root, {}), actual);
    }

    TEST_F(IniFileReadersTest, SearchContinuesAfterAnUnreadableIniFile) {
      const auto root = std::filesystem::current_path();
      writeSiocIni("IOCP_port=9000\nCONFIG_FILE=blocked.ssi\n");
      const auto blocked = siocFolder_ / "sioc.ini";
      const auto handle = CreateFileW(blocked.c_str(), GENERIC_READ, 0,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
      ASSERT_NE(handle, INVALID_HANDLE_VALUE) << GetLastError();
      const auto close = gsl::finally([handle] { CloseHandle(handle); });

      EXPECT_TRUE(gf_findSiocIni(root, {}).empty());
      const auto actual = root / "Other installation" / "sioc.ini";
      ASSERT_TRUE(std::filesystem::create_directory(actual.parent_path()));
      writeIniFile(actual, "IOCP_port=8092\nCONFIG_FILE=panel.ssi\n");
      EXPECT_EQ(gf_findSiocIni(root, {}), actual);
    }

    TEST_F(IniFileReadersTest, CancelledFileSearchReturnsNoIniEvenWhenOneExists) {
      writeSiocIni("IOCP_port=8092\nCONFIG_FILE=panel.ssi\n");
      std::stop_source stop;
      stop.request_stop();
      EXPECT_TRUE(gf_findSiocIni(std::filesystem::current_path(), stop.get_token()).empty());
    }

    TEST_F(IniFileReadersTest, ResolvesRelativeIniPathsAndKeepsAbsolutePaths) {
      writeSiocIni("IOCP_port=8092\nCONFIG_FILE=panel.ssi\n");
      expectParameters("127.0.0.1", 8092, siocFolder_ / "panel.ssi");

      writeSiocIni("IOCP_port=8092\nCONFIG_FILE=..\\profiles\\panel.ssi\n");
      const auto profile = siocFolder_.parent_path() / "profiles" / "panel.ssi";
      expectParameters("127.0.0.1", 8092, profile);

      writeSiocIni(std::format("IOCP_port=8092\nCONFIG_FILE={}\n", profile.string()));
      expectParameters("127.0.0.1", 8092, profile);
    }

    TEST_F(IniFileReadersTest, CompleteCfgTakesPriorityOverSiocIni) {
      writeConfig("iocp_hostaddress=192.168.1.25\nIOCP_port=9000\nConfig_File=preferred.lst\n");
      writeSiocIni("IOCP_port=8092\nCONFIG_FILE=fallback.ssi\n");
      ASSERT_TRUE(g_log.openFile("Log.txt"));

      expectParameters("192.168.1.25", 9000, "preferred.ssi");

      g_log.closeFile();
      EXPECT_EQ(readFile("Log.txt").find("Using SIOC configuration file "), std::string::npos);
    }

    TEST_F(IniFileReadersTest, LogsTheFullPathOfTheIniUsedForMissingCfgSettings) {
      const auto folder = std::filesystem::current_path() / "IOCP profiles";
      ASSERT_TRUE(std::filesystem::create_directory(folder));
      const auto iniFile = folder / "sioc.ini";
      writeIniFile(iniFile, "IOCP_port=8092\nCONFIG_FILE=panel.ssi\n");
      writeSiocIni("IOCP_port=9000\nCONFIG_FILE=unused.ssi\n");
      writeConfig("IOCP_HOSTADDRESS=192.168.1.25\n");
      ASSERT_TRUE(g_log.openFile("Log.txt"));

      const auto relativeFolder = siocFolder_.filename() / ".." / folder.filename();
      const auto parameters = gf_determineSiocParameters({}, relativeFolder);
      ASSERT_NE(parameters, nullptr);
      EXPECT_EQ(*parameters->hostaddress, "192.168.1.25");
      EXPECT_EQ(*parameters->port, 8092);

      g_log.closeFile();
      const auto log = readFile("Log.txt");
      EXPECT_NE(log.find("Using SIOC configuration file " + iniFile.string() + "\n"), std::string::npos);
      EXPECT_EQ(log.find((siocFolder_ / "sioc.ini").string()), std::string::npos);
    }

    TEST_F(IniFileReadersTest, UsesSiocIniOnlyForTheMissingCfgFields) {
      writeConfig("IOCP_HOSTADDRESS=192.168.1.25\n");
      writeSiocIni("IOCP_port=8092\nCONFIG_FILE=fallback.lst\n");
      expectParameters("192.168.1.25", 8092, siocFolder_ / "fallback.ssi");

      writeConfig("IOCP_port=9000\nCONFIG_FILE=preferred.ssi\n");
      expectParameters("127.0.0.1", 9000, "preferred.ssi");
    }

    TEST_F(IniFileReadersTest, FallsBackToSiocIniForInvalidCfgHostsAndPorts) {
      writeSiocIni("IOCP_port=8092\nCONFIG_FILE=fallback.ssi\n");
      for (const auto host : { "localhost", "999.168.1.25", "255.255.255.255" }) {
        for (const auto port : { "invalid", "0", "-1", "65536", "2147483648" }) {
          SCOPED_TRACE(host);
          SCOPED_TRACE(port);
          writeConfig(std::format("IOCP_HOSTADDRESS={}\nIOCP_port={}\nCONFIG_FILE=preferred.ssi\n", host, port));
          expectParameters("127.0.0.1", 8092, "preferred.ssi");
        }
      }
    }

    TEST_F(IniFileReadersTest, FallsBackToTheIniFileForAnUnsupportedCfgExtension) {
      writeConfig("IOCP_HOSTADDRESS=192.168.1.25\nIOCP_port=9000\nCONFIG_FILE=profiles.lst\\panel.txt\n");
      writeSiocIni("IOCP_port=8092\nCONFIG_FILE=fallback.lst\n");

      expectParameters("192.168.1.25", 9000, siocFolder_ / "fallback.ssi");
    }

    TEST_F(IniFileReadersTest, ConvertsOnlyTheLstFilenameExtension) {
      writeConfig("IOCP_HOSTADDRESS=127.0.0.1\nIOCP_port=8092\nCONFIG_FILE=profiles.lst\\panel.lst\n");

      expectParameters("127.0.0.1", 8092, "profiles.lst\\panel.ssi");
    }

    TEST_F(IniFileReadersTest, AcceptsTheFirstAndLastValidTcpPorts) {
      for (const uint16_t port : { uint16_t{ 1 }, uint16_t{ 65535 } }) {
        SCOPED_TRACE(port);
        writeConfig(std::format("IOCP_HOSTADDRESS=127.0.0.1\nIOCP_port={}\nCONFIG_FILE=preferred.ssi\n", port));
        expectParameters("127.0.0.1", port, "preferred.ssi");
      }
    }

    TEST_F(IniFileReadersTest, ReportsWhenBothConfigurationFilesAreMissing) {
      expectUserError(11, "sioc.ini and PSXseecon.cfg not found");
    }

    TEST_F(IniFileReadersTest, ReportsMissingOrInvalidIniFieldsWhenNoCfgValueIsAvailable) {
      for (const auto config : { "CONFIG_FILE=panel.ssi\n", "IOCP_port=0\nCONFIG_FILE=panel.ssi\n",
        "IOCP_port=65536\nCONFIG_FILE=panel.ssi\n" }) {
        SCOPED_TRACE(config);
        writeSiocIni(config);
        expectUserError(15, "IOCP_port");
      }

      writeSiocIni("IOCP_port=8092\n");
      expectUserError(16, "CONFIG_FILE");
    }

    TEST_F(IniFileReadersTest, ReportsUnsupportedFileExtensionsWithoutAValidFallback) {
      writeConfig("IOCP_HOSTADDRESS=127.0.0.1\nIOCP_port=8092\nCONFIG_FILE=preferred.txt\n");

      expectUserError(17, "preferred.txt");
    }

    TEST_F(IniFileReadersTest, CancelledSearchReturnsNoParameters) {
      writeConfig("IOCP_HOSTADDRESS=127.0.0.1\nIOCP_port=8092\nCONFIG_FILE=preferred.ssi\n");
      std::stop_source stop;
      stop.request_stop();

      EXPECT_EQ(gf_determineSiocParameters(stop.get_token()), nullptr);
    }
  }
}
