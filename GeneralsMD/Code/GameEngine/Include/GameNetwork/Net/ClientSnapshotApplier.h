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

// TheSuperHackers @feature S5-02 ClientSnapshotApplier: creates/updates/removes proxy Objects from NetClient snapshots.

#include "GameNetwork/Net/SnapshotCodec.h"
#include "GameNetwork/Net/PresentationTrack.h"

#include <cstdint>
#include <map>
#include <unordered_map>
#include <vector>

class CommandButton;
class WeaponTemplate;
class Drawable;
class Object;

namespace Net
{

class NetClient;

class ClientSnapshotApplier
{
public:
	ClientSnapshotApplier() = default;
	~ClientSnapshotApplier() = default;

	void reset();
	// Negative for non-proxies: caller must use the native inventory instead.
	int passengers(uint32_t parent, void (*visit)(Object*,void*) = nullptr, void* data = nullptr) const;
	bool isProxy(uint32_t id) const;
	// What a container holds, for the checks that ask it on a client: false when it is not a proxy.
	bool passengerCount(const Object* container, int& count, int& slots) const;
	// See controlButtonState. 0 for non-proxies.
	int buttonState(const Object* obj, const CommandButton* button) const;
	// Own airfield: the server has no parking place left for another jet.
	bool parkingFull(const Object* obj) const;
	bool isDisplayContained(const Object* obj) const;
	Object* displayContainerOf(const Object* obj) const;
	// TheSuperHackers @bugfix QA 2026-12-20 Client proxies are never really contained: the riding add-on (portable structure)
	// of an Overlord-style container, or of the container itself, from the mirrored containedBy. Null for non-proxies.
	Object* displayRiderOf(const Object* container) const;
	Object* displayRiddenBy(const Object* rider) const;
	Object* topDisplayContainerOf(Object* obj) const;

	// Apply the latest snapshot held by client if newer than the last applied sequence.
	void applyIfNeeded(NetClient& client);
	bool runLifecycleRegression();
	static ClientSnapshotApplier& instance();
	double renderFrame() const { return m_renderFrame; }
	bool flashVisible(uint32_t id, int slot) const;
	bool flashBarrelVisible(uint32_t id, int slot, int barrelIdx, int barrelCount) const;
	bool renderConstruction(uint32_t id, float& percent) const;
	bool eventOrigin(uint32_t id, uint32_t tick, RenderPose& pose) const;
	bool renderJoint(uint32_t id, int slot, float& yaw, float& pitch) const;
	bool renderPose(uint32_t id, RenderPose& pose, RenderPose& rate) const;
	// Where the object is on screen at this moment. model: with everything logic did to the model, else just the object.
	bool drawnTransform(const Object* obj, Matrix3D& m, bool model) const;
	// TheSuperHackers @bugfix QA 2026-12-28 The FIRING model state lasts one tick and snapshots come every second tick, so shots on
	// the skipped ticks never played their firing animation. Every shot arrives as an event: show FIRING for one tick from it.
	void showShot(uint32_t id, int slot, unsigned barrel, uint32_t tick, bool emptiesClip);
	void showWindowShot(uint32_t id, const Coord3D& target, bool flash); // the same for someone shooting out of a building
	void showStream(uint32_t shooter, const WeaponTemplate* weapon, const Coord3D& target, uint32_t tick); // flame and toxin jets
	void setAnimTime(uint32_t id, uint32_t tick, uint32_t packed);
	// TheSuperHackers @bugfix QA 2026-12-28 The body gets its health as soon as it arrives, the picture runs a few ticks behind.
	// While true, ActiveBody leaves the damaged model, smoke and sparks to updatePresentationStates; otherwise the model
	// flickers damaged - intact - damaged and restarts its animations (the gunner of a Technical stood on the wreck).
	static bool damageVisualsDeferred() { return s_deferDamageVisuals; }

	size_t proxyCount() const { return m_proxies.size(); }
	size_t ghostCount() const;
	float lastFps() const { return m_lastFps; }
	double lastDelayTicks() const { return m_lastDelayTicks; }

private:
	// High reserved ObjectID range so client-only objects never collide with server ObjectIDs.
	static constexpr uint32_t CLIENT_LOCAL_ID_BASE = 0x40000000u;

