#include <stdafx.hpp>
#include "exceptions.hpp"
#include "readcfg.hpp"
#include "varpool.hpp"
#include "vars.hpp"

#include <gtest/gtest.h>

namespace nwk {
  namespace {
    class VarPoolTest : public testing::Test {
    protected:
      void SetUp() override {
        gf_initReadCfg();
      }

      void TearDown() override {
        gf_initReadCfg();
      }

      VarPool pool_;
    };

    TEST_F(VarPoolTest, StartsEmpty) {
      EXPECT_EQ(pool_.getNumberOfVars(), 0U);
      EXPECT_EQ(pool_.getVarPtr(Qcode::Qh78), nullptr);
      EXPECT_TRUE(pool_.getInicio().empty());
      EXPECT_TRUE(pool_.getInicioPsx().empty());
      EXPECT_TRUE(pool_.getVarNumbersForLog().empty());
    }

    TEST_F(VarPoolTest, LooksUpConfiguredVariablesAndDropsUnconfiguredOnes) {
      QcodeSet configured{ Qcode::Qh78, Qcode::Qi33, Qcode::Qi219 };
      pool_.preparePool(configured);
      const auto headingControl = pool_.getVarPtr(Qcode::Qh78);
      ASSERT_NE(headingControl, nullptr);
      ASSERT_NE(pool_.getVarPtr(Qcode::Qh79), nullptr);

      pool_.configurePool(configured);

      EXPECT_EQ(pool_.getVarPtr(Qcode::Qh78), headingControl);
      EXPECT_EQ(headingControl->getQcode(), Qcode::Qh78);
      EXPECT_EQ(headingControl->getName(), "McpTurnHdg");
      EXPECT_FALSE(headingControl->isInfoVar());

      const auto headingDisplay = pool_.getVarPtr(Qcode::Qi33);
      ASSERT_NE(headingDisplay, nullptr);
      EXPECT_EQ(headingDisplay->getQcode(), Qcode::Qi33);
      EXPECT_EQ(headingDisplay->getName(), "McpWdoHdg");
      EXPECT_TRUE(headingDisplay->isInfoVar());
      EXPECT_EQ(pool_.getVarPtr(Qcode::Qh79), nullptr);

      const QcodeSet expectedSioc{ Qcode::Qh78 };
      const QcodeSet expectedPsx{ Qcode::Qh78, Qcode::Qi33, Qcode::Qi219 };
      EXPECT_EQ(pool_.getNumberOfVars(), 3U);
      EXPECT_EQ(pool_.getInicio(), expectedSioc);
      EXPECT_EQ(pool_.getInicioPsx(), expectedPsx);
    }

    TEST_F(VarPoolTest, RegistersInformationVariablesOnlyWithPsx) {
      const QcodeSet displays{ Qcode::Qi33, Qcode::Qi219 };
      pool_.configurePool(displays);

      EXPECT_EQ(pool_.getNumberOfVars(), 2U);
      EXPECT_TRUE(pool_.getInicio().empty());
      EXPECT_EQ(pool_.getInicioPsx(), displays);
    }

    TEST_F(VarPoolTest, RegistersStandaloneControlsWithBothClients) {
      const QcodeSet controls{ Qcode::Qh78, Qcode::Qh79 };
      pool_.configurePool(controls);

      EXPECT_EQ(pool_.getNumberOfVars(), 2U);
      EXPECT_EQ(pool_.getInicio(), controls);
      EXPECT_EQ(pool_.getInicioPsx(), controls);
    }

    TEST_F(VarPoolTest, RegistersOnlyTheControllersNeededBySelectedTerminalsWithPsx) {
      QcodeSet configured{ Qcode::TcasPanOff, Qcode::TcasPanOn, Qcode::AcpRotSelVHF_L_L, Qcode::Qi219 };
      pool_.preparePool(configured);
      pool_.configurePool(configured);

      const QcodeSet expectedSioc{ Qcode::TcasPanOff, Qcode::TcasPanOn, Qcode::AcpRotSelVHF_L_L };
      const QcodeSet expectedPsx{
        Qcode::TcasPanOff, Qcode::TcasPanOn, Qcode::AcpRotSelVHF_L_L, Qcode::Qi219, Qcode::Qs117, Qcode::Qs113
      };
      EXPECT_EQ(pool_.getInicio(), expectedSioc);
      EXPECT_EQ(pool_.getInicioPsx(), expectedPsx);
      EXPECT_EQ(pool_.getNumberOfVars(), 4U);
      EXPECT_NE(pool_.getVarPtr(Qcode::Qs117), nullptr);
      EXPECT_NE(pool_.getVarPtr(Qcode::Qs113), nullptr);
      EXPECT_EQ(pool_.getVarPtr(Qcode::Qs114), nullptr);
      EXPECT_EQ(pool_.getVarPtr(Qcode::TcasPanL), nullptr);
    }

