#include "configuration.hpp"
#include "exceptions.hpp"
#include "main.hpp"
#include "support.hpp"

#include <windows.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <format>
#include <forward_list>
#include <fstream>
#include <iterator>
#include <limits>
#include <list>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <gsl/util>
#include <gtest/gtest.h>

namespace nwk {
  namespace {
    using namespace std::chrono;

    template<typename Read, typename Format>
    void expectCurrentUtc(Read read, Format format) {
      const auto before = floor<seconds>(system_clock::now());
      const auto actual = read();
      const auto after = floor<seconds>(system_clock::now());
      for (auto second = before; second <= after; second += seconds{ 1 }) {
        if (actual == format(second)) {
          return;
        }
      }
      ADD_FAILURE() << "Unexpected UTC value: " << actual;
    }

    auto dayOfMonth(sys_seconds utc) -> unsigned {
      return static_cast<unsigned>(year_month_day{ floor<days>(utc) }.day());
    }

    TEST(SupportTest, ThreadStartIncrementsTheCount) {
      const auto initial = g_nr_threads.load();
      gf_threadStart("support test");
      EXPECT_EQ(g_nr_threads.exchange(initial), initial + 1);
    }

    TEST(SupportTest, ThreadFinishedDecrementsTheCount) {
      const auto initial = g_nr_threads.load();
      g_nr_threads.store(initial + 1);
      gf_threadFinished("support test");
      EXPECT_EQ(g_nr_threads.exchange(initial), initial);
    }

    TEST(SupportTest, PluralSuffixIsEmptyOnlyForOne) {
      EXPECT_EQ(gf_Plural(0), "s");
      EXPECT_EQ(gf_Plural(1), "");
      EXPECT_EQ(gf_Plural(2), "s");
      EXPECT_EQ(gf_Plural((std::numeric_limits<std::size_t>::max)()), "s");
    }

    TEST(SupportTest, TrimsOnlyOuterSpacesAndTabs) {
      EXPECT_EQ(gf_removeLeadTrailSpaces(""), "");
      EXPECT_EQ(gf_removeLeadTrailSpaces(" \t \t"), "");
      EXPECT_EQ(gf_removeLeadTrailSpaces("unchanged"), "unchanged");
      EXPECT_EQ(gf_removeLeadTrailSpaces(" \tleft"), "left");
      EXPECT_EQ(gf_removeLeadTrailSpaces("right\t "), "right");
      EXPECT_EQ(gf_removeLeadTrailSpaces(" \tleft \t right \t "), "left \t right");
      EXPECT_EQ(gf_removeLeadTrailSpaces(" \nline\r\n \t"), "\nline\r\n");
      EXPECT_EQ(gf_removeLeadTrailSpaces(std::string_view{ "  view  following" }.substr(0, 8)), "view");
    }

    TEST(SupportTest, UtcDateTimeFormatsTheCurrentUtcSecond) {
      expectCurrentUtc(gf_UTCDateTime, [](sys_seconds utc) {
        return std::format("{:%a %b} {:2} {:%H:%M:%S %Y}", utc, dayOfMonth(utc), utc);
      });
    }

    TEST(SupportTest, UtcTimeFormatsHoursMinutesAndSeconds) {
      expectCurrentUtc(gf_UTCTime, [](sys_seconds utc) {
        return std::format("{:%H:%M:%S}", utc);
      });
    }

    TEST(SupportTest, UtcDateFormatsMonthDayAndYear) {
      expectCurrentUtc(gf_UTCDate, [](sys_seconds utc) {
        return std::format("{:%b} {:2}, {:%Y}", utc, dayOfMonth(utc), utc);
      });
    }

    TEST(SupportTest, UtcHhMmSsFormatsSixDigits) {
      expectCurrentUtc(gf_UTChhmmss, [](sys_seconds utc) {
        return std::format("{:%H%M%S}", utc);
      });
    }

