/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// CommandLine.h
// The command-line interface
// Author: Matthew D. Campbell, September 2001

#pragma once

class CommandLine
{
public:

	// Parses startup flags and applies the process working directory.
	static void parseCommandLineForStartup();
	static void parseCommandLineForEngineInit();
	// TheSuperHackers @bugfix QA 2026-12-19 Re-apply engine-init options after GameData.ini is re-read from a -mod.
	static void reapplyCommandLineForEngineInit();
	// TheSuperHackers @feature QA 2026-12-20 Client camera zoom-out (GenTool-style), 1.0 = original. Applied once after
	// GameData (incl. the mod's) is final, so the multiplier never compounds on the -mod GameData re-read.
	static float getCameraHeightScale();
	// TheSuperHackers @feature QA 2026-12-20 -clientMod <dir>: GenLauncher addons/patches staged by the launcher. Loaded
	// over the -mod archives on clients only and kept OUT of the mod fingerprint (art/text/hotkeys are client-side;
	// gameplay changes still show up in the ThingTemplate part of the data hash).
	static const char* getClientModDir();

	// Returns true if command-line parsing consumed the zero-based argument index.
	// The index excludes the executable name.
	static bool wasCommandLineArgumentParsed(int argIndex);
};
