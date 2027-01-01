#include "config_test_fixture.hpp"
#include "readcfg.hpp"

namespace nwk {
  namespace {
    class ReadCfgTest : public test::ConfigFileTest {
    protected:
      void SetUp() override {
        ASSERT_NO_FATAL_FAILURE(ConfigFileTest::SetUp());
        gf_initReadCfg();
      }

      void TearDown() override {
        gf_initReadCfg();
        ConfigFileTest::TearDown();
      }

      void expectStartupDefaults() const {
        EXPECT_EQ(*g_CfgPSXHostAddress, "127.0.0.1");
        EXPECT_EQ(g_CfgPSXPort, 10'747);
        EXPECT_TRUE(g_CfgPSXClientId.empty());
        EXPECT_TRUE(g_CfgPSXClientDescription.empty());
        EXPECT_FALSE(*g_CfgListSiocVars);
        EXPECT_FALSE(*g_CfgMONITOR_PSX_IN_Qh);
        EXPECT_FALSE(*g_CfgMONITOR_PSX_IN_Qi);
        EXPECT_FALSE(*g_CfgMONITOR_PSX_IN_Qs);
        EXPECT_FALSE(*g_CfgMONITOR_SIOC_IN);
        EXPECT_TRUE(*g_cfgDominance);
        EXPECT_TRUE(*g_CfgDualRCPLeft);
        EXPECT_FALSE(*g_CfgSquawkAsInt);
        EXPECT_FALSE(*g_CfgInvertMcpTurnHdg);
        EXPECT_FALSE(g_CfgCduScreen);
        EXPECT_FALSE(*g_CfgCduLScreen);
        EXPECT_FALSE(*g_CfgCduCScreen);
        EXPECT_FALSE(*g_CfgCduRScreen);
        EXPECT_TRUE(*g_CfgCduBold);
        EXPECT_EQ(*g_CfgPSXseeconAsCduWindowWidth, 900);
        EXPECT_EQ(*g_CfgCduScreenWidth, 620);
        EXPECT_EQ(*g_CfgFontSize, 44);
        EXPECT_EQ(*g_CfgCduColorG, 205);

        EXPECT_TRUE(gf_isQhvarlist(78));
        EXPECT_TRUE(gf_isQhvarlist(79));
        EXPECT_TRUE(gf_isQivarlist(33));
        EXPECT_TRUE(gf_isQivarlist(34));
        EXPECT_TRUE(gf_isQsvarlist(458));
        EXPECT_TRUE(gf_isQsvarlist(459));
        EXPECT_TRUE(g_blacklist_vars.empty());
        EXPECT_TRUE(g_whitelist_vars.empty());
      }
    };

    TEST_F(ReadCfgTest, UsesStartupDefaultsWhenTheConfigFileIsMissing) {
      gf_getCfgData();

      expectStartupDefaults();
      EXPECT_FALSE(std::filesystem::exists(gkProductNameCfgPath));
    }

    TEST_F(ReadCfgTest, UsesStartupDefaultsWhenTheConfigFileIsEmpty) {
      writeConfig("");
      gf_getCfgData();

      expectStartupDefaults();
      EXPECT_EQ(readFile(gkProductNameCfgPath), "");
    }

    TEST_F(ReadCfgTest, ReadsSiocVariableListSettingAsAnOptIn) {
      writeConfig("LIST_SIOC_VARS=1\n");
      gf_getCfgData();
      EXPECT_TRUE(*g_CfgListSiocVars);

      writeConfig("LIST_SIOC_VARS=0\n");
      gf_getCfgData();
      EXPECT_FALSE(*g_CfgListSiocVars);

      writeConfig("LIST_SIOC_VARS=1\n");
      gf_getCfgData();
      ASSERT_TRUE(*g_CfgListSiocVars);

      writeConfig("LIST_SIOC_VARS=yes\n");
      gf_getCfgData();
      EXPECT_FALSE(*g_CfgListSiocVars);
    }

