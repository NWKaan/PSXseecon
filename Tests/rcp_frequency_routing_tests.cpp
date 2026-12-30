#include "rcp_display.hpp"

#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace nwk::rcp {
  namespace {
    using FrequencyUpdate = std::pair<Qcode, std::int32_t>;

    auto collectFrequencies(const Qcode code, const std::string_view payload) -> std::vector<FrequencyUpdate> {
      std::vector<FrequencyUpdate> updates;
      decodeDisplayFrequencies(code, payload, [&updates](Qcode display, std::int32_t frequencyKhz) {
        updates.emplace_back(display, frequencyKhz);
      });
      return updates;
    }

    TEST(RcpFrequencyRouting, RoutesQs458ToLeftActiveThenStandby) {
      const std::vector<FrequencyUpdate> expected{ { Qcode::RcpLa, 118'025 }, { Qcode::RcpLs, 123'450 } };
      EXPECT_EQ(collectFrequencies(Qcode::Qs458, "118.025" "123.450" ";"), expected);
    }

    TEST(RcpFrequencyRouting, RoutesQs459ToCenterActiveThenStandby) {
      const std::vector<FrequencyUpdate> expected{ { Qcode::RcpCa, 2'850 }, { Qcode::RcpCs, 18'700 } };
      EXPECT_EQ(collectFrequencies(Qcode::Qs459, "02.850 " "18.700 " ";"), expected);
    }

    TEST(RcpFrequencyRouting, RoutesQs460ToRightActiveThenStandby) {
      const std::vector<FrequencyUpdate> expected{ { Qcode::RcpRa, 136'975 }, { Qcode::RcpRs, 121'500 } };
      EXPECT_EQ(collectFrequencies(Qcode::Qs460, "136.975" "121.500" ";"), expected);
    }

    TEST(RcpFrequencyRouting, ClearsOnlyTheSlotWithoutAFrequency) {
      const std::vector<FrequencyUpdate> standbySensitivity{ { Qcode::RcpLa, 18'700 }, { Qcode::RcpLs, 0 } };
      EXPECT_EQ(collectFrequencies(Qcode::Qs458, "18.700 " "SEN 85 " ";"), standbySensitivity);

      const std::vector<FrequencyUpdate> activeBlank{ { Qcode::RcpRa, 0 }, { Qcode::RcpRs, 5'500 } };
      EXPECT_EQ(collectFrequencies(Qcode::Qs460, "       " "05.500 " ";"), activeBlank);
    }
  }
}
