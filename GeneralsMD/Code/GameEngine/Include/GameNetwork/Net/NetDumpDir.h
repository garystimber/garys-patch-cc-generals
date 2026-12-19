/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// TheSuperHackers @feature Netcode debug dumps (-eventDump, -scopeDump, -dumpTable) write under
// %ZH_NET_DUMP_DIR% (default: "NetDump" in the working directory). Returns "<dir>\<sub>" and
// creates both folders.

#pragma once

#include <cstdlib>
#include <direct.h>
#include <string>

namespace Net
{
inline std::string netDumpDir(const char* sub)
{
	const char* env = std::getenv("ZH_NET_DUMP_DIR");
	std::string dir = (env && *env) ? env : "NetDump";
	_mkdir(dir.c_str());
	dir += "\\";
	dir += sub;
	_mkdir(dir.c_str());
	return dir;
}
} // namespace Net
