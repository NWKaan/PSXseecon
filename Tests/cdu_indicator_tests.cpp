#include "display_test_fixture.hpp"

namespace nwk {
  namespace {
    using test::Output;

    constexpr int32_t kExecContact = 1 << 0;
    constexpr int32_t kDspyContact = 1 << 1;
    constexpr int32_t kFailContact = 1 << 2;
    constexpr int32_t kMsgContact = 1 << 3;
    constexpr int32_t kOfstContact = 1 << 4;
    constexpr int32_t kLampTest = 1 << 13;
    constexpr int32_t kExecLamp = 1 << 14;
    constexpr int32_t kDspyLamp = 1 << 15;
    constexpr int32_t kFailLamp = 1 << 16;
    constexpr int32_t kMsgLamp = 1 << 17;
    constexpr int32_t kOfstLamp = 1 << 18;
    constexpr int32_t kAllLamps = kExecLamp | kDspyLamp | kFailLamp | kMsgLamp | kOfstLamp;

    class CduIndicatorLightsTest : public test::DisplayReceiveFixture {
    protected:
      void receivePower(int32_t left, int32_t center, int32_t right) {
        // Qs323 fields 8, 9 and 11 carry dimRelayK2b, dimRelayK4a and dimRelayK6a.
        const auto row = std::format("Qs323=0;0;0;0;0;0;0;{};{};0;{};0;0;0;0;0\r\n", left, center, right);
        receive({ row });
      }

      void receiveStatus(int qiNumber, int32_t status) {
        const auto message = std::format("Qi{}={}\r\n", qiNumber, status);
        receive({ message });
      }

      void expectLights(const std::vector<Output>& expected) {
        EXPECT_EQ(flushAndCheckDisplays(), expected);
      }
    };

    TEST_F(CduIndicatorLightsTest, MapsEachOfTheFiveContactsToItsOwnSiocBit) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi86 }));
      receivePower(1, 0, 0);
      constexpr std::array cases{
        std::pair{ kExecContact, kExecLamp },
        std::pair{ kDspyContact, kDspyLamp },
        std::pair{ kFailContact, kFailLamp },
        std::pair{ kMsgContact, kMsgLamp },
        std::pair{ kOfstContact, kOfstLamp },
        std::pair{ kExecContact | kMsgContact | kOfstContact, kExecLamp | kMsgLamp | kOfstLamp },
        std::pair{ 0, 0 },
      };
      for (const auto& [contacts, lamps] : cases) {
        SCOPED_TRACE(contacts);
        receiveStatus(86, contacts);
        expectLights({ { Qcode::Qi86, contacts | lamps } });
      }
    }

    TEST_F(CduIndicatorLightsTest, EachCduUsesItsOwnPowerRelayAndPreservesUnpoweredContacts) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi86, Qcode::Qi87, Qcode::Qi88 }));
      receiveStatus(86, kExecContact);
      receiveStatus(87, kDspyContact | kOfstContact);
      receiveStatus(88, kMsgContact);
      expectLights({
        { Qcode::Qi86, kExecContact }, { Qcode::Qi87, kDspyContact | kOfstContact }, { Qcode::Qi88, kMsgContact },
      });

      receivePower(2, 0, 0);
      expectLights({ { Qcode::Qi86, kExecContact | kExecLamp } });

      receivePower(0, 1, 0);
      expectLights({
        { Qcode::Qi86, kExecContact }, { Qcode::Qi87, kDspyContact | kOfstContact | kDspyLamp | kOfstLamp },
      });

      receivePower(0, 0, 1);
      expectLights({ { Qcode::Qi87, kDspyContact | kOfstContact }, { Qcode::Qi88, kMsgContact | kMsgLamp } });

      receivePower(0, 0, 0);
      expectLights({ { Qcode::Qi88, kMsgContact } });
    }

    TEST_F(CduIndicatorLightsTest, LampTestSendsExactlyAllFiveLampBitsWithOrWithoutPower) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi86, Qcode::Qi87, Qcode::Qi88 }));
      receivePower(1, 0, 0);

      receiveStatus(86, kLampTest | kExecContact);
      receiveStatus(87, kLampTest);
      receiveStatus(88, kLampTest | kFailContact | kMsgContact);
      expectLights({ { Qcode::Qi86, kAllLamps }, { Qcode::Qi87, kAllLamps }, { Qcode::Qi88, kAllLamps } });

      receivePower(0, 1, 1);
      EXPECT_TRUE(flushAndCheckDisplays().empty());
    }

    TEST_F(CduIndicatorLightsTest, LeavingLampTestUsesTheLatestContactsAndSupply) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi87 }));
      receivePower(0, 1, 0);
      receiveStatus(87, kExecContact);
      expectLights({ { Qcode::Qi87, kExecContact | kExecLamp } });

      receiveStatus(87, kLampTest | kExecContact);
      expectLights({ { Qcode::Qi87, kAllLamps } });
      receivePower(0, 0, 0);
      constexpr auto changedContacts = kDspyContact | kMsgContact;
      receiveStatus(87, kLampTest | changedContacts);
      EXPECT_TRUE(flushAndCheckDisplays().empty());

      receiveStatus(87, changedContacts);
      expectLights({ { Qcode::Qi87, changedContacts } });
      receivePower(0, 1, 0);
      expectLights({ { Qcode::Qi87, changedContacts | kDspyLamp | kMsgLamp } });
    }

    TEST_F(CduIndicatorLightsTest, InterleavedPowerAndStatusAffectOnlyTheRegisteredCdu) {
      ASSERT_NO_FATAL_FAILURE(startReceiver({ Qcode::Qi86, Qcode::Qi88 }));

      receiveStatus(88, kLampTest);
      receivePower(1, 1, 0);
      receiveStatus(87, kLampTest);
      receiveStatus(86, kOfstContact);

      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qi86));
      EXPECT_FALSE(receiver_.hasBufferedUpdate(Qcode::Qi87));
      EXPECT_TRUE(receiver_.hasBufferedUpdate(Qcode::Qi88));
      expectLights({ { Qcode::Qi86, kOfstContact | kOfstLamp }, { Qcode::Qi88, kAllLamps } });

      receivePower(1, 0, 1);
      receiveStatus(88, kFailContact);
      expectLights({ { Qcode::Qi88, kFailContact | kFailLamp } });
      receiveStatus(87, kExecContact);
      receiveStatus(86, kOfstContact);
      EXPECT_TRUE(flushAndCheckDisplays().empty());
    }
  }
}
