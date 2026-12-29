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

// TheSuperHackers @feature S5-01 Reusable GNS client networking core (pumped once per frame by real client and NetClientStub).

#include "GameNetwork/Net/EventCodec.h"
#include "GameNetwork/Net/PlaybackQueue.h"
#include "GameNetwork/Net/NetProtocol.h"
#include "GameNetwork/Net/SnapshotCodec.h"

#include <array>
#include <utility>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// Forward declarations avoid pulling Steam's steamtypes.h (which conflicts with engine uint32 typedef) into engine headers.
class ISteamNetworkingSockets;
struct SteamNetConnectionStatusChangedCallback_t;

namespace Net
{

// TheSuperHackers @feature S5-01 Compute FNV-1a 32 hash of ThingTemplate name list (in ID order) + mapCRC.
uint32_t computeDataHash(uint32_t mapCRC);

class NetClient
{
public:
	NetClient();
	~NetClient();

	NetClient(const NetClient&) = delete;
	NetClient& operator=(const NetClient&) = delete;

	bool connect(
		const char* addrPort,
		const char* playerName,
		int requestedSlot = -1,
		float fakeLossPct = 0.0f,
		int fakeLagMs = 0,
		int dumpTableFrame = -1,
		int eventDumpFrom = -1,
		int eventDumpTo = -1,
		bool logSnapshotsEvery300 = true);

	void disconnect();
	void poll();

	bool sendUserCmd(UserCmd& cmd, bool allowRaw = false);
	void logSummary() const;

	bool isConnected() const { return m_connected; }
	bool isHandshakeAccepted() const { return m_handshakeAccepted; }
	bool isMatchStarted() const { return m_matchStarted; }
	bool isMapLoaded() const { return m_mapLoaded; }
	bool popPlayback(double frame, NetEvent& event) { return m_playback.pop(frame,event); }
	const std::string& eventName(uint32_t id) const { return m_eventStrings.lookup(id); }
	uint32_t eventCountByName(const char* name) const;
	void setMapLoaded(bool v) { m_mapLoaded = v; }
	bool isDisconnected() const { return m_disconnected; }
	bool hasDataHashMismatch() const { return m_dataHashMismatch; }
	bool gotDebugObjectList() const { return m_gotDebugObjectList; }
	int  exitCode() const { return m_exitCode; }

	uint8_t assignedSlot() const { return m_assignedSlot; }
	uint8_t realPlayerIndex() const { return m_realPlayerIndex; }
	const MatchStart& matchStart() const { return m_matchStart; }

	bool hasValidBaseline() const { return m_hasValidBaseline; }
	uint32_t appliedFrame() const { return m_appliedFrame; }
	uint64_t snapshotSequence() const { return m_snapshotSequence; }
	uint32_t sentCmdCount() const { return m_sentCmdCount; }
	uint32_t rejectCount() const { return m_rejectCount; }
	uint32_t snapsReceived() const { return m_snapsReceived; }
	uint32_t fullSnapsReceived() const { return m_fullSnapsReceived; }
	uint32_t deltaSnapsReceived() const { return m_deltaSnapsReceived; }
	uint32_t hashChecks() const { return m_hashChecks; }
	uint32_t hashMismatches() const { return m_hashMismatches; }
	uint32_t resyncRequests() const { return m_resyncRequests; }
	uint32_t decodeErrors() const { return m_decodeErrors; }
	uint32_t eventTotalCount() const { return m_eventTotalCount; }
	const std::vector<NetObjectState>& worldObjects() const { return m_worldObjects; }
	const NetPlayerState& playerState() const { return m_playerState; }
	// Worlds that a newer one replaced before the picture asked for them (long frames), oldest first.
	struct SkippedWorld { uint32_t frame = 0; std::vector<NetObjectState> objects; };
	std::vector<SkippedWorld> takeSkippedWorlds() { m_takenSequence = m_snapshotSequence; return std::exchange(m_skippedWorlds, {}); }
	const std::vector<DebugObjectEntry>& ownDebugObjects() const { return m_ownObjects; }

	// TheSuperHackers @feature QA 2026-12-16 Dota-style match pause. The server decides; the client asks
	// and mirrors the last PauseState. Timers in the state are relative to pauseStateReceivedMs().
	bool requestPause(bool pause);
	bool requestPauseToggle();
	bool isServerPaused() const { return m_pause.phase != PausePhase::Running; }
	bool isSpectator() const { return m_requestedSlot >= 100 && m_requestedSlot <= 108; }
	// TheSuperHackers @feature QA 2026-12-21 -spectate all (request 108): original observer, whole map without fog.
	bool isObserverAll() const { return m_requestedSlot == 108; }
	const PauseState& pauseState() const { return m_pause; }
	uint64_t pauseStateReceivedMs() const { return m_pauseRecvMs; }
	uint32_t pauseStateSeq() const { return m_pauseSeq; }
	// Remaining part of a server-relative timer from the last PauseState (e.g. unpauseLockMs, resumeInMs).
	uint32_t pauseRemainingMs(uint32_t sentMs) const;
	static uint64_t nowMs();

