#include "targetver.hpp"
#include "txtfileio.hpp"

#include <windows.h>

#include <algorithm>
#include <barrier>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <format>
#include <forward_list>
#include <fstream>
#include <iterator>
#include <list>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

namespace nwk {
  namespace {
    class TxtFileTest : public testing::Test {
    protected:
      void SetUp() override {
        const auto name = std::format("PSXseecon-txtfileio-{}-{}",
          GetCurrentProcessId(), std::chrono::steady_clock::now().time_since_epoch().count());
        auto directory = std::filesystem::temp_directory_path() / name;
        ASSERT_TRUE(std::filesystem::create_directory(directory));
        directory_ = std::move(directory);
      }

      void TearDown() override {
        if (!directory_.empty()) {
          std::error_code error;
          std::filesystem::remove_all(directory_, error);
          EXPECT_FALSE(error) << error.message();
        }
      }

      auto path(const std::filesystem::path& name) const -> std::filesystem::path {
        return directory_ / name;
      }

      void writeFile(const std::filesystem::path& name, std::string_view contents) const {
        std::ofstream file(path(name), std::ios::binary);
        file << contents;
        file.close();
        EXPECT_TRUE(file) << name;
      }

      auto readFile(const std::filesystem::path& name) const -> std::string {
        std::ifstream file(path(name), std::ios::binary);
        EXPECT_TRUE(file) << name;
        return { std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
      }

    private:
      std::filesystem::path directory_;
    };

    class TxtFileReaderTest : public TxtFileTest {
    protected:
      void expectNoInput(TxtFileReader& reader) {
        std::string line;
        EXPECT_FALSE(reader.getLine(line));

        std::vector<std::string> lines;
        reader.toStringVector(lines);
        EXPECT_TRUE(lines.empty());

        EXPECT_TRUE(reader.findArgString("key").empty());
        EXPECT_TRUE(reader.findArgNumber("key").empty());
        EXPECT_TRUE(reader.findArgIntAsBool("key").empty());
        EXPECT_TRUE(reader.findArgIPaddress("key").empty());
      }
    };

    TEST_F(TxtFileReaderTest, ReadsCrLfBlankLinesAndAnUnterminatedLastLine) {
      writeFile("lines.txt", "first\r\n\r\n  spaced \r\nlast");
      TxtFileReader reader;
      ASSERT_TRUE(reader.openFile(path("lines.txt")));

      for (const auto expected : { "first", "", "  spaced ", "last" }) {
        std::string line;
        ASSERT_TRUE(reader.getLine(line));
        EXPECT_EQ(line, expected);
      }

      std::string line;
      EXPECT_FALSE(reader.getLine(line));
      EXPECT_FALSE(reader.getLine(line));
    }

    TEST_F(TxtFileReaderTest, AppendsRemainingLinesToVectorAndListAndPrependsToForwardList) {
      writeFile("lines.txt", "skip\nfirst\n\nlast");
      TxtFileReader reader;
      std::string line;
      ASSERT_TRUE(reader.openFile(path("lines.txt")));
      ASSERT_TRUE(reader.getLine(line));
      EXPECT_EQ(line, "skip");

      std::vector<std::string> vectorLines{ "existing" };
      reader.toStringVector(vectorLines);
      const std::vector<std::string> expectedVector{ "existing", "first", "", "last" };
      EXPECT_EQ(vectorLines, expectedVector);
      EXPECT_FALSE(reader.getLine(line));

      reader.closeFile();
      ASSERT_TRUE(reader.openFile(path("lines.txt")));
      std::list<std::string> listLines{ "existing" };
      reader.toStringList(listLines);
      const std::list<std::string> expectedList{ "existing", "skip", "first", "", "last" };
      EXPECT_EQ(listLines, expectedList);

      reader.closeFile();
      ASSERT_TRUE(reader.openFile(path("lines.txt")));
      std::forward_list<std::string> forwardLines{ "existing" };
      reader.toStringList(forwardLines);
      const std::forward_list<std::string> expectedForwardList{ "last", "", "first", "skip", "existing" };
      EXPECT_EQ(forwardLines, expectedForwardList);
    }

    TEST_F(TxtFileReaderTest, OpensAnEmptyFileWithoutReturningAnyContent) {
      writeFile("empty.txt", "");
      TxtFileReader reader;
      ASSERT_TRUE(reader.openFile(path("empty.txt")));
      expectNoInput(reader);
    }

