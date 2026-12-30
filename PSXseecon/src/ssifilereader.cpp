//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//
#include "stdafx.hpp"
#include "ssifilereader.hpp"
#include "exceptions.hpp"

#include <share.h>

namespace nwk {
	constexpr auto k_r_grabaRecordSize = 400U;

	struct c_var {
		bool activo;   // bool is 1 byte, but 3 bytes padding to let padre begin at 4 byte boundary?
		int32_t padre;
		int32_t nvar;  // number of the variable, negative if static
		char nombre[14];
		char dummy1[2];
		int32_t link;  // type of link
		char  desc[40];
		int32_t dummy2;
		int32_t valori;
		int32_t valori_b;  //  valori_b:boolean ...boolean is 32 bit in Pascal?
		char varl[20];
		int32_t longitud;
		int32_t device;
		int32_t entrada;   // input or output
		char tipo2[2];
		char dummy3[2];
		int32_t digito1;  // digit
		int32_t cifras;   // numbers
	};

	struct r_graba {  // 400 bytes in total; MUST BE EQUAL TO kRecord_size  !
		uint8_t vers;   // version
		int32_t contador;
		char des[120];
		// In the SSI format version 4 files tested, the on-disk tipo is at byte offset 129
		// (0 = variable, 1 = command). The Pascal string des includes a length byte,
		// so this C++ field is at offset 128.
		// Command records repeated numbers from variable records in those files.
		// Registration does not filter by tipo because the set already removes duplicates
		// and the offset has not been verified for other SSI versions.
		uint8_t tipo;
		c_var v;
		char dummy4[140];    // make it fit 400 bytes
	};


	// source Ferdie from Opencockpits, oktober 2008:

	//  The .ssi structure is binary file with this register (is a tree) :

	// r_graba = record
	//  vers:byte; // version
	//  contador:integer;
	//  des:std::string[120]; // description
	//  tipo:byte; // 0=variable, 1=line of commands
	//  v:c_var; // register for variable
	//  c:c_lin; // register for line of commands
	// end;
	//
	// c_var = record
	//  activo:boolean;
	//  padre:integer;
	//  nvar:integer; // number of the variable, negative if static
	//  nombre:std::string[14];
	//  link:integer; // type of link
	//  desc:std::string[40];
	//  valori:integer;
	//  valori_b:boolean;
	//  varl:std::string[20];
	//  longitud:integer;
	//  device:integer;
	//  entrada:integer;
	//  tipo:std::string[2];
	//  digito1:integer;
	//  cifras:integer;
	//  aceleracion:integer;
	//  posi,posc,posd:integer;
	// end;
	//
	// c_lin = record
	//  activo:boolean;
	//  padre:integer;
	//  tipo:integer;  // type of cmnd
	//  comments:std::string[40];
	//  funcion:integer;
	//  valor1:real;
	//  valor2:real;
	//  valor3:real;
	//  valor4:real;
	//  vari1:integer;
	//  vari2:integer;
	//  vari3:integer;
	//  vari4:integer;
	//  operador:integer;
	// end;

	SsiFileReader::SsiFileReader(const Qcode static_var_from, const Qcode static_var_to)  // static_var_to inclusive
		:
		static_var_from_{ static_var_from },
		static_var_to_{ static_var_to } {
#ifndef PMDG_NGX
		static_assert(k_r_grabaRecordSize == static_cast<uint32_t>(sizeof(r_graba)));
#endif
	}

	auto SsiFileReader::openFile(std::filesystem::path const& ssi_file) noexcept -> bool {
		if (!file_) {
			file_.reset(_wfsopen(ssi_file.c_str(), L"rb", _SH_DENYNO));
		}
		return static_cast<bool>(file_);
	}

	auto SsiFileReader::closeFile() noexcept -> void {
		file_.reset();
	}

	auto SsiFileReader::collectStaticVarNumbers() -> void {
		static_vars_.clear();
		auto* const file = file_.get();
		if (file == nullptr || std::fseek(file, 0, SEEK_SET) != 0) {
			throw UserErrorException(20, "Cannot read SSI file");
		}
		std::clearerr(file);

		QcodeSet staticVars;
		int32_t previousvar{ 99'999 };
		r_graba record;
		std::size_t bytesRead;
		while ((bytesRead = std::fread(&record, 1, k_r_grabaRecordSize, file)) == k_r_grabaRecordSize) {
			if (const auto var = record.v.nvar; var < 0 && var != previousvar) {
				previousvar = var;
				const auto usvar{ static_cast<uint32_t>(-static_cast<int64_t>(var)) }; // static var numbers are negative!
				if (usvar >= static_cast<uint32_t>(static_var_from_) && usvar <= static_cast<uint32_t>(static_var_to_)) {
					staticVars.insert(static_cast<Qcode>(usvar));
				}
			}
		}

		if (std::ferror(file) || !std::feof(file)) {
			throw UserErrorException(20, "Cannot read SSI file");
		}
		if (bytesRead != 0) {
			throw UserErrorException(20, std::format("Incomplete SSI record ({} of {} bytes)", bytesRead, k_r_grabaRecordSize));
		}
		static_vars_ = std::move(staticVars);
	}
}  
