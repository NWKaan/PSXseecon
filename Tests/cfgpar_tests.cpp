#include "config_test_fixture.hpp"
#include "CfgPar.hpp"

#include <gsl/util>

namespace nwk {
  namespace {
    using CfgParTest = test::ConfigFileTest;

    TEST_F(CfgParTest, ReadsBoolIntAndStringValues) {
      writeConfig(" \tENABLED = 1 \t\n disabled = 0\n offset = -17\n path = settings=custom.ssi \t\n");
      CfgBool enabled{ "enabled", false };
      CfgBool disabled{ "Disabled", true };
      CfgInt offset{ "Offset", 0, -50, 50 };
      CfgString path{ "Path", "default.ssi" };

      enabled.readValue();
      disabled.readValue();
      offset.readValue();
      path.readValue();

      EXPECT_TRUE(*enabled);
      EXPECT_FALSE(*disabled);
      EXPECT_EQ(*offset, -17);
      EXPECT_EQ(*path, "settings=custom.ssi \t");
    }

    TEST_F(CfgParTest, MissingConfigFileKeepsCurrentValuesWithoutCreatingAFile) {
      CfgBool enabled{ "Enabled", true };
      CfgInt offset{ "Offset", 5, -50, 50 };
      CfgString path{ "Path", "default.ssi" };

      enabled.readValue();
      offset.readValue();
      path.readValue();
      EXPECT_TRUE(*enabled);
      EXPECT_EQ(*offset, 5);
      EXPECT_EQ(*path, "default.ssi");

      enabled.value_ = false;
      offset.value_ = -12;
      path.value_ = "previous.ssi";
      enabled.readValue();
      offset.readValue();
      path.readValue();

      EXPECT_FALSE(*enabled);
      EXPECT_EQ(*offset, -12);
      EXPECT_EQ(*path, "previous.ssi");
      EXPECT_FALSE(std::filesystem::exists(gkProductNameCfgPath));
    }

    TEST_F(CfgParTest, MissingKeysInAnExistingFileRestoreInitialValues) {
      for (const auto config : { "", "Other=123\n" }) {
        SCOPED_TRACE(config);
        writeConfig(config);
        CfgBool enabled{ "Enabled", true };
        CfgInt offset{ "Offset", 5, -50, 50 };
        CfgString path{ "Path", "default.ssi" };
        enabled.value_ = false;
        offset.value_ = -12;
        path.value_ = "previous.ssi";

        enabled.readValue();
        offset.readValue();
        path.readValue();

        EXPECT_TRUE(*enabled);
        EXPECT_EQ(*offset, 5);
        EXPECT_EQ(*path, "default.ssi");
      }
    }

    TEST_F(CfgParTest, EmptyOrMalformedValuesRestoreInitialValues) {
      for (const auto config : { "Enabled=\nOffset=\nPath=\n", "Enabled=true\nOffset=3x\nPath= \t\n" }) {
        SCOPED_TRACE(config);
        writeConfig(config);
        CfgBool enabled{ "Enabled", true };
        CfgInt offset{ "Offset", 5, -50, 50 };
        CfgString path{ "Path", "default.ssi" };
        enabled.value_ = false;
        offset.value_ = -12;
        path.value_ = "previous.ssi";

        enabled.readValue();
        offset.readValue();
        path.readValue();

        EXPECT_TRUE(*enabled);
        EXPECT_EQ(*offset, 5);
        EXPECT_EQ(*path, "default.ssi");
      }
    }

    TEST_F(CfgParTest, ReadingNumericOverflowKeepsThePreviousValueAndLogsTheError) {
      const std::filesystem::path log{ "cfg-test.log" };
      ASSERT_TRUE(g_log.openFile(log));
      CfgInt offset{ "Offset", 5, -50, 50 };
      offset.value_ = -12;

      for (const auto token : { "2147483648", "-2147483649" }) {
        SCOPED_TRACE(token);
        writeConfig(std::format("Offset={}\n", token));
        offset.readValue();
        EXPECT_EQ(*offset, -12);
      }
      g_log.closeFile();

      EXPECT_EQ(readFile(log),
        "read in value EXCEPTION 2147483648\nOffset=-12\n"
        "read in value EXCEPTION -2147483649\nOffset=-12\n");
    }

