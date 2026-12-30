#include <stdafx.hpp>
#include "siocparameters.hpp"

#include <gtest/gtest.h>

namespace nwk {
  namespace {
    auto makeParametersWithValues() -> SiocParameters {
      SiocParameters parameters;
      parameters.hostaddress.value_ = "192.168.1.25";
      parameters.port.value_ = 8092;
      parameters.configfile.value_ = R"(D:\SIOC Profiles\747=panel.ssi)";
      return parameters;
    }

    TEST(SiocParametersTest, FormatsAllSetParametersInOrder) {
      auto parameters = makeParametersWithValues();
      parameters.hostaddress.isSet_ = true;
      parameters.port.isSet_ = true;
      parameters.configfile.isSet_ = true;

      EXPECT_EQ(parameters.toString(),
        " IOCP_HOSTADDRESS=192.168.1.25\n"
        " IOCP_port=8092\n"
        " CONFIG_FILE=D:\\SIOC Profiles\\747=panel.ssi\n");
    }

    TEST(SiocParametersTest, FormatsOnlySetParametersInEveryPartialCombination) {
      struct Sample {
        bool hostSet;
        bool portSet;
        bool configSet;
        const char* expected;
      };

      constexpr std::array samples{
        Sample{ true, false, false, " IOCP_HOSTADDRESS=192.168.1.25\n" },
        Sample{ false, true, false, " IOCP_port=8092\n" },
        Sample{ false, false, true, " CONFIG_FILE=D:\\SIOC Profiles\\747=panel.ssi\n" },
        Sample{ true, true, false, " IOCP_HOSTADDRESS=192.168.1.25\n IOCP_port=8092\n" },
        Sample{ true, false, true, " IOCP_HOSTADDRESS=192.168.1.25\n CONFIG_FILE=D:\\SIOC Profiles\\747=panel.ssi\n" },
        Sample{ false, true, true, " IOCP_port=8092\n CONFIG_FILE=D:\\SIOC Profiles\\747=panel.ssi\n" },
      };

      auto parameters = makeParametersWithValues();
      for (const auto& sample : samples) {
        SCOPED_TRACE(sample.expected);
        parameters.hostaddress.isSet_ = sample.hostSet;
        parameters.port.isSet_ = sample.portSet;
        parameters.configfile.isSet_ = sample.configSet;

        EXPECT_EQ(parameters.toString(), sample.expected);
      }
    }

    TEST(SiocParametersTest, ReturnsAnEmptyStringWhenNoParametersAreSet) {
      EXPECT_TRUE(SiocParameters{}.toString().empty());
      EXPECT_TRUE(makeParametersWithValues().toString().empty());
    }

    TEST(SiocParametersTest, FormatsEmptyAndZeroValuesWhenExplicitlySet) {
      SiocParameters parameters;
      parameters.hostaddress.isSet_ = true;
      parameters.port.isSet_ = true;
      parameters.configfile.isSet_ = true;
      parameters.configfile.value_.clear();

      EXPECT_EQ(parameters.toString(), " IOCP_HOSTADDRESS=\n IOCP_port=0\n CONFIG_FILE=\n");
    }
  }
}
