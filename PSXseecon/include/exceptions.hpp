#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#include <cstdint>
#include <stdexcept>
#include <string>

namespace nwk {
	class UserErrorException : public std::runtime_error {
	public:
		explicit UserErrorException(int32_t error_num, std::string const& what_arg);
	};

	class RetryableConnectException final : public UserErrorException {
	public:
		using UserErrorException::UserErrorException;
	};

	class InvalidPsxUpdate final : public std::invalid_argument {
	public:
		using std::invalid_argument::invalid_argument;
	};

	class SysErrorException : public std::runtime_error {
	public:
		explicit SysErrorException(int32_t error_num, std::string const& what_arg);
	};

	class UserIPAddressErrorException final : public UserErrorException {
	public:
		explicit UserIPAddressErrorException(std::string const& what_arg);
	};


	class SIOC_FD_CLOSE_Exception final : public std::runtime_error {
	public:
		SIOC_FD_CLOSE_Exception();
	};

	class PSX_FD_CLOSE_Exception final : public std::runtime_error {
	public:
		PSX_FD_CLOSE_Exception();
	};

	class FinReceivedException final : public std::runtime_error {
	public:
		FinReceivedException();
	};

	class ExitPSXReceivedException final : public std::runtime_error {
	public:
		ExitPSXReceivedException();
	};

} 