    TEST_F(VarPoolTest, FiltersADirectInternalQhRegistrationWithoutASelectedTerminal) {
      QcodeSet configured{ Qcode::Qh224, Qcode::Qh78, Qcode::Qi33 };
      pool_.preparePool(configured);

      const QcodeSet expectedPsx{ Qcode::Qh78, Qcode::Qi33 };
      ASSERT_EQ(configured, expectedPsx);
      pool_.configurePool(configured);

      const QcodeSet expectedSioc{ Qcode::Qh78 };
      EXPECT_EQ(pool_.getInicio(), expectedSioc);
      EXPECT_EQ(pool_.getInicioPsx(), expectedPsx);
      EXPECT_EQ(pool_.getVarPtr(Qcode::Qh224), nullptr);
    }

    TEST_F(VarPoolTest, RegistersAnInternalQhWithPsxWhenItsTerminalIsSelected) {
      QcodeSet configured{ Qcode::Qh224, Qcode::EltL };
      pool_.preparePool(configured);

      const QcodeSet expectedSioc{ Qcode::EltL };
      ASSERT_EQ(configured, expectedSioc);
      pool_.configurePool(configured);

      const QcodeSet expectedPsx{ Qcode::EltL, Qcode::Qh224 };
      EXPECT_EQ(pool_.getInicio(), expectedSioc);
      EXPECT_EQ(pool_.getInicioPsx(), expectedPsx);
      EXPECT_EQ(pool_.getNumberOfVars(), 1U);
      EXPECT_NE(pool_.getVarPtr(Qcode::Qh224), nullptr);
      EXPECT_EQ(pool_.getVarPtr(Qcode::EltR), nullptr);
    }

    TEST_F(VarPoolTest, RegistersEncoderVariablesForTheSelectedRcpModes) {
      g_CfgDualRCPCenter.value_ = false;
      QcodeSet configured{
        Qcode::BigFreqKnobL, Qcode::BigSmallFreqKnobC, Qcode::BigSmallFreqSwitchC, Qcode::SmallFreqKnobR,
        Qcode::BigSmallFreqKnobL, Qcode::BigFreqKnobC, Qcode::BigSmallFreqKnobR
      };
      pool_.preparePool(configured);
      pool_.configurePool(configured);

      const QcodeSet expectedSioc{
        Qcode::BigFreqKnobL, Qcode::BigSmallFreqKnobC, Qcode::BigSmallFreqSwitchC, Qcode::SmallFreqKnobR
      };
      const QcodeSet expectedPsx{
        Qcode::BigFreqKnobL, Qcode::BigSmallFreqKnobC, Qcode::BigSmallFreqSwitchC, Qcode::SmallFreqKnobR,
        Qcode::Qs109, Qcode::Qs110, Qcode::Qs111
      };
      EXPECT_EQ(pool_.getInicio(), expectedSioc);
      EXPECT_EQ(pool_.getInicioPsx(), expectedPsx);
      EXPECT_EQ(pool_.getNumberOfVars(), 4U);
      EXPECT_EQ(pool_.getVarPtr(Qcode::BigSmallFreqKnobL), nullptr);
      EXPECT_EQ(pool_.getVarPtr(Qcode::BigFreqKnobC), nullptr);
      EXPECT_EQ(pool_.getVarPtr(Qcode::BigSmallFreqKnobR), nullptr);
    }

    TEST_F(VarPoolTest, RejectsAnEmptyConfiguration) {
      const QcodeSet configured;
      EXPECT_THROW(pool_.configurePool(configured), UserErrorException);
      EXPECT_TRUE(pool_.getInicio().empty());
      EXPECT_TRUE(pool_.getInicioPsx().empty());
    }

    TEST_F(VarPoolTest, RejectsAConfigurationWithoutAnyKnownVariable) {
      const QcodeSet configured{ Qcode::QCODE_DUMMY_END };
      EXPECT_THROW(pool_.configurePool(configured), UserErrorException);
      EXPECT_EQ(pool_.getVarPtr(Qcode::QCODE_DUMMY_END), nullptr);
      EXPECT_EQ(pool_.getNumberOfVars(), 0U);
      EXPECT_TRUE(pool_.getInicio().empty());
      EXPECT_TRUE(pool_.getInicioPsx().empty());
    }
  }
}