    TEST_F(TxtFileReaderTest, RejectsAMissingFileAndCanOpenAValidFileAfterwards) {
      TxtFileReader reader;
      EXPECT_FALSE(reader.openFile(path("missing.txt")));
      expectNoInput(reader);

      writeFile("present.txt", "available");
      ASSERT_TRUE(reader.openFile(path("present.txt")));
      std::string line;
      ASSERT_TRUE(reader.getLine(line));
      EXPECT_EQ(line, "available");
    }

    TEST_F(TxtFileReaderTest, FindsExactKeysIgnoringCaseAndPreservesTrailingStringWhitespace) {
      writeFile("settings.cfg",
        "name without separator\r\n"
        "\t = no key\r\n"
        "nameExtra=wrong key\r\n"
        "name= \t\r\n"
        " \tNaMe \t=  value=with equals \t\r\n"
        "name=duplicate\r\n"
        "other=next");
      TxtFileReader reader;
      ASSERT_TRUE(reader.openFile(path("settings.cfg")));

      EXPECT_EQ(reader.findArgString("nAME"), "value=with equals \t");
      EXPECT_EQ(reader.findArgString("OTHER"), "next");
      EXPECT_TRUE(reader.findArgString("absent").empty());
      EXPECT_EQ(reader.findArgString("NAME"), "value=with equals \t");
    }

    TEST_F(TxtFileReaderTest, RewindsArgumentSearchAfterGetLineReachesEndOfFile) {
      writeFile("settings.cfg", "Port=10747\nlast line");
      TxtFileReader reader;
      ASSERT_TRUE(reader.openFile(path("settings.cfg")));
      std::string line;
      ASSERT_TRUE(reader.getLine(line));
      ASSERT_TRUE(reader.getLine(line));
      ASSERT_FALSE(reader.getLine(line));

      EXPECT_EQ(reader.findArgNumber("Port"), "10747");
    }

    TEST_F(TxtFileReaderTest, FindsSignedAndUnsignedDigitStringsAfterSkippingInvalidValues) {
      writeFile("settings.cfg",
        "offset=-\n"
        "offset=+1\n"
        "offset=1.5\n"
        "offset=42 junk\n"
        "offset= \t-007 \t\n"
        "port= 10747 \t\n"
        "invalid=3 4");
      TxtFileReader reader;
      ASSERT_TRUE(reader.openFile(path("settings.cfg")));

      EXPECT_EQ(reader.findArgNumber("OFFSET"), "-007");
      EXPECT_EQ(reader.findArgNumber("port"), "10747");
      EXPECT_TRUE(reader.findArgNumber("invalid").empty());
    }

    TEST_F(TxtFileReaderTest, FindsSingleDigitFlagsAfterSkippingInvalidValues) {
      writeFile("settings.cfg",
        "enabled=01\n"
        "enabled=-1\n"
        "enabled=true\n"
        "enabled= 1 \t\n"
        "disabled=0\n"
        "invalid=10");
      TxtFileReader reader;
      ASSERT_TRUE(reader.openFile(path("settings.cfg")));

      EXPECT_EQ(reader.findArgIntAsBool("enabled"), "1");
      EXPECT_EQ(reader.findArgIntAsBool("disabled"), "0");
      EXPECT_TRUE(reader.findArgIntAsBool("invalid").empty());
    }

    TEST_F(TxtFileReaderTest, FindsDottedAddressesWithFourNonemptyDigitGroups) {
      writeFile("settings.cfg",
        "host=127.0.1\n"
        "host=127..0.1\n"
        "host=127.0.0.1.2\n"
        "host=127.0.0.x\n"
        "host= \t127.0.0.1 \t\n"
        "invalid=localhost");
      TxtFileReader reader;
      ASSERT_TRUE(reader.openFile(path("settings.cfg")));

      EXPECT_EQ(reader.findArgIPaddress("HOST"), "127.0.0.1");
      EXPECT_TRUE(reader.findArgIPaddress("invalid").empty());
    }

    using TxtFileWriterTest = TxtFileTest;

