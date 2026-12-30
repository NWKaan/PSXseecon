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

#include <list>

namespace nwk {
	auto gft_logline(std::string const& s) -> void {
		g_log.line(s);
	}

	auto gf_updateCfgPar(std::string const& arg, std::string const& value) -> void {
		const auto newPar{ arg + "=" + value };
		g_log.line(newPar);

		if (TxtFileReader t; t.openFile(gkProductNameCfgPath)) {
			std::list<std::string> li;
			t.toStringList(li);
			li.remove_if([&arg](std::string_view line) {
				const auto separator{line.find('=')};
				return separator != std::string_view::npos && gf_matchesConfigKey(line.substr(0, separator), arg);
			});
			li.push_back(newPar);
			t.closeFile();
			li.sort();
			li.unique();
			remove(gkProductNameCfgPath);
			if (TxtFileWriter w; w.openFile(gkProductNameCfgPath)) {
				w.writeStringList(li);
			}
		} else { // create a new one
			if (TxtFileWriter w; w.openFile(gkProductNameCfgPath)) {
				w.writeString(newPar);
			}
		}
	}
}
