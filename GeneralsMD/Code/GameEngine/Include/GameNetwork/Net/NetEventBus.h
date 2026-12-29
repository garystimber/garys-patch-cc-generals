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

// How game logic sets the length of the animation a unit is playing (Drawable::setAnimation*).
enum class AnimTimeKind : uint32_t { LOOP = 0, COMPLETE = 1, FRAME = 2 };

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
	static void captureAudio(const char* name, const Coord3D* pos, uint32_t objId, NetEventAudience defaultAudience, int defaultPlayer, uint32_t loopKey = 0u);
	// Endless sounds: captureAudio with a loopKey (in secondaryId) starts one, stopLoop sends FX "AL-" and is false for other handles.
	static void startLoop(uint32_t loopKey);
	static bool stopLoop(uint32_t loopKey);
	static bool isLoopActive(uint32_t loopKey);
	static void captureEva(const char* name, NetEventAudience defaultAudience, int defaultPlayer);
	static void captureRadar(const char* name, const Coord3D* pos, NetEventAudience defaultAudience, int defaultPlayer);
	static void captureText(const char* text, NetEventAudience defaultAudience, int defaultPlayer);
	// The typed caption of a map script ("MC|milliseconds|label"). Maps show their intro in the script pass of frame 0, before
	// the match start enables the bus: that one is kept and sent then.
	static void captureCaption(const char* label, int milliseconds);
	// TheSuperHackers @bugfix QA 2026-12-20 World floating text ('+$N' from hackers, supply docks, oil, crates): a TEXT event
	// with a position and the color in secondaryId. Clients draw it with InGameUI::addFloatingText.
	static void captureFloatingText(const char* text, const Coord3D* pos, uint32_t color);
	// TheSuperHackers @bugfix QA 2026-12-29 Small pictures floating up in the world (promotion chevron, picked up crate, healed):
	// FX event "WA:<animation>|<options>|<seconds>|<rise per second>". Clients draw it with InGameUI::addWorldAnimation.
	static void captureWorldAnimation(const char* animation, const Coord3D* pos, uint32_t options, float seconds, float rise);
	// TheSuperHackers @bugfix QA 2026-12-20 Particle systems that game logic creates directly (heal pulses, hacker disable
	// sparks): an FX event named "PS:<template>". With attachId the position is the offset from that object;
	// lifetimeFrames 0 keeps the template lifetime.
	// tracked: the client remembers the system under attachId until captureParticleStop(attachId) ("PS!" prefix).
	static void captureParticle(const char* templateName, const Coord3D* pos, uint32_t attachId, uint32_t lifetimeFrames, bool tracked = false, const Coord3D* worldPos = nullptr);
	static void captureParticleStop(uint32_t attachId);

	// TheSuperHackers @bugfix QA 2026-12-28 Pictures made by logic only. "FI:<frames>" / "FO:<frames>": the object fades in / out (units
	// of an ambush). "RP+<rope>|..." a rope let down from a helicopter at a place, "RP-" it is let go; the id is the server's drawable.
	static void captureFade(uint32_t objId, const Coord3D* worldPos, bool in, uint32_t frames);
	// TheSuperHackers @bugfix QA 2026-12-29 An object flashes once (being captured, changed sides, took a crate, got stealth):
	// "CF:<red>|<green>|<blue>", the finished colour, which may be below zero. Clients used to guess the colour of the capturer.
	static void captureFlash(uint32_t objId, const Coord3D* worldPos, float red, float green, float blue);
	static void captureRope(uint32_t key, const Coord3D* top, const char* rope, float length, float dropSpeed, float width,
		float red, float green, float blue, float wobbleLen, float wobbleAmp, float wobbleRate);
	static void captureRopeEnd(uint32_t key);
	// TheSuperHackers @bugfix QA 2026-12-28 Flying wreckage (GenericDebris) gets its model by name when it is made; clients tracked an
	// object without a model. FX event "DB:<model>|<team color 0/1>|<shadow type>|<3 animations>|<final FX>" for the object.
	static void captureDebris(uint32_t objId, const Coord3D* worldPos, const char* model, bool teamColor, int shadowType,
		const char* animInitial, const char* animFlying, const char* animFinal, const char* fxFinal);

	// TheSuperHackers @bugfix QA 2026-12-28 Animation length set by game logic (pre-attack, hacking, unpacking, deploying): an FX event
	// "AT!" with kind and frames in secondaryId. Clients played those animations at their natural speed.
	static void captureAnimTime(uint32_t objId, AnimTimeKind kind, uint32_t frames);

	// TheSuperHackers @bugfix QA 2026-12-28 Laser beams (laser weapons, targeting lasers, particle cannon). Their end points live in a
	// client module the server never shares, so clients drew no beam at all. FX events: "LZ!<template>|<bone>|<grow>|<life>" with the
	// end point, the shooter in objectId and the beam key in secondaryId; without a shooter "LS!" brings the start point first.
	// "LD!" starts the decay (frames in objectId), "LZ-" removes a beam without a known lifetime (life 0).
	// "^" instead of "!": the height is LASER_HIGH_Z more than sent (the particle cannon comes from above the position range).
	static constexpr float LASER_HIGH_Z = 2000.0f;
	static void captureLaser(const char* templateName, const char* boneName, uint32_t key, uint32_t shooterId, const Coord3D* start,
		const Coord3D* end, int growFrames, uint32_t lifeFrames);
	static void captureLaserDecay(uint32_t key, uint32_t frames);
	static void captureLaserStop(uint32_t key);

	// Model states the game logic has looked at, once each per round ("MS!<template>|<draw module>|<state>", see
	// W3DModelDraw::sendLogicSaw). A new round starts with a match and when somebody joins a running one.
	static void captureModelState(const char* templateName, int module, const char* state); // number, or "FROMKEY>TOKEY" for a transition
	static unsigned modelStateRound();
	static void nextModelStateRound();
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
