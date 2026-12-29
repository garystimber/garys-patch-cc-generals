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

// TheSuperHackers @feature S2-03 Dedicated server GNS connection manager.

#include "GameNetwork/Net/CommandValidator.h"
#include "GameNetwork/Net/NetProtocol.h"
#include "GameNetwork/Net/SnapshotCodec.h"
#include "GameNetwork/Net/EventCodec.h"
#include "GameNetwork/Net/NetEventBus.h"

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <memory>
#include <vector>

#include <steam/steamnetworkingsockets.h>

class Object;
class Player;

namespace Net
{

struct ServerSlotConfig
{
	int     slotIndex = 0;
	int     playerIndex = 0;
	bool    isHuman = false;
	// TheSuperHackers @feature S5-01 Slot setup echoed in MatchStart for client GameInfo parity.
	uint8_t slotState = 0;
	int16_t playerTemplate = -1;
	int8_t  teamNumber = -1;
};

#if defined(RTS_HAS_NETCODE) && defined(RTS_TEST_API)
class NetServerManager;
struct TestApiServerSummary;
bool testApiGetServerSummary(const NetServerManager* mgr, TestApiServerSummary& out);
bool testApiDropServerSlot(NetServerManager* mgr, int slotIndex, const char* reason);
#endif

class NetServerManager
{
#if defined(RTS_HAS_NETCODE) && defined(RTS_TEST_API)
	friend bool testApiGetServerSummary(const NetServerManager* mgr, TestApiServerSummary& out);
	friend bool testApiDropServerSlot(NetServerManager* mgr, int slotIndex, const char* reason);
#endif
public:
	NetServerManager();
	~NetServerManager();

	NetServerManager(const NetServerManager&) = delete;
	NetServerManager& operator=(const NetServerManager&) = delete;

	bool startListening(uint16_t port, const std::vector<ServerSlotConfig>& slots);
	void shutdown();

	// Pump GNS callbacks and drain incoming messages.
	void poll();

	// TheSuperHackers @feature S2-05 Map server slot indices to real GameLogic Player* / PlayerIndex.
	void bindPlayersFromGameLogic();

	// Notify connected clients that the match has started and mark unfilled human slots idle.
	void onMatchStart(uint32_t seed, const std::string& mapName, uint32_t mapCRC = 0u, uint32_t mapSize = 0u);

	// TheSuperHackers @feature S3-02 Send quantized full/delta snapshots to all connected clients on Lane 3.
	// onlyWithoutBaseline: send only to clients that have not acked any snapshot yet (rejoin during a pause).
	void sendSnapshots(uint32_t serverFrame, bool onlyWithoutBaseline = false);
	void rememberFlights(uint32_t serverFrame); // on the ticks between snapshots
	bool anyClientWithoutBaseline() const;

	// TheSuperHackers @feature S3-02 Log per-client snapshot rate, avg/max bytes, and KB/s over the last window.
	void logSnapshotStats(uint32_t currentFrame, uint32_t windowLogicFrames);

	// TheSuperHackers @feature S3-03 Log Drawable & model-condition diagnostic counts for headless verification.
	void logDrawableDiagnostics(uint32_t frame) const;

	static void rejectPlacement(int playerIndex, uint32_t seq, uint16_t type, int code);
	int  humanSlotCount() const;
	std::string slotPlayerName(int slotIndex) const; // nickname from the handshake, empty if nobody joined
	int  connectedHumanCount() const;
	bool allHumanSlotsFilled() const;
	uint64_t receivedUserCmdCount() const { return m_receivedUserCmdCount; }
	uint64_t acceptedUserCmdCount() const { return m_acceptedUserCmdCount; }
	uint64_t rejectedUserCmdCount() const { return m_rejectedUserCmdCount; }

	// Look up authoritative player index for a connection (-1 if unassigned).
	int getPlayerIndexForConnection(HSteamNetConnection hConn) const;
	Player* getPlayerForSlot(int slotIndex) const;