    TEST_F(ReadCfgTest, ReadsHostMonitoringDominanceAndEncoderSettings) {
      writeConfig(" \tpsx_HOSTaddress \t= 192.168.1.25 \t\n"
        "MONITOR_PSX_IN_Qh=1\nMONITOR_PSX_IN_Qi=1\nMONITOR_PSX_OUT=1\nMONITOR_SIOC_IN=1\n"
        "DOMINANCE=0\nQI_DOMINANCE=0\nAUTOBRAKES_DOMINANT=0\nDUAL_ENCODER_RCPC=0\nSQUAWK_AS_INT=1\n"
        "InvertMcpTurnHdg=1\nInvertMcpTurnAlt=1\nInvertAbsStbyIasBug3=1\n");
      gf_getCfgData();

      EXPECT_EQ(*g_CfgPSXHostAddress, "192.168.1.25");
      EXPECT_TRUE(*g_CfgMONITOR_PSX_IN_Qh);
      EXPECT_TRUE(*g_CfgMONITOR_PSX_IN_Qi);
      EXPECT_TRUE(*g_CfgMONITOR_PSX_OUT);
      EXPECT_TRUE(*g_CfgMONITOR_SIOC_IN);
      EXPECT_FALSE(*g_cfgDominance);
      EXPECT_FALSE(*g_cfgQiDominance);
      EXPECT_FALSE(*g_cfgAutobrakesDominant);
      EXPECT_FALSE(*g_CfgDualRCPCenter);
      EXPECT_TRUE(*g_CfgSquawkAsInt);
      EXPECT_TRUE(*g_CfgInvertMcpTurnHdg);
      EXPECT_TRUE(*g_CfgInvertMcpTurnAlt);
      EXPECT_TRUE(*g_CfgInvertAbsStbyIasBug3);
      EXPECT_FALSE(*g_CfgMONITOR_PSX_IN_Qs);
      EXPECT_TRUE(*g_CfgDualRCPLeft);
    }

    TEST_F(ReadCfgTest, ValidatesAllPsxAddressOctetsAndFallsBackToLocalhost) {
      for (const auto invalid : { "256.0.0.1", "127.256.0.1", "127.0.256.1", "127.0.0.256",
        "255.255.255.255" }) {
        SCOPED_TRACE(invalid);
        writeConfig("PSX_HOSTADDRESS=192.168.1.255\n");
        gf_getCfgData();
        ASSERT_EQ(*g_CfgPSXHostAddress, "192.168.1.255");

        writeConfig(std::format("PSX_HOSTADDRESS={}\n", invalid));
        gf_getCfgData();
        EXPECT_EQ(*g_CfgPSXHostAddress, "127.0.0.1");
      }
    }

    TEST_F(ReadCfgTest, AcceptsNonDefaultPsxPortsAndBothTcpPortBoundaries) {
      for (const auto port : { 1, 10'748, 65'535 }) {
        SCOPED_TRACE(port);
        writeConfig(std::format(" \tpsx_Port \t= {} \t\n", port));
        gf_getCfgData();
        EXPECT_EQ(g_CfgPSXPort, port);
      }
    }

