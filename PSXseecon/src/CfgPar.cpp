//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"
#include "CfgPar.hpp"
#include "main.hpp"

#include <fstream>
#include <list>
#include <mutex>
#include <system_error>
#include <utility>

#include <gsl/util>

namespace nwk {
	namespace {
		std::mutex cfgWriteMutex;
	}
	auto gft_logline(std::string const& s) -> void {
		g_log.line(s);
	}

	auto gf_updateCfgPar(std::string const& arg, std::string const& value) -> void {
		const std::lock_guard lock(cfgWriteMutex);
		const auto newPar{ arg + "=" + value };
		std::list<std::string> lines;
		std::ifstream input(gkProductNameCfgPath);
		const bool existingConfig = input.is_open();
		if (existingConfig) {
			for (std::string line; std::getline(input, line);) {
				lines.push_back(std::move(line));
			}
			if (input.bad() || !input.eof()) {
				g_log.line("Could not read all of PSXseecon.cfg");
				return;
			}
			input.close();

			lines.remove_if([&arg](std::string_view line) {
				const auto separator{line.find('=')};
				return separator != std::string_view::npos && gf_matchesConfigKey(line.substr(0, separator), arg);
			});
			lines.push_back(newPar);
			lines.sort();
			lines.unique();
		} else if (std::error_code error; std::filesystem::exists(gkProductNameCfgPath, error) || error) {
			g_log.line("Could not open the existing PSXseecon.cfg for reading");
			return;
		}

		if (gf_writeCfgFile(existingConfig, [&](std::ostream& output) {
			if (existingConfig) {
				for (const auto& line : lines) {
					output << line << '\n';
				}
			} else {
				output << newPar;
			}
		})) {
			g_log.line(newPar);
		}
	}

	auto gf_writeCfgFile(bool existingConfig, const std::function<void(std::ostream&)>& write) -> bool {
		// The config and its temporary replacement are both in the working directory.
		std::array<wchar_t, MAX_PATH> tempName{};
		if (GetTempFileNameW(L".", L"PSX", 0, tempName.data()) == 0) {
			g_log.line(std::format("Could not create a temporary file for PSXseecon.cfg (Windows error {})", GetLastError()));
			return false;
		}
		bool replaced = false;
		const auto removeTemp = gsl::finally([&] {
			if (!replaced) {
				DeleteFileW(tempName.data());
			}
		});

		std::ofstream output{std::filesystem::path(tempName.data())};
		if (!output.is_open()) {
			g_log.line("Could not open the temporary file for PSXseecon.cfg");
			return false;
		}
		write(output);
		output.close();
		if (!output) {
			g_log.line("Could not finish writing the temporary file for PSXseecon.cfg");
			return false;
		}

		const DWORD flags = existingConfig ? MOVEFILE_REPLACE_EXISTING : 0;
		replaced = MoveFileExW(tempName.data(), gkProductNameCfgPath.c_str(), flags) != FALSE;
		if (!replaced) {
			g_log.line(std::format("Could not replace PSXseecon.cfg (Windows error {})", GetLastError()));
		}
		return replaced;
	}
}