	// TheSuperHackers @feature QA 2026-12-16 Dota-style match pause. Call once per server loop iteration
	// after poll(); returns false while the match is paused or counting down to resume (skip the logic tick
	// and snapshot send, keep polling).
	bool updatePause();
	bool isLogicPaused() const { return m_pausePhase != PausePhase::Running; }
	PausePhase pausePhase() const { return m_pausePhase; }

	// TheSuperHackers @feature QA 2026-12-17 End of match: call after a logic tick (cheap; samples every 15 frames).
	// Uses the game's VictoryConditions per slot; tells eliminated players at once and everyone when one
	// alliance (or no human) is left. matchEndLingerDone() becomes true MATCH_END_LINGER_SEC later (or once
	// every client left) so the dedicated loop can exit cleanly.
	void checkMatchOutcome(uint32_t serverFrame);
	bool matchEnded() const { return m_matchEnded; }
	bool matchEndLingerDone() const;
	static constexpr double MATCH_END_LINGER_SEC = 20.0;

	static constexpr int    MAX_PAUSES_PER_PLAYER = 3;
	static constexpr double UNPAUSE_LOCK_SEC      = 30.0;  // others may unpause after this long
	static constexpr double RESUME_COUNTDOWN_SEC  = 3.0;
	static constexpr double AUTO_RESUME_SEC       = 300.0; // safety: a pause never lasts longer
	// TheSuperHackers @feature QA 2026-12-17 A player dropping out pauses the match by itself; nobody may
	// unpause for this long unless that player comes back (which starts the resume countdown on its own).
	static constexpr double DROP_PAUSE_SEC        = 120.0;

private:
	// TheSuperHackers @feature S3-02 Per-client 64-entry snapshot ring buffer and bandwidth telemetry.
	static constexpr size_t SNAPSHOT_RING_SIZE = 64;
	// TheSuperHackers @feature S3-03 Warn when a snapshot frame exceeds 64 KB; throttle unacked FULLs to 1 per 500 ms.
	static constexpr size_t SNAPSHOT_WARN_BYTES = 65536;
	static constexpr double FULL_SNAPSHOT_MIN_INTERVAL_SEC = 0.5;

	struct SnapshotRingEntry
	{
		uint32_t                    frame = 0;
		bool                        valid = false;
		std::vector<NetObjectState> objects;
		NetPlayerState              playerState;
	};

	// TheSuperHackers @feature S4-02 Frozen last-seen structure state for fog-of-war ghosts.
	struct GhostRecord
	{
		NetObjectState state;
		float          worldX = 0.0f;
		float          worldY = 0.0f;
		float          worldZ = 0.0f;
	};

	struct ClientSnapshotState
	{
		std::array<SnapshotRingEntry, SNAPSHOT_RING_SIZE> ring{};
		size_t   ringHead = 0;
		uint32_t newestAckedFrame = 0;
		uint64_t snapshotsSent = 0;
		uint64_t fullSnapshotsSent = 0;
		uint64_t deltaSnapshotsSent = 0;
		uint64_t acksReceived = 0;
		bool     lastWasDelta = false;
		double   lastFullSentSec = -1.0;

		// TheSuperHackers @feature S4-02 Per-client ghost set and last-seen structure cache.
		std::unordered_map<uint32_t, GhostRecord> ghosts;
		std::unordered_map<uint32_t, GhostRecord> lastSeenStructures;

		uint32_t windowSnapCount = 0;
		uint32_t windowFullCount = 0;
		uint32_t windowDeltaCount = 0;
		uint64_t windowBytesSum = 0;
		size_t   windowBytesMax = 0;
		// TheSuperHackers @feature S4-02 Per-client interest filter cost telemetry (ms/snapshot).
		double   windowFilterMsSum = 0.0;
		double   windowFilterMsMax = 0.0;
		uint32_t windowFilterCount = 0;
		// TheSuperHackers @feature S3B-01 Per-client Lane 2 event stream state & 300-frame telemetry.
		uint32_t lastSentStringId = 0;
		uint32_t windowEventCount = 0;
		uint64_t windowEventBytes = 0;
		uint32_t windowEventBatches = 0;
		uint64_t totalEventsSent = 0;
		uint64_t totalEventBytesSent = 0;

