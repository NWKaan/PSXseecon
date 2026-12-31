#pragma once

#include "constants.hpp"
#include "main.hpp"

#include <windows.h>

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace nwk::test {
  class ConfigFileTest : public testing::Test {
  protected:
    void SetUp() override {
      const auto name = std::format("PSXseecon-cfgpar-{}-{}",
        GetCurrentProcessId(), std::chrono::steady_clock::now().time_since_epoch().count());
      auto directory = std::filesystem::temp_directory_path() / name;
      ASSERT_TRUE(std::filesystem::create_directory(directory));
      directory_ = std::move(directory);
      originalWorkingDirectory_ = std::filesystem::current_path();
      std::filesystem::current_path(directory_);
    }

    void TearDown() override {
      g_log.closeFile();
      if (!originalWorkingDirectory_.empty()) {
        std::error_code error;
        std::filesystem::current_path(originalWorkingDirectory_, error);
        EXPECT_FALSE(error) << error.message();
      }
      if (!directory_.empty()) {
        std::error_code error;
        std::filesystem::remove_all(directory_, error);
        EXPECT_FALSE(error) << error.message();
      }
    }

    void writeConfig(std::string_view contents, std::ios::openmode mode = std::ios::out) const {
      std::ofstream file(gkProductNameCfgPath, mode);
      file << contents;
      file.close();
      EXPECT_TRUE(file) << gkProductNameCfgPath;
    }

    auto readFile(const std::filesystem::path& path, std::ios::openmode mode = std::ios::in) const -> std::string {
      std::ifstream file(path, mode);
      EXPECT_TRUE(file) << path;
      return { std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
    }

  private:
    std::filesystem::path directory_;
    std::filesystem::path originalWorkingDirectory_;
  };
}
