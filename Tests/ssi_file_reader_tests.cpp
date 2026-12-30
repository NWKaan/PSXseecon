#include "exceptions.hpp"
#include "qcode.hpp"
#include "ssifilereader.hpp"
#include "targetver.hpp"

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <system_error>

#include <gtest/gtest.h>

namespace nwk {
  namespace {
    constexpr std::size_t kSsiRecordSize = 400;
    constexpr std::size_t kRecordTypeOffset = 129;
    constexpr std::size_t kVariableNumberOffset = 140;
    using SsiRecord = std::array<char, kSsiRecordSize>;

    auto makeRecord(int32_t variableNumber, char recordType = 0) -> SsiRecord {
      SsiRecord record{};
      record[0] = 4;
      record[kRecordTypeOffset] = recordType;
      const auto encoded = static_cast<uint32_t>(variableNumber);
      for (std::size_t byte = 0; byte < sizeof(encoded); ++byte) {
        record[kVariableNumberOffset + byte] = static_cast<char>((encoded >> (8 * byte)) & 0xFFU);
      }
      return record;
    }

    void writeRecord(std::ofstream& file, int32_t variableNumber, char recordType = 0) {
      const auto record = makeRecord(variableNumber, recordType);
      file.write(record.data(), static_cast<std::streamsize>(record.size()));
    }

    class SsiFileReaderTest : public testing::Test {
    protected:
      void SetUp() override {
        const auto directory = std::filesystem::temp_directory_path();
        std::array<wchar_t, MAX_PATH> filename{};
        ASSERT_NE(GetTempFileNameW(directory.c_str(), L"ssi", 0, filename.data()), 0U);
        path_ = filename.data();
      }

      void TearDown() override {
        if (!path_.empty()) {
          std::error_code error;
          std::filesystem::remove(path_, error);
          EXPECT_FALSE(error) << error.message();
        }
      }

      std::filesystem::path path_;
    };

    TEST_F(SsiFileReaderTest, CollectsUniqueStaticVariablesWithinInclusiveRange) {
      std::ofstream file(path_, std::ios::binary);
      writeRecord(file, -999);
      writeRecord(file, -1000);
      writeRecord(file, 1001);
      writeRecord(file, -1002);
      writeRecord(file, -1000, 1);
      writeRecord(file, -1003);
      file.close();
      ASSERT_TRUE(file);

      SsiFileReader reader(Qcode::Qh0, Qcode::Qh2);
      ASSERT_TRUE(reader.openFile(path_));
      reader.collectStaticVarNumbers();

      const QcodeSet expected{ Qcode::Qh0, Qcode::Qh2 };
      EXPECT_EQ(reader.static_vars_, expected);
    }

    TEST_F(SsiFileReaderTest, TreatsAnEmptyFileAsAValidEmptyResult) {
      SsiFileReader reader(Qcode::Qh0, Qcode::Qh2);
      ASSERT_TRUE(reader.openFile(path_));
      EXPECT_NO_THROW(reader.collectStaticVarNumbers());
      EXPECT_TRUE(reader.static_vars_.empty());
    }

    TEST_F(SsiFileReaderTest, RejectsATruncatedRecordWithoutPublishingEarlierRecords) {
      std::ofstream file(path_, std::ios::binary);
      writeRecord(file, -1000);
      const auto partialRecord = makeRecord(-1001);
      file.write(partialRecord.data(), static_cast<std::streamsize>(partialRecord.size() - 1));
      file.close();
      ASSERT_TRUE(file);

      SsiFileReader reader(Qcode::Qh0, Qcode::Qh2);
      ASSERT_TRUE(reader.openFile(path_));
      EXPECT_THROW(reader.collectStaticVarNumbers(), UserErrorException);
      EXPECT_TRUE(reader.static_vars_.empty());
    }

    TEST_F(SsiFileReaderTest, RewindsBeforeReadingTheSameFileAgain) {
      std::ofstream file(path_, std::ios::binary);
      writeRecord(file, -1000);
      file.close();
      ASSERT_TRUE(file);

      SsiFileReader reader(Qcode::Qh0, Qcode::Qh2);
      ASSERT_TRUE(reader.openFile(path_));
      reader.collectStaticVarNumbers();
      reader.collectStaticVarNumbers();

      const QcodeSet expected{ Qcode::Qh0 };
      EXPECT_EQ(reader.static_vars_, expected);
    }

    TEST(SsiFileReaderErrors, RejectsReadingWithoutAnOpenFile) {
      SsiFileReader reader(Qcode::Qh0, Qcode::Qh2);
      EXPECT_THROW(reader.collectStaticVarNumbers(), UserErrorException);
      EXPECT_TRUE(reader.static_vars_.empty());
    }
  }
}
