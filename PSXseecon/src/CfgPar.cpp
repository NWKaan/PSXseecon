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
#include <mutex>
#include <string_view>
#include <system_error>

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
		std::string contents;
		std::string_view newline = "\r\n";
		bool keyReplaced = false;
		std::ifstream input(gkProductNameCfgPath, std::ios::binary);
		const bool existingConfig = input.is_open();
		if (existingConfig) {
			for (std::string line; std::getline(input, line);) {
				const bool terminated = !input.eof();
				if (terminated) {
					const bool crlf = line.ends_with('\r');
					newline = crlf ? "\r\n" : "\n";
					if (crlf) {
						line.pop_back();
					}
				}

				const auto separator = line.find('=');
				if (separator != std::string::npos && gf_matchesConfigKey(std::string_view{line}.substr(0, separator), arg)) {
					// Write the new value at the first occurrence and discard later copies of this key.
					if (keyReplaced) {
						continue;
					}
					line = newPar;
					keyReplaced = true;
				}
				contents += line;
				if (terminated) {
					contents += newline;
				}
			}
			if (input.bad() || !input.eof()) {
				g_log.line("Could not read all of PSXseecon.cfg");
				return;
			}
			input.close();
		} else if (std::error_code error; std::filesystem::exists(gkProductNameCfgPath, error) || error) {
			g_log.line("Could not open the existing PSXseecon.cfg for reading");
			return;
		}

		if (!keyReplaced) {
			const bool hadFinalNewline = contents.ends_with('\n');
			if (!contents.empty() && !hadFinalNewline) {
				contents += newline;
			}
			contents += newPar;
			if (hadFinalNewline) {
				contents += newline;
			}
		}

		if (gf_writeCfgFile(existingConfig, [&contents](std::ostream& output) {
			output << contents;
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

		std::ofstream output{std::filesystem::path(tempName.data()), std::ios::binary};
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
