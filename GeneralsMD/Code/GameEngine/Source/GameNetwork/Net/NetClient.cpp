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

// TheSuperHackers @feature S5-01 Reusable GNS client networking core & data-hash verifier.

#include "GameNetwork/Net/NetDumpDir.h"
#include "GameNetwork/Net/NetClient.h"
#include "GameNetwork/Net/ModFingerprint.h"

#include "Common/ThingFactory.h"
extern void showNetPlacementFeedback(unsigned type, unsigned seq, const char* reason, bool showUI);
#include "Common/ThingTemplate.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <steam/isteamnetworkingutils.h>
#include <steam/steamnetworkingsockets.h>

Net::NetClient* TheNetClient = nullptr;

namespace Net
{

NetClient* NetClient::s_activeInstance = nullptr;

static uint32_t fnv1aUpdate(uint32_t hash, const void* data, size_t len)
{
	const uint8_t* bytes = static_cast<const uint8_t*>(data);
	for (size_t i = 0; i < len; ++i)
	{
		hash ^= static_cast<uint32_t>(bytes[i]);
		hash *= 16777619u;
	}
	return hash;
}

uint32_t computeDataHash(uint32_t mapCRC)
{
	uint32_t hash = 2166136261u;
	if (TheThingFactory)
	{
		std::vector<std::pair<uint16_t, std::string>> entries;
		for (const ThingTemplate* tmpl = TheThingFactory->firstTemplate();
			tmpl != nullptr;
			tmpl = tmpl->friend_getNextTemplate())
		{
			// TheSuperHackers @bugfix QA 2026-12-20 Skip templates a map's map.ini created (e.g. Contra [RANK] maps add
			// ParticleFXTestObject). The server hashes after loading the map, the client before, so counting them
			// made every such map fail with "Data hash mismatch". Both sides load the same map.ini anyway.
			if (tmpl->isOverride())
				continue;
			entries.emplace_back(static_cast<uint16_t>(tmpl->getTemplateID()), tmpl->getName().str());
		}
		std::sort(entries.begin(), entries.end(),
			[](const std::pair<uint16_t, std::string>& a, const std::pair<uint16_t, std::string>& b)
			{
				return a.first < b.first;
			});
		for (const auto& e : entries)
		{
			hash = fnv1aUpdate(hash, &e.first, sizeof(e.first));
			hash = fnv1aUpdate(hash, e.second.data(), e.second.size());
			const uint8_t sep = 0;
			hash = fnv1aUpdate(hash, &sep, 1);
		}
	}
	hash = fnv1aUpdate(hash, &mapCRC, sizeof(mapCRC));
	// TheSuperHackers @fix CTO2 2026-12-14 WO-4: include mod bytes in the existing match compatibility check.
	if (modFingerprint.count) {
		hash=fnv1aUpdate(hash,&modFingerprint.count,sizeof(modFingerprint.count));
		hash=fnv1aUpdate(hash,&modFingerprint.value,sizeof(modFingerprint.value));
		if (!hash) hash=1; // Zero is the legacy unchecked sentinel.
	}
	return hash;
}

NetClient::NetClient() = default;

NetClient::~NetClient()
{
	disconnect();
}

void NetClient::clearSnapshotState()
{
	for (ClientSnapRingEntry& e : m_snapRing)
	{
		e.frame = 0;
		e.valid = false;
		e.objects.clear();
		e.playerState = NetPlayerState{};
	}
	m_snapRingHead = 0;
	m_worldObjects.clear();
	m_skippedWorlds.clear();
	m_playerState = NetPlayerState{};
	m_hasValidBaseline = false;
	m_appliedFrame = 0;
}

const NetClient::ClientSnapRingEntry* NetClient::findBaseline(uint32_t frame) const
{
	if (frame == 0u)
		return nullptr;
	for (const ClientSnapRingEntry& e : m_snapRing)
	{
		if (e.valid && e.frame == frame)
			return &e;
	}
	return nullptr;
}

void NetClient::storeBaseline(uint32_t frame, const std::vector<NetObjectState>& objs, const NetPlayerState& ps)
{
	ClientSnapRingEntry& dst = m_snapRing[m_snapRingHead];
	dst.frame = frame;
	dst.valid = true;
	dst.objects = objs;
	dst.playerState = ps;
	m_snapRingHead = (m_snapRingHead + 1u) % CLIENT_SNAPSHOT_RING_SIZE;
}

void NetClient::sendSnapshotAck(uint32_t frame)
{
	SnapshotAck ack{ frame };
	std::vector<uint8_t> ackFrame;
	if (encodeSnapshotAck(ack, ackFrame))
		sendFrame(LANE_SNAPSHOTS, ackFrame, false);
}

bool NetClient::sendFrame(Lane lane, const std::vector<uint8_t>& frame, bool reliable)
{
	if (!m_sockets || m_conn == k_HSteamNetConnection_Invalid || frame.empty())
		return false;
	ISteamNetworkingUtils* utils = SteamNetworkingUtils();
	if (!utils)
		return false;
	SteamNetworkingMessage_t* msg = utils->AllocateMessage(static_cast<int>(frame.size()));
	if (!msg)
		return false;
	std::memcpy(msg->m_pData, frame.data(), frame.size());
	msg->m_conn = m_conn;
	msg->m_idxLane = static_cast<uint16>(lane);
	msg->m_nFlags = reliable ? k_nSteamNetworkingSend_ReliableNoNagle : k_nSteamNetworkingSend_UnreliableNoNagle;
	int64 outRes = 0;
	m_sockets->SendMessages(1, &msg, &outRes, true);
	return outRes > 0;
}

bool NetClient::sendUserCmd(UserCmd& cmd, bool allowRaw)
{
	// TheSuperHackers @feature CTO2 2026-12-13 S6-02 read-only player-view spectators.
	if (m_requestedSlot>=100 && m_requestedSlot<=108) {
		std::printf("[NetClient] Spectator: order suppressed\n");
		return false;
	}
	cmd.clientSeq = m_nextSeq++;
	std::vector<uint8_t> frame;
	const bool encoded = allowRaw ? encodeUserCmdRaw(cmd, frame) : encodeUserCmd(cmd, frame);
	if (!encoded)
	{
		std::printf("[NetClient] Failed to encode UserCmd seq=%u type=%u\n",
			static_cast<unsigned>(cmd.clientSeq), static_cast<unsigned>(cmd.msgType));
		std::fflush(stdout);
		return false;
	}
	if (sendFrame(LANE_COMMANDS, frame, true))
	{
		++m_sentCmdCount;
		return true;
	}
	return false;
}

uint64_t NetClient::nowMs()
{
	static double msPerTick = 0.0;
	if (msPerTick == 0.0)
	{
		LARGE_INTEGER freq;
		QueryPerformanceFrequency(&freq);
		msPerTick = (freq.QuadPart > 0) ? (1000.0 / static_cast<double>(freq.QuadPart)) : 1.0;
	}
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return static_cast<uint64_t>(static_cast<double>(now.QuadPart) * msPerTick);
}

uint32_t NetClient::pauseRemainingMs(uint32_t sentMs) const
{
	const uint64_t elapsed = nowMs() - m_pauseRecvMs;
	return elapsed >= sentMs ? 0u : static_cast<uint32_t>(sentMs - elapsed);
}

// TheSuperHackers @feature QA 2026-12-16 Ask the server to pause or unpause the match (Lane 0).
bool NetClient::requestPause(bool pause)
{
	PauseRequest req;
	req.action = pause ? PauseAction::Pause : PauseAction::Unpause;
	std::vector<uint8_t> frame;
	if (!encodePauseRequest(req, frame))
		return false;
	std::printf("[NetClient] PauseRequest sent: %s\n", pause ? "pause" : "unpause");
	std::fflush(stdout);
	return sendFrame(LANE_CONTROL, frame, true);
}

bool NetClient::requestReplay()
{
	std::vector<uint8_t> frame;
	return encodeFrame(WireMsgType::ReplayRequest, std::vector<uint8_t>(), frame) && sendFrame(LANE_CONTROL, frame, true);
}

bool NetClient::requestPauseToggle()
{
	// Running or counting down to resume -> pause (again); paused -> ask to unpause.
	return requestPause(m_pause.phase != PausePhase::Paused);
}

void NetClient::onConnectionStatusChangedStatic(SteamNetConnectionStatusChangedCallback_t* info)
{
	if (s_activeInstance)
		s_activeInstance->onConnectionStatusChanged(info);
}

void NetClient::onConnectionStatusChanged(SteamNetConnectionStatusChangedCallback_t* info)
{
	if (!info || info->m_hConn != m_conn)
		return;

	switch (info->m_info.m_eState)
	{
	case k_ESteamNetworkingConnectionState_Connected:
	{
		m_connected = true;
		std::printf("[NetClient] Connected to server (conn=%u)\n", static_cast<unsigned>(info->m_hConn));
		std::fflush(stdout);

		const int priorities[LANE_COUNT] = { 1, 1, 2, 3 };
		const uint16 weights[LANE_COUNT] = { 1, 1, 1, 1 };
		m_sockets->ConfigureConnectionLanes(m_conn, LANE_COUNT, priorities, weights);

		HandshakeRequest req;
		req.protocolVersion = PROTOCOL_VERSION;
		req.requestedSlot = static_cast<int8_t>(m_requestedSlot);
		req.playerName = m_playerName;
		std::vector<uint8_t> frame;
		if (encodeHandshakeRequest(req, frame))
		{
			sendFrame(LANE_CONTROL, frame, true);
			m_handshakeSent = true;
			std::printf("[NetClient] Sent HandshakeRequest (v%u name=\"%s\" requestedSlot=%d)\n",
				static_cast<unsigned>(req.protocolVersion),
				req.playerName.c_str(),
				static_cast<int>(req.requestedSlot));
			std::fflush(stdout);
		}
		break;
	}

	case k_ESteamNetworkingConnectionState_ClosedByPeer:
	case k_ESteamNetworkingConnectionState_ProblemDetectedLocally:
	{
		const char* reason = info->m_info.m_szEndDebug[0] ? info->m_info.m_szEndDebug : "closed";
		std::printf("[NetClient] Disconnected: %s\n", reason);
		std::fflush(stdout);
		m_disconnected = true;
		break;
	}

	default:
		break;
	}
}

bool NetClient::connect(
	const char* addrPort,
	const char* playerName,
	int requestedSlot,
	float fakeLossPct,
	int fakeLagMs,
	int dumpTableFrame,
	int eventDumpFrom,
	int eventDumpTo,
	bool logSnapshotsEvery300)
{
	disconnect();

	m_sockets = SteamNetworkingSockets();
	if (!m_sockets)
	{
		std::printf("[NetClient] SteamNetworkingSockets() is null\n");
		std::fflush(stdout);
		return false;
	}

	SteamNetworkingIPAddr serverAddr;
	serverAddr.Clear();
	if (!addrPort || !serverAddr.ParseString(addrPort))
	{
		std::printf("[NetClient] Invalid server address \"%s\" (expected ip:port)\n", addrPort ? addrPort : "");
		std::fflush(stdout);
		return false;
	}

	m_playerName = (playerName && playerName[0]) ? playerName : "Client";
	m_requestedSlot = requestedSlot;
	if (requestedSlot>=100 && requestedSlot<=108) {
		if (requestedSlot==108) std::printf("[NetClient] Observing the whole map (read-only)\n");
		else std::printf("[NetClient] Spectating slot %d (read-only)\n",requestedSlot-100);
		eventDumpFrom=-1;
		eventDumpTo=-1;
		dumpTableFrame=-1;
	}
	m_dumpTableFrame = dumpTableFrame;
	m_eventDumpFrom = eventDumpFrom;
	m_eventDumpTo = eventDumpTo;
	m_logSnapshotsEvery300 = logSnapshotsEvery300;
	m_connected = false;
	m_handshakeSent = false;
	m_handshakeAccepted = false;
	m_matchStarted = false;
	m_dataHashMismatch = false;
	m_gotDebugObjectList = false;
	m_disconnected = false;
	m_exitCode = 0;
	m_tableDumped = false;
	m_eventDumpInitialized = false;
	m_playback = PlaybackQueue{};
	m_eventStrings.clear();
	m_snapshotSequence = 0;
	clearSnapshotState();

	if (ISteamNetworkingUtils* utils = SteamNetworkingUtils())
	{
		if (fakeLossPct > 0.0f)
			utils->SetGlobalConfigValueFloat(k_ESteamNetworkingConfig_FakePacketLoss_Recv, fakeLossPct);
		if (fakeLagMs > 0)
			utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_FakePacketLag_Recv, static_cast<int32>(fakeLagMs));
		if (fakeLossPct > 0.0f || fakeLagMs > 0)
		{
			std::printf("[NetClient] Simulated recv conditions: loss=%.1f%% lag=%d ms\n", fakeLossPct, fakeLagMs);
			std::fflush(stdout);
		}
	}