    TEST_F(CfgParTest, ClampsReadValuesToTheConfiguredIntegerRange) {
      CfgInt offset{ "Offset", 5, -10, 10 };

      writeConfig("Offset=-99");
      offset.readValue();
      EXPECT_EQ(*offset, -10);

      writeConfig("Offset=12");
      offset.readValue();
      EXPECT_EQ(*offset, 10);

      writeConfig("Offset=7");
      offset.readValue();
      EXPECT_EQ(*offset, 7);
    }

    TEST_F(CfgParTest, CreatesTheConfigFileAndRoundTripsAllValueTypes) {
      CfgBool enabled{ "Enabled", false };
      CfgInt offset{ "Offset", 0, -50, 50 };
      CfgString path{ "Path", "default.ssi" };
      EXPECT_FALSE(std::filesystem::exists(gkProductNameCfgPath));

      enabled.setValue(true);
      EXPECT_EQ(readFile(gkProductNameCfgPath), "Enabled=1");

      offset.setValue(-17);
      path.setValue("settings=custom.ssi");

      CfgBool savedEnabled{ "Enabled", false };
      CfgInt savedOffset{ "Offset", 0, -50, 50 };
      CfgString savedPath{ "Path", "default.ssi" };
      savedEnabled.readValue();
      savedOffset.readValue();
      savedPath.readValue();
      EXPECT_TRUE(*savedEnabled);
      EXPECT_EQ(*savedOffset, -17);
      EXPECT_EQ(*savedPath, "settings=custom.ssi");

      enabled.setValue(false);
      EXPECT_EQ(readFile(gkProductNameCfgPath), "Enabled=0\nOffset=-17\nPath=settings=custom.ssi");
      savedEnabled.readValue();
      EXPECT_FALSE(*savedEnabled);
    }

    TEST_F(CfgParTest, SavesTheClampedIntegerValue) {
      CfgInt offset{ "Offset", 0, -10, 10 };
      CfgInt savedOffset{ "Offset", 0, INT32_MIN, INT32_MAX };

      offset.setValue(-99);
      savedOffset.readValue();
      EXPECT_EQ(*offset, -10);
      EXPECT_EQ(*savedOffset, -10);

      offset.setValue(99);
      savedOffset.readValue();
      EXPECT_EQ(*offset, 10);
      EXPECT_EQ(*savedOffset, 10);
    }

