#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include <atomic>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <forward_list>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>

namespace nwk {
	extern std::atomic<int32_t> g_nr_threads; // ? in support

	[[nodiscard]] auto gf_removeLeadTrailSpaces(std::string_view s) -> std::string;   // at beginning of end of the std::string, leading and trailing

	auto gf_saveUpto2GenerationsOf(std::filesystem::path file) -> void;

//	[[nodiscard]] auto gf_isWin10OrLater() noexcept -> bool;

	auto gf_openLog() -> void;
	[[nodiscard]] auto gf_openLogForStartup() -> std::optional<std::string>;
	auto gf_logUnexpectedAndUnhandledException(std::string const& s) noexcept -> void;
	auto gf_threadStart(std::string_view s) noexcept -> void;
	auto gf_threadFinished(std::string_view s) noexcept -> void;

	[[nodiscard]] auto gf_Plural(const size_t num) -> std::string;

	[[nodiscard]] auto gf_UTCDateTime() -> std::string;
	[[nodiscard]] auto gf_UTCTime() -> std::string;
	[[nodiscard]] auto gf_UTCDate() -> std::string;

	[[nodiscard]] auto gf_UTChhmmss() -> std::string;

	struct UtcData final {
		int32_t hour, min, month, day, year;
	};

	[[nodiscard]] auto gf_decode_utc(time_t seconds_since_1970) -> UtcData;

	[[nodiscard]] auto gf_errornum2String(const int32_t error_num) -> std::string;

	template<typename T>
	auto gt_string2Container(std::string const& s, const char separator) -> T {
		T res;
		std::stringstream linestream{ s };
		std::string e;
		while (getline(linestream, e, separator)) {
			if constexpr (std::is_same<std::forward_list<std::string>, T>::value) {
				res.emplace_front(gf_removeLeadTrailSpaces(e));
			} else {
				res.emplace_back(gf_removeLeadTrailSpaces(e));
			}
		}
		return res;
	}

	template<typename T>
	[[nodiscard]] auto gt_fromChars(std::string_view s) noexcept -> std::optional<T> {
		T value{};
		const auto end = s.data() + s.size();
		const auto [ptr, ec] = std::from_chars(s.data(), end, value);
		if (ec != std::errc{} || ptr != end) {
			return std::nullopt;
		}
		return value;
	}

	[[nodiscard]]
	inline auto str2int32(std::string_view s) -> int32_t {
		if (const auto value = gt_fromChars<int32_t>(s)) {
			return *value;
		}
		throw std::invalid_argument{ "str2int32: invalid integer input" };
	}

}