	s_activeInstance = this;

	SteamNetworkingConfigValue_t opt;
	opt.SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged,
		reinterpret_cast<void*>(&NetClient::onConnectionStatusChangedStatic));

	std::printf("[NetClient] Connecting to %s as \"%s\" (requestedSlot=%d)...\n",
		addrPort, m_playerName.c_str(), requestedSlot);
	std::fflush(stdout);

	m_conn = m_sockets->ConnectByIPAddress(serverAddr, 1, &opt);
	if (m_conn == k_HSteamNetConnection_Invalid)
	{
		std::printf("[NetClient] ConnectByIPAddress failed\n");
		std::fflush(stdout);
		s_activeInstance = nullptr;
		return false;
	}

	return true;
}

void NetClient::disconnect()
{
	if (m_sockets && m_conn != k_HSteamNetConnection_Invalid)
	{
		m_sockets->CloseConnection(m_conn, 0, "client shutdown", true);
		m_sockets->RunCallbacks();
		m_conn = k_HSteamNetConnection_Invalid;
	}
	if (s_activeInstance == this)
		s_activeInstance = nullptr;
}

void NetClient::poll()
{
	if (!m_sockets || m_conn == k_HSteamNetConnection_Invalid)
		return;

	m_sockets->RunCallbacks();
	SteamNetworkingMessage_t* msgs[64];
	while (true)
	{
		const int count = m_sockets->ReceiveMessagesOnConnection(m_conn, msgs, 64);
		if (count <= 0)
			break;

		for (int i = 0; i < count; ++i)
		{
			SteamNetworkingMessage_t* m = msgs[i];
			FrameView fv;
			ParseError err = ParseError::Ok;
			if (parseFrame(static_cast<const uint8_t*>(m->m_pData), static_cast<size_t>(m->m_cbSize), fv, err))
			{
				if (fv.type == WireMsgType::HandshakeAccept)
				{
					HandshakeAccept acc;
					if (parseHandshakeAccept(fv.payload, fv.length, acc, err))
					{
						m_handshakeAccepted = true;
						m_assignedSlot = acc.assignedSlot;
						m_realPlayerIndex = acc.playerIndex;
						std::printf("[NetClient] HandshakeAccepted: version=v%u slot=%u totalSlots=%u\n",
							static_cast<unsigned>(acc.protocolVersion),
							static_cast<unsigned>(acc.assignedSlot),
							static_cast<unsigned>(acc.totalSlots));
						std::fflush(stdout);
					}
				}
				else if (fv.type == WireMsgType::HandshakeReject)
				{
					HandshakeReject rej;
					if (parseHandshakeReject(fv.payload, fv.length, rej, err))
					{
						std::printf("[NetClient] HandshakeRejected: serverVersion=v%u code=%u reason=\"%s\"\n",
							static_cast<unsigned>(rej.serverProtocolVersion),
							static_cast<unsigned>(rej.reasonCode),
							rej.reason.c_str());
						std::fflush(stdout);
						m_exitCode = 1;
						m_disconnected = true;
					}
				}
				else if (fv.type == WireMsgType::MatchStart)
				{
					MatchStart ms;
					if (parseMatchStart(fv.payload, fv.length, ms, err))
					{
						m_matchStart = std::move(ms);
						const uint32_t localHash = computeDataHash(m_matchStart.mapCRC);
						std::printf("[NetClient] MatchStart: seed=%u slots=%u map=\"%s\" mapCRC=0x%08X dataHash=0x%08X (local=0x%08X)\n",
							static_cast<unsigned>(m_matchStart.seed),
							static_cast<unsigned>(m_matchStart.slotCount),
							m_matchStart.mapName.c_str(),
							static_cast<unsigned>(m_matchStart.mapCRC),
							static_cast<unsigned>(m_matchStart.dataHash),
							static_cast<unsigned>(localHash));
						std::fflush(stdout);

						if (m_matchStart.dataHash != 0u && localHash != m_matchStart.dataHash)
						{
							std::printf("[NetClient] FATAL: Data hash mismatch (server=0x%08X local=0x%08X) - refusing to play\n",
								static_cast<unsigned>(m_matchStart.dataHash),
								static_cast<unsigned>(localHash));
							std::fflush(stdout);
							m_dataHashMismatch = true;
							m_exitCode = 1;
							m_disconnected = true;
						}
						else
						{
							m_matchStarted = true;
						}
					}
				}
				else if (fv.type == WireMsgType::DebugObjectList)
				{
					DebugObjectList dol;
					if (parseDebugObjectList(fv.payload, fv.length, dol, err))
					{
						m_gotDebugObjectList = true;
						m_realPlayerIndex = dol.playerIndex;
						m_ownObjects = std::move(dol.objects);
						std::printf("[NetClient] DebugObjectList: player=%u objects=%u:",
							static_cast<unsigned>(m_realPlayerIndex),
							static_cast<unsigned>(m_ownObjects.size()));
						for (const DebugObjectEntry& e : m_ownObjects)
						{
							std::printf(" [id=%u %s @(%.1f,%.1f)]",
								static_cast<unsigned>(e.objectID), e.templateName.c_str(), e.x, e.y);
						}
						std::printf("\n");
						std::fflush(stdout);
					}
				}
				else if (fv.type == WireMsgType::PauseState)
				{
					PauseState ps;
					if (parsePauseState(fv.payload, fv.length, ps, err))
					{
						m_pause = std::move(ps);
						m_pauseRecvMs = nowMs();
						++m_pauseSeq;
						std::printf("[NetClient] PauseState: phase=%u by=\"%s\" slot=%u frame=%u lockMs=%u resumeInMs=%u autoMs=%u left=%u notice=%u\n",
							static_cast<unsigned>(m_pause.phase), m_pause.byName.c_str(),
							static_cast<unsigned>(m_pause.bySlot), static_cast<unsigned>(m_pause.serverFrame),
							static_cast<unsigned>(m_pause.unpauseLockMs), static_cast<unsigned>(m_pause.resumeInMs),
							static_cast<unsigned>(m_pause.autoResumeMs), static_cast<unsigned>(m_pause.pausesLeft),
							static_cast<unsigned>(m_pause.notice));
						std::fflush(stdout);
					}
				}
				else if (fv.type == WireMsgType::MatchResult)
				{
					MatchResult mr;
					if (parseMatchResult(fv.payload, fv.length, mr, err))
					{
						m_matchResult = std::move(mr);
						++m_matchResultSeq;
						std::printf("[NetClient] MatchResult: outcome=%u frame=%u winners=\"%s\"\n",
							static_cast<unsigned>(m_matchResult.outcome), static_cast<unsigned>(m_matchResult.serverFrame),
							m_matchResult.winners.c_str());
						std::fflush(stdout);
					}
				}
				else if (fv.type == WireMsgType::MatchScores)
				{
					MatchScores ms;
					if (parseMatchScores(fv.payload, fv.length, ms, err))
					{
						m_matchScores = std::move(ms);
						++m_matchScoresSeq;
						std::printf("[NetClient] MatchScores: players=%u\n", static_cast<unsigned>(m_matchScores.players.size()));
						std::fflush(stdout);
					}
				}
				// TheSuperHackers @bugfix QA 2027-01-01 CommandReject has the same number as ObserverScores and only differs by its lane.
				// It was taken for scores, so players never saw why the server had refused a building site.
				else if ((fv.type == WireMsgType::ObserverScores && m->m_idxLane == LANE_CONTROL) || fv.type == WireMsgType::ObserverEcon)
				{
					MatchScores os;
					if (parseMatchScores(fv.payload, fv.length, os, err))
					{
						if (fv.type == WireMsgType::ObserverScores) m_observerScores = std::move(os);
						else { m_observerEcon = std::move(os); ++m_observerStatsSeq; }
					}
				}
				else if (fv.type == WireMsgType::ReplayData)
				{
					ReplayChunk rc;
					if (parseReplayChunk(fv.payload, fv.length, rc, err))
					{
						if (rc.offset == 0)
						{
							m_replay.clear();
							m_replayTotal = rc.totalBytes;
						}
						if (rc.totalBytes == m_replayTotal && rc.offset == m_replay.size())
						{
							m_replay.insert(m_replay.end(), rc.bytes.begin(), rc.bytes.end());
							if (m_replay.size() == m_replayTotal)
							{
								++m_replaySeq;
								std::printf("[NetClient] Replay received: %u bytes\n", static_cast<unsigned>(m_replayTotal));
								std::fflush(stdout);
							}
						}
					}
				}
				else if (fv.type == WireMsgType::PlayerNames)
				{
					MatchScores pn;
					if (parseMatchScores(fv.payload, fv.length, pn, err))
					{
						m_playerNames = std::move(pn);
						++m_playerNamesSeq;
						std::printf("[NetClient] PlayerNames: players=%u\n", static_cast<unsigned>(m_playerNames.players.size()));
						std::fflush(stdout);
					}
				}
				else if (fv.type == WireMsgType::CommandReject)
				{
					CommandReject cr;
					if (parseCommandReject(fv.payload, fv.length, cr, err))
					{
						++m_rejectCount;
					showNetPlacementFeedback(cr.msgType, cr.clientSeq, cr.reason.c_str(), TheNetClient==this);
					std::printf("[NetClient] CommandReject: seq=%u type=%u code=%s reason=\"%s\"\n",
							static_cast<unsigned>(cr.clientSeq),
							static_cast<unsigned>(cr.msgType),
							rejectReasonToString(cr.reasonCode),
							cr.reason.c_str());
						std::fflush(stdout);
					}
				}
				else if (fv.type == WireMsgType::EventStringTable)
				{
					std::vector<NetStringDef> defs;
					if (decodeStringTablePayload(fv.payload, fv.length, defs))
					{
						for (const NetStringDef& d : defs)
							m_eventStrings.define(d.id, d.name);
					}
					else
					{
						++m_eventDecodeErrors;
					}
				}
				else if (fv.type == WireMsgType::EventBatch)
				{
					std::vector<NetStringDef> incDefs;
					std::vector<NetEvent> evs;
					if (decodeEventBatchPayload(fv.payload, fv.length, incDefs, evs))
					{
						for (const NetStringDef& d : incDefs)
							m_eventStrings.define(d.id, d.name);
						++m_eventBatchCount;
						m_eventTotalBytes += static_cast<uint64_t>(m->m_cbSize);

						FILE* dumpF = nullptr;
						const bool wantDump = (m_eventDumpFrom >= 0 && m_eventDumpTo >= 0);
						char dumpPath[256];
						if (wantDump)
						{
							std::snprintf(dumpPath, sizeof(dumpPath),
								"%s\\client_recv_slot%u_p%u.txt", Net::netDumpDir("events").c_str(),
								static_cast<unsigned>(m_assignedSlot),
								static_cast<unsigned>(m_realPlayerIndex));
							if (!m_eventDumpInitialized)
							{
								if (FILE* fi = std::fopen(dumpPath, "w"))
									std::fclose(fi);
								m_eventDumpInitialized = true;
							}
						}

						for (const NetEvent& ev : evs)
						{
							++m_eventTotalCount;
							if (m_mapLoaded || PlaybackQueue::isMessage(ev)) m_playback.push(ev);
							const size_t kIdx = static_cast<size_t>(ev.kind);
							if (kIdx < m_eventKindCounts.size())
								++m_eventKindCounts[kIdx];
							++m_eventNameCounts[ev.nameId];

							if (wantDump &&
								ev.frame >= static_cast<uint32_t>(m_eventDumpFrom) &&
								ev.frame <= static_cast<uint32_t>(m_eventDumpTo))
							{
								if (!dumpF)
									dumpF = std::fopen(dumpPath, "a");
								if (dumpF)
								{
									const std::string& nm = m_eventStrings.lookup(ev.nameId);
									std::fprintf(dumpF, "f=%u kind=%s aud=%s p=%u obj=%u sec=%u pos=%d(%.1f,%.1f,%.1f) name=%s\n",
										static_cast<unsigned>(ev.frame),
										netEventKindToString(ev.kind),
										netEventAudienceToString(ev.audience),
										static_cast<unsigned>(ev.player),
										ev.hasObjectId ? static_cast<unsigned>(ev.objectId) : 0u,
										ev.hasSecondaryId ? static_cast<unsigned>(ev.secondaryId) : 0u,
										ev.hasPosition ? 1 : 0,
										ev.hasPosition ? dequantizePosXY(ev.posX) : 0.0f,
										ev.hasPosition ? dequantizePosXY(ev.posY) : 0.0f,
										ev.hasPosition ? dequantizePosZ(ev.posZ) : 0.0f,
										nm.empty() ? "?" : nm.c_str());
								}
							}
						}
						if (dumpF)
							std::fclose(dumpF);
					}
					else
					{
						++m_eventDecodeErrors;
					}
				}
				else if (fv.type == WireMsgType::Snapshot)
				{
					uint32_t srvFrame = 0;
					uint32_t baseFrame = 0;
					if (peekSnapshotFrames(fv.payload, fv.length, srvFrame, baseFrame))
					{
						if (m_hasValidBaseline && srvFrame <= m_appliedFrame)
						{
							// Stale/out-of-order snapshot; ignore.
						}
						else
						{
							std::vector<NetObjectState> workObjects;
							NetPlayerState workPlayer;
							bool haveBase = true;
							if (baseFrame != 0u)
							{
								const ClientSnapRingEntry* baseEntry = findBaseline(baseFrame);
								if (!baseEntry)
								{
									++m_droppedNoBase;
									haveBase = false;
								}
								else
								{
									workObjects = baseEntry->objects;
									workPlayer = baseEntry->playerState;
								}
							}

							if (haveBase)
							{
								SnapshotHeader hdr;
								if (!decodeAndApplySnapshotPayload(fv.payload, fv.length, hdr, workObjects, workPlayer))
								{
									++m_decodeErrors;
									std::printf("[NetClient] Snapshot decode failed: frame=%u base=%u (%u B)\n",
										static_cast<unsigned>(srvFrame),
										static_cast<unsigned>(baseFrame),
										static_cast<unsigned>(fv.length));
									std::fflush(stdout);
								}
								else
								{
									bool hashOk = true;
									if (hdr.hasHash)
									{
										++m_hashChecks;
										const uint32_t localHash = computeSnapshotStateHash(workObjects, workPlayer);
										if (localHash != hdr.stateHash)
										{
											hashOk = false;
											++m_hashMismatches;
											++m_resyncRequests;
											std::printf("[NetClient] STATE HASH MISMATCH frame=%u base=%u expected=0x%08X got=0x%08X -> clearing table & sending SnapshotAck{0}\n",
												static_cast<unsigned>(hdr.serverFrame),
												static_cast<unsigned>(hdr.baselineFrame),
												static_cast<unsigned>(hdr.stateHash),
												static_cast<unsigned>(localHash));
											std::fflush(stdout);
											clearSnapshotState();
											sendSnapshotAck(0u);
										}
									}

									if (hashOk)
									{
										storeBaseline(hdr.serverFrame, workObjects, workPlayer);
										if (m_hasValidBaseline && m_snapshotSequence != m_takenSequence)
										{
											if (m_skippedWorlds.size() >= 8u) m_skippedWorlds.erase(m_skippedWorlds.begin());
											m_skippedWorlds.push_back({m_appliedFrame, std::move(m_worldObjects)});
										}
										m_worldObjects = std::move(workObjects);
										m_playerState = std::move(workPlayer);
										m_appliedFrame = hdr.serverFrame;
										m_hasValidBaseline = true;
										++m_snapshotSequence;
										++m_snapsReceived;
										m_lastSnapFrame = hdr.serverFrame;

										if (hdr.baselineFrame == 0u)
										{
											++m_fullSnapsReceived;
											if (m_fullSnapsReceived == 1u)
											{
												std::printf("[NetClient] First FULL snapshot applied: frame=%u (%u B, entities=%u)\n",
													static_cast<unsigned>(hdr.serverFrame),
													static_cast<unsigned>(fv.length),
													static_cast<unsigned>(m_worldObjects.size()));
												std::fflush(stdout);
											}
											else
											{
												std::printf("[NetClient] FULL resync snapshot applied: frame=%u (%u B, entities=%u)\n",
													static_cast<unsigned>(hdr.serverFrame),
													static_cast<unsigned>(fv.length),
													static_cast<unsigned>(m_worldObjects.size()));
												std::fflush(stdout);
											}
										}
										else
										{
											++m_deltaSnapsReceived;
											if (m_deltaSnapsReceived == 1u)
											{
												std::printf("[NetClient] First DELTA snapshot applied: frame=%u base=%u (%u B, entities=%u)\n",
													static_cast<unsigned>(hdr.serverFrame),
													static_cast<unsigned>(hdr.baselineFrame),
													static_cast<unsigned>(fv.length),
													static_cast<unsigned>(m_worldObjects.size()));
												std::fflush(stdout);
											}
										}

										sendSnapshotAck(hdr.serverFrame);

										// TheSuperHackers @feature S4-02/S5-01 Dump client entity table at target frame (-dumpTable <frame>).
										if (!m_tableDumped && m_dumpTableFrame >= 0 &&
											hdr.serverFrame >= static_cast<uint32_t>(m_dumpTableFrame))
										{
											m_tableDumped = true;
											char path[256];
											std::snprintf(path, sizeof(path), "%s\\client_table_slot%u_p%u_f%u.txt", Net::netDumpDir("fog").c_str(),
												static_cast<unsigned>(m_assignedSlot),
												static_cast<unsigned>(m_realPlayerIndex),
												static_cast<unsigned>(hdr.serverFrame));
											FILE* f = std::fopen(path, "w");
											if (f)
											{
												for (const NetObjectState& obj : m_worldObjects)
												{
													std::fprintf(f, "%u %u %u %s\n",
														static_cast<unsigned>(obj.objectID),
														static_cast<unsigned>(obj.ownerPlayerIndex),
														static_cast<unsigned>(obj.templateID),
														obj.isGhost ? "ghost" : "live");
												}
												std::fclose(f);
												std::printf("[NetClient] DumpTable wrote %u entities at frame=%u -> %s\n",
													static_cast<unsigned>(m_worldObjects.size()),
													static_cast<unsigned>(hdr.serverFrame),
													path);
											}
											else
											{
												std::printf("[NetClient] DumpTable FAILED to open %s\n", path);
											}
											std::fflush(stdout);
										}

										if (m_logSnapshotsEvery300 && hdr.serverFrame >= m_nextLogFrame)
										{
											std::printf("[NetClient] State frame=%u entities=%u money=%u power=%u/%u own:",
												static_cast<unsigned>(hdr.serverFrame),
												static_cast<unsigned>(m_worldObjects.size()),
												static_cast<unsigned>(m_playerState.money),
												static_cast<unsigned>(m_playerState.powerProduced),
												static_cast<unsigned>(m_playerState.powerConsumed));
											int printedOwn = 0;
											for (const NetObjectState& obj : m_worldObjects)
											{
												if (obj.ownerPlayerIndex != m_realPlayerIndex)
													continue;
												std::printf(" [id=%u pos=(%.1f,%.1f,%.1f) hp=%.0f/%.0f]",
													static_cast<unsigned>(obj.objectID),
													dequantizePosXY(obj.posX),
													dequantizePosXY(obj.posY),
													dequantizePosZ(obj.posZ),
													dequantizeHealth(obj.health),
													dequantizeHealth(obj.maxHealth));
												if (++printedOwn >= 3)
													break;
											}
											if (printedOwn == 0)
												std::printf(" (none)");
											std::printf("\n");

											std::vector<std::pair<uint32_t, uint32_t>> topNames(m_eventNameCounts.begin(), m_eventNameCounts.end());
											std::sort(topNames.begin(), topNames.end(),
												[](const std::pair<uint32_t, uint32_t>& a, const std::pair<uint32_t, uint32_t>& b) { return a.second > b.second; });
											std::printf("[NetClient] Events frame=%u total=%u (FX=%u AUDIO=%u EVA=%u RADAR=%u TEXT=%u WEAPON_FIRE=%u) batches=%u bytes=%llu err=%u top=[",
												static_cast<unsigned>(hdr.serverFrame),
												static_cast<unsigned>(m_eventTotalCount),
												static_cast<unsigned>(m_eventKindCounts[0]),
												static_cast<unsigned>(m_eventKindCounts[1]),
												static_cast<unsigned>(m_eventKindCounts[2]),
												static_cast<unsigned>(m_eventKindCounts[3]),
												static_cast<unsigned>(m_eventKindCounts[4]),
												static_cast<unsigned>(m_eventKindCounts[5]),
												static_cast<unsigned>(m_eventBatchCount),
												static_cast<unsigned long long>(m_eventTotalBytes),
												static_cast<unsigned>(m_eventDecodeErrors));
											const size_t topN = (topNames.size() < 5u) ? topNames.size() : 5u;
											for (size_t ti = 0; ti < topN; ++ti)
											{
												const std::string& nm = m_eventStrings.lookup(topNames[ti].first);
												std::printf("%s%s:%u", (ti > 0 ? ", " : ""), nm.empty() ? "?" : nm.c_str(), static_cast<unsigned>(topNames[ti].second));
											}
											std::printf("]\n");
											std::fflush(stdout);
											while (m_nextLogFrame <= hdr.serverFrame)
												m_nextLogFrame += 300u;
										}
									}
								}
							}
						}
					}
				}
			}
			m->Release();
		}
	}
}