    TEST_F(CfgParTest, ReplacesAnExistingKeyAndPreservesOtherSettings) {
      writeConfig("PortBackup=8092\n \tPort \t=9000\n# note\n");
      CfgInt port{ "Port", 0, 0, 65'535 };

      port.setValue(10747);

      EXPECT_EQ(readFile(gkProductNameCfgPath), "PortBackup=8092\nPort=10747\n# note\n");
    }

    TEST_F(CfgParTest, KeepsUnrelatedDuplicateKeysInTheirOriginalReadOrder) {
      writeConfig("# PSX connection\nPSX_HOSTADDRESS=192.168.1.20\n\n"
        "MAIN_WINDOW_X=400\nPSX_HOSTADDRESS=127.0.0.1\nPSX_HOSTADDRESS=127.0.0.1\n");
      CfgInt windowX{ "MAIN_WINDOW_X", 400, -30'000, 30'000 };

      windowX.setValue(250);

      EXPECT_EQ(readFile(gkProductNameCfgPath),
        "# PSX connection\nPSX_HOSTADDRESS=192.168.1.20\n\n"
        "MAIN_WINDOW_X=250\nPSX_HOSTADDRESS=127.0.0.1\nPSX_HOSTADDRESS=127.0.0.1\n");
      CfgString savedHost{ "PSX_HOSTADDRESS", "" };
      savedHost.readValue();
      EXPECT_EQ(*savedHost, "192.168.1.20");
    }

    TEST_F(CfgParTest, AppendsAMissingKeyAfterTheExistingLines) {
      constexpr std::string_view original = "Zebra=1\n\n# final comment";
      for (const std::string_view ending : { "", "\n" }) {
        SCOPED_TRACE(ending.size());
        writeConfig(std::string(original).append(ending), std::ios::binary);
        CfgInt port{ "Port", 0, 0, 65'535 };

        port.setValue(10747);

        EXPECT_EQ(readFile(gkProductNameCfgPath, std::ios::binary),
          std::string(original).append("\nPort=10747").append(ending));
      }
    }

    TEST_F(CfgParTest, PreservesMixedLineEndingsAndAnUnterminatedLastLine) {
      writeConfig("# settings\r\n\nPort=9000\nPortBackup=8092\r\n# final comment", std::ios::binary);
      CfgInt port{ "Port", 0, 0, 65'535 };

      port.setValue(10747);

      EXPECT_EQ(readFile(gkProductNameCfgPath, std::ios::binary),
        "# settings\r\n\nPort=10747\nPortBackup=8092\r\n# final comment");
    }

    TEST_F(CfgParTest, PreservesTheConfigWhenWritingTheTemporaryFileFails) {
      constexpr auto original = "Port=9000\n# note\n";
      const std::filesystem::path log{ "cfg-test.log" };
      writeConfig(original);
      ASSERT_TRUE(g_log.openFile(log));

      EXPECT_FALSE(gf_writeCfgFile(true, [](std::ostream& output) {
        output << "Port=10";
        output.setstate(std::ios::badbit);
      }));

      EXPECT_EQ(readFile(gkProductNameCfgPath), original);
      g_log.closeFile();
      EXPECT_NE(readFile(log).find("Could not finish writing the temporary file for PSXseecon.cfg"), std::string::npos);
      EXPECT_EQ(std::distance(std::filesystem::directory_iterator("."), std::filesystem::directory_iterator{}), 2);

      CfgInt port{ "Port", 0, 0, 65'535 };
      port.setValue(10747);
      EXPECT_EQ(readFile(gkProductNameCfgPath), "Port=10747\n# note\n");
    }

    TEST_F(CfgParTest, PreservesTheConfigAndRemovesTheTemporaryFileWhenReplacementIsBlocked) {
      constexpr auto original = "Port=9000\n# note\n";
      const std::filesystem::path log{ "cfg-test.log" };
      writeConfig(original);
      ASSERT_TRUE(g_log.openFile(log));
      CfgInt port{ "Port", 0, 0, 65'535 };
      {
        const auto handle = CreateFileW(gkProductNameCfgPath.c_str(), GENERIC_READ, FILE_SHARE_READ,
          nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        ASSERT_NE(handle, INVALID_HANDLE_VALUE);
        const auto closeHandle = gsl::finally([handle] { CloseHandle(handle); });

        EXPECT_NO_THROW(port.setValue(10747));
        EXPECT_EQ(readFile(gkProductNameCfgPath), original);
      }

      g_log.closeFile();
      EXPECT_NE(readFile(log).find("Could not replace PSXseecon.cfg"), std::string::npos);
      EXPECT_EQ(std::distance(std::filesystem::directory_iterator("."), std::filesystem::directory_iterator{}), 2);
    }

    TEST_F(CfgParTest, SavingReplacesAllSpellingsOfTheSameKey) {
      for (const auto config : { "# note\nPORT=8092\nPortBackup=4466\n", "# note\n\tPORT\t=8092\nPortBackup=4466\nport=9000\n" }) {
        SCOPED_TRACE(config);
        writeConfig(config);
        CfgInt port{ "Port", 0, 0, 65'535 };
        port.setValue(10747);

        CfgInt savedPort{ "PORT", 0, 0, 65'535 };
        savedPort.readValue();
        EXPECT_EQ(*savedPort, 10747);
        EXPECT_EQ(readFile(gkProductNameCfgPath), "# note\nPort=10747\nPortBackup=4466\n");
      }
    }
  }
}