		void reset()
		{
			for (SnapshotRingEntry& e : ring)
			{
				e.frame = 0;
				e.valid = false;
				e.objects.clear();
				e.playerState = NetPlayerState{};
			}
			ringHead = 0;
			newestAckedFrame = 0;
			snapshotsSent = 0;
			fullSnapshotsSent = 0;
			deltaSnapshotsSent = 0;
			acksReceived = 0;
			lastWasDelta = false;
			lastFullSentSec = -1.0;
			ghosts.clear();
			lastSeenStructures.clear();
			lastSentStringId = 0;
			totalEventsSent = 0;
			totalEventBytesSent = 0;
			resetWindow();
		}

		void resetWindow()
		{
			windowSnapCount = 0;
			windowFullCount = 0;
			windowDeltaCount = 0;
			windowBytesSum = 0;
			windowBytesMax = 0;
			windowFilterMsSum = 0.0;
			windowFilterMsMax = 0.0;
			windowFilterCount = 0;
			windowEventCount = 0;
			windowEventBytes = 0;
			windowEventBatches = 0;
		}
	};

	struct SlotStateInfo
	{
		int                 slotIndex = 0;
		int                 playerIndex = 0;
		bool                isHuman = false;
		bool                spectator = false;
		bool                observeAll = false; // TheSuperHackers @feature QA 2026-12-21 original-style observer: whole map, no player view
		uint8_t             slotState = 0;
		int16_t             playerTemplate = -1;
		int8_t              teamNumber = -1;
		bool                connected = false;
		HSteamNetConnection conn = k_HSteamNetConnection_Invalid;
		std::string         playerName;
		ClientSnapshotState snap;
		int                 pausesUsed = 0; // survives reconnects; reset at match start
		bool                defeated = false;                 // eliminated (VictoryConditions); reset at match start
		MatchOutcome        outcome = MatchOutcome::None;     // last result sent to this slot
		std::shared_ptr<const std::vector<uint8_t>> replay;   // replay being sent to this client (null = none)
		size_t              replayOffset = 0;
		double              lastReplayRequestSec = -1.0e9;
	};

	static void onConnectionStatusChangedStatic(SteamNetConnectionStatusChangedCallback_t* info);
	void onConnectionStatusChanged(SteamNetConnectionStatusChangedCallback_t* info);

	void handleIncomingMessage(HSteamNetConnection hConn, const uint8_t* data, size_t size);
	void handleHandshakeRequest(HSteamNetConnection hConn, const uint8_t* payload, size_t len);
	void handleUserCmd(HSteamNetConnection hConn, const uint8_t* payload, size_t len);
	void handleSnapshotAck(HSteamNetConnection hConn, const uint8_t* payload, size_t len);
	void handlePauseRequest(HSteamNetConnection hConn, const uint8_t* payload, size_t len);
	void beginResume(int bySlotIdx, const char* why);
	void buildPauseState(const SlotStateInfo* recipient, PauseNotice notice, PauseState& out) const;
	void sendPauseStateTo(SlotStateInfo& slot, PauseNotice notice);
	void broadcastPauseState();
	bool pauserConnected() const;
	int  connectedPlayerCount() const; // connected humans that are not spectators
	void sendMatchResultTo(SlotStateInfo& slot);
	// TheSuperHackers @feature QA 2026-12-22 Match replay for the players: sent at match end, or on request to a player who leaves early.
	void handleReplayRequest(HSteamNetConnection hConn);
	void pumpReplays();
	static std::shared_ptr<const std::vector<uint8_t>> captureReplay();
	std::shared_ptr<const std::vector<uint8_t>> m_finalReplay;
	std::string slotDisplayName(const SlotStateInfo& slot) const;
	void extractSingleObject(const Object* obj, NetObjectState& outState);
	void buildClientView(
		SlotStateInfo& slot,
		const std::vector<Object*>& worldObjs,
		std::vector<uint8_t>& extractedFlags,
		std::vector<NetObjectState>& extractedCache,
		std::vector<NetObjectState>& outClientObjects,
		double& outFilterMs);
	void writeScopeDumpAll(uint32_t serverFrame, const std::vector<Object*>& worldObjs) const;
	void writeScopeDumpClient(uint32_t serverFrame, const SlotStateInfo& slot, const std::vector<NetObjectState>& clientObjects) const;
	// TheSuperHackers @feature S3B-01 Filter & batch captured events per client on Lane 2 + eventDump.
	void sendInitialStringTables();
	// TheSuperHackers @feature S6-01 CTO Reconnect: send the full event string table to one (re)joining slot.
	void sendStringTableTo(SlotStateInfo& slot);
	// Encoded MatchStart frame, cached so a reconnecting client gets the identical match setup.
	std::vector<uint8_t> m_matchStartFrame;
	std::vector<uint8_t> m_playerNamesFrame; // TheSuperHackers @feature QA 2026-12-21 nicknames, resent with MatchStart
	void filterAndSendEvents(
		SlotStateInfo& slot,
		const std::vector<NetObjectState>& clientObjects,
		const std::vector<CapturedNetEvent>& capturedEvents);
	void appendEventDumpServerAll(const std::vector<CapturedNetEvent>& capturedEvents);
	void appendEventDumpClientSent(const SlotStateInfo& slot, const std::vector<NetEvent>& sentEvents);
	void extractPlayerState(int playerIndex, NetPlayerState& outState) const;
	void buildMatchScores(MatchScores& scores) const;
	void sendObserverStats(uint32_t serverFrame);