    TEST_F(ReadCfgTest, UsesTheDefaultPsxPortWhenTheSettingIsRemoved) {
      writeConfig("PSX_PORT=10748\n");
      gf_getCfgData();
      ASSERT_EQ(g_CfgPSXPort, 10'748);

      writeConfig("PSX_HOSTADDRESS=192.168.1.25\n");
      gf_getCfgData();
      EXPECT_EQ(g_CfgPSXPort, 10'747);
      EXPECT_EQ(*g_CfgPSXHostAddress, "192.168.1.25");
    }

    TEST_F(ReadCfgTest, ReadsOptionalPsxClientIdentityFieldsIndependently) {
      writeConfig(" psx_client_id = PSC1 \t\nPSX_CLIENT_DESCRIPTION= PSXseecon: Captain \t\n");
      gf_getCfgData();
      EXPECT_EQ(g_CfgPSXClientId, "PSC1");
      EXPECT_EQ(g_CfgPSXClientDescription, "PSXseecon: Captain");

      writeConfig("PSX_CLIENT_DESCRIPTION=PSXseecon First Officer\n");
      gf_getCfgData();
      EXPECT_TRUE(g_CfgPSXClientId.empty());
      EXPECT_EQ(g_CfgPSXClientDescription, "PSXseecon First Officer");

      writeConfig("PSX_CLIENT_ID=PSC2\nPSX_CLIENT_DESCRIPTION=  \t\n");
      gf_getCfgData();
      EXPECT_EQ(g_CfgPSXClientId, "PSC2");
      EXPECT_TRUE(g_CfgPSXClientDescription.empty());
    }

    TEST_F(ReadCfgTest, IgnoresAColonInTheClientIdAndControlCharactersInEitherField) {
      writeConfig("PSX_CLIENT_ID=PSC:1\nPSX_CLIENT_DESCRIPTION=PSXseecon Captain\n");
      gf_getCfgData();
      EXPECT_TRUE(g_CfgPSXClientId.empty());
      EXPECT_EQ(g_CfgPSXClientDescription, "PSXseecon Captain");

      writeConfig("PSX_CLIENT_ID=PSC\t1\nPSX_CLIENT_DESCRIPTION=PSXseecon\tCaptain\n");
      gf_getCfgData();
      EXPECT_TRUE(g_CfgPSXClientId.empty());
      EXPECT_TRUE(g_CfgPSXClientDescription.empty());
    }

    TEST_F(ReadCfgTest, UsesTheDefaultPsxPortWhenTheSettingIsInvalid) {
      for (const auto invalid : { "", " \t", "0", "-1", "65536", "99999999999", "abc", "10748x", "10.5" }) {
        SCOPED_TRACE(invalid);
        writeConfig("PSX_PORT=10748\n");
        gf_getCfgData();
        ASSERT_EQ(g_CfgPSXPort, 10'748);

        writeConfig(std::format("PSX_PORT={}\n", invalid));
        gf_getCfgData();
        EXPECT_EQ(g_CfgPSXPort, 10'747);
      }
    }

    TEST_F(ReadCfgTest, UsesDefaultsForMissingAndMalformedSettingsInAPartialFile) {
      writeConfig("PSX_HOSTADDRESS=127.0.x.1\n"
        "MONITOR_SIOC_OUT=on\nDOMINANCE=yes\nDUAL_ENCODER_RCPL=-1\n"
        "CDU_R=1\nLCD_CDU=-1\nCDU_BOLD=01\nCDU_HEIGHT= \t\nCDU_FONTSIZE=12x\n"
        "CDU_COLOR_G=99999999999\n");
      gf_getCfgData();

      EXPECT_EQ(*g_CfgPSXHostAddress, "127.0.0.1");
      EXPECT_FALSE(*g_CfgMONITOR_SIOC_OUT);
      EXPECT_TRUE(*g_cfgDominance);
      EXPECT_TRUE(*g_CfgDualRCPLeft);
      EXPECT_TRUE(*g_CfgDualRCPRight);

      EXPECT_TRUE(g_CfgCduScreen);
      EXPECT_TRUE(*g_CfgCduRScreen);
      EXPECT_FALSE(*g_CfgLCDCdu);
      EXPECT_TRUE(*g_CfgCduBold);
      EXPECT_EQ(*g_CfgCduScreenHeight, 510);
      EXPECT_EQ(*g_CfgCduScreenWidth, 620);
      EXPECT_EQ(*g_CfgFontSize, 44);
      EXPECT_EQ(*g_CfgCduColorG, 205);
    }

    TEST_F(ReadCfgTest, SelectsLeftCduAndReadsAndClampsDisplaySettings) {
      writeConfig("CDU_L=1\nCDU_C=1\nCDU_R=1\nLCD_CDU=1\nCDU_BOLD=0\nCDU_BORDER=0\n"
        "PSXSEECON_AS_CDU_WIDTH=1100\nPSXSEECON_AS_CDU_HEIGHT=500\n"
        "CDU_WIDTH=100\nCDU_HEIGHT=1500\nCDU_X_OFFSET=275\nCDU_Y_OFFSET=-2\n"
        "CDU_FONTSIZE=60\nCDU_SMALL_FONT_Y_OFFSET=25\nCDU_COLOR_R=-1\nCDU_COLOR_G=120\nCDU_COLOR_B=256\n");
      gf_getCfgData();

      EXPECT_TRUE(g_CfgCduScreen);
      EXPECT_TRUE(*g_CfgCduLScreen);
      EXPECT_FALSE(*g_CfgCduCScreen);
      EXPECT_FALSE(*g_CfgCduRScreen);
      EXPECT_TRUE(*g_CfgLCDCdu);
      EXPECT_FALSE(*g_CfgCduBold);
      EXPECT_FALSE(*g_CfgCduBorder);
      EXPECT_EQ(*g_CfgPSXseeconAsCduWindowWidth, 1100);
      EXPECT_EQ(*g_CfgPSXseeconAsCduWindowHeight, 500);
      EXPECT_EQ(*g_CfgCduScreenWidth, 200);
      EXPECT_EQ(*g_CfgCduScreenHeight, 1000);
      EXPECT_EQ(*g_CfgCduScreenX, 275);
      EXPECT_EQ(*g_CfgCduScreenY, 0);
      EXPECT_EQ(*g_CfgFontSize, 60);
      EXPECT_EQ(*g_CfgSmallFontYOffset, 18);
      EXPECT_EQ(*g_CfgCduColorR, 0);
      EXPECT_EQ(*g_CfgCduColorG, 120);
      EXPECT_EQ(*g_CfgCduColorB, 255);
    }

    TEST_F(ReadCfgTest, SelectsCenterBeforeRightWhenLeftIsDisabled) {
      writeConfig("CDU_L=0\nCDU_C=1\nCDU_R=1\n");
      gf_getCfgData();

      EXPECT_TRUE(g_CfgCduScreen);
      EXPECT_FALSE(*g_CfgCduLScreen);
      EXPECT_TRUE(*g_CfgCduCScreen);
      EXPECT_FALSE(*g_CfgCduRScreen);
    }

    TEST_F(ReadCfgTest, LoadsMonitorFiltersAndQcodeLists) {
      writeConfig("Qh_VarList=0,78,430,-1,431\n"
        "Qi_VarList=0,33,274,-1,275\n"
        "Qs_VarList=0,458,561,-1,562\n"
        "BLACKLIST=1078,2033,1078\nWHITELIST=1079,2034\n");
      gf_getCfgData();

      EXPECT_TRUE(gf_isQhvarlist(0));
      EXPECT_TRUE(gf_isQhvarlist(78));
      EXPECT_TRUE(gf_isQhvarlist(430));
      EXPECT_FALSE(gf_isQhvarlist(79));
      EXPECT_FALSE(gf_isQhvarlist(431));

      EXPECT_TRUE(gf_isQivarlist(0));
      EXPECT_TRUE(gf_isQivarlist(33));
      EXPECT_TRUE(gf_isQivarlist(274));
      EXPECT_FALSE(gf_isQivarlist(34));
      EXPECT_FALSE(gf_isQivarlist(275));

      EXPECT_TRUE(gf_isQsvarlist(0));
      EXPECT_TRUE(gf_isQsvarlist(458));
      EXPECT_TRUE(gf_isQsvarlist(561));
      EXPECT_FALSE(gf_isQsvarlist(459));
      EXPECT_FALSE(gf_isQsvarlist(562));

      const QcodeSet expectedBlacklist{ Qcode::Qh78, Qcode::Qi33 };
      const QcodeSet expectedWhitelist{ Qcode::Qh79, Qcode::Qi34 };
      EXPECT_EQ(g_blacklist_vars, expectedBlacklist);
      EXPECT_EQ(g_whitelist_vars, expectedWhitelist);
    }

    TEST_F(ReadCfgTest, SkipsMalformedListEntriesAndContinuesLoading) {
      writeConfig("Qh_VarList=78, bad , 79 \t,2147483648\n"
        "Qi_VarList=bad, ,\t\n"
        "Qs_VarList=458,,460\n"
        "BLACKLIST=bad, 1078\nWHITELIST=2033, bad\n"
        "CDU_R=1\nCDU_FONTSIZE=50\n");
      gf_getCfgData();

      EXPECT_TRUE(gf_isQhvarlist(78));
      EXPECT_TRUE(gf_isQhvarlist(79));
      EXPECT_FALSE(gf_isQhvarlist(80));
      EXPECT_TRUE(gf_isQivarlist(33));
      EXPECT_TRUE(gf_isQivarlist(34));
      EXPECT_TRUE(gf_isQsvarlist(458));
      EXPECT_TRUE(gf_isQsvarlist(460));
      EXPECT_FALSE(gf_isQsvarlist(459));
      EXPECT_EQ(g_blacklist_vars, QcodeSet{ Qcode::Qh78 });
      EXPECT_EQ(g_whitelist_vars, QcodeSet{ Qcode::Qi33 });
      EXPECT_TRUE(*g_CfgCduRScreen);
      EXPECT_EQ(*g_CfgFontSize, 50);
    }

    TEST_F(ReadCfgTest, InvalidOccduModeKeepsLoadingCduSettings) {
      writeConfig("OCCDU=2147483648\nCDU_C=1\nCDU_FONTSIZE=50\n");
      gf_getCfgData();

      EXPECT_TRUE(g_CfgCduScreen);
      EXPECT_TRUE(*g_CfgCduCScreen);
      EXPECT_EQ(*g_CfgFontSize, 50);
    }

    TEST_F(ReadCfgTest, ReinitializingClearsPreviousCduSelectionAndFilters) {
      writeConfig("PSX_HOSTADDRESS=192.168.1.25\nCDU_C=1\n"
        "Qh_VarList=78\nQi_VarList=33\nQs_VarList=458\n"
        "BLACKLIST=1078\nWHITELIST=2033\n");
      gf_getCfgData();
      ASSERT_TRUE(g_CfgCduScreen);
      EXPECT_FALSE(gf_isQhvarlist(79));
      EXPECT_FALSE(gf_isQivarlist(34));
      EXPECT_FALSE(gf_isQsvarlist(459));
      EXPECT_FALSE(g_blacklist_vars.empty());
      EXPECT_FALSE(g_whitelist_vars.empty());

      ASSERT_TRUE(std::filesystem::remove(gkProductNameCfgPath));
      gf_initReadCfg();
      gf_getCfgData();

      expectStartupDefaults();
    }
  }
}
