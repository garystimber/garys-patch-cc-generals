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

#include "PreRTS.h" // Must be first in every GameEngine cpp

// TheSuperHackers @feature S3B-01 Dedicated server event capture bus (docs/STAGE3B_EVENTS.md §1-§2).

#include "GameNetwork/Net/NetEventBus.h"

#include "Common/GlobalData.h"
#include "GameLogic/GameLogic.h"

#include <array>

namespace Net
{
namespace
{

struct AudienceOverride
{
	NetEventAudience audience = NetEventAudience::POSITIONAL;
	int              playerIndex = 0;
};

static bool                          g_enabled = false;
static NetStringTable                g_stringTable;
static std::vector<CapturedNetEvent> g_queue;
static constexpr size_t              MAX_AUDIENCE_STACK = 16;
static std::array<AudienceOverride, MAX_AUDIENCE_STACK> g_audienceStack{};
static size_t                        g_audienceDepth = 0;

uint32_t currentLogicFrame()
{
	return TheGameLogic ? static_cast<uint32_t>(TheGameLogic->getFrame()) : 0u;
}

uint8_t clampPlayerIndex(int playerIndex)
{
	if (playerIndex < 0)
		return 0u;
	if (playerIndex > 15)
		return 15u;
	return static_cast<uint8_t>(playerIndex);
}

void pushEvent(
	NetEventKind kind,
	const char* name,
	const Coord3D* pos,
	uint32_t objId,
	uint32_t secId,
	NetEventAudience defaultAudience,
	int defaultPlayer)
{
	if (!g_enabled || !name || name[0] == '\0')
		return;

	const uint32_t nameId = g_stringTable.intern(name);
	if (nameId == 0u)
		return;

	NetEventAudience aud = defaultAudience;
	int playerIdx = defaultPlayer;
	if (g_audienceDepth > 0)
	{
		const AudienceOverride& top = g_audienceStack[g_audienceDepth - 1];
		aud = top.audience;
		playerIdx = top.playerIndex;
	}

	CapturedNetEvent cap;
	cap.ev.frame = currentLogicFrame();
	cap.ev.kind = kind;
	cap.ev.nameId = nameId;
	if (pos != nullptr)
	{
		cap.ev.hasPosition = true;
		cap.worldX = static_cast<float>(pos->x);
		cap.worldY = static_cast<float>(pos->y);
		cap.worldZ = static_cast<float>(pos->z);
		cap.ev.posX = quantizePosXY(cap.worldX);
		cap.ev.posY = quantizePosXY(cap.worldY);
		cap.ev.posZ = quantizePosZ(cap.worldZ);
	}
	if (objId != 0u)
	{
		cap.ev.hasObjectId = true;
		cap.ev.objectId = objId;
	}
	if (secId != 0u)
	{
		cap.ev.hasSecondaryId = true;
		cap.ev.secondaryId = secId;
	}
	cap.ev.audience = aud;
	if (aud == NetEventAudience::OWNER || aud == NetEventAudience::ALLIES)
		cap.ev.player = clampPlayerIndex(playerIdx);

	g_queue.push_back(cap);
}

} // namespace

void NetEventBus::setEnabled(bool enabled)
{
	g_enabled = enabled;
}

bool NetEventBus::isEnabled()
{
	return g_enabled && TheGlobalData && TheGlobalData->m_dedicated;
}

void NetEventBus::reset()
{
	g_enabled = false;
	g_stringTable.clear();
	g_queue.clear();
	g_audienceDepth = 0;
}

void NetEventBus::captureFX(const char* name, const Coord3D* pos, uint32_t objId, uint32_t secId)
{
	pushEvent(NetEventKind::FX, name, pos, objId, secId, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureWeaponFire(const char* weaponName, const Coord3D* targetPos, uint32_t shooterId, uint32_t packedInfo)
{
	if (shooterId == 0u)
		return;
	pushEvent(NetEventKind::WEAPON_FIRE, weaponName, targetPos, shooterId, packedInfo, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureAudio(const char* name, const Coord3D* pos, uint32_t objId, NetEventAudience defaultAudience, int defaultPlayer)
{
	pushEvent(NetEventKind::AUDIO, name, pos, objId, 0u, defaultAudience, defaultPlayer);
}

void NetEventBus::captureEva(const char* name, NetEventAudience defaultAudience, int defaultPlayer)
{
	pushEvent(NetEventKind::EVA, name, nullptr, 0u, 0u, defaultAudience, defaultPlayer);
}

void NetEventBus::captureRadar(const char* name, const Coord3D* pos, NetEventAudience defaultAudience, int defaultPlayer)
{
	pushEvent(NetEventKind::RADAR, name, pos, 0u, 0u, defaultAudience, defaultPlayer);
}

void NetEventBus::captureText(const char* text, NetEventAudience defaultAudience, int defaultPlayer)
{
	pushEvent(NetEventKind::TEXT, text, nullptr, 0u, 0u, defaultAudience, defaultPlayer);
}

void NetEventBus::captureFloatingText(const char* text, const Coord3D* pos, uint32_t color)
{
	if (pos == nullptr)
		return;
	pushEvent(NetEventKind::TEXT, text, pos, 0u, color != 0u ? color : 0xFFFFFFFFu, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureParticle(const char* templateName, const Coord3D* pos, uint32_t attachId, uint32_t lifetimeFrames, bool tracked)
{
	if (!g_enabled || templateName == nullptr || templateName[0] == '\0' || pos == nullptr)
		return;
	std::string name((tracked && attachId != 0u) ? "PS!" : "PS:");
	name += templateName;
	pushEvent(NetEventKind::FX, name.c_str(), pos, attachId, lifetimeFrames, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureParticleStop(uint32_t attachId)
{
	if (attachId != 0u)
		pushEvent(NetEventKind::FX, "PS-", nullptr, attachId, 0u, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::drainEvents(std::vector<CapturedNetEvent>& outEvents)
{
	outEvents.clear();
	outEvents.swap(g_queue);
}

const NetStringTable& NetEventBus::getStringTable()
{
	return g_stringTable;
}

void NetEventBus::pushAudienceOverride(NetEventAudience audience, int playerIndex)
{
	if (g_audienceDepth < MAX_AUDIENCE_STACK)
	{
		g_audienceStack[g_audienceDepth].audience = audience;
		g_audienceStack[g_audienceDepth].playerIndex = playerIndex;
	}
	++g_audienceDepth;
}

void NetEventBus::popAudienceOverride()
{
	if (g_audienceDepth > 0)
		--g_audienceDepth;
}

bool NetEventBus::hasAudienceOverride(NetEventAudience& outAudience, int& outPlayerIndex)
{
	if (g_audienceDepth == 0)
		return false;
	const size_t idx = (g_audienceDepth <= MAX_AUDIENCE_STACK) ? (g_audienceDepth - 1) : (MAX_AUDIENCE_STACK - 1);
	outAudience = g_audienceStack[idx].audience;
	outPlayerIndex = g_audienceStack[idx].playerIndex;
	return true;
}

} // namespace Net
