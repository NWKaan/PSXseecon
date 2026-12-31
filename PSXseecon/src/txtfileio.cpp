//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include "stdafx.hpp"
#include "txtfileio.hpp"

namespace nwk {
	TxtFileReader::~TxtFileReader() noexcept {
		try {
			closeFile();
		} catch (...) {
		}
	};

  auto TxtFileReader::openFile(std::filesystem::path const& path_name) -> bool {
    if (file_.open(path_name.string().c_str()); !file_.is_open()) {
      file_.clear();
      return false;
    }
    return true;
  }

  auto TxtFileReader::closeFile() -> void {
		if (file_.is_open()) {
			file_.close();
		}
	};

	auto TxtFileReader::toStringVector(std::vector<std::string>& sv) -> void {
		for (std::string l; getline(file_, l); ) {
			sv.push_back(l);
		}
		file_.clear();
	}


	auto TxtFileReader::toStringList(std::list<std::string>& li) -> void {
		for (std::string l; getline(file_, l); ) {
			li.push_back(l);
		}
		file_.clear();
	}

	auto TxtFileReader::toStringList(std::forward_list<std::string>& li) -> void {
		for (std::string l; getline(file_, l); ) {
			li.push_front(l);
		}
		file_.clear();
	}

	auto TxtFileReader::getLine(std::string& s) -> bool {
		return getline(file_, s) ? true : false;  // NOLINT
	}

	auto TxtFileReader::gotoBeginOfFile() -> void {
		try {
			file_.clear();
			file_.seekg(0, std::ios::beg);
		} catch (...) {
		}
	}

	namespace {
		constexpr std::string_view kWhitespace{" \t\r\n\f\v"};

		auto lf_asciiLower(char c) -> char {
			return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
		}

		auto lf_isDigits(std::string_view value) -> bool {
			return !value.empty() &&
				value.find_first_not_of("0123456789") == std::string_view::npos;
		}
	}

	auto gf_matchesConfigKey(std::string_view key, std::string_view argument) noexcept -> bool {
		const auto keyStart{key.find_first_not_of(kWhitespace)};
		if (keyStart == std::string_view::npos) {
			return false;
		}
		key = key.substr(keyStart, key.find_last_not_of(kWhitespace) - keyStart + 1);
		return std::ranges::equal(key, argument, {}, lf_asciiLower, lf_asciiLower);
	}

	auto TxtFileReader::findArg(std::string_view argument, bool trimTrailing,
		bool (*accept)(std::string_view)) -> std::string {
		gotoBeginOfFile();
		std::string result;

		for (std::string line; std::getline(file_, line); ) {
			const auto separator{line.find('=')};
			if (separator == std::string::npos) {
				continue;
			}

			if (!gf_matchesConfigKey(std::string_view{line}.substr(0, separator), argument)) {
				continue;
			}

			auto value{std::string_view{line}.substr(separator + 1)};
			const auto valueStart{value.find_first_not_of(kWhitespace)};
			if (valueStart == std::string_view::npos) {
				continue;
			}
			value.remove_prefix(valueStart);
			if (trimTrailing) {
				value = value.substr(0, value.find_last_not_of(kWhitespace) + 1);
			}

			if (accept(value)) {
				result = value;
				break;
			}
		}

		file_.clear();
		return result;
	}

	auto TxtFileReader::findArgIntAsBool(std::string const& argument) -> std::string {
		return findArg(argument, true, [](std::string_view value) {
			return value.size() == 1 && lf_isDigits(value);
		});
	}

	auto TxtFileReader::findArgNumber(std::string const& argument) -> std::string {
		return findArg(argument, true, [](std::string_view value) {
			if (value.starts_with('-')) {
				value.remove_prefix(1);
			}
			return lf_isDigits(value);
		});
	}

	auto TxtFileReader::findArgString(std::string const& argument) -> std::string {
		return findArg(argument, false, [](std::string_view value) {
			return value.find_first_of("\r\n") == std::string_view::npos;
		});
	}

	auto TxtFileReader::findArgIPaddress(std::string const& argument) -> std::string {
		auto address = findArg(argument, true, [](std::string_view value) {
			for (int i = 0; i < 3; ++i) {
				const auto dot{value.find('.')};
				if (dot == std::string_view::npos || !lf_isDigits(value.substr(0, dot))) {
					return false;
				}
				value.remove_prefix(dot + 1);
			}
			return lf_isDigits(value);
		});
		if (!address.empty() && inet_addr(address.c_str()) == INADDR_NONE) {
			return {};
		}
		return address;
	}





	TxtFileWriter::~TxtFileWriter() noexcept {
		try {
			closeFile();
		} catch (...) {
		}
	};

	auto TxtFileWriter::openFile(std::filesystem::path const& path_name) -> bool {
		const std::lock_guard lock(mutex_);
		if (file_.open(path_name.string().c_str()); !file_.is_open()) {
			file_.clear();
			return false;
		}
		return true;
	}

	auto TxtFileWriter::closeFile() -> void {
		const std::lock_guard lock(mutex_);
		if (file_.is_open()) {
			file_.flush();
			file_.close();
		}
	}

	auto TxtFileWriter::writeString(std::string_view s) -> void {
		const std::lock_guard lock(mutex_);
		if (file_.is_open()) {
			file_ << s;
		}
	}

	auto TxtFileWriter::writeStringList(const std::list<std::string>& li) -> void {
		const std::lock_guard lock(mutex_);
		if (file_.is_open()) {
			for (auto const& s : li) {
				(file_ << s) << std::endl;
			};
		}
	}

	auto TxtFileWriter::line(std::string_view s) -> void {
		const std::lock_guard lock(mutex_);
		if (file_.is_open()) {
			(file_ << s) << std::endl;
		}
	}

	auto TxtFileWriter::newLine() -> void {
		const std::lock_guard lock(mutex_);
		if (file_.is_open()) {
			file_ << std::endl;
		}
	}
}