	// TheSuperHackers @feature QA 2026-12-17 End of match: last MatchResult from the server (outcome None = none yet).
	const MatchResult& matchResult() const { return m_matchResult; }
	uint32_t matchResultSeq() const { return m_matchResultSeq; }
	const MatchScores& matchScores() const { return m_matchScores; }
	uint32_t matchScoresSeq() const { return m_matchScoresSeq; }
	const MatchScores& playerNames() const { return m_playerNames; }
	uint32_t playerNamesSeq() const { return m_playerNamesSeq; }
	const MatchScores& observerScores() const { return m_observerScores; }
	const MatchScores& observerEcon() const { return m_observerEcon; }
	uint32_t observerStatsSeq() const { return m_observerStatsSeq; }
	// TheSuperHackers @feature QA 2026-12-22 Replay of the match, recorded by the server.
	bool requestReplay();
	const std::vector<uint8_t>& replay() const { return m_replay; }  // complete once replaySeq() has gone up
	uint32_t replaySeq() const { return m_replaySeq; }
	bool isReplayArriving() const { return m_replayTotal != 0 && m_replay.size() < m_replayTotal; }

	bool isMatchOver() const
	{
		return m_matchResult.outcome == MatchOutcome::Victory || m_matchResult.outcome == MatchOutcome::Defeat ||
			m_matchResult.outcome == MatchOutcome::Ended;
	}

private:
	static constexpr size_t CLIENT_SNAPSHOT_RING_SIZE = 64;

	struct ClientSnapRingEntry
	{
		uint32_t                    frame = 0;
		bool                        valid = false;
		std::vector<NetObjectState> objects;
		NetPlayerState              playerState;
	};

	static void onConnectionStatusChangedStatic(SteamNetConnectionStatusChangedCallback_t* info);
	void onConnectionStatusChanged(SteamNetConnectionStatusChangedCallback_t* info);

	void clearSnapshotState();
	const ClientSnapRingEntry* findBaseline(uint32_t frame) const;
	void storeBaseline(uint32_t frame, const std::vector<NetObjectState>& objs, const NetPlayerState& ps);
	void sendSnapshotAck(uint32_t frame);
	bool sendFrame(Lane lane, const std::vector<uint8_t>& frame, bool reliable);

	static NetClient* s_activeInstance;

	ISteamNetworkingSockets*      m_sockets = nullptr;
	uint32_t                      m_conn = 0; // HSteamNetConnection (0 == k_HSteamNetConnection_Invalid)
	std::string                   m_playerName;
	int                           m_requestedSlot = -1;
	bool                          m_connected = false;
	bool                          m_handshakeSent = false;
	bool                          m_handshakeAccepted = false;
	bool                          m_matchStarted = false;
	bool                          m_mapLoaded = false;
	bool                          m_dataHashMismatch = false;
	bool                          m_gotDebugObjectList = false;
	bool                          m_disconnected = false;
	bool                          m_logSnapshotsEvery300 = true;
	int                           m_exitCode = 0;
	uint32_t                      m_nextSeq = 1;
	uint32_t                      m_sentCmdCount = 0;
	uint32_t                      m_rejectCount = 0;
	uint32_t                      m_snapsReceived = 0;
	uint32_t                      m_fullSnapsReceived = 0;
	uint32_t                      m_deltaSnapsReceived = 0;
	uint32_t                      m_lastSnapFrame = 0;
	uint8_t                       m_realPlayerIndex = 0;
	uint8_t                       m_assignedSlot = 0;
	int                           m_dumpTableFrame = -1;
	bool                          m_tableDumped = false;
	int                           m_eventDumpFrom = -1;
	int                           m_eventDumpTo = -1;
	bool                          m_eventDumpInitialized = false;
	MatchStart                    m_matchStart;
	std::vector<DebugObjectEntry> m_ownObjects;
	PauseState                    m_pause;
	uint64_t                      m_pauseRecvMs = 0;
	uint32_t                      m_pauseSeq = 0;
	MatchResult                   m_matchResult;
	uint32_t                      m_matchResultSeq = 0;
	MatchScores                   m_matchScores;
	uint32_t                      m_matchScoresSeq = 0;
	MatchScores                   m_playerNames;
	uint32_t                      m_playerNamesSeq = 0;
	MatchScores                   m_observerScores;
	MatchScores                   m_observerEcon;
	uint32_t                      m_observerStatsSeq = 0;
	std::vector<uint8_t>          m_replay;
	uint32_t                      m_replayTotal = 0;
	uint32_t                      m_replaySeq = 0;

	// Event stream state & telemetry
	PlaybackQueue m_playback;
	NetStringTable                         m_eventStrings;
	std::array<uint32_t, 6>                m_eventKindCounts{};
	std::unordered_map<uint32_t, uint32_t> m_eventNameCounts;
	uint32_t                               m_eventTotalCount = 0;
	uint64_t                               m_eventTotalBytes = 0;
	uint32_t                               m_eventBatchCount = 0;
	uint32_t                               m_eventDecodeErrors = 0;

	// Snapshot table & 64-entry baseline ring
	std::array<ClientSnapRingEntry, CLIENT_SNAPSHOT_RING_SIZE> m_snapRing{};
	size_t                      m_snapRingHead = 0;
	std::vector<NetObjectState> m_worldObjects;
	NetPlayerState              m_playerState;
	bool                        m_hasValidBaseline = false;
	uint32_t                    m_appliedFrame = 0;
	uint64_t                    m_snapshotSequence = 0;
	uint64_t                    m_takenSequence = 0;
	std::vector<SkippedWorld>   m_skippedWorlds;
	uint32_t                    m_nextLogFrame = 300;
	uint32_t                    m_hashChecks = 0;
	uint32_t                    m_hashMismatches = 0;
	uint32_t                    m_resyncRequests = 0;
	uint32_t                    m_decodeErrors = 0;
	uint32_t                    m_droppedNoBase = 0;
};

} // namespace Net

// TheSuperHackers @feature S5-01 Active net client instance when running with -connect.
extern Net::NetClient* TheNetClient;
