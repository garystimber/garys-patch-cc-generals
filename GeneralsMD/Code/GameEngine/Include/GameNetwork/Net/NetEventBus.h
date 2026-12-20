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

#pragma once

// TheSuperHackers @feature S3B-01 Dedicated server event capture bus and explicit audience scopes (docs/STAGE3B_EVENTS.md §1-§2).

#include "GameNetwork/Net/EventCodec.h"

#include <cstdint>
#include <string>
#include <vector>

struct Coord3D;

namespace Net
{

struct CapturedNetEvent
{
	NetEvent ev;
	// Unquantized world position for exact Stage 4 cell shroud evaluation during audience filtering.
	float worldX = 0.0f;
	float worldY = 0.0f;
	float worldZ = 0.0f;
};

class NetEventBus
{
public:
	static void setEnabled(bool enabled);
	static bool isEnabled();
	static void reset();

	// Capture entry points (docs/STAGE3B_EVENTS.md §1).
	static void captureFX(const char* name, const Coord3D* pos, uint32_t objId, uint32_t secId);
	// v16: one shot of a weapon; the client replays it on its own drawable (barrel bones, turret, muzzle flash, recoil, tracers).
	static void captureWeaponFire(const char* weaponName, const Coord3D* targetPos, uint32_t shooterId, uint32_t packedInfo);
	static void captureAudio(const char* name, const Coord3D* pos, uint32_t objId, NetEventAudience defaultAudience, int defaultPlayer);
	static void captureEva(const char* name, NetEventAudience defaultAudience, int defaultPlayer);
	static void captureRadar(const char* name, const Coord3D* pos, NetEventAudience defaultAudience, int defaultPlayer);
	static void captureText(const char* text, NetEventAudience defaultAudience, int defaultPlayer);
	// TheSuperHackers @bugfix QA 2026-12-20 World floating text ('+$N' from hackers, supply docks, oil, crates): a TEXT event
	// with a position and the color in secondaryId. Clients draw it with InGameUI::addFloatingText.
	static void captureFloatingText(const char* text, const Coord3D* pos, uint32_t color);
	// TheSuperHackers @bugfix QA 2026-12-20 Particle systems that game logic creates directly (heal pulses, hacker disable
	// sparks): an FX event named "PS:<template>". With attachId the position is the offset from that object;
	// lifetimeFrames 0 keeps the template lifetime.
	// tracked: the client remembers the system under attachId until captureParticleStop(attachId) ("PS!" prefix).
	static void captureParticle(const char* templateName, const Coord3D* pos, uint32_t attachId, uint32_t lifetimeFrames, bool tracked = false);
	static void captureParticleStop(uint32_t attachId);

	static void drainEvents(std::vector<CapturedNetEvent>& outEvents);
	static const NetStringTable& getStringTable();

	static void pushAudienceOverride(NetEventAudience audience, int playerIndex);
	static void popAudienceOverride();
	static bool hasAudienceOverride(NetEventAudience& outAudience, int& outPlayerIndex);
};

// RAII scope for converted local-player gates (docs/STAGE3B_EVENTS.md §2).
class ScopedEventAudience
{
public:
	ScopedEventAudience(bool active, NetEventAudience audience, int playerIndex)
		: m_active(active && NetEventBus::isEnabled())
	{
		if (m_active)
			NetEventBus::pushAudienceOverride(audience, playerIndex);
	}

	~ScopedEventAudience()
	{
		if (m_active)
			NetEventBus::popAudienceOverride();
	}

	ScopedEventAudience(const ScopedEventAudience&) = delete;
	ScopedEventAudience& operator=(const ScopedEventAudience&) = delete;

private:
	bool m_active = false;
};

} // namespace Net
