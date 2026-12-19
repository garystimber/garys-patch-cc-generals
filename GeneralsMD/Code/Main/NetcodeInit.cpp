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

// TheSuperHackers @feature Valve GameNetworkingSockets initialization/shutdown for dedicated mode.

#include "NetcodeInit.h"

#include <cstdio>
#include <steam/isteamnetworkingutils.h>
#include <steam/steamnetworkingsockets.h>

ScopedNetcodeInit::ScopedNetcodeInit(bool enable)
{
	if (!enable)
		return;

	SteamDatagramErrMsg errMsg;
	errMsg[0] = '\0';
	if (!GameNetworkingSockets_Init(nullptr, errMsg))
	{
		std::printf("[Netcode] GameNetworkingSockets_Init failed: %s\n", errMsg);
		std::fflush(stdout);
		m_ok = false;
		return;
	}

	m_initialized = true;
	m_ok = true;
	std::printf("[Netcode] GameNetworkingSockets initialized (interface=%s, utils=%s)\n",
		STEAMNETWORKINGSOCKETS_INTERFACE_VERSION,
		STEAMNETWORKINGUTILS_INTERFACE_VERSION);
	std::fflush(stdout);
}

ScopedNetcodeInit::~ScopedNetcodeInit()
{
	if (!m_initialized)
		return;

	GameNetworkingSockets_Kill();
	m_initialized = false;
	std::printf("[Netcode] GameNetworkingSockets shut down\n");
	std::fflush(stdout);
}