	struct ProxyRecord
	{
		uint32_t objectID = 0;
		uint16_t templateID = 0;
		uint8_t  ownerPlayerIndex = 0;
		bool     isGhost = false;
		bool     hiddenByContainer = false;
		uint32_t containedBy = 0;
		int32_t  lastPosX = 0;
		int32_t  lastPosY = 0;
		int32_t  lastPosZ = 0;
		PresentationTrack track;
		FlashPulses flashes;
		uint32_t displayedSample = 0;
		bool hasDisplayedSample = false;
		int      shotSlot = -1;           // weapon slot shown as FIRING during render tick shotTick
		uint32_t shotTick = 0;
		uint32_t shotServerTick = 0;
		bool     shotReloads = false;     // the clip is empty: RELOADING follows the shot, not BETWEEN_FIRING_SHOTS
		uint32_t animTime = 0;            // pending setAnimTime value, 0 = none
		uint32_t animTimeTick = 0;
		bool animTimeApplied = false;
		bool     damagePending = false;   // the body changed its damage state, the picture has not reached that tick yet
		uint8_t  damageFrom = 0;          // BodyDamageType on screen
		uint32_t damageTick = 0;
		int      visionSpiedPlayer = -1;
		int      idleWorkerPlayer = -1; // player list this proxy sits in for the idle-worker button
		bool     wasUnderConstruction = false;
		uint16_t lastShroudClearingRange = 0;
		NetControl control;               // on the proxy
		bool     hasControl = false;
		NetLook  look;                    // newest look received
		NetLook  shownLook;               // look on screen
		std::vector<std::pair<uint32_t, NetLook>> looks; // on their way to the screen, by tick
		bool     flies = false;           // missile, shell, bomb
		bool     waiting = false;         // flies: the picture has not reached the tick of the launch yet
		bool     landed = false;          // flies: gone on the server, the picture has not reached that tick yet
		uint32_t firstTick = 0;
		uint32_t landedTick = 0;          // of the snapshot without it
	};
	void removeProxy(std::unordered_map<uint32_t, ProxyRecord>::iterator it, uint32_t tick);
	void updateFlights();
	std::vector<uint32_t> m_flights;  // waiting or landed
	struct Stream { uint32_t id = 0, lastShot = 0; float x = 0, y = 0; };
	std::map<std::pair<uint32_t, const WeaponTemplate*>, Stream> m_streams; // shooter and weapon -> object that draws the jet
	static void showLook(Object* obj, Drawable* draw, ProxyRecord& rec, const NetLook& look);

	Object* createProxy(const NetObjectState& state);
	void updatePresentationStates();
	static void applyAnimTime(Drawable* draw, ProxyRecord& rec);
	static void showDamageState(Object* obj, Drawable* draw, ProxyRecord& rec, uint32_t tick);
	static bool s_deferDamageVisuals;
	bool m_shotsMarked = false; // the server marks the shots of the selected weapon (v0.1.17+); older ones: use the FIRING flags
	void applyObjects(const std::vector<NetObjectState>& objs, uint32_t tick, int viewer, bool onlyFlights = false);
	void applyObjectState(Object* obj, ProxyRecord& rec, const NetObjectState& state, bool isNew, int viewer);
	void applyPlayerState(const NetClient& client, const NetPlayerState& ps);
	void logPeriodicStats(const NetClient& client, uint32_t serverFrame) const;
	// TheSuperHackers @fix CTO 12/12/2026 Server sends startPos=-1, so the "Player_N_Start" camera waypoint
	// is never found and the client renders an off-map view (black screen). Point the camera at the local
	// player's Command Center (or first own object) as soon as it arrives in a snapshot.
	void ensureCameraOnOwnBase(const NetClient& client);
	std::unordered_map<uint32_t, ProxyRecord> m_proxies;
	std::unordered_map<uint32_t,std::vector<uint32_t>> m_passengers;
	std::unordered_map<uint32_t,uint32_t> m_riders; // container id -> riding portable structure id (any owner)
	struct WindowGun { uint32_t drawable = 0; double flashEnd = -1; };
	std::unordered_map<uint32_t,WindowGun> m_windowGuns; // soldier id -> gun barrel in the window of the building
	void updateWindowGuns();
	RecentEventOrigins m_recentOrigins;
	double m_renderFrame = -1;
	float m_statsTime = 0;
	unsigned m_statsFrames = 0;
	float m_fpsWindowTime = 0;
	unsigned m_fpsWindowFrames = 0;
	float m_lastFps = 0;
	double m_lastDelayTicks = 0;
	uint32_t m_applyTick = 0; // tick of the snapshot being applied
	uint64_t                                  m_lastAppliedSeq = 0;
	mutable uint32_t                          m_nextLogFrame = 300;
	bool                                      m_cameraPositioned = false;
};

} // namespace Net