uint32_t NetClient::eventCountByName(const char* name) const
{
	if (!name || !name[0])
		return 0u;
	uint32_t total = 0u;
	for (const auto& kv : m_eventNameCounts)
	{
		if (m_eventStrings.lookup(kv.first) == name)
			total += kv.second;
	}
	return total;
}

void NetClient::logSummary() const
{
	std::printf("[NetClient] Summary: connected=%d handshakeAccepted=%d matchStarted=%d sentCmds=%u rejects=%u snaps=%u (full=%u delta=%u lastFrame=%u entities=%u hashChecks=%u hashMismatches=%u resyncs=%u decodeErr=%u droppedNoBase=%u) events=%u (FX=%u AUDIO=%u EVA=%u RADAR=%u TEXT=%u WEAPON_FIRE=%u batches=%u bytes=%llu err=%u) exitCode=%d\n",
		m_connected ? 1 : 0,
		m_handshakeAccepted ? 1 : 0,
		m_matchStarted ? 1 : 0,
		static_cast<unsigned>(m_sentCmdCount),
		static_cast<unsigned>(m_rejectCount),
		static_cast<unsigned>(m_snapsReceived),
		static_cast<unsigned>(m_fullSnapsReceived),
		static_cast<unsigned>(m_deltaSnapsReceived),
		static_cast<unsigned>(m_lastSnapFrame),
		static_cast<unsigned>(m_worldObjects.size()),
		static_cast<unsigned>(m_hashChecks),
		static_cast<unsigned>(m_hashMismatches),
		static_cast<unsigned>(m_resyncRequests),
		static_cast<unsigned>(m_decodeErrors),
		static_cast<unsigned>(m_droppedNoBase),
		static_cast<unsigned>(m_eventTotalCount),
		static_cast<unsigned>(m_eventKindCounts[0]),
		static_cast<unsigned>(m_eventKindCounts[1]),
		static_cast<unsigned>(m_eventKindCounts[2]),
		static_cast<unsigned>(m_eventKindCounts[3]),
		static_cast<unsigned>(m_eventKindCounts[4]),
		static_cast<unsigned>(m_eventKindCounts[5]),
		static_cast<unsigned>(m_eventBatchCount),
		static_cast<unsigned long long>(m_eventTotalBytes),
		static_cast<unsigned>(m_eventDecodeErrors),
		m_exitCode);
	std::fflush(stdout);
}

} // namespace Net