    TEST(SupportTest, DecodesUtcEpochAndCalendarBoundaries) {
      struct Sample {
        std::time_t timestamp;
        UtcData utc;
      };
      constexpr std::array samples{
        Sample{ 0, { 0, 0, 1, 1, 1970 } },
        Sample{ 946'684'799, { 23, 59, 12, 31, 1999 } },
        Sample{ 946'684'800, { 0, 0, 1, 1, 2000 } },
        Sample{ 1'709'251'199, { 23, 59, 2, 29, 2024 } },
        Sample{ 1'709'251'200, { 0, 0, 3, 1, 2024 } },
      };

      for (const auto& [timestamp, expected] : samples) {
        SCOPED_TRACE(timestamp);
        const auto actual = gf_decode_utc(timestamp);
        EXPECT_EQ(actual.year, expected.year);
        EXPECT_EQ(actual.month, expected.month);
        EXPECT_EQ(actual.day, expected.day);
        EXPECT_EQ(actual.hour, expected.hour);
        EXPECT_EQ(actual.min, expected.min);
      }
    }

    TEST(SupportTest, FormatsKnownWinsockErrorsAndUnknownCodes) {
      constexpr std::array knownCodes{
        10004, 10009, 10013, 10014, 10022, 10024, 10035, 10036, 10037, 10038,
        10039, 10040, 10041, 10042, 10043, 10044, 10045, 10046, 10047, 10048,
        10049, 10050, 10051, 10052, 10053, 10054, 10055, 10056, 10057, 10058,
        10059, 10060, 10061, 10062, 10063, 10064, 10065, 10066, 10067, 10068,
        10069, 10070, 10071, 10091, 10092, 10093, 10101, 11001, 11004,
      };
      for (const auto code : knownCodes) {
        SCOPED_TRACE(code);
        const auto message = gf_errornum2String(code);
        const auto prefix = std::format("{} ", code);
        EXPECT_TRUE(message.starts_with(prefix)) << message;
        EXPECT_GT(message.size(), prefix.size());
      }
      EXPECT_EQ(gf_errornum2String(WSAEWOULDBLOCK), "10035 Operation would block");
      EXPECT_EQ(gf_errornum2String(WSAECONNRESET), "10054 Connection reset by peer");
      EXPECT_EQ(gf_errornum2String(WSAETIMEDOUT), "10060 Connection timed out");
      EXPECT_EQ(gf_errornum2String(WSAECONNREFUSED), "10061 Connection refused");
      EXPECT_EQ(gf_errornum2String(WSAHOST_NOT_FOUND), "11001 Host not found");

      for (const auto code : { -1, 0, 10034 }) {
        SCOPED_TRACE(code);
        const auto message = gf_errornum2String(code);
        EXPECT_TRUE(message.starts_with("Unknown")) << message;
        EXPECT_TRUE(message.ends_with(std::to_string(code))) << message;
      }
    }

    TEST(SupportHeaderTest, StringToContainerTrimsFieldsAndKeepsSequenceOrder) {
      const std::string input = " \tSPD | \tvertical speed\t | ALT ";
      const std::vector<std::string> expectedVector{ "SPD", "vertical speed", "ALT" };
      const std::list<std::string> expectedList{ "SPD", "vertical speed", "ALT" };
      EXPECT_EQ(gt_string2Container<std::vector<std::string>>(input, '|'), expectedVector);
      EXPECT_EQ(gt_string2Container<std::list<std::string>>(input, '|'), expectedList);
    }

    TEST(SupportHeaderTest, StringToContainerInsertsForwardListFieldsAtTheFront) {
      const std::forward_list<std::string> expected{ "ALT", "V/S", "SPD" };
      EXPECT_EQ(gt_string2Container<std::forward_list<std::string>>(" SPD \t; V/S;\tALT ", ';'), expected);
    }

    TEST(SupportHeaderTest, StringToContainerKeepsEmptyFieldsBeforeTheFinalDelimiter) {
      using Fields = std::vector<std::string>;
      const Fields expected{ "", "SPD", "", "", "ALT" };
      EXPECT_EQ(gt_string2Container<Fields>(",SPD,, \t,ALT,", ','), expected);
      EXPECT_EQ(gt_string2Container<Fields>(",", ','), Fields{ "" });
      EXPECT_EQ(gt_string2Container<Fields>(" ALT ", ','), Fields{ "ALT" });
      EXPECT_TRUE(gt_string2Container<Fields>("", ',').empty());
    }

    TEST(SupportHeaderTest, FromCharsParsesSignedIntegerLimits) {
      EXPECT_EQ(gt_fromChars<int32_t>("0"), std::optional<int32_t>{ 0 });
      EXPECT_EQ(gt_fromChars<int32_t>("-42"), std::optional<int32_t>{ -42 });
      EXPECT_EQ(gt_fromChars<int32_t>("2147483647"), std::optional<int32_t>{ INT32_MAX });
      EXPECT_EQ(gt_fromChars<int32_t>("-2147483648"), std::optional<int32_t>{ INT32_MIN });
      EXPECT_FALSE(gt_fromChars<int32_t>("2147483648").has_value());
      EXPECT_FALSE(gt_fromChars<int32_t>("-2147483649").has_value());

      EXPECT_EQ(gt_fromChars<int64_t>("9223372036854775807"), std::optional<int64_t>{ INT64_MAX });
      EXPECT_EQ(gt_fromChars<int64_t>("-9223372036854775808"), std::optional<int64_t>{ INT64_MIN });
      EXPECT_FALSE(gt_fromChars<int64_t>("9223372036854775808").has_value());
      EXPECT_FALSE(gt_fromChars<int64_t>("-9223372036854775809").has_value());
    }

    TEST(SupportHeaderTest, FromCharsParsesUnsignedIntegerLimits) {
      EXPECT_EQ(gt_fromChars<uint32_t>("0"), std::optional<uint32_t>{ 0 });
      EXPECT_EQ(gt_fromChars<uint32_t>("0042"), std::optional<uint32_t>{ 42 });
      EXPECT_EQ(gt_fromChars<uint32_t>("4294967295"), std::optional<uint32_t>{ UINT32_MAX });
      EXPECT_FALSE(gt_fromChars<uint32_t>("4294967296").has_value());
      EXPECT_FALSE(gt_fromChars<uint32_t>("-1").has_value());
    }

    TEST(SupportHeaderTest, FromCharsRequiresACompleteIntegerToken) {
      for (const auto token : { "", "-", "+42", " 42", "42 ", "42x", "4.2", "0x2a", "foo" }) {
        SCOPED_TRACE(token);
        EXPECT_FALSE(gt_fromChars<int32_t>(token).has_value());
      }
      EXPECT_FALSE(gt_fromChars<int32_t>(std::string_view{ "42\0x", 4 }).has_value());
    }

    TEST(SupportHeaderTest, FromCharsReadsOnlyTheGivenStringView) {
      constexpr std::string_view message{ "Qh78=-15\r\n" };
      EXPECT_EQ(gt_fromChars<uint32_t>(message.substr(2, 2)), std::optional<uint32_t>{ 78 });
      EXPECT_EQ(gt_fromChars<int32_t>(message.substr(5, 3)), std::optional<int32_t>{ -15 });
      EXPECT_FALSE(gt_fromChars<int32_t>(message.substr(5)).has_value());
    }

    TEST(SupportHeaderTest, FromCharsParsesFloatIncludingScientificNotation) {
      EXPECT_EQ(gt_fromChars<float>("0.125"), std::optional<float>{ 0.125f });
      EXPECT_EQ(gt_fromChars<float>("-12.5"), std::optional<float>{ -12.5f });
      EXPECT_EQ(gt_fromChars<float>("1.25e2"), std::optional<float>{ 125.0f });

      for (const auto token : { "", " 1.25", "1.25 ", "1.2e", "1,25", "1e100", "1e-100" }) {
        SCOPED_TRACE(token);
        EXPECT_FALSE(gt_fromChars<float>(token).has_value());
      }
    }

    TEST(SupportHeaderTest, StringToInt32ReturnsExactBoundaryValues) {
      EXPECT_EQ(str2int32("0"), 0);
      EXPECT_EQ(str2int32("00042"), 42);
      EXPECT_EQ(str2int32("-1"), -1);
      EXPECT_EQ(str2int32("2147483647"), INT32_MAX);
      EXPECT_EQ(str2int32("-2147483648"), INT32_MIN);
    }

    TEST(SupportHeaderTest, StringToInt32ThrowsForMalformedAndOutOfRangeInput) {
      for (const auto token : { "", "+1", " 42", "42\r\n", "42x", "2147483648", "-2147483649" }) {
        SCOPED_TRACE(token);
        EXPECT_THROW(static_cast<void>(str2int32(token)), std::invalid_argument);
      }
    }

    class SupportFileTest : public testing::Test {
    protected:
      void SetUp() override {
        const auto name = std::format("PSXseecon-support-{}-{}",
          GetCurrentProcessId(), steady_clock::now().time_since_epoch().count());
        auto directory = std::filesystem::temp_directory_path() / name;
        ASSERT_TRUE(std::filesystem::create_directory(directory));
        directory_ = std::move(directory);
      }

      void TearDown() override {
        g_log.closeFile();
        if (originalWorkingDirectory_) {
          std::error_code error;
          std::filesystem::current_path(*originalWorkingDirectory_, error);
          EXPECT_FALSE(error) << error.message();
        }
        if (!directory_.empty()) {
          std::error_code error;
          std::filesystem::remove_all(directory_, error);
          EXPECT_FALSE(error) << error.message();
        }
      }

      void useTemporaryWorkingDirectory() {
        originalWorkingDirectory_ = std::filesystem::current_path();
        std::filesystem::current_path(directory_);
      }

      void writeFile(const std::filesystem::path& name, std::string_view contents) const {
        std::ofstream file(directory_ / name);
        file << contents;
        file.close();
        EXPECT_TRUE(file) << name;
      }

      auto readFile(const std::filesystem::path& name) const -> std::string {
        std::ifstream file(directory_ / name);
        EXPECT_TRUE(file) << name;
        return { std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
      }

      std::filesystem::path directory_;
      std::optional<std::filesystem::path> originalWorkingDirectory_;
    };

    TEST_F(SupportFileTest, LogRotationKeepsTheTwoNewestCopies) {
      const auto source = directory_ / "trace.log.txt";
      gf_saveUpto2GenerationsOf(source);
      EXPECT_FALSE(std::filesystem::exists(directory_ / "trace.log0.txt"));
      EXPECT_FALSE(std::filesystem::exists(directory_ / "trace.log00.txt"));

      writeFile("trace.log.txt", "first");
      gf_saveUpto2GenerationsOf(source);
      EXPECT_EQ(readFile("trace.log0.txt"), "first");
      EXPECT_FALSE(std::filesystem::exists(directory_ / "trace.log00.txt"));

      writeFile("trace.log.txt", "second");
      gf_saveUpto2GenerationsOf(source);
      writeFile("trace.log.txt", "third");
      gf_saveUpto2GenerationsOf(source);

      EXPECT_EQ(readFile("trace.log.txt"), "third");
      EXPECT_EQ(readFile("trace.log0.txt"), "third");
      EXPECT_EQ(readFile("trace.log00.txt"), "second");
    }

    TEST_F(SupportFileTest, OpenLogRotatesTheOldFileAndWritesTheStartupBanner) {
      writeFile("Log.txt", "previous run");
      writeFile("Log0.txt", "older run");
      useTemporaryWorkingDirectory();

      expectCurrentUtc([this] {
        gf_openLog();
        g_log.closeFile();
        return readFile("Log.txt");
      }, [](sys_seconds utc) {
        return std::format("{:%a %b} {:2} {:%H:%M:%S %Y} (utc) {} version {}\n",
          utc, dayOfMonth(utc), utc, g_ProductName, VER_FILEVERSION_STR);
      });
      EXPECT_EQ(readFile("Log0.txt"), "previous run");
      EXPECT_EQ(readFile("Log00.txt"), "older run");
    }

    TEST_F(SupportFileTest, OpenLogReportsAnErrorIfTheFileCannotBeOpenedForWriting) {
      writeFile("Log.txt", "locked");
      const auto file = directory_ / "Log.txt";
      const auto handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
      ASSERT_NE(handle, INVALID_HANDLE_VALUE);
      const auto closeHandle = gsl::finally([handle] { CloseHandle(handle); });
      useTemporaryWorkingDirectory();

      EXPECT_THROW(gf_openLog(), SysErrorException);
      EXPECT_EQ(readFile("Log.txt"), "locked");
    }

    TEST_F(SupportFileTest, StartupReportsALockedLogAndKeepsTheOriginalContents) {
      writeFile("Log.txt", "locked");
      const auto file = directory_ / "Log.txt";
      useTemporaryWorkingDirectory();

      for (const DWORD sharing : std::array<DWORD, 2>{ 0, FILE_SHARE_READ }) {
        SCOPED_TRACE(sharing);
        {
          const auto handle = CreateFileW(file.c_str(), GENERIC_READ, sharing, nullptr,
            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
          ASSERT_NE(handle, INVALID_HANDLE_VALUE);
          const auto closeHandle = gsl::finally([handle] { CloseHandle(handle); });

          const auto error = gf_openLogForStartup();
          ASSERT_TRUE(error.has_value());
          EXPECT_TRUE(error->starts_with("PSXseecon could not open Log.txt."));
          EXPECT_NE(error->find("Close any program using the log file"), std::string::npos);
        }
        EXPECT_EQ(readFile("Log.txt"), "locked");
      }

      EXPECT_FALSE(gf_openLogForStartup().has_value());
    }

    TEST_F(SupportFileTest, UnexpectedExceptionWritesOneLineAndToleratesAClosedLog) {
      ASSERT_TRUE(g_log.openFile(directory_ / "unexpected.txt"));
      gf_logUnexpectedAndUnhandledException("support test");
      g_log.closeFile();

      EXPECT_EQ(readFile("unexpected.txt"), "! Exception in support test\n");
      EXPECT_NO_THROW(gf_logUnexpectedAndUnhandledException("closed log"));
      EXPECT_EQ(readFile("unexpected.txt"), "! Exception in support test\n");
    }
  }
}