	bool configureLanes(HSteamNetConnection hConn);
	bool sendFrame(HSteamNetConnection hConn, Lane lane, const std::vector<uint8_t>& frame, bool reliable);
	void sendHandshakeRejectAndClose(HSteamNetConnection hConn, RejectReason code, const char* reason);
	void sendCommandReject(HSteamNetConnection hConn, uint32_t clientSeq, uint16_t msgType, RejectReason code, const std::string& reason);

	// TheSuperHackers @fix CTO 12/13/2026 The command lane is reliable+ordered, so a UserCmd sequence number
	// must never execute twice. Guards against duplicated sends (observed: one build click produced two units).
	std::unordered_map<int, uint32_t> m_lastCmdSeqByPlayer;
	void dispatchValidatedCmd(int playerIndex, const UserCmd& cmd);
	void sendDebugObjectLists();
	static double getMonotonicSec();

	static NetServerManager* s_activeInstance;

	ISteamNetworkingSockets*                     m_sockets = nullptr;
	HSteamListenSocket                           m_listenSocket = k_HSteamListenSocket_Invalid;
	HSteamNetPollGroup                           m_pollGroup = k_HSteamNetPollGroup_Invalid;
	// TheSuperHackers @feature CTO2 2026-12-13 S6-02 read-only player-view spectators.
	int m_playableCount = 0;
	std::vector<SlotStateInfo>                   m_slots;
	std::unordered_map<HSteamNetConnection, int> m_connToSlotIdx;
	std::unordered_set<HSteamNetConnection>      m_pendingConns;
	bool                                         m_matchStarted = false;
	CommandValidator                             m_validator;
	uint64_t                                     m_receivedUserCmdCount = 0;
	uint64_t                                     m_acceptedUserCmdCount = 0;
	uint64_t                                     m_rejectedUserCmdCount = 0;
	std::unordered_set<uint32_t>                 m_loggedClampObjects;
	bool                                         m_scopeDumped = false;
	bool                                         m_eventDumpInitialized = false;

	PausePhase                                   m_pausePhase = PausePhase::Running;
	int                                          m_pauseBySlotIdx = -1; // index into m_slots, -1 = server
	double                                       m_pauseStartSec = 0.0;
	bool                                         m_dropPause = false; // current pause was started by a disconnect
	double                                       m_resumeAtSec = 0.0;

	bool                                         m_matchEnded = false;
	double                                       m_matchEndSec = 0.0;
	uint32_t                                     m_matchEndFrame = 0;
	std::string                                  m_matchWinners;
};

} // namespace Net