    TEST_F(TxtFileWriterTest, CreatesAMissingFileAndCanLeaveItEmpty) {
      EXPECT_FALSE(std::filesystem::exists(path("empty.txt")));
      TxtFileWriter writer;
      ASSERT_TRUE(writer.openFile(path("empty.txt")));

      writer.writeString("");
      writer.writeStringList({});
      writer.closeFile();
      EXPECT_EQ(readFile("empty.txt"), "");
    }

    TEST_F(TxtFileWriterTest, WritesStringsLinesAndBlankLinesInOrder) {
      TxtFileWriter writer;
      ASSERT_TRUE(writer.openFile(path("output.txt")));
      writer.writeString("first");
      writer.writeString(" ");
      writer.line("line");
      writer.newLine();
      writer.writeStringList({ "second line", "", "third line" });
      writer.writeString("tail");
      writer.closeFile();

      EXPECT_EQ(readFile("output.txt"), "first line\r\n\r\nsecond line\r\n\r\nthird line\r\ntail");
    }

    TEST_F(TxtFileWriterTest, KeepsConcurrentWritesAndLineBatchesIntact) {
      TxtFileWriter writer;
      ASSERT_TRUE(writer.openFile(path("Log.txt")));

      constexpr int rounds = 200;
      constexpr std::string_view batchFirst = "batch first ";
      constexpr std::string_view batchLast = "batch last ";
      const std::string payload(512, 'x');
      const auto record = [&payload](std::string_view label, int index) {
        return std::format("{}{} {}", label, index, payload);
      };
      std::barrier startRound(3);
      {
        std::jthread rawWriter([&] {
          for (int i = 0; i < rounds; ++i) {
            const auto text = record("raw ", i) + '\n';
            startRound.arrive_and_wait();
            writer.writeString(text);
          }
        });
        std::jthread batchWriter([&] {
          for (int i = 0; i < rounds; ++i) {
            const std::list<std::string> batch{record(batchFirst, i), record(batchLast, i)};
            startRound.arrive_and_wait();
            writer.writeStringList(batch);
          }
        });
        for (int i = 0; i < rounds; ++i) {
          const auto text = record("line ", i);
          startRound.arrive_and_wait();
          writer.line(text);
          writer.newLine();
        }
      }
      writer.closeFile();

      TxtFileReader reader;
      ASSERT_TRUE(reader.openFile(path("Log.txt")));
      std::vector<std::string> actual;
      reader.toStringVector(actual);
      std::vector<std::string> expected;
      for (int i = 0; i < rounds; ++i) {
        expected.push_back(record("raw ", i));
        expected.push_back(record("line ", i));
        expected.push_back(record(batchFirst, i));
        expected.push_back(record(batchLast, i));
        expected.emplace_back();
      }
      ASSERT_EQ(actual.size(), expected.size());
      for (std::size_t i = 0; i < actual.size(); ++i) {
        if (std::string_view first = actual[i]; first.starts_with(batchFirst)) {
          ASSERT_LT(i + 1, actual.size());
          ASSERT_TRUE(actual[i + 1] == std::format("{}{}", batchLast, first.substr(batchFirst.size())))
            << "Log lines from the batch at line " << i + 1 << " were separated or corrupted";
        }
      }
      std::ranges::sort(actual);
      std::ranges::sort(expected);
      EXPECT_TRUE(actual == expected) << "Missing, duplicate or corrupted log lines";
    }

    TEST_F(TxtFileWriterTest, TruncatesAnExistingFileAndFlushesWhenDestroyed) {
      writeFile("output.txt", "old longer content");
      {
        TxtFileWriter writer;
        ASSERT_TRUE(writer.openFile(path("output.txt")));
        writer.writeString("new");
      }

      EXPECT_EQ(readFile("output.txt"), "new");
    }

    TEST_F(TxtFileWriterTest, RejectsAMissingParentAndCanOpenAValidFileAfterwards) {
      TxtFileWriter writer;
      EXPECT_FALSE(writer.openFile(path("missing/output.txt")));
      writer.writeString("ignored");
      writer.writeStringList({ "ignored" });
      writer.line("ignored");
      writer.newLine();
      writer.closeFile();
      EXPECT_FALSE(std::filesystem::exists(path("missing")));

      ASSERT_TRUE(writer.openFile(path("output.txt")));
      writer.line("available");
      writer.closeFile();

      writer.writeString("ignored");
      EXPECT_EQ(readFile("output.txt"), "available\r\n");
    }
  }
}
