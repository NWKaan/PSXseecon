#include "qcode.hpp"
#include "qs_fields.hpp"
#include "rcp_display.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

namespace nwk::rcp {
  namespace {
    constexpr std::string_view kMemoryPrefix = "121500;123450;122800;124100;125000;126450;2850;3100;5700;8900;63;85;";
    constexpr int kLeftHfContact = 1 << 3;
    constexpr int kRightHfContact = 1 << 5;
    constexpr int kAmLamp = 1 << 20;

    class RcpAmModeTest : public testing::Test {
    protected:
      auto applyMemory(const Qcode code, std::string_view amFields) -> Qcode {
        std::string payload(kMemoryPrefix);
        payload.append(amFields);
        return state_.applyMemory(code, splitQsFields(payload));
      }

      void expectModes(const Qcode indicator, const bool left, const bool right) const {
        SCOPED_TRACE(gf_qcodeNumber(indicator, Qcode::Qi92));
        const auto am = state_.forIndicator(indicator);
        EXPECT_EQ(am.left, left);
        EXPECT_EQ(am.right, right);
      }

      HfAmState state_;
    };

    TEST_F(RcpAmModeTest, ReadsLeftAndRightAmAfterTheTwoSensitivityFields) {
      applyMemory(Qcode::Qs106, "0;0;");
      expectModes(Qcode::Qi92, false, false);
      applyMemory(Qcode::Qs106, "1;0;");
      expectModes(Qcode::Qi92, true, false);
      applyMemory(Qcode::Qs106, "0;1;");
      expectModes(Qcode::Qi92, false, true);
      applyMemory(Qcode::Qs106, "1;1;");
      expectModes(Qcode::Qi92, true, true);
    }

    TEST_F(RcpAmModeTest, RoutesQs106Qs107AndQs108ToSeparatePanels) {
      EXPECT_EQ(applyMemory(Qcode::Qs106, "1;0;"), Qcode::L_ActVHFL);
      EXPECT_EQ(applyMemory(Qcode::Qs107, "0;1;"), Qcode::C_ActVHFL);
      EXPECT_EQ(applyMemory(Qcode::Qs108, "1;1;"), Qcode::R_ActVHFL);
      expectModes(Qcode::Qi92, true, false);
      expectModes(Qcode::Qi93, false, true);
      expectModes(Qcode::Qi94, true, true);

      applyMemory(Qcode::Qs107, "0;0;");
      expectModes(Qcode::Qi92, true, false);
      expectModes(Qcode::Qi93, false, false);
      expectModes(Qcode::Qi94, true, true);
    }

    TEST_F(RcpAmModeTest, InterpretsTheAmFieldsAsNumericFlags) {
      applyMemory(Qcode::Qs107, " 00 ; 2 ;");
      expectModes(Qcode::Qi93, false, true);
      applyMemory(Qcode::Qs107, " -1 ; -0 ;");
      expectModes(Qcode::Qi93, true, false);
    }

    TEST_F(RcpAmModeTest, KeepsTheLastPairIfEitherAmFieldIsMissingOrInvalid) {
      applyMemory(Qcode::Qs108, "1;0;");
      EXPECT_THROW(applyMemory(Qcode::Qs108, "0;"), std::out_of_range);
      expectModes(Qcode::Qi94, true, false);
      EXPECT_THROW(applyMemory(Qcode::Qs108, "0;invalid;"), std::invalid_argument);
      expectModes(Qcode::Qi94, true, false);
      EXPECT_THROW(applyMemory(Qcode::Qs108, "invalid;1;"), std::invalid_argument);
      expectModes(Qcode::Qi94, true, false);
    }

    TEST_F(RcpAmModeTest, DrivesAmLampUsingTheModesOfThePanelAndContactSide) {
      applyMemory(Qcode::Qs106, "1;0;");
      applyMemory(Qcode::Qs107, "0;1;");
      applyMemory(Qcode::Qs108, "0;0;");
      EXPECT_EQ(formatIndicators(kLeftHfContact, true, state_.forIndicator(Qcode::Qi92)) & kAmLamp, kAmLamp);
      EXPECT_EQ(formatIndicators(kRightHfContact, true, state_.forIndicator(Qcode::Qi92)) & kAmLamp, 0);
      EXPECT_EQ(formatIndicators(kLeftHfContact, true, state_.forIndicator(Qcode::Qi93)) & kAmLamp, 0);
      EXPECT_EQ(formatIndicators(kRightHfContact, true, state_.forIndicator(Qcode::Qi93)) & kAmLamp, kAmLamp);
      EXPECT_EQ(formatIndicators(kLeftHfContact | kRightHfContact, true, state_.forIndicator(Qcode::Qi94)) & kAmLamp, 0);
    }
  }
}
