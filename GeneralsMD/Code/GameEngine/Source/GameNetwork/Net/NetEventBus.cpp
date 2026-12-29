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
#include <unordered_set>

#include "Common/GlobalData.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"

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
static std::string                   g_startCaption; // see captureCaption
static NetStringTable                g_stringTable;
static std::vector<CapturedNetEvent> g_queue;
static std::unordered_set<uint32_t> g_loops;
static unsigned                      g_modelStateRound = 1u;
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
	if (enabled && !g_startCaption.empty())
		captureText(g_startCaption.c_str(), NetEventAudience::GLOBAL, 0);
	g_startCaption.clear();
}

bool NetEventBus::isEnabled()
{
	return g_enabled && TheGlobalData && TheGlobalData->m_dedicated;
}

void NetEventBus::reset()
{
	++g_modelStateRound;
	g_enabled = false;
	g_stringTable.clear();
	g_queue.clear();
	g_audienceDepth = 0;
	g_loops.clear();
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

void NetEventBus::captureAudio(const char* name, const Coord3D* pos, uint32_t objId, NetEventAudience defaultAudience, int defaultPlayer, uint32_t loopKey)
{
	pushEvent(NetEventKind::AUDIO, name, pos, objId, loopKey, defaultAudience, defaultPlayer);
}

void NetEventBus::startLoop(uint32_t loopKey)
{
	if (isEnabled())
		g_loops.insert(loopKey);
}

bool NetEventBus::stopLoop(uint32_t loopKey)
{
	if (g_loops.erase(loopKey) == 0u)
		return false;
	pushEvent(NetEventKind::FX, "AL-", nullptr, 0u, loopKey, NetEventAudience::GLOBAL, 0);
	return true;
}

bool NetEventBus::isLoopActive(uint32_t loopKey)
{
	return g_loops.count(loopKey) > 0u;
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

void NetEventBus::captureCaption(const char* label, int milliseconds)
{
	if (!label || !label[0])
		return;
	const std::string text = "MC|" + std::to_string(milliseconds) + "|" + label;
	if (g_enabled)
		captureText(text.c_str(), NetEventAudience::GLOBAL, 0);
	else
		g_startCaption = text;
}

void NetEventBus::captureFloatingText(const char* text, const Coord3D* pos, uint32_t color)
{
	if (pos == nullptr)
		return;
	pushEvent(NetEventKind::TEXT, text, pos, 0u, color != 0u ? color : 0xFFFFFFFFu, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureWorldAnimation(const char* animation, const Coord3D* pos, uint32_t options, float seconds, float rise)
{
	if (!g_enabled || !animation || !animation[0] || !pos)
		return;
	char numbers[64];
	std::snprintf(numbers, sizeof(numbers), "|%u|%.3f|%.3f", static_cast<unsigned>(options), seconds, rise);
	pushEvent(NetEventKind::FX, (std::string("WA:") + animation + numbers).c_str(), pos, 0u, 0u, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureParticle(const char* templateName, const Coord3D* pos, uint32_t attachId, uint32_t lifetimeFrames, bool tracked, const Coord3D* worldPos)
{
	if (!g_enabled || templateName == nullptr || templateName[0] == '\0' || pos == nullptr)
		return;
	std::string name((tracked && attachId != 0u) ? "PS!" : "PS:");
	name += templateName;
	const size_t before = g_queue.size();
	pushEvent(NetEventKind::FX, name.c_str(), pos, attachId, lifetimeFrames, NetEventAudience::POSITIONAL, 0);
	// With attachId the position is an offset from the object: visibility needs the place in the world.
	if (attachId != 0u && !worldPos && TheGameLogic)
		if (const Object* obj = TheGameLogic->findObjectByID(static_cast<ObjectID>(attachId)))
			worldPos = obj->getPosition();
	if (worldPos && attachId != 0u && g_queue.size() > before)
	{
		g_queue.back().worldX = static_cast<float>(worldPos->x);
		g_queue.back().worldY = static_cast<float>(worldPos->y);
		g_queue.back().worldZ = static_cast<float>(worldPos->z);
	}
}

void NetEventBus::captureFade(uint32_t objId, const Coord3D* worldPos, bool in, uint32_t frames)
{
	if (!g_enabled || !worldPos)
		return;
	pushEvent(NetEventKind::FX, ((in ? "FI:" : "FO:") + std::to_string(frames)).c_str(), worldPos, objId, 0u, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureFlash(uint32_t objId, const Coord3D* worldPos, float red, float green, float blue)
{
	if (!g_enabled || !worldPos)
		return;
	char name[64];
	std::snprintf(name, sizeof(name), "CF:%.3f|%.3f|%.3f", red, green, blue);
	pushEvent(NetEventKind::FX, name, worldPos, objId, 0u, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureRope(uint32_t key, const Coord3D* top, const char* rope, float length, float dropSpeed, float width,
	float red, float green, float blue, float wobbleLen, float wobbleAmp, float wobbleRate)
{
	if (!g_enabled || !top || !rope || !rope[0] || key == 0u)
		return;
	char numbers[160];
	std::snprintf(numbers, sizeof(numbers), "|%.0f %.3f %.3f %.3f %.3f %.3f %.2f %.3f %.4f", length, dropSpeed, width, red, green, blue, wobbleLen, wobbleAmp, wobbleRate);
	pushEvent(NetEventKind::FX, (std::string("RP+") + rope + numbers).c_str(), top, 0u, key, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureRopeEnd(uint32_t key)
{
	if (g_enabled && key != 0u)
		pushEvent(NetEventKind::FX, "RP-", nullptr, 0u, key, NetEventAudience::GLOBAL, 0);
}

void NetEventBus::captureDebris(uint32_t objId, const Coord3D* worldPos, const char* model, bool teamColor, int shadowType,
	const char* animInitial, const char* animFlying, const char* animFinal, const char* fxFinal)
{
	if (!g_enabled || !worldPos || !model || !model[0])
		return;
	const std::string name = std::string("DB:") + model + (teamColor ? "|1|" : "|0|") + std::to_string(shadowType) + '|' +
		animInitial + '|' + animFlying + '|' + animFinal + '|' + fxFinal;
	pushEvent(NetEventKind::FX, name.c_str(), worldPos, objId, 0u, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureParticleStop(uint32_t attachId)
{
	if (attachId != 0u)
		pushEvent(NetEventKind::FX, "PS-", nullptr, attachId, 0u, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureAnimTime(uint32_t objId, AnimTimeKind kind, uint32_t frames)
{
	if (!g_enabled || objId == 0u)
		return;
	if (frames > 0x00FFFFFFu)
		frames = 0x00FFFFFFu;
	// Bit 31 keeps the value non-zero, so it is always sent.
	pushEvent(NetEventKind::FX, "AT!", nullptr, objId, 0x80000000u | (static_cast<uint32_t>(kind) << 24) | frames, NetEventAudience::POSITIONAL, 0);
}

void NetEventBus::captureLaser(const char* templateName, const char* boneName, uint32_t key, uint32_t shooterId,
	const Coord3D* start, const Coord3D* end, int growFrames, uint32_t lifeFrames)
{
	if (!g_enabled || !templateName || !templateName[0] || key == 0u || !start || !end)
		return;
	const bool highStart = start->z > LASER_HIGH_Z;
	const bool highEnd = end->z > LASER_HIGH_Z;
	// The beam from the sky has no object behind it, so the original draws it through the fog of war as well.
	const NetEventAudience audience = (highStart || highEnd) ? NetEventAudience::GLOBAL : NetEventAudience::POSITIONAL;
	if (shooterId == 0u)
	{
		Coord3D from = *start;
		if (highStart)
			from.z -= LASER_HIGH_Z;
		pushEvent(NetEventKind::FX, highStart ? "LS^" : "LS!", &from, 0u, key, audience, 0);
	}
	std::string name(highEnd ? "LZ^" : "LZ!");
	name += templateName;
	name += '|';
	name += boneName ? boneName : "";
	name += '|' + std::to_string(growFrames) + '|' + std::to_string(lifeFrames);
	Coord3D to = *end;
	if (highEnd)
		to.z -= LASER_HIGH_Z;
	const size_t before = g_queue.size();
	pushEvent(NetEventKind::FX, name.c_str(), &to, shooterId, key, audience, 0);
	if (g_queue.size() > before)
	{
		// Who may see it is decided where the beam starts, not at its far end.
		g_queue.back().worldX = static_cast<float>(start->x);
		g_queue.back().worldY = static_cast<float>(start->y);
		g_queue.back().worldZ = static_cast<float>(start->z);
	}
}

void NetEventBus::captureLaserDecay(uint32_t key, uint32_t frames)
{
	pushEvent(NetEventKind::FX, "LD!", nullptr, frames, key, NetEventAudience::GLOBAL, 0);
}

void NetEventBus::captureLaserStop(uint32_t key)
{
	pushEvent(NetEventKind::FX, "LZ-", nullptr, 0u, key, NetEventAudience::GLOBAL, 0);
}

void NetEventBus::captureModelState(const char* templateName, int module, const char* state)
{
	if (!g_enabled || !templateName || !templateName[0])
		return;
	const std::string name = std::string("MS!") + templateName + '|' + std::to_string(module) + '|' + state;
	pushEvent(NetEventKind::FX, name.c_str(), nullptr, 0u, 0u, NetEventAudience::GLOBAL, 0);
}

unsigned NetEventBus::modelStateRound()
{
	return g_modelStateRound;
}

void NetEventBus::nextModelStateRound()
{
	++g_modelStateRound;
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
