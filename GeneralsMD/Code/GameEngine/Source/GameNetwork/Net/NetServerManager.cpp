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

// TheSuperHackers @feature S2-03 Dedicated server GNS connection manager implementation.

#include "GameNetwork/Net/NetDumpDir.h"
#include "GameNetwork/Net/NetServerManager.h"
#include "WWLib/jobpool.h"
#include "GameNetwork/Net/NetClient.h"
#ifdef RTS_TEST_API
#include "GameNetwork/Net/TestApi.h"
#endif

#include "Common/Energy.h"
#include "Common/GlobalData.h"
#include "Common/KindOf.h"
#include "Common/MessageStream.h"
#include "Common/ModelState.h"
#include "Common/Money.h"
#include "Common/ObjectStatusTypes.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/Recorder.h"
#include "Common/ScoreKeeper.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Module/OCLUpdate.h"
#include "GameClient/Drawable.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/VictoryConditions.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/SupplyWarehouseDockUpdate.h"
#include "GameLogic/Module/PhysicsUpdate.h"
#include "GameNetwork/Net/ControlState.h"
#include "GameNetwork/Net/MotionSample.h"
#include "GameNetwork/Net/PresentationTrack.h"
#include "Common/SpecialPower.h"
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Object.h"

// TheSuperHackers @feature S4-02 Forward helper in PartitionManager.cpp to avoid WWLib/bittype.h vs steamtypes.h uint32 clash.
extern CellShroudStatus Net_GetCellShroudStatusForPlayer(Int playerIndex, const Coord3D* pos);
extern void Net_GetModelLook(const Drawable* draw, unsigned short clip[6], std::string& parts); // W3DModelDraw.cpp

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <steam/isteamnetworkingutils.h>

namespace Net
{

static_assert(NET_MSG_TYPE_MIN == static_cast<uint16_t>(GameMessage::MSG_BEGIN_NETWORK_MESSAGES) + 1,
	"NET_MSG_TYPE_MIN must match GameMessage::MSG_BEGIN_NETWORK_MESSAGES + 1");
static_assert(NET_MSG_TYPE_MAX_EXCLUSIVE == static_cast<uint16_t>(GameMessage::MSG_BEGIN_DEBUG_NETWORK_MESSAGES),
	"NET_MSG_TYPE_MAX_EXCLUSIVE must match GameMessage::MSG_BEGIN_DEBUG_NETWORK_MESSAGES");

// TheSuperHackers @feature S3-02 Verify ObjectStatusMaskType and ModelConditionFlags fit wire bit widths (64 / 128).
static_assert(static_cast<size_t>(OBJECT_STATUS_COUNT) <= 64u,
	"OBJECT_STATUS_COUNT exceeds 64-bit snapshot wire encoding (docs/STAGE3_SNAPSHOTS.md §4)");
static_assert(static_cast<size_t>(MODELCONDITION_COUNT) <= 128u,
	"MODELCONDITION_COUNT exceeds 128-bit snapshot wire encoding (docs/STAGE3_SNAPSHOTS.md §4)");

NetServerManager* NetServerManager::s_activeInstance = nullptr;

NetServerManager::NetServerManager() = default;

NetServerManager::~NetServerManager()
{
	shutdown();
}

bool NetServerManager::startListening(uint16_t port, const std::vector<ServerSlotConfig>& slots)
{
	shutdown();

	m_sockets = SteamNetworkingSockets();
	if (!m_sockets)
	{
		std::printf("[NetServer] SteamNetworkingSockets() is null; was GameNetworkingSockets_Init called?\n");
		std::fflush(stdout);
		return false;
	}

	m_slots.clear();
	// TheSuperHackers @feature CTO2 2026-12-13 S6-02 read-only player-view spectators.
	m_playableCount=static_cast<int>(slots.size());
	m_slots.reserve(slots.size()+4);
	for (const ServerSlotConfig& cfg : slots)
	{
		SlotStateInfo info;
		info.slotIndex = cfg.slotIndex;
		info.playerIndex = cfg.playerIndex;
		info.isHuman = cfg.isHuman;
		info.slotState = cfg.slotState;
		info.playerTemplate = cfg.playerTemplate;
		info.teamNumber = cfg.teamNumber;
		info.connected = false;
		info.conn = k_HSteamNetConnection_Invalid;
		m_slots.push_back(info);
	}

	m_pollGroup = m_sockets->CreatePollGroup();
	if (m_pollGroup == k_HSteamNetPollGroup_Invalid)
	{
		std::printf("[NetServer] CreatePollGroup failed\n");
		std::fflush(stdout);
		return false;
	}

	s_activeInstance = this;

	SteamNetworkingIPAddr localAddr;
	localAddr.Clear();
	localAddr.m_port = port;
	// Launcher child only. Ordinary dedicated sessions retain their configured reachability.
	char loopback[2]={};
	if (GetEnvironmentVariableA("ZH_LAUNCHER_LOOPBACK",loopback,sizeof(loopback))==1 && loopback[0]=='1') {
		localAddr.SetIPv4(0x7f000001u,port);
		std::printf("[NetServer] Launcher bind=127.0.0.1:%u\n",unsigned(port));
	}

	SteamNetworkingConfigValue_t opt;
	opt.SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged,
		reinterpret_cast<void*>(&NetServerManager::onConnectionStatusChangedStatic));

	m_listenSocket = m_sockets->CreateListenSocketIP(localAddr, 1, &opt);
	if (m_listenSocket == k_HSteamListenSocket_Invalid)
	{
		std::printf("[NetServer] CreateListenSocketIP failed on port %u\n", static_cast<unsigned>(port));
		std::fflush(stdout);
		shutdown();
		return false;
	}

	std::printf("[NetServer] Listening on UDP port %u (humanSlots=%d totalSlots=%u protocol=v%u)\n",
		static_cast<unsigned>(port),
		humanSlotCount(),
		static_cast<unsigned>(m_slots.size()),
		static_cast<unsigned>(PROTOCOL_VERSION));
	std::fflush(stdout);
	return true;
}

void NetServerManager::shutdown()
{
	if (m_sockets)
	{
		for (SlotStateInfo& slot : m_slots)
		{
			if (slot.conn != k_HSteamNetConnection_Invalid)
			{
				m_sockets->CloseConnection(slot.conn, 0, "server shutdown", false);
				slot.conn = k_HSteamNetConnection_Invalid;
				slot.connected = false;
			}
		}
		for (HSteamNetConnection hConn : m_pendingConns)
		{
			m_sockets->CloseConnection(hConn, 0, "server shutdown", false);
		}
		if (m_listenSocket != k_HSteamListenSocket_Invalid)
		{
			m_sockets->CloseListenSocket(m_listenSocket);
			m_listenSocket = k_HSteamListenSocket_Invalid;
		}
		if (m_pollGroup != k_HSteamNetPollGroup_Invalid)
		{
			m_sockets->DestroyPollGroup(m_pollGroup);
			m_pollGroup = k_HSteamNetPollGroup_Invalid;
		}
	}

	// TheSuperHackers @feature S3B-01 Disable & reset event capture bus on server shutdown.
	NetEventBus::setEnabled(false);
	NetEventBus::reset();
	m_connToSlotIdx.clear();
	m_pendingConns.clear();
	m_slots.clear();
	m_matchStarted = false;
	m_eventDumpInitialized = false;
	if (s_activeInstance == this)
		s_activeInstance = nullptr;
	m_sockets = nullptr;
}

int NetServerManager::humanSlotCount() const
{
	int count = 0;
	for (const SlotStateInfo& s : m_slots)
	{
		if (s.isHuman)
			++count;
	}
	return count;
}

int NetServerManager::connectedHumanCount() const
{
	int count = 0;
	for (const SlotStateInfo& s : m_slots)
	{
		if (s.isHuman && s.connected)
			++count;
	}
	return count;
}

bool NetServerManager::allHumanSlotsFilled() const
{
	return connectedHumanCount() >= humanSlotCount();
}

int NetServerManager::getPlayerIndexForConnection(HSteamNetConnection hConn) const
{
	auto it = m_connToSlotIdx.find(hConn);
	if (it == m_connToSlotIdx.end())
		return -1;
	const int idx = it->second;
	if (idx < 0 || idx >= static_cast<int>(m_slots.size()))
		return -1;
	// A spectator has a view identity, never a command identity.
	return m_slots[idx].spectator ? -1 : m_slots[idx].playerIndex;
}

Player* NetServerManager::getPlayerForSlot(int slotIndex) const
{
	if (!ThePlayerList)
		return nullptr;
	return ThePlayerList->getPlayerFromSlotIndex(slotIndex);
}

// TheSuperHackers @feature S2-05 Resolve NetServerManager slotIndex -> real GameLogic Player*/PlayerIndex.
void NetServerManager::bindPlayersFromGameLogic()
{
	if (!ThePlayerList)
	{
		std::printf("[NetServer] bindPlayersFromGameLogic: ThePlayerList is null\n");
		std::fflush(stdout);
		return;
	}

	std::printf("[NetServer] Slot -> Player mapping (totalPlayers=%d):\n", ThePlayerList->getPlayerCount());
	for (SlotStateInfo& slot : m_slots)
	{
		Player* player = getPlayerForSlot(slot.slotIndex);
		if (player)
		{
			slot.playerIndex = player->getPlayerIndex();
			std::printf("[NetServer]   slot=%d -> playerIndex=%d side=\"%s\" human=%d connected=%d name=\"%s\"\n",
				slot.slotIndex,
				slot.playerIndex,
				player->getSide().str(),
				slot.isHuman ? 1 : 0,
				slot.connected ? 1 : 0,
				slot.playerName.c_str());
		}
		else
		{
			slot.playerIndex = -1;
			std::printf("[NetServer]   slot=%d -> UNMAPPED (no Player in ThePlayerList)\n", slot.slotIndex);
		}
	}
	std::fflush(stdout);
}

void NetServerManager::onConnectionStatusChangedStatic(SteamNetConnectionStatusChangedCallback_t* info)
{
	if (s_activeInstance && info)
		s_activeInstance->onConnectionStatusChanged(info);
}

bool NetServerManager::configureLanes(HSteamNetConnection hConn)
{
	if (!m_sockets)
		return false;

	// ARCHITECTURE.md §4:
	// Lane 0 Control (reliable), Lane 1 Commands (reliable), Lane 2 Events (reliable), Lane 3 Snapshots (unreliable).
	const int priorities[LANE_COUNT] = { 1, 1, 2, 3 };
	const uint16 weights[LANE_COUNT] = { 1, 1, 1, 1 };
	const EResult res = m_sockets->ConfigureConnectionLanes(hConn, LANE_COUNT, priorities, weights);
	if (res != k_EResultOK)
	{
		std::printf("[NetServer] ConfigureConnectionLanes failed for conn=%u (EResult=%d)\n",
			static_cast<unsigned>(hConn), static_cast<int>(res));
		std::fflush(stdout);
		return false;
	}
	return true;
}

void NetServerManager::onConnectionStatusChanged(SteamNetConnectionStatusChangedCallback_t* info)
{
	const HSteamNetConnection hConn = info->m_hConn;
	const ESteamNetworkingConnectionState newState = info->m_info.m_eState;

	switch (newState)
	{
	case k_ESteamNetworkingConnectionState_Connecting:
	{
		if (m_sockets->AcceptConnection(hConn) != k_EResultOK)
		{
			m_sockets->CloseConnection(hConn, 0, nullptr, false);
			std::printf("[NetServer] Failed to accept incoming conn=%u\n", static_cast<unsigned>(hConn));
			std::fflush(stdout);
			break;
		}
		if (!m_sockets->SetConnectionPollGroup(hConn, m_pollGroup))
		{
			m_sockets->CloseConnection(hConn, 0, nullptr, false);
			std::printf("[NetServer] Failed to assign poll group for conn=%u\n", static_cast<unsigned>(hConn));
			std::fflush(stdout);
			break;
		}
		configureLanes(hConn);
		m_pendingConns.insert(hConn);
		std::printf("[NetServer] Incoming connection accepted: conn=%u addr=%s\n",
			static_cast<unsigned>(hConn), info->m_info.m_szConnectionDescription);
		std::fflush(stdout);
		break;
	}

	case k_ESteamNetworkingConnectionState_Connected:
		break;

	case k_ESteamNetworkingConnectionState_ClosedByPeer:
	case k_ESteamNetworkingConnectionState_ProblemDetectedLocally:
	{
		const char* reason = info->m_info.m_szEndDebug[0] ? info->m_info.m_szEndDebug : "connection closed";
		auto it = m_connToSlotIdx.find(hConn);
		if (it != m_connToSlotIdx.end())
		{
			SlotStateInfo& slot = m_slots[it->second];
			std::printf("[NetServer] Client disconnected: conn=%u player=%d slot=%d name=\"%s\" reason=\"%s\" (match continues)\n",
				static_cast<unsigned>(hConn),
				slot.playerIndex,
				slot.slotIndex,
				slot.playerName.c_str(),
				reason);
			std::fflush(stdout);
			slot.connected = false;
			slot.conn = k_HSteamNetConnection_Invalid;
			slot.snap.reset();
			const int droppedIdx = it->second;
			m_connToSlotIdx.erase(it);
			// A player dropping out of a running match pauses it for everyone (DROP_PAUSE_SEC lock, costs no
			// pause). Spectators, AI and eliminated players do not hold the match up.
			const bool countsAsPlayer = slot.isHuman && !slot.spectator && !slot.defeated;
			if (countsAsPlayer && m_matchStarted && !m_matchEnded && !m_dropPause)
			{
				m_pausePhase = PausePhase::Paused;
				m_pauseBySlotIdx = droppedIdx;
				m_pauseStartSec = getMonotonicSec();
				m_dropPause = true;
				std::printf("[NetServer] PAUSE (disconnect) for \"%s\" at frame=%u: others may unpause in %.0fs\n",
					slot.playerName.c_str(), TheGameLogic ? static_cast<unsigned>(TheGameLogic->getFrame()) : 0u, DROP_PAUSE_SEC);
				std::fflush(stdout);
				broadcastPauseState();
			}
			else if (m_pausePhase == PausePhase::Paused && droppedIdx == m_pauseBySlotIdx)
			{
				// The unpause lock belongs to a connected pauser; tell the others they may unpause now.
				broadcastPauseState();
			}
		}
		else
		{
			m_pendingConns.erase(hConn);
			std::printf("[NetServer] Unassigned client disconnected: conn=%u reason=\"%s\"\n",
				static_cast<unsigned>(hConn), reason);
			std::fflush(stdout);
		}
		m_sockets->CloseConnection(hConn, 0, nullptr, false);
		break;
	}

	default:
		break;
	}
}

bool NetServerManager::sendFrame(HSteamNetConnection hConn, Lane lane, const std::vector<uint8_t>& frame, bool reliable)
{
	if (!m_sockets || hConn == k_HSteamNetConnection_Invalid || frame.empty())
		return false;

	ISteamNetworkingUtils* utils = SteamNetworkingUtils();
	if (!utils)
		return false;

	SteamNetworkingMessage_t* msg = utils->AllocateMessage(static_cast<int>(frame.size()));
	if (!msg)
		return false;

	std::memcpy(msg->m_pData, frame.data(), frame.size());
	msg->m_conn = hConn;
	msg->m_idxLane = static_cast<uint16>(lane);
	msg->m_nFlags = reliable ? k_nSteamNetworkingSend_ReliableNoNagle : k_nSteamNetworkingSend_UnreliableNoNagle;

	int64 outRes = 0;
	m_sockets->SendMessages(1, &msg, &outRes, true);
	return outRes > 0;
}

void NetServerManager::sendHandshakeRejectAndClose(HSteamNetConnection hConn, RejectReason code, const char* reason)
{
	HandshakeReject rej;
	rej.serverProtocolVersion = PROTOCOL_VERSION;
	rej.reasonCode = code;
	rej.reason = reason ? reason : "";

	std::vector<uint8_t> frame;
	if (encodeHandshakeReject(rej, frame))
	{
		sendFrame(hConn, LANE_CONTROL, frame, true);
	}
	m_pendingConns.erase(hConn);
	m_sockets->CloseConnection(hConn, static_cast<int>(code), rej.reason.c_str(), true);
}

void NetServerManager::poll()
{
	if (!m_sockets || m_pollGroup == k_HSteamNetPollGroup_Invalid)
		return;

	m_sockets->RunCallbacks();

	SteamNetworkingMessage_t* msgs[64];
	while (true)
	{
		const int count = m_sockets->ReceiveMessagesOnPollGroup(m_pollGroup, msgs, 64);
		if (count <= 0)
			break;

		for (int i = 0; i < count; ++i)
		{
			SteamNetworkingMessage_t* m = msgs[i];
			handleIncomingMessage(
				m->m_conn,
				static_cast<const uint8_t*>(m->m_pData),
				static_cast<size_t>(m->m_cbSize));
			m->Release();
		}
	}
	pumpReplays();
}

std::string NetServerManager::slotPlayerName(int slotIndex) const
{
	for (const SlotStateInfo& s : m_slots)
		if (s.slotIndex == slotIndex && !s.spectator)
			return s.playerName;
	return std::string();
}

std::shared_ptr<const std::vector<uint8_t>> NetServerManager::captureReplay()
{
	auto bytes = std::make_shared<std::vector<uint8_t>>();
	if (!TheRecorder || !TheRecorder->captureRecording(*bytes) || bytes->size() > MAX_REPLAY_BYTES)
		return nullptr;
	return bytes;
}

void NetServerManager::handleReplayRequest(HSteamNetConnection hConn)
{
	auto it = m_connToSlotIdx.find(hConn);
	if (!m_matchStarted || it == m_connToSlotIdx.end() || it->second < 0 || it->second >= static_cast<int>(m_slots.size()))
		return;
	SlotStateInfo& slot = m_slots[it->second];
	// The replay holds everybody's orders, so it is for players on their way out, not something to poll during a match.
	const double now = getMonotonicSec();
	if (slot.replay || now - slot.lastReplayRequestSec < 30.0)
		return;
	slot.lastReplayRequestSec = now;
	slot.replay = m_matchEnded ? m_finalReplay : captureReplay();
	slot.replayOffset = 0;
	std::printf("[NetServer] Replay requested by slot=%d: %u bytes\n", slot.slotIndex,
		static_cast<unsigned>(slot.replay ? slot.replay->size() : 0u));
	std::fflush(stdout);
}

// Feed the replay in small pieces and keep little of it queued, so a long one never fills the connection's send buffer.
void NetServerManager::pumpReplays()
{
	static constexpr int MAX_QUEUED_BYTES = 64 * 1024;
	for (SlotStateInfo& slot : m_slots)
	{
		if (!slot.replay)
			continue;
		if (!slot.connected || slot.conn == k_HSteamNetConnection_Invalid)
		{
			slot.replay.reset();
			continue;
		}
		SteamNetConnectionRealTimeStatus_t st;
		if (m_sockets->GetConnectionRealTimeStatus(slot.conn, &st, 0, nullptr) != k_EResultOK)
			continue;
		int queued = st.m_cbPendingReliable + st.m_cbSentUnackedReliable;
		const std::vector<uint8_t>& all = *slot.replay;
		while (queued < MAX_QUEUED_BYTES && slot.replayOffset < all.size())
		{
			ReplayChunk c;
			c.totalBytes = static_cast<uint32_t>(all.size());
			c.offset = static_cast<uint32_t>(slot.replayOffset);
			const size_t n = std::min(MAX_REPLAY_CHUNK_BYTES, all.size() - slot.replayOffset);
			c.bytes.assign(all.begin() + slot.replayOffset, all.begin() + slot.replayOffset + n);
			std::vector<uint8_t> frame;
			if (!encodeReplayChunk(c, frame) || !sendFrame(slot.conn, LANE_CONTROL, frame, true))
				break; // send buffer full: try again on the next poll
			slot.replayOffset += n;
			queued += static_cast<int>(frame.size());
		}
		if (slot.replayOffset >= all.size())
		{
			std::printf("[NetServer] Replay sent to slot=%d (%u bytes)\n", slot.slotIndex, static_cast<unsigned>(all.size()));
			std::fflush(stdout);
			slot.replay.reset();
		}
	}
}

void NetServerManager::handleIncomingMessage(HSteamNetConnection hConn, const uint8_t* data, size_t size)
{
	FrameView fv;
	ParseError err = ParseError::Ok;
	if (!parseFrame(data, size, fv, err))
	{
		std::printf("[NetServer] Dropped malformed frame from conn=%u (bytes=%u err=%s)\n",
			static_cast<unsigned>(hConn), static_cast<unsigned>(size), parseErrorToString(err));
		std::fflush(stdout);
		return;
	}

	switch (fv.type)
	{
	case WireMsgType::HandshakeRequest:
		handleHandshakeRequest(hConn, fv.payload, fv.length);
		break;

	case WireMsgType::UserCmd:
		handleUserCmd(hConn, fv.payload, fv.length);
		break;

	case WireMsgType::SnapshotAck:
		handleSnapshotAck(hConn, fv.payload, fv.length);
		break;

	case WireMsgType::ReplayRequest:
		handleReplayRequest(hConn);
		break;

	case WireMsgType::PauseRequest:
		handlePauseRequest(hConn, fv.payload, fv.length);
		break;

	default:
		std::printf("[NetServer] Ignored unexpected wire message type=%u from conn=%u\n",
			static_cast<unsigned>(fv.type), static_cast<unsigned>(hConn));
		std::fflush(stdout);
		break;
	}
}

void NetServerManager::handleHandshakeRequest(HSteamNetConnection hConn, const uint8_t* payload, size_t len)
{
	HandshakeRequest req;
	ParseError err = ParseError::Ok;
	if (!parseHandshakeRequest(payload, len, req, err))
	{
		std::printf("[NetServer] Handshake rejected (conn=%u): malformed request (%s)\n",
			static_cast<unsigned>(hConn), parseErrorToString(err));
		std::fflush(stdout);
		sendHandshakeRejectAndClose(hConn, RejectReason::MalformedPacket, "malformed handshake");
		return;
	}

	if (req.protocolVersion != PROTOCOL_VERSION)
	{
		std::printf("[NetServer] Handshake rejected (conn=%u): protocol version mismatch (client=%u server=%u)\n",
			static_cast<unsigned>(hConn),
			static_cast<unsigned>(req.protocolVersion),
			static_cast<unsigned>(PROTOCOL_VERSION));
		std::fflush(stdout);
		sendHandshakeRejectAndClose(hConn, RejectReason::VersionMismatch, "protocol version mismatch");
		return;
	}

	if (m_connToSlotIdx.find(hConn) != m_connToSlotIdx.end())
	{
		sendHandshakeRejectAndClose(hConn, RejectReason::AlreadyAssigned, "connection already assigned");
		return;
	}

	// TheSuperHackers @feature S6-01 CTO 12/13/2026 Reconnect: once the match is running, a client may take over
	// an idle human slot (its previous connection dropped, or it was never filled). The slot selection below
	// already only accepts idle human slots; after acceptance the client receives the cached MatchStart,
	// the event string table and then a FULL snapshot because its snapshot state is reset.
	const Bool isReconnect = m_matchStarted;
	if (isReconnect && m_matchStartFrame.empty())
	{
		sendHandshakeRejectAndClose(hConn, RejectReason::MatchStarted, "match already started");
		return;
	}

	int chosenIdx = -1;
	// TheSuperHackers @feature CTO2 2026-12-13 S6-02 read-only player-view spectators.
	// 100..107 are outside the playable range; older servers reject these requests.
	const bool observing=req.requestedSlot>=100 && req.requestedSlot<=108;
	if (observing)
	{
		// TheSuperHackers @feature QA 2026-12-21 108 = original observer: the whole map, no fog. It rides on the first
		// playing slot for bookkeeping only; the client watches as its ReplayObserver player.
		const bool observeAll=req.requestedSlot==108;
		int target=req.requestedSlot-100;
		if (observeAll) {
			target=-1;
			for (int i=0;i<m_playableCount;++i)
				if (m_slots[i].playerIndex>=0) { target=i; break; }
			if (target<0) target=m_playableCount;
		}
		if (!isReconnect || target>=m_playableCount || m_slots[target].playerIndex<0) {
			sendHandshakeRejectAndClose(hConn,RejectReason::NoAvailableSlot,"spectate requires a running match and valid slot");
			return;
		}
		for (int i=m_playableCount;i<static_cast<int>(m_slots.size());++i)
			if (!m_slots[i].connected) { chosenIdx=i; break; }
		if (chosenIdx<0) {
			if (static_cast<int>(m_slots.size())>=m_playableCount+4) {
				sendHandshakeRejectAndClose(hConn,RejectReason::NoAvailableSlot,"spectator limit reached");
				return;
			}
			chosenIdx=static_cast<int>(m_slots.size());
			m_slots.emplace_back();
		}
		auto& observer=m_slots[chosenIdx];
		observer.spectator=true;
		observer.observeAll=observeAll;
		observer.slotIndex=target;
		observer.playerIndex=m_slots[target].playerIndex;
	}
	else if (req.requestedSlot >= 0)
	{
		const int reqIdx = static_cast<int>(req.requestedSlot);
		if (reqIdx >= static_cast<int>(m_slots.size()) || !m_slots[reqIdx].isHuman)
		{
			std::printf("[NetServer] Handshake rejected (conn=%u name=\"%s\"): invalid requested slot %d\n",
				static_cast<unsigned>(hConn), req.playerName.c_str(), reqIdx);
			std::fflush(stdout);
			sendHandshakeRejectAndClose(hConn, RejectReason::InvalidSlot, "requested slot is not a human slot");
			return;
		}
		if (m_slots[reqIdx].connected)
		{
			// TheSuperHackers @fix B2 2026-12-16 Allow the same player name to immediately take over
			// a stale/half-open connection on an explicitly requested playable slot instead of waiting
			// ~25 s for GNS idle timeout after crash-and-relaunch. Different names are still rejected.
			const std::string reqName = req.playerName.empty() ? "Player" : req.playerName;
			const std::string& curName = m_slots[reqIdx].playerName;
#ifdef _WIN32
			const bool samePlayer = (reqIdx < m_playableCount) && (_stricmp(reqName.c_str(), curName.c_str()) == 0);
#else
			const bool samePlayer = (reqIdx < m_playableCount) && (strcasecmp(reqName.c_str(), curName.c_str()) == 0);
#endif
			if (samePlayer)
			{
				const HSteamNetConnection oldConn = m_slots[reqIdx].conn;
				std::printf("[NetServer] Replacing stale connection conn=%u on slot=%d for player \"%s\" with conn=%u\n",
					static_cast<unsigned>(oldConn), reqIdx, reqName.c_str(), static_cast<unsigned>(hConn));
				std::fflush(stdout);
				m_connToSlotIdx.erase(oldConn);
				m_slots[reqIdx].connected = false;
				m_slots[reqIdx].conn = k_HSteamNetConnection_Invalid;
				m_slots[reqIdx].snap.reset();
				if (m_sockets && oldConn != k_HSteamNetConnection_Invalid && oldConn != hConn)
				{
					m_sockets->CloseConnection(oldConn, 0, "replaced by reconnect", false);
				}
			}
			else
			{
				std::printf("[NetServer] Handshake rejected (conn=%u name=\"%s\"): requested slot %d already taken by \"%s\"\n",
					static_cast<unsigned>(hConn), req.playerName.c_str(), reqIdx, curName.c_str());
				std::fflush(stdout);
				sendHandshakeRejectAndClose(hConn, RejectReason::NoAvailableSlot, "requested slot already taken");
				return;
			}
		}
		chosenIdx = reqIdx;
	}
	else
	{
		for (int i = 0; i < static_cast<int>(m_slots.size()); ++i)
		{
			if (m_slots[i].isHuman && !m_slots[i].connected)
			{
				chosenIdx = i;
				break;
			}
		}
		if (chosenIdx < 0)
		{
			std::printf("[NetServer] Handshake rejected (conn=%u name=\"%s\"): no open human slots\n",
				static_cast<unsigned>(hConn), req.playerName.c_str());
			std::fflush(stdout);
			sendHandshakeRejectAndClose(hConn, RejectReason::NoAvailableSlot, "no open human slots");
			return;
		}
	}

	SlotStateInfo& slot = m_slots[chosenIdx];
	slot.connected = true;
	slot.conn = hConn;
	slot.playerName = req.playerName.empty() ? "Player" : req.playerName;
	m_connToSlotIdx[hConn] = chosenIdx;
	m_pendingConns.erase(hConn);

	HandshakeAccept acc;
	acc.protocolVersion = PROTOCOL_VERSION;
	acc.assignedSlot = static_cast<uint8_t>(slot.slotIndex);
	acc.playerIndex = static_cast<uint8_t>(slot.playerIndex);
	acc.totalSlots = static_cast<uint8_t>(m_playableCount);

	std::vector<uint8_t> frame;
	if (encodeHandshakeAccept(acc, frame))
	{
		sendFrame(hConn, LANE_CONTROL, frame, true);
	}

	std::printf("[NetServer] Handshake accepted: conn=%u name=\"%s\" -> slot=%d player=%d (filled=%d/%d)\n",
		static_cast<unsigned>(hConn),
		slot.playerName.c_str(),
		slot.slotIndex,
		slot.playerIndex,
		connectedHumanCount(),
		humanSlotCount());
	std::fflush(stdout);

	if (isReconnect)
	{
		NetEventBus::nextModelStateRound();
		// Fresh client state: FULL snapshot next tick, sequence numbers restart at 1.
		slot.snap.reset();
		if (!observing) m_lastCmdSeqByPlayer.erase(slot.playerIndex);
		sendFrame(hConn, LANE_CONTROL, m_matchStartFrame, true);
		if (!m_playerNamesFrame.empty())
			sendFrame(hConn, LANE_CONTROL, m_playerNamesFrame, true);
		sendStringTableTo(slot);
		// A client joining a paused match must show the pause banner straight away.
		if (m_pausePhase != PausePhase::Running)
			sendPauseStateTo(slot, PauseNotice::None);
		// The player whose drop paused the match is back: start the resume countdown.
		if (!observing && m_dropPause && m_pausePhase == PausePhase::Paused &&
			m_pauseBySlotIdx >= 0 && &m_slots[m_pauseBySlotIdx] == &slot)
			beginResume(m_pauseBySlotIdx, "dropped player reconnected");
		// ...and one that was eliminated, or joins after the end, gets its result again.
		if (m_matchEnded && slot.outcome == MatchOutcome::None)
			slot.outcome = MatchOutcome::Ended;
		sendMatchResultTo(slot);
		std::printf("[NetServer] %s: slot=%d player=%d name=\"%s\" rejoined running match at frame=%u (full snapshot follows)\n",
			observing ? "Spectator" : "Reconnect", slot.slotIndex, slot.playerIndex, slot.playerName.c_str(),
			TheGameLogic ? static_cast<unsigned>(TheGameLogic->getFrame()) : 0u);
		std::fflush(stdout);
	}
}

double NetServerManager::getMonotonicSec()
{
	static double invFreq = 0.0;
	if (invFreq == 0.0)
	{
		LARGE_INTEGER freq;
		QueryPerformanceFrequency(&freq);
		invFreq = (freq.QuadPart > 0) ? (1.0 / static_cast<double>(freq.QuadPart)) : 0.0;
	}
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return static_cast<double>(now.QuadPart) * invFreq;
}

// ------------------------------------------------------------------------------------------------
// TheSuperHackers @feature QA 2026-12-16 Dota-style match pause.
// Rules (server-owned): any connected player (not a spectator) may pause, MAX_PAUSES_PER_PLAYER times
// per match. The pauser may unpause at any time; everybody else after UNPAUSE_LOCK_SEC, or at once if
// the pauser disconnected. Unpausing starts a RESUME_COUNTDOWN_SEC countdown; a pause during the
// countdown cancels it (and costs a pause). The server resumes on its own after AUTO_RESUME_SEC or
// when no player is connected any more. While paused or resuming, logic does not tick, no snapshots
// are sent and gameplay orders are rejected with RejectReason::Paused.
// ------------------------------------------------------------------------------------------------
static uint32_t secToMs(double sec)
{
	return sec <= 0.0 ? 0u : static_cast<uint32_t>(sec * 1000.0 + 0.5);
}

int NetServerManager::connectedPlayerCount() const
{
	int count = 0;
	for (const SlotStateInfo& s : m_slots)
		if (s.isHuman && !s.spectator && s.connected)
			++count;
	return count;
}

bool NetServerManager::pauserConnected() const
{
	return m_pauseBySlotIdx >= 0 && m_pauseBySlotIdx < static_cast<int>(m_slots.size()) &&
		m_slots[m_pauseBySlotIdx].connected;
}

void NetServerManager::buildPauseState(const SlotStateInfo* recipient, PauseNotice notice, PauseState& out) const
{
	const double now = getMonotonicSec();
	out = PauseState{};
	out.phase = m_pausePhase;
	out.serverFrame = TheGameLogic ? static_cast<uint32_t>(TheGameLogic->getFrame()) : 0u;
	out.notice = notice;
	if (m_pauseBySlotIdx >= 0 && m_pauseBySlotIdx < static_cast<int>(m_slots.size()))
	{
		const SlotStateInfo& by = m_slots[m_pauseBySlotIdx];
		out.bySlot = static_cast<uint8_t>(by.slotIndex);
		out.byName = by.playerName.substr(0, MAX_PLAYER_NAME_BYTES);
	}
	if (m_pausePhase == PausePhase::Paused)
	{
		const double elapsed = now - m_pauseStartSec;
		out.pausedMs = secToMs(elapsed);
		out.unpauseLockMs = m_dropPause ? secToMs(DROP_PAUSE_SEC - elapsed)
			: pauserConnected() ? secToMs(UNPAUSE_LOCK_SEC - elapsed) : 0u;
		out.autoResumeMs = secToMs(AUTO_RESUME_SEC - elapsed);
	}
	else if (m_pausePhase == PausePhase::Resuming)
	{
		out.pausedMs = secToMs(now - m_pauseStartSec);
		out.resumeInMs = secToMs(m_resumeAtSec - now);
	}
	if (!recipient || recipient->spectator || !recipient->isHuman)
		out.pausesLeft = PAUSE_UNLIMITED;
	else
	{
		const int left = MAX_PAUSES_PER_PLAYER - recipient->pausesUsed;
		out.pausesLeft = static_cast<uint8_t>(left > 0 ? left : 0);
	}
}

void NetServerManager::sendPauseStateTo(SlotStateInfo& slot, PauseNotice notice)
{
	if (!slot.connected || slot.conn == k_HSteamNetConnection_Invalid)
		return;
	PauseState ps;
	buildPauseState(&slot, notice, ps);
	std::vector<uint8_t> frame;
	if (encodePauseState(ps, frame))
		sendFrame(slot.conn, LANE_CONTROL, frame, true);
}

void NetServerManager::broadcastPauseState()
{
	for (SlotStateInfo& slot : m_slots)
		sendPauseStateTo(slot, PauseNotice::None);
}

void NetServerManager::beginResume(int bySlotIdx, const char* why)
{
	m_pausePhase = PausePhase::Resuming;
	m_pauseBySlotIdx = bySlotIdx;
	m_dropPause = false;
	m_resumeAtSec = getMonotonicSec() + RESUME_COUNTDOWN_SEC;
	std::printf("[NetServer] PAUSE resume countdown %.0fs at frame=%u by=%s (%s)\n",
		RESUME_COUNTDOWN_SEC,
		TheGameLogic ? static_cast<unsigned>(TheGameLogic->getFrame()) : 0u,
		bySlotIdx >= 0 ? m_slots[bySlotIdx].playerName.c_str() : "server",
		why);
	std::fflush(stdout);
	broadcastPauseState();
}

void NetServerManager::handlePauseRequest(HSteamNetConnection hConn, const uint8_t* payload, size_t len)
{
	auto it = m_connToSlotIdx.find(hConn);
	if (it == m_connToSlotIdx.end() || it->second < 0 || it->second >= static_cast<int>(m_slots.size()))
	{
		std::printf("[NetServer] Dropped PauseRequest from unauthenticated conn=%u\n", static_cast<unsigned>(hConn));
		std::fflush(stdout);
		return;
	}
	const int idx = it->second;
	SlotStateInfo& slot = m_slots[idx];

	PauseRequest req;
	ParseError err = ParseError::Ok;
	if (!parsePauseRequest(payload, len, req, err))
	{
		std::printf("[NetServer] Dropped malformed PauseRequest from slot=%d (%s)\n", slot.slotIndex, parseErrorToString(err));
		std::fflush(stdout);
		return;
	}

	const unsigned frame = TheGameLogic ? static_cast<unsigned>(TheGameLogic->getFrame()) : 0u;
	if (!m_matchStarted || m_matchEnded)
	{
		sendPauseStateTo(slot, PauseNotice::NotStarted);
		return;
	}
	// An eliminated player is only watching now; it may not hold the others up (unpausing stays
	// allowed, so a defeated pauser can still release its own pause).
	if (slot.defeated && req.action == PauseAction::Pause)
	{
		std::printf("[NetServer] PAUSE refused: \"%s\" was defeated\n", slot.playerName.c_str());
		std::fflush(stdout);
		sendPauseStateTo(slot, PauseNotice::Defeated);
		return;
	}
	if (slot.spectator || !slot.isHuman)
	{
		std::printf("[NetServer] PAUSE refused: spectator \"%s\" cannot %s\n", slot.playerName.c_str(),
			req.action == PauseAction::Pause ? "pause" : "unpause");
		std::fflush(stdout);
		sendPauseStateTo(slot, PauseNotice::NotAPlayer);
		return;
	}

	if (req.action == PauseAction::Pause)
	{
		if (m_pausePhase == PausePhase::Paused)
		{
			sendPauseStateTo(slot, PauseNotice::None); // already paused; just refresh this client
			return;
		}
		if (slot.pausesUsed >= MAX_PAUSES_PER_PLAYER)
		{
			std::printf("[NetServer] PAUSE refused: \"%s\" has no pauses left (%d used)\n", slot.playerName.c_str(), slot.pausesUsed);
			std::fflush(stdout);
			sendPauseStateTo(slot, PauseNotice::NoPausesLeft);
			return;
		}
		++slot.pausesUsed;
		m_pausePhase = PausePhase::Paused;
		m_pauseBySlotIdx = idx;
		m_pauseStartSec = getMonotonicSec();
		std::printf("[NetServer] PAUSE by slot=%d player=%d name=\"%s\" at frame=%u (pauses left %d)\n",
			slot.slotIndex, slot.playerIndex, slot.playerName.c_str(), frame, MAX_PAUSES_PER_PLAYER - slot.pausesUsed);
		std::fflush(stdout);
		broadcastPauseState();
		return;
	}

	// Unpause.
	if (m_pausePhase != PausePhase::Paused)
	{
		sendPauseStateTo(slot, PauseNotice::None); // running or already resuming
		return;
	}
	const bool isPauser = (idx == m_pauseBySlotIdx);
	const double pausedFor = getMonotonicSec() - m_pauseStartSec;
	const bool lockExpired = m_dropPause ? pausedFor >= DROP_PAUSE_SEC
		: (pausedFor >= UNPAUSE_LOCK_SEC || !pauserConnected());
	if (!isPauser && !lockExpired)
	{
		std::printf("[NetServer] PAUSE unpause refused: \"%s\" must wait for the unpause lock\n", slot.playerName.c_str());
		std::fflush(stdout);
		sendPauseStateTo(slot, PauseNotice::UnpauseLocked);
		return;
	}
	beginResume(idx, isPauser ? "pauser unpaused" : "unpaused after lock");
}

bool NetServerManager::updatePause()
{
	if (m_pausePhase == PausePhase::Running)
		return true;

	const double now = getMonotonicSec();
	if (m_pausePhase == PausePhase::Paused)
	{
		if (connectedPlayerCount() == 0)
			beginResume(-1, "no player connected");
		else if (now - m_pauseStartSec >= AUTO_RESUME_SEC)
			beginResume(-1, "pause time limit");
		return false;
	}

	// Resuming.
	if (now >= m_resumeAtSec)
	{
		m_pausePhase = PausePhase::Running;
		std::printf("[NetServer] PAUSE ended at frame=%u after %.1fs\n",
			TheGameLogic ? static_cast<unsigned>(TheGameLogic->getFrame()) : 0u, now - m_pauseStartSec);
		std::fflush(stdout);
		broadcastPauseState();
		m_pauseBySlotIdx = -1;
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------------------------
// TheSuperHackers @feature QA 2026-12-17 End of match.
// The original game ends a match through map scripts that run on every peer and pop the Victorious /
// Defeat window for the local player. Here only the server simulates, so it decides with the same
// VictoryConditions and tells each client its own outcome; the client shows the original window.
// ---------------------------------------------------------------------------------------------
std::string NetServerManager::slotDisplayName(const SlotStateInfo& slot) const
{
	if (!slot.playerName.empty())
		return slot.playerName;
	const Player* p = (ThePlayerList && slot.playerIndex >= 0) ? ThePlayerList->getNthPlayer(slot.playerIndex) : nullptr;
	if (p)
		return std::string("AI (") + p->getSide().str() + ")";
	return std::string("AI");
}

// TheSuperHackers @feature QA 2026-12-20 Every non-neutral player's ScoreKeeper totals plus human nicknames.
void NetServerManager::buildMatchScores(MatchScores& scores) const
{
	scores.players.clear();
	if (!ThePlayerList)
		return;
	for (Int i = 0; i < ThePlayerList->getPlayerCount() && scores.players.size() < MAX_MATCH_SCORE_PLAYERS; ++i)
	{
		Player* p = ThePlayerList->getNthPlayer(i);
		if (!p || p == ThePlayerList->getNeutralPlayer() || p->isPlayerObserver())
			continue;
		ScoreKeeper::NetTotals t;
		p->getScoreKeeper()->getNetTotals(t);
		static_assert(sizeof(ScoreKeeper::NetTotals) == MATCH_SCORE_FIELDS * sizeof(Int), "NetTotals must be MATCH_SCORE_FIELDS Ints");
		MatchScoreEntry e;
		e.playerIndex = static_cast<uint8_t>(i);
		for (const SlotStateInfo& s : m_slots)
			if (s.isHuman && !s.spectator && s.playerIndex == i)
				e.name = s.playerName.substr(0, MAX_MATCH_SCORE_NAME_BYTES);
		const Int* v = reinterpret_cast<const Int*>(&t);
		for (size_t f = 0; f < MATCH_SCORE_FIELDS; ++f)
			e.values[f] = static_cast<int32_t>(v[f]);
		scores.players.push_back(e);
	}
}

// TheSuperHackers @feature QA 2026-12-21 Whole-map observers get every player's money, rank, XP and score totals
// once a second, for the observer player list and player info window like the original.
void NetServerManager::sendObserverStats(uint32_t serverFrame)
{
	if (serverFrame % LOGICFRAMES_PER_SECOND != 0 || !ThePlayerList)
		return;
	bool any = false;
	for (const SlotStateInfo& s : m_slots)
		if (s.observeAll && s.connected && s.conn != k_HSteamNetConnection_Invalid) { any = true; break; }
	if (!any)
		return;
	MatchScores scores;
	buildMatchScores(scores);
	MatchScores econ = scores;
	for (MatchScoreEntry& e : econ.players)
	{
		Player* p = ThePlayerList->getNthPlayer(e.playerIndex);
		for (size_t f = 0; f < MATCH_SCORE_FIELDS; ++f) e.values[f] = 0;
		e.name.clear();
		if (!p) continue;
		e.values[0] = p->getMoney() ? static_cast<int32_t>(p->getMoney()->countMoney()) : 0;
		e.values[1] = p->getRankLevel();
		e.values[2] = p->getSkillPoints();
	}
	std::vector<uint8_t> scoreFrame, econFrame;
	if (!encodeMatchScores(scores, scoreFrame, WireMsgType::ObserverScores) || !encodeMatchScores(econ, econFrame, WireMsgType::ObserverEcon))
		return;
	for (const SlotStateInfo& s : m_slots)
		if (s.observeAll && s.connected && s.conn != k_HSteamNetConnection_Invalid)
		{
			sendFrame(s.conn, LANE_CONTROL, scoreFrame, true);
			sendFrame(s.conn, LANE_CONTROL, econFrame, true);
		}
}

void NetServerManager::sendMatchResultTo(SlotStateInfo& slot)
{
	if (slot.outcome == MatchOutcome::None || !slot.connected || slot.conn == k_HSteamNetConnection_Invalid)
		return;
	MatchResult mr;
	mr.outcome = slot.outcome;
	mr.serverFrame = m_matchEnded ? m_matchEndFrame : (TheGameLogic ? static_cast<uint32_t>(TheGameLogic->getFrame()) : 0u);
	mr.winners = m_matchWinners.substr(0, MAX_MATCH_WINNERS_BYTES);
	std::vector<uint8_t> frame;
	// TheSuperHackers @feature QA 2026-12-20 Score screen: send every player's ScoreKeeper totals before the final result.
	if (m_matchEnded && ThePlayerList)
	{
		MatchScores scores;
		buildMatchScores(scores);
		if (encodeMatchScores(scores, frame))
			sendFrame(slot.conn, LANE_CONTROL, frame, true);
		frame.clear();
	}
	if (encodeMatchResult(mr, frame))
		sendFrame(slot.conn, LANE_CONTROL, frame, true);
	if (m_matchEnded)
	{
		slot.replay = m_finalReplay; // sent piece by piece from poll()
		slot.replayOffset = 0;
	}
}

void NetServerManager::checkMatchOutcome(uint32_t serverFrame)
{
	if (!m_matchStarted || m_matchEnded || !ThePlayerList || !TheVictoryConditions || (serverFrame % 15u) != 0u)
		return;

	// 1) Eliminations.
	std::vector<SlotStateInfo*> eliminated;
	for (SlotStateInfo& slot : m_slots)
	{
		if (slot.spectator || slot.playerIndex < 0 || slot.defeated)
			continue;
		Player* p = ThePlayerList->getNthPlayer(slot.playerIndex);
		if (!p || !TheVictoryConditions->hasSinglePlayerBeenDefeated(p))
			continue;
		slot.defeated = true;
		std::printf("[NetServer] MATCH player defeated: slot=%d player=%d name=\"%s\" at frame=%u\n",
			slot.slotIndex, slot.playerIndex, slotDisplayName(slot).c_str(), static_cast<unsigned>(serverFrame));
		std::fflush(stdout);
		if (slot.isHuman)
		{
			slot.outcome = MatchOutcome::Eliminated;
			eliminated.push_back(&slot);
		}
	}

	// 2) Is the match over? Over when no human is left alive, or all survivors are mutual allies.
	std::vector<SlotStateInfo*> alive;
	bool humanAlive = false;
	for (SlotStateInfo& slot : m_slots)
	{
		if (slot.spectator || slot.playerIndex < 0 || slot.defeated || !ThePlayerList->getNthPlayer(slot.playerIndex))
			continue;
		alive.push_back(&slot);
		if (slot.isHuman)
			humanAlive = true;
	}
	auto allied = [](const SlotStateInfo& a, const SlotStateInfo& b) -> bool
	{
		Player* pa = ThePlayerList->getNthPlayer(a.playerIndex);
		Player* pb = ThePlayerList->getNthPlayer(b.playerIndex);
		if (!pa || !pb)
			return false;
		if (pa == pb)
			return true;
		return pa->getRelationship(pb->getDefaultTeam()) == ALLIES && pb->getRelationship(pa->getDefaultTeam()) == ALLIES;
	};
	bool oneAlliance = true;
	for (size_t i = 0; i < alive.size() && oneAlliance; ++i)
		for (size_t j = i + 1; j < alive.size(); ++j)
			if (!allied(*alive[i], *alive[j])) { oneAlliance = false; break; }
	if (humanAlive && !oneAlliance)
	{
		for (SlotStateInfo* slot : eliminated)
			sendMatchResultTo(*slot);
		return;
	}

	m_matchEnded = true;
	m_matchEndSec = getMonotonicSec();
	m_matchEndFrame = serverFrame;
	m_finalReplay = captureReplay();
	m_matchWinners.clear();
	for (const SlotStateInfo* s : alive)
	{
		// The match ends with the last human, so computer players of both sides may be left: allies of the losers have not won.
		if (!humanAlive && std::any_of(m_slots.begin(), m_slots.end(), [&](const SlotStateInfo& h) { return h.isHuman && !h.spectator && h.playerIndex >= 0 && allied(h, *s); }))
			continue;
		if (!m_matchWinners.empty())
			m_matchWinners += ", ";
		m_matchWinners += slotDisplayName(*s);
	}

	for (SlotStateInfo& slot : m_slots)
	{
		if (slot.spectator)
			slot.outcome = MatchOutcome::Ended;
		else if (!slot.isHuman || slot.playerIndex < 0)
			continue;
		else
		{
			// Victory for the surviving alliance, including its members that were eliminated earlier.
			const bool won = humanAlive && !alive.empty() && allied(slot, *alive.front());
			slot.outcome = won ? MatchOutcome::Victory : MatchOutcome::Defeat;
		}
		sendMatchResultTo(slot);
	}

	std::printf("[NetServer] MATCH END at frame=%u: %s; winners: %s\n", static_cast<unsigned>(serverFrame),
		humanAlive ? "humans won" : "all humans defeated", m_matchWinners.empty() ? "(none)" : m_matchWinners.c_str());
	for (const SlotStateInfo& slot : m_slots)
		if (slot.outcome != MatchOutcome::None)
			std::printf("[NetServer] MATCH result slot=%d name=\"%s\" outcome=%u\n", slot.slotIndex,
				slotDisplayName(slot).c_str(), static_cast<unsigned>(slot.outcome));
	std::fflush(stdout);
}

bool NetServerManager::matchEndLingerDone() const
{
	if (!m_matchEnded)
		return false;
	if (getMonotonicSec() - m_matchEndSec >= MATCH_END_LINGER_SEC)
		return true;
	// Everyone has seen the result and left: no reason to wait.
	for (const SlotStateInfo& slot : m_slots)
		if (slot.connected)
			return false;
	return getMonotonicSec() - m_matchEndSec >= 2.0;
}

void reportPlacementFailure(int player, unsigned seq, unsigned short type, int code)
{
	NetServerManager::rejectPlacement(player,seq,type,code);
}

void NetServerManager::rejectPlacement(int playerIndex, uint32_t seq, uint16_t type, int code)
{
	auto* server=s_activeInstance;
	if (!server || !seq) return;
	for (const auto& slot : server->m_slots) {
		if (!slot.connected || !slot.isHuman || slot.playerIndex!=playerIndex) continue;
		// Transport acceptance and execution are separate. Correct the final result.
		if (server->m_acceptedUserCmdCount) --server->m_acceptedUserCmdCount;
		++server->m_rejectedUserCmdCount;
		std::printf("[Placement] rejected player=%d seq=%u code=%d\n",playerIndex,seq,code);
		const std::string pReason = "placement:"+std::to_string(code);
#ifdef RTS_TEST_API
		if (TestApi::instance().isActive())
			TestApi::instance().recordServerCmd(TheGameLogic ? (uint32_t)TheGameLogic->getFrame() : 0u, playerIndex, type, seq, false, "InvalidTarget", pReason.c_str());
#endif
		server->sendCommandReject(slot.conn,seq,type,RejectReason::InvalidTarget,pReason);
		return;
	}
}

void NetServerManager::sendCommandReject(HSteamNetConnection hConn, uint32_t clientSeq, uint16_t msgType, RejectReason code, const std::string& reason)
{
	CommandReject rej;
	rej.clientSeq = clientSeq;
	rej.msgType = msgType;
	rej.reasonCode = code;
	rej.reason = reason.size() > MAX_REASON_BYTES ? reason.substr(0, MAX_REASON_BYTES) : reason;
	std::vector<uint8_t> frame;
	if (encodeCommandReject(rej, frame))
		sendFrame(hConn, LANE_COMMANDS, frame, true);
}

// TheSuperHackers @feature S2-05 Convert validated UserCmd into GameMessage with authoritative playerIndex and enqueue on TheCommandList.
void NetServerManager::dispatchValidatedCmd(int playerIndex, const UserCmd& cmd)
{
	if (!TheCommandList)
		return;

	GameMessage* gm = newInstance(GameMessage)(static_cast<GameMessage::Type>(cmd.msgType));
	gm->friend_setPlayerIndex(playerIndex);
	if (gm->getType()==GameMessage::MSG_DOZER_CONSTRUCT || gm->getType()==GameMessage::MSG_DOZER_CONSTRUCT_LINE)
		gm->setPlacementSequence(cmd.clientSeq);

	for (const UserCmdArg& arg : cmd.args)
	{
		switch (arg.type)
		{
		case UserCmdArgType::Integer:
			gm->appendIntegerArgument(static_cast<Int>(arg.data.integer));
			break;
		case UserCmdArgType::Real:
			gm->appendRealArgument(static_cast<Real>(arg.data.real));
			break;
		case UserCmdArgType::Boolean:
			gm->appendBooleanArgument(arg.data.boolean ? TRUE : FALSE);
			break;
		case UserCmdArgType::ObjectID:
			gm->appendObjectIDArgument(static_cast<ObjectID>(arg.data.objectID));
			break;
		case UserCmdArgType::DrawableID:
			gm->appendDrawableIDArgument(static_cast<DrawableID>(arg.data.drawableID));
			break;
		case UserCmdArgType::TeamID:
			gm->appendTeamIDArgument(static_cast<UnsignedInt>(arg.data.teamID));
			break;
		case UserCmdArgType::Location:
		{
			Coord3D loc;
			loc.x = static_cast<Real>(arg.data.location.x);
			loc.y = static_cast<Real>(arg.data.location.y);
			loc.z = static_cast<Real>(arg.data.location.z);
			gm->appendLocationArgument(loc);
			break;
		}
		case UserCmdArgType::Pixel:
		{
			ICoord2D px;
			px.x = static_cast<Int>(arg.data.pixel.x);
			px.y = static_cast<Int>(arg.data.pixel.y);
			gm->appendPixelArgument(px);
			break;
		}
		case UserCmdArgType::PixelRegion:
		{
			IRegion2D reg;
			reg.lo.x = static_cast<Int>(arg.data.pixelRegion.loX);
			reg.lo.y = static_cast<Int>(arg.data.pixelRegion.loY);
			reg.hi.x = static_cast<Int>(arg.data.pixelRegion.hiX);
			reg.hi.y = static_cast<Int>(arg.data.pixelRegion.hiY);
			gm->appendPixelRegionArgument(reg);
			break;
		}
		case UserCmdArgType::Timestamp:
			gm->appendTimestampArgument(static_cast<UnsignedInt>(arg.data.timestamp));
			break;
		case UserCmdArgType::WideChar:
			gm->appendWideCharArgument(static_cast<WideChar>(arg.data.wideChar));
			break;
		}
	}

	// TheSuperHackers @feature QA 2026-12-22 The server refuses illegal building sites, and the replay has to refuse the
	// same ones. The recorder stores arguments only, so mark the order with one extra argument.
	if (gm->placementSequence() != 0)
		gm->appendIntegerArgument(1);

	TheCommandList->appendMessage(gm);
}

void NetServerManager::handleUserCmd(HSteamNetConnection hConn, const uint8_t* payload, size_t len)
{
	// Identity rule: server maps connection -> player index. NEVER read player index from a client packet.
	const int playerIndex = getPlayerIndexForConnection(hConn);
	if (!m_matchStarted || playerIndex < 0)
	{
		std::printf("[NetServer] Dropped UserCmd from unauthenticated/pre-match conn=%u\n", static_cast<unsigned>(hConn));
		std::fflush(stdout);
		return;
	}

	UserCmd cmd;
	ParseError err = ParseError::Ok;
	if (!parseUserCmd(payload, len, cmd, err))
	{
		// Peek seq & msgType from wire header if available so rejection logs identify forged debug types.
		uint32_t peekSeq = 0;
		uint16_t peekType = 0;
		if (payload && len >= 10)
		{
			peekSeq = static_cast<uint32_t>(payload[0]) |
				(static_cast<uint32_t>(payload[1]) << 8) |
				(static_cast<uint32_t>(payload[2]) << 16) |
				(static_cast<uint32_t>(payload[3]) << 24);
			peekType = static_cast<uint16_t>(payload[8]) |
				(static_cast<uint16_t>(payload[9]) << 8);
		}

		++m_rejectedUserCmdCount;
		const RejectReason code = (err == ParseError::InvalidMsgType)
			? RejectReason::InvalidMsgType
			: RejectReason::MalformedPacket;
		std::printf("[NetServer] REJECT player=%d msgType=%u seq=%u code=%s reason=\"%s\"\n",
			playerIndex,
			static_cast<unsigned>(peekType),
			static_cast<unsigned>(peekSeq),
			rejectReasonToString(code),
			parseErrorToString(err));
		std::fflush(stdout);
#ifdef RTS_TEST_API
		if (TestApi::instance().isActive())
			TestApi::instance().recordServerCmd(TheGameLogic ? (uint32_t)TheGameLogic->getFrame() : 0u, playerIndex, peekType, peekSeq, false, rejectReasonToString(code), parseErrorToString(err));
#endif
		sendCommandReject(hConn, peekSeq, peekType, code, parseErrorToString(err));
		return;
	}

	++m_receivedUserCmdCount;

	// Reject clientSeq == 0 so a forged first command cannot bypass seq-gated placement validation.
	if (cmd.clientSeq == 0u)
	{
		++m_rejectedUserCmdCount;
		std::printf("[NetServer] REJECT player=%d msgType=%u seq=0 code=InvalidArgs reason=\"clientSeq must be >= 1\"\n",
			playerIndex, static_cast<unsigned>(cmd.msgType));
		std::fflush(stdout);
#ifdef RTS_TEST_API
		if (TestApi::instance().isActive())
			TestApi::instance().recordServerCmd(TheGameLogic ? (uint32_t)TheGameLogic->getFrame() : 0u, playerIndex, cmd.msgType, 0u, false, "InvalidArgs", "clientSeq must be >= 1");
#endif
		sendCommandReject(hConn, cmd.clientSeq, cmd.msgType, RejectReason::InvalidArgs, "clientSeq must be >= 1");
		return;
	}

	// Duplicate / out-of-order guard: the Commands lane is reliable and ordered, so any seq we have already
	// executed for this player is a duplicate and must be ignored (it would double-execute the order).
	{
		auto itSeq = m_lastCmdSeqByPlayer.find(playerIndex);
		if (itSeq != m_lastCmdSeqByPlayer.end() && cmd.clientSeq <= itSeq->second)
		{
			std::printf("[NetServer] DUPLICATE ignored player=%d msgType=%u seq=%u (lastSeq=%u)\n",
				playerIndex, static_cast<unsigned>(cmd.msgType),
				static_cast<unsigned>(cmd.clientSeq), static_cast<unsigned>(itSeq->second));
			std::fflush(stdout);
			return;
		}
		m_lastCmdSeqByPlayer[playerIndex] = cmd.clientSeq;
	}

	// TheSuperHackers @feature QA 2026-12-16 No orders while the match is paused or counting down to resume.
	// Selection changes are queued and applied in order on the first tick after resume.
	if (m_pausePhase != PausePhase::Running && !isAllowedWhilePaused(cmd.msgType))
	{
		++m_rejectedUserCmdCount;
		std::printf("[NetServer] REJECT player=%d msgType=%u seq=%u code=Paused reason=\"match is paused\"\n",
			playerIndex, static_cast<unsigned>(cmd.msgType), static_cast<unsigned>(cmd.clientSeq));
		std::fflush(stdout);
#ifdef RTS_TEST_API
		if (TestApi::instance().isActive())
			TestApi::instance().recordServerCmd(TheGameLogic ? (uint32_t)TheGameLogic->getFrame() : 0u, playerIndex, cmd.msgType, cmd.clientSeq, false, "Paused", "match is paused");
#endif
		sendCommandReject(hConn, cmd.clientSeq, cmd.msgType, RejectReason::Paused, "match is paused");
		return;
	}

	const ValidationResult vr = m_validator.validate(playerIndex, cmd, getMonotonicSec());
	if (!vr.accepted)
	{
		++m_rejectedUserCmdCount;
		std::printf("[NetServer] REJECT player=%d msgType=%u seq=%u code=%s reason=\"%s\"\n",
			playerIndex,
			static_cast<unsigned>(cmd.msgType),
			static_cast<unsigned>(cmd.clientSeq),
			rejectReasonToString(vr.reasonCode),
			vr.reason.c_str());
		std::fflush(stdout);
#ifdef RTS_TEST_API
		if (TestApi::instance().isActive())
			TestApi::instance().recordServerCmd(TheGameLogic ? (uint32_t)TheGameLogic->getFrame() : 0u, playerIndex, cmd.msgType, cmd.clientSeq, false, rejectReasonToString(vr.reasonCode), vr.reason.c_str());
#endif
		sendCommandReject(hConn, cmd.clientSeq, cmd.msgType, vr.reasonCode, vr.reason);
		return;
	}

	++m_acceptedUserCmdCount;
	std::printf("[NetServer] ACCEPT player=%d msgType=%u argCount=%u seq=%u\n",
		playerIndex,
		static_cast<unsigned>(vr.sanitizedCmd.msgType),
		static_cast<unsigned>(vr.sanitizedCmd.args.size()),
		static_cast<unsigned>(vr.sanitizedCmd.clientSeq));
	std::fflush(stdout);
#ifdef RTS_TEST_API
	if (TestApi::instance().isActive())
		TestApi::instance().recordServerCmd(TheGameLogic ? (uint32_t)TheGameLogic->getFrame() : 0u, playerIndex, vr.sanitizedCmd.msgType, vr.sanitizedCmd.clientSeq, true, "OK", "");
#endif
	dispatchValidatedCmd(playerIndex, vr.sanitizedCmd);
}

void NetServerManager::onMatchStart(uint32_t seed, const std::string& mapName, uint32_t mapCRC, uint32_t mapSize)
{
	bindPlayersFromGameLogic();
	m_validator.reset();
	m_lastCmdSeqByPlayer.clear();
	m_loggedClampObjects.clear();
	m_scopeDumped = false;
	m_eventDumpInitialized = false;
	// TheSuperHackers @feature S3B-01 Reset and enable dedicated event capture bus at match start.
	NetEventBus::reset();
	NetEventBus::setEnabled(true);
	for (SlotStateInfo& slot : m_slots)
	{
		slot.snap.reset();
		slot.pausesUsed = 0;
		slot.defeated = false;
		slot.outcome = MatchOutcome::None;
		slot.replay.reset();
	}
	m_finalReplay.reset();
	m_pausePhase = PausePhase::Running;
	m_pauseBySlotIdx = -1;
	m_matchEnded = false;
	m_matchEndSec = 0.0;
	m_matchEndFrame = 0;
	m_matchWinners.clear();
	m_matchStarted = true;

	for (const SlotStateInfo& slot : m_slots)
	{
		if (slot.isHuman && !slot.connected)
		{
			std::printf("[NetServer] Human slot %d (player=%d) unfilled at match start -> idle\n",
				slot.slotIndex, slot.playerIndex);
			std::fflush(stdout);
		}
	}

	MatchStart ms;
	ms.seed = seed;
	ms.slotCount = static_cast<uint8_t>(m_slots.size());
	ms.dataHash = computeDataHash(mapCRC);
	ms.mapCRC = mapCRC;
	ms.mapSize = mapSize;
	ms.mapName = mapName;
	ms.slots.reserve(m_slots.size());
	for (const SlotStateInfo& slot : m_slots)
	{
		MatchStartSlot s;
		s.slotState = slot.slotState;
		s.playerTemplate = slot.playerTemplate;
		s.teamNumber = slot.teamNumber;
		ms.slots.push_back(s);
	}

	std::vector<uint8_t> frame;
	if (!encodeMatchStart(ms, frame))
		return;
	m_matchStartFrame = frame;
	{
		// TheSuperHackers @feature QA 2026-12-21 Human nicknames for the player list, observer bar and score screen.
		MatchScores names;
		for (const SlotStateInfo& s : m_slots)
			if (s.isHuman && !s.spectator && s.playerIndex >= 0 && !s.playerName.empty() && names.players.size() < MAX_MATCH_SCORE_PLAYERS)
			{
				MatchScoreEntry e;
				e.playerIndex = static_cast<uint8_t>(s.playerIndex);
				e.name = s.playerName.substr(0, MAX_MATCH_SCORE_NAME_BYTES);
				names.players.push_back(e);
			}
		m_playerNamesFrame.clear();
		encodeMatchScores(names, m_playerNamesFrame, WireMsgType::PlayerNames);
	}

	int sentCount = 0;
	for (const SlotStateInfo& slot : m_slots)
	{
		if (slot.isHuman && slot.connected && slot.conn != k_HSteamNetConnection_Invalid)
		{
			if (sendFrame(slot.conn, LANE_CONTROL, frame, true))
				++sentCount;
			if (!m_playerNamesFrame.empty())
				sendFrame(slot.conn, LANE_CONTROL, m_playerNamesFrame, true);
		}
	}

	std::printf("[NetServer] Broadcast MatchStart to %d connected client(s) (seed=%u map=\"%s\" mapCRC=0x%08X dataHash=0x%08X)\n",
		sentCount, static_cast<unsigned>(seed), mapName.c_str(), static_cast<unsigned>(mapCRC), static_cast<unsigned>(ms.dataHash));
	std::fflush(stdout);

	sendInitialStringTables();
	sendDebugObjectLists();
	// TheSuperHackers @feature S3-03 Log Drawable/model-condition diagnostic once at match start.
	logDrawableDiagnostics(TheGameLogic ? static_cast<uint32_t>(TheGameLogic->getFrame()) : 0u);
}

// TheSuperHackers @feature S2-04 Temporary: send each connected human player ONLY its own controlled objects on lane 0.
void NetServerManager::sendDebugObjectLists()
{
	struct CollectCtx
	{
		Player* player;
		DebugObjectList* list;
	};

	auto collectCb = [](Object* obj, void* userData)
	{
		CollectCtx* ctx = static_cast<CollectCtx*>(userData);
		if (!obj || obj->getControllingPlayer() != ctx->player)
			return;
		DebugObjectEntry e;
		e.objectID = static_cast<uint32_t>(obj->getID());
		e.templateName = (obj->getTemplate()) ? obj->getTemplate()->getName().str() : "Unknown";
		const Coord3D* pos = obj->getPosition();
		if (pos)
		{
			e.x = static_cast<float>(pos->x);
			e.y = static_cast<float>(pos->y);
			e.z = static_cast<float>(pos->z);
		}
		ctx->list->objects.push_back(std::move(e));
	};

	for (const SlotStateInfo& slot : m_slots)
	{
		if (!slot.isHuman || !slot.connected || slot.conn == k_HSteamNetConnection_Invalid || slot.playerIndex < 0)
			continue;

		Player* player = ThePlayerList ? ThePlayerList->getNthPlayer(slot.playerIndex) : nullptr;
		if (!player)
			continue;

		DebugObjectList list;
		list.playerIndex = static_cast<uint8_t>(slot.playerIndex);
		CollectCtx ctx{ player, &list };
		player->iterateObjects(collectCb, &ctx);

		std::vector<uint8_t> frame;
		if (encodeDebugObjectList(list, frame))
		{
			sendFrame(slot.conn, LANE_CONTROL, frame, true);
			std::printf("[NetServer] Sent DebugObjectList to player=%d (slot=%d): %u objects:",
				slot.playerIndex, slot.slotIndex, static_cast<unsigned>(list.objects.size()));
			for (const DebugObjectEntry& e : list.objects)
			{
				std::printf(" [id=%u %s @(%.1f,%.1f)]", static_cast<unsigned>(e.objectID), e.templateName.c_str(), e.x, e.y);
			}
			std::printf("\n");
			std::fflush(stdout);
		}
	}
}

// TheSuperHackers @feature S3-02 Handle unreliable SnapshotAck from client on Lane 3.
void NetServerManager::handleSnapshotAck(HSteamNetConnection hConn, const uint8_t* payload, size_t len)
{
	auto it = m_connToSlotIdx.find(hConn);
	if (!m_matchStarted || it == m_connToSlotIdx.end())
		return;

	SnapshotAck ack;
	ParseError err = ParseError::Ok;
	if (!parseSnapshotAck(payload, len, ack, err))
		return;

	SlotStateInfo& slot = m_slots[it->second];
	++slot.snap.acksReceived;

	if (ack.frame == 0u)
	{
		// Client requested a full resync (e.g. stateHash mismatch).
		slot.snap.newestAckedFrame = 0u;
		std::printf("[NetServer] Client player=%d requested full resync (SnapshotAck{0})\n", slot.playerIndex);
		std::fflush(stdout);
	}
	else if (ack.frame > slot.snap.newestAckedFrame)
	{
		slot.snap.newestAckedFrame = ack.frame;
	}
}

// TheSuperHackers @feature S3-02/S4-02 Extract quantized NetObjectState for a single world object.
// TheSuperHackers @bugfix QA 2026-12-30 Missiles turn up to 80 degrees in one tick, snapshots come every second one: remember
// where they pointed in between.
struct FlightBefore { float yaw, pitch; };
static std::unordered_map<uint32_t, FlightBefore> s_flightsBefore;
static uint32_t s_flightsBeforeFrame = 0;

static float pitchOf(const Matrix3D& m) { return std::asin(std::max(-1.0f, std::min(1.0f, -m[2][0]))); }

void NetServerManager::rememberFlights(uint32_t serverFrame)
{
	s_flightsBefore.clear();
	s_flightsBeforeFrame = serverFrame;
	for (const Object* obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
		if (obj->isKindOf(KINDOF_PROJECTILE))
			s_flightsBefore[static_cast<uint32_t>(obj->getID())] = { static_cast<float>(obj->getOrientation()), pitchOf(*obj->getTransformMatrix()) };
}

void NetServerManager::extractSingleObject(const Object* obj, NetObjectState& s)
{
	s = NetObjectState{};
	if (!obj)
		return;

	bool clamped = false;
	s.objectID = static_cast<uint32_t>(obj->getID());
	const ThingTemplate* tmpl = obj->getTemplate();
	s.templateID = tmpl ? static_cast<uint16_t>(tmpl->getTemplateID()) : 0u;

	// Group 0: Position
	const Coord3D* pos = obj->getPosition();
	if (pos)
	{
		s.posX = quantizePosXY(static_cast<float>(pos->x), &clamped);
		s.posY = quantizePosXY(static_cast<float>(pos->y), &clamped);
		s.posZ = quantizePosZ(static_cast<float>(pos->z), &clamped);
	}

	// Group 1: Orientation
	s.orientation = quantizeAngle(static_cast<float>(obj->getOrientation()), &clamped);
	if (const PhysicsBehavior* physics = obj->getPhysics())
	{
		const Coord3D& v = *physics->getVelocity();
		const Coord3D& a = *physics->getAcceleration();
		s.motion = MotionSample{v.x,v.y,v.z,a.x,a.y,a.z,int(physics->getTurning()),bool(physics->isMotive())}.pack();
	}

	static_assert(MAX_TURRETS == 2, "Art pose wire layout");
	s.rally={};
	if (auto* exit=obj->getObjectExitInterface()) {
		if (const Coord3D* p=exit->getRallyPoint())
			s.rally={true,quantizePosXY(p->x),quantizePosXY(p->y),quantizePosZ(p->z)};
	}
	s.timers.clear();
	for (auto m=obj->getBehaviorModules(); m && *m && s.timers.size()<MAX_POWER_TIMERS; ++m) {
		const auto* sp=(*m)->getSpecialPower();
		const auto* def=sp ? sp->getSpecialPowerTemplate() : nullptr;
		if (!def || sp->isScriptOnly()) continue;
		PowerTimer t{def->getID(),0,0};
		const auto now=TheGameLogic->getFrame();
		const bool underConst = obj->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION);
		const bool blocked = !sp->canDoSpecialPower();
		// Shared timers normally allocate on lookup. Snapshot reads must not start one.
		if (def->isSharedNSync()) {
			const auto* player=obj->getControllingPlayer();
			t.readyFrame=player ? player->peekSharedDeadline(t.id) : 0;
			if (underConst) t.progress=0;
			else if (t.readyFrame<=now) t.progress=blocked ? 254 : 255;
			else if (def->getReloadTime()>t.readyFrame-now) {
				const float p=254.f*(1.f-(t.readyFrame-now)/float(def->getReloadTime()));
				t.progress=static_cast<uint8_t>(p<0.f ? 0.f : (p>254.f ? 254.f : p));
			}
		} else {
			t.readyFrame=sp->getReadyFrame();
			const float pct=def->getReloadTime() ? sp->getPercentReady() : 0.f;
			const float scaled=pct*255.f;
			t.progress=sp->isReady() ? 255 : (pct>=1.f || scaled>=254.f ? 254 : (scaled>0.f ? static_cast<uint8_t>(scaled) : 0));
		}
		auto pos=std::lower_bound(s.timers.begin(),s.timers.end(),t.id,[](const PowerTimer& a,uint32_t id){return a.id<id;});
		if (pos==s.timers.end() || pos->id!=t.id) s.timers.insert(pos,t);
	}
	{
		static const NameKeyType key_OCLUpdate = NAMEKEY("OCLUpdate");
		if (s.timers.size() + 2 > MAX_POWER_TIMERS) {}
		else if (const auto* ocl = static_cast<const OCLUpdate*>(obj->findUpdateModule(key_OCLUpdate))) {
			// Sorted ids: both reserved ids are above every real special power id, so they go at the end.
			s.timers.push_back(PowerTimer{OCL_TIMER_NEXT_ID, ocl->getNextCreationFrame(), 0});
			s.timers.push_back(PowerTimer{OCL_TIMER_START_ID, ocl->getTimerStartedFrame(), 0});
		}
	}
	s.objectUpgrades.clear();
	const auto& completed=obj->getObjectCompletedUpgradeMask();
	if (UPGRADE_MASK_ANY_SET(completed)) {
		for (int i=0; i<UPGRADE_MAX_COUNT; ++i)
			if (TEST_UPGRADE_MASK(completed,i)) s.objectUpgrades.push_back(static_cast<uint16_t>(i));
	}
	s.artPose = 0;
	if (const AIUpdateInterface* ai = obj->getAIUpdateInterface())
	{
		for (int slot=0; slot<MAX_TURRETS; ++slot)
		{
			Real yaw=0, pitch=0;
			if (ai->getTurretRotAndPitch(static_cast<WhichTurretType>(slot), &yaw, &pitch))
				s.artPose |= packJoint(slot,yaw,pitch);
		}
	}

	// Group 2: Health
	const BodyModuleInterface* body = obj->getBodyModule();
	if (body)
	{
		s.health = quantizeHealth(static_cast<float>(body->getHealth()), &clamped);
		s.maxHealth = quantizeHealth(static_cast<float>(body->getMaxHealth()), &clamped);
	}

	// Group 3: Status bits (64-bit)
	const ObjectStatusMaskType status = obj->getStatusBits();
	uint64_t statusMask = 0;
	for (Int bit = 0; bit < static_cast<Int>(OBJECT_STATUS_COUNT); ++bit)
	{
		if (status.test(bit))
			statusMask |= (1ull << bit);
	}
	static_assert(OBJECT_STATUS_COUNT <= NET_STATUS_IDLE_WORKER_BIT, "idle worker bit overlaps an object status");
	if (obj->isKindOf(KINDOF_DOZER) && !obj->isEffectivelyDead())
		if (const AIUpdateInterface* idleAi = obj->getAIUpdateInterface())
			if (idleAi->isIdle())
				statusMask |= (1ull << NET_STATUS_IDLE_WORKER_BIT);
	s.statusBits = statusMask;

	// Group 4: Model condition bits (128-bit)
	const Drawable* drawable = obj->getDrawable();
	if (drawable)
	{
		const ModelConditionFlags& mc = drawable->getModelConditionFlags();
		uint64_t lo = 0;
		uint64_t hi = 0;
		for (Int bit = 0; bit < static_cast<Int>(MODELCONDITION_COUNT); ++bit)
		{
			if (mc.test(bit))
			{
				if (bit < 64)
					lo |= (1ull << bit);
				else
					hi |= (1ull << (bit - 64));
			}
		}
		s.modelCondLo = lo;
		s.modelCondHi = hi;
	}

	// v17: the look given by logic.
	s.look = NetLook();
	if (drawable)
	{
		NetLook& k = s.look;
		for (int bit = 0; bit < 5; ++bit)
			if (drawable->testTintStatus(static_cast<TintStatus>(1 << bit))) k.tint |= static_cast<uint8_t>(1 << bit);
		const TerrainDecalType decal = drawable->getTerrainDecalType();
		if (decal != TERRAIN_DECAL_NONE && (decal == TERRAIN_DECAL_CHEMSUIT || drawable->getTerrainDecalFadeTarget() > 0.0f) && static_cast<int>(decal) < 15)
			k.decal = static_cast<uint8_t>(decal + 1);
		const ContainModuleInterface* inside = obj->getContainedBy() ? obj->getContainedBy()->getContain() : nullptr;
		k.hidden = drawable->isHiddenByLogic() && (!inside || !inside->isEnclosingContainerFor(obj));
		// Drawable::drawHealing shows the wrench or cross for three seconds, to damaged objects only.
		const UnsignedInt* healed = body && body->getHealth() != body->getMaxHealth() ? body->getLastHealingTimestamp() : nullptr;
		const UnsignedInt nowFrame = TheGameLogic->getFrame();
		k.healing = healed && nowFrame > LOGICFRAMES_PER_SECOND * 3 && nowFrame - *healed <= LOGICFRAMES_PER_SECOND * 3;
		const Real scale = drawable->getInstanceScale();
		if (std::fabs(scale - obj->getTemplate()->getAssetScale()) > 0.002f)
			k.scale = static_cast<uint16_t>(std::max(1L, std::min(65535L, std::lround(scale * 256.0f))));
		// TheSuperHackers @bugfix QA 2026-12-30 Group 1 is only the heading. Missiles, shells, bombs and debris also climb, dive and
		// tumble: players saw them fly level all the way.
		const Matrix3D& body3D = *obj->getTransformMatrix();
		const bool leans = std::fabs(body3D[2][0]) > 0.004f || std::fabs(body3D[2][1]) > 0.004f;
		if (leans || !drawable->isInstanceIdentity())
		{
			Matrix3D m(true);
			if (leans)
			{
				Matrix3D turn = body3D;
				turn.Set_Translation(Vector3(0.0f, 0.0f, 0.0f));
				m.Rotate_Z(-obj->getOrientation());
				m.postMul(turn);
			}
			if (!drawable->isInstanceIdentity()) m.postMul(*drawable->getInstanceMatrix());
			const Real move[3] = { m.Get_X_Translation(), m.Get_Y_Translation(), m.Get_Z_Translation() };
			for (int i = 0; i < 3; ++i) k.move[i] = static_cast<int16_t>(std::max(-32767L, std::min(32767L, std::lround(move[i] * 8.0f))));
			for (int i = 0; i < 2; ++i) k.tilt[i] = static_cast<int8_t>(std::max(-127L, std::min(127L, std::lround(m[2][i] * 127.0f))));
			// The tilt is seven degrees coarse near the vertical.
			if (s.artPose == 0 && (obj->isKindOf(KINDOF_PROJECTILE) || obj->getProjectileUpdateInterface()))
			{
				const auto before = TheGameLogic->getFrame() == s_flightsBeforeFrame + 1u ? s_flightsBefore.find(s.objectID) : s_flightsBefore.end();
				const bool known = before != s_flightsBefore.end() && drawable->isInstanceIdentity();
				s.artPose = packFlight(static_cast<float>(std::atan2(m[2][1], m[2][2])), pitchOf(m), known,
					known ? before->second.yaw : 0.0f, known ? before->second.pitch : 0.0f);
			}
		}
		Net_GetModelLook(drawable, k.clip, k.parts);
		if (k.parts.size() > MAX_LOOK_PARTS_BYTES) k.parts.clear();
	}

	// Group 5: Construction percent (engine uses CONSTRUCTION_COMPLETE == -1 when complete -> map to 100)
	const float rawConstr = static_cast<float>(obj->getConstructionPercent());
	s.constructionPercent = (rawConstr < 0.0f)
		? CONSTRUCTION_MAX
		: quantizeConstructionPercent(rawConstr, &clamped);

	// Group 6: Owner player index (0..15)
	const Player* owner = obj->getControllingPlayer();
	s.ownerPlayerIndex = owner ? quantizeOwner(static_cast<int32_t>(owner->getPlayerIndex()), &clamped) : 0u;
	readControlState(obj, owner && owner->getPlayerType() == PLAYER_HUMAN, s.control);

	// Group 7: Veterancy (0..3)
	s.veterancy = quantizeVeterancy(static_cast<int32_t>(obj->getVeterancyLevel()), &clamped);

	// Group 8: Container ObjectID (0 = none)
	const Object* container = obj->getContainedBy();
	s.containedBy = container ? static_cast<uint32_t>(container->getID()) : 0u;
	static const NameKeyType warehouseKey = NAMEKEY("SupplyWarehouseDockUpdate");
	const auto* warehouse = static_cast<const SupplyWarehouseDockUpdate*>(obj->findUpdateModule(warehouseKey));
	s.supplyBoxes = warehouse ? warehouse->getBoxesStored() : -1;
	s.isGhost = false;

	// Group 15 (v13): Dynamic shroud-clearing range, spied vision (per-viewer in buildClientView), and overridable steering.
	const Real rawVision = obj->getShroudClearingRange();
	if (rawVision > 0.0f && std::isfinite(rawVision))
	{
		const long rounded = std::lround(rawVision);
		s.shroudClearingRange = static_cast<uint16_t>(rounded > 8191L ? 8191L : (rounded < 0L ? 0L : rounded));
	}
	else
	{
		s.shroudClearingRange = 0u;
	}
	s.visionSpied = false;
	s.overridableActive = (obj->findSpecialPowerWithOverridableDestinationActive() != nullptr);

	if (clamped && m_loggedClampObjects.insert(s.objectID).second)
	{
		std::printf("[NetServer] Clamped out-of-range snapshot field(s) on object id=%u (%s)\n",
			static_cast<unsigned>(s.objectID),
			tmpl ? tmpl->getName().str() : "Unknown");
		std::fflush(stdout);
	}
}

// TheSuperHackers @feature S4-02 Per-client fog-of-war interest filter + structure ghosts (docs/STAGE4_FOG.md §1-§3).
void NetServerManager::buildClientView(
	SlotStateInfo& slot,
	const std::vector<Object*>& worldObjs,
	std::vector<uint8_t>& extractedFlags,
	std::vector<NetObjectState>& extractedCache,
	std::vector<NetObjectState>& outClientObjects,
	double& outFilterMs)
{
	const double t0 = getMonotonicSec();
	outClientObjects.clear();
	outFilterMs = 0.0;

	if (!TheGameLogic || !ThePlayerList || slot.playerIndex < 0)
		return;

	Player* selfPlayer = ThePlayerList->getNthPlayer(slot.playerIndex);
	if (!selfPlayer)
		return;

	// 1. Collect viewers = self + all ALLIES players (co-op team vision).
	Int viewerIndices[MAX_PLAYER_COUNT];
	int viewerCount = 0;
	uint32_t viewerMask = 0u;
	const Int totalPlayers = ThePlayerList->getPlayerCount();
	for (Int pi = 0; pi < totalPlayers && viewerCount < MAX_PLAYER_COUNT; ++pi)
	{
		Player* p = ThePlayerList->getNthPlayer(pi);
		if (!p)
			continue;
		if (pi == slot.playerIndex || selfPlayer->getRelationship(p->getDefaultTeam()) == ALLIES)
		{
			viewerIndices[viewerCount++] = pi;
			if (pi >= 0 && pi < 32)
				viewerMask |= (1u << pi);
		}
	}

	outClientObjects.reserve(worldObjs.size());

	// 2. Evaluate visibility & ghost transitions for all live world objects.
	for (size_t i = 0; i < worldObjs.size(); ++i)
	{
		Object* obj = worldObjs[i];
		const uint32_t oid = static_cast<uint32_t>(obj->getID());
		const Player* owner = obj->getControllingPlayer();
		const int ownerIdx = owner ? static_cast<int>(owner->getPlayerIndex()) : -1;
		const bool ownedByViewer = (ownerIdx >= 0 && ownerIdx < 32 && (viewerMask & (1u << ownerIdx)) != 0u);

		// TheSuperHackers @bugfix QA 2026-12-29 Of other players' passengers only those the original draws are in scope:
		// Overlord, Helix and Wuldor turrets, soldiers on parachutes, riders and flags on open vehicles. They have no
		// PartitionData (getShroudedStatus() would say CLEAR), so the outermost carrier decides what fog and stealth do.
		const Object* top = obj;
		bool enclosed = false;
		while (const Object* carrier = top->getContainedBy())
		{
			const ContainModuleInterface* contain = carrier->getContain();
			if (!contain || contain->isEnclosingContainerFor(top))
				enclosed = true;
			top = carrier;
		}
		// Someone shooting out of a building or vehicle shows by the gun in the window, tracers and muzzle flashes.
		const auto shooting = [obj]() { return obj->testStatus(OBJECT_STATUS_IS_ATTACKING) || obj->getLastShotFiredFrame() + LOGICFRAMES_PER_SECOND / 2 > TheGameLogic->getFrame(); };
		if (enclosed && !ownedByViewer && !slot.observeAll && !shooting())
			continue;

		// Never leak always-visible helpers of other players (beacons) across fog of war. Inert objects are ordinary to
		// the original: toxin and fuel fields, mine decals, tunnel holes, frenzy clouds show wherever the ground is visible.
		if (!ownedByViewer && obj->isKindOf(KINDOF_ALWAYS_VISIBLE) && !obj->isKindOf(KINDOF_INERT))
			continue;

		// TheSuperHackers @feature QA 2026-12-21 The whole-map observer sees every object, like the original observer.
		bool inScope = ownedByViewer || slot.observeAll;
		bool anyFogged = false;

		if (!inScope)
		{
			bool anyClear = false;
			for (int vi = 0; vi < viewerCount; ++vi)
			{
				const ObjectShroudStatus st = top->getShroudedStatus(viewerIndices[vi]);
				if (st == OBJECTSHROUD_CLEAR || st == OBJECTSHROUD_PARTIAL_CLEAR)
				{
					anyClear = true;
					break;
				}
				else if (st == OBJECTSHROUD_FOGGED)
				{
					anyFogged = true;
				}
			}

			if (anyClear)
			{
				// Stealth rule: hide enemy/neutral objects that are STEALTHED and not DETECTED.
				const auto unseen = [](const Object* o) { return o->testStatus(OBJECT_STATUS_STEALTHED) && !o->testStatus(OBJECT_STATUS_DETECTED); };
				const bool alliedTeam = (obj->getTeam() && selfPlayer->getRelationship(obj->getTeam()) == ALLIES);
				if (alliedTeam || (!unseen(obj) && !unseen(top)))
				{
					inScope = true;
				}
			}
		}

		if (inScope)
		{
			if (!extractedFlags[i])
			{
				extractSingleObject(obj, extractedCache[i]);
				extractedFlags[i] = 1u;
			}
			outClientObjects.push_back(extractedCache[i]);
			NetObjectState& st = outClientObjects.back();
			st.isGhost = false;
			if (ownedByViewer)
			{
				st.visionSpied = false;
				if (ownerIdx != slot.playerIndex)
					st.overridableActive = false;
			}
			else if ((obj->getVisionSpiedMask() & viewerMask) != 0)
			{
				st.visionSpied = true;
				st.overridableActive = false;
			}
			else
			{
				st.shroudClearingRange = 0u;
				st.visionSpied = false;
				st.overridableActive = false;
			}


			if (ownedByViewer)
			{
				// Owned/captured by a viewer: never tracked as an enemy/neutral ghost.
				slot.snap.ghosts.erase(oid);
				slot.snap.lastSeenStructures.erase(oid);
			}
			else if (obj->isKindOf(KINDOF_STRUCTURE) && top == obj && !slot.observeAll) // the whole-map observer has no fog to remember through
			{
				GhostRecord& rec = slot.snap.lastSeenStructures[oid];
				rec.state = st;
				rec.state.isGhost = true;
				rec.state.shroudClearingRange = 0u;
				rec.state.visionSpied = false;
				rec.state.overridableActive = false;
				if (const Coord3D* pos = obj->getPosition())
				{
					rec.worldX = static_cast<float>(pos->x);
					rec.worldY = static_cast<float>(pos->y);
					rec.worldZ = static_cast<float>(pos->z);
				}
				slot.snap.ghosts.erase(oid);
			}
		}
		else if (!ownedByViewer && top == obj && (obj->isKindOf(KINDOF_STRUCTURE) || obj->isKindOf(KINDOF_IMMOBILE)))
		{
			// Section 2: Fogged enemy/neutral structure keeps last-seen ghost; shrouded drops it.
			// TheSuperHackers @bugfix QA 2026-12-21 Same rule as the original PartitionData::getShroudedStatus: FOGGED
			// already means "draw it in the fog" (neutral immobile objects always, enemy buildings once seen). With
			// multiplayer.ini UseShroud = No the whole map starts explored, so civilian and tech buildings, derricks and
			// supply docks show in the fog from the start. An object never seen clear is frozen as it is now, like the
			// original GhostObject snapshot taken when it went into the fog.
			if (anyFogged)
			{
				auto gIt = slot.snap.ghosts.find(oid);
				if (gIt != slot.snap.ghosts.end())
				{
					outClientObjects.push_back(gIt->second.state);
				}
				else
				{
					auto lsIt = slot.snap.lastSeenStructures.find(oid);
					GhostRecord gr;
					// Enemy buildings only once seen clear (lastSeen): never send what the player has not seen.
					const bool neutralToViewer = obj->getTeam() && selfPlayer->getRelationship(obj->getTeam()) == NEUTRAL;
					if (lsIt == slot.snap.lastSeenStructures.end() && !neutralToViewer)
						continue;
					if (lsIt != slot.snap.lastSeenStructures.end())
						gr = lsIt->second;
					else
					{
						if (!extractedFlags[i])
						{
							extractSingleObject(obj, extractedCache[i]);
							extractedFlags[i] = 1u;
						}
						gr.state = extractedCache[i];
						gr.state.shroudClearingRange = 0u;
						gr.state.visionSpied = false;
						gr.state.overridableActive = false;
						if (const Coord3D* pos = obj->getPosition())
						{
							gr.worldX = static_cast<float>(pos->x);
							gr.worldY = static_cast<float>(pos->y);
							gr.worldZ = static_cast<float>(pos->z);
						}
						slot.snap.lastSeenStructures[oid] = gr;
					}
					gr.state.isGhost = true;
					slot.snap.ghosts[oid] = gr;
					outClientObjects.push_back(gr.state);
				}
			}
			else
			{
				slot.snap.ghosts.erase(oid);
				slot.snap.lastSeenStructures.erase(oid);
			}
		}
	}

	// 3. Dead structures: keep ghost while area is fogged; remove-on-reveal when any viewer sees the cell again.
	for (auto it = slot.snap.lastSeenStructures.begin(); it != slot.snap.lastSeenStructures.end(); )
	{
		const uint32_t oid = it->first;
		if (TheGameLogic->findObjectByID(static_cast<ObjectID>(oid)) != nullptr)
		{
			++it;
			continue;
		}

		Coord3D pos;
		pos.x = it->second.worldX;
		pos.y = it->second.worldY;
		pos.z = it->second.worldZ;

		bool anyClear = false;
		bool anyFogged = false;
		for (int vi = 0; vi < viewerCount; ++vi)
		{
			const CellShroudStatus cs = Net_GetCellShroudStatusForPlayer(viewerIndices[vi], &pos);
			if (cs == CELLSHROUD_CLEAR)
			{
				anyClear = true;
				break;
			}
			else if (cs == CELLSHROUD_FOGGED)
			{
				anyFogged = true;
			}
		}

		if (anyClear || !anyFogged)
		{
			slot.snap.ghosts.erase(oid);
			it = slot.snap.lastSeenStructures.erase(it);
		}
		else
		{
			auto gIt = slot.snap.ghosts.find(oid);
			if (gIt == slot.snap.ghosts.end())
			{
				GhostRecord gr = it->second;
				gr.state.isGhost = true;
				gIt = slot.snap.ghosts.emplace(oid, gr).first;
			}
			outClientObjects.push_back(gIt->second.state);
			++it;
		}
	}

	std::sort(outClientObjects.begin(), outClientObjects.end(),
		[](const NetObjectState& a, const NetObjectState& b) { return a.objectID < b.objectID; });

	outFilterMs = (getMonotonicSec() - t0) * 1000.0;
}

// TheSuperHackers @feature S4-02 Write server full object list for -scopeDump <frame> verification.
void NetServerManager::writeScopeDumpAll(uint32_t serverFrame, const std::vector<Object*>& worldObjs) const
{

	std::vector<const Object*> sorted(worldObjs.begin(), worldObjs.end());
	std::sort(sorted.begin(), sorted.end(),
		[](const Object* a, const Object* b) { return static_cast<uint32_t>(a->getID()) < static_cast<uint32_t>(b->getID()); });

	char path[256];
	std::snprintf(path, sizeof(path), "%s\\server_all_f%u.txt", Net::netDumpDir("fog").c_str(),
		static_cast<unsigned>(serverFrame));
	FILE* f = std::fopen(path, "w");
	if (!f)
	{
		std::printf("[NetServer] ScopeDump FAILED to open %s\n", path);
		std::fflush(stdout);
		return;
	}
	for (const Object* obj : sorted)
	{
		const Player* owner = obj->getControllingPlayer();
		const int ownerIdx = owner ? static_cast<int>(owner->getPlayerIndex()) : -1;
		const char* side = (owner && !owner->getSide().isEmpty()) ? owner->getSide().str() : "Neutral";
		const char* tmpl = obj->getTemplate() ? obj->getTemplate()->getName().str() : "Unknown";
		std::fprintf(f, "%u %d %s %s\n",
			static_cast<unsigned>(obj->getID()), ownerIdx, side, tmpl);
	}
	std::fclose(f);
	std::printf("[NetServer] ScopeDump wrote %u total objects -> %s\n",
		static_cast<unsigned>(sorted.size()), path);
	std::fflush(stdout);
}

// TheSuperHackers @feature S4-02 Write per-client in-scope + ghost object list for -scopeDump <frame>.
void NetServerManager::writeScopeDumpClient(uint32_t serverFrame, const SlotStateInfo& slot, const std::vector<NetObjectState>& clientObjects) const
{

	char path[256];
	std::snprintf(path, sizeof(path), "%s\\server_scope_slot%d_p%d_f%u.txt", Net::netDumpDir("fog").c_str(),
		slot.slotIndex, slot.playerIndex, static_cast<unsigned>(serverFrame));
	FILE* f = std::fopen(path, "w");
	if (!f)
	{
		std::printf("[NetServer] ScopeDump FAILED to open %s\n", path);
		std::fflush(stdout);
		return;
	}
	for (const NetObjectState& s : clientObjects)
	{
		const Player* owner = (ThePlayerList && s.ownerPlayerIndex < static_cast<uint8_t>(ThePlayerList->getPlayerCount()))
			? ThePlayerList->getNthPlayer(static_cast<Int>(s.ownerPlayerIndex))
			: nullptr;
		const char* side = (owner && !owner->getSide().isEmpty()) ? owner->getSide().str() : "Neutral";
		const Object* liveObj = TheGameLogic ? TheGameLogic->findObjectByID(static_cast<ObjectID>(s.objectID)) : nullptr;
		const char* tmpl = (liveObj && liveObj->getTemplate()) ? liveObj->getTemplate()->getName().str() : "GhostOrDead";
		std::fprintf(f, "%u %u %s %s %s\n",
			static_cast<unsigned>(s.objectID),
			static_cast<unsigned>(s.ownerPlayerIndex),
			side,
			s.isGhost ? "ghost" : "live",
			tmpl);
	}
	std::fclose(f);
	std::printf("[NetServer] ScopeDump wrote %u in-scope objects (slot=%d player=%d) -> %s\n",
		static_cast<unsigned>(clientObjects.size()), slot.slotIndex, slot.playerIndex, path);
	std::fflush(stdout);
}

// TheSuperHackers @feature S3B-01 Send initial per-match event string table on Lane 0 at match start.
void NetServerManager::sendStringTableTo(SlotStateInfo& slot)
{
	if (!slot.connected || slot.conn == k_HSteamNetConnection_Invalid)
		return;
	std::vector<NetStringDef> defs;
	const NetStringTable& tbl = NetEventBus::getStringTable();
	tbl.exportRange(0u, defs);
	std::vector<uint8_t> payload;
	std::vector<uint8_t> frame;
	if (!encodeStringTablePayload(defs, payload) || !encodeFrame(WireMsgType::EventStringTable, payload, frame))
		return;
	if (sendFrame(slot.conn, LANE_CONTROL, frame, true))
		slot.snap.lastSentStringId = tbl.size();
}

void NetServerManager::sendInitialStringTables()
{
	std::vector<NetStringDef> defs;
	const NetStringTable& tbl = NetEventBus::getStringTable();
	tbl.exportRange(0u, defs);

	std::vector<uint8_t> payload;
	std::vector<uint8_t> frame;
	if (!encodeStringTablePayload(defs, payload) || !encodeFrame(WireMsgType::EventStringTable, payload, frame))
		return;

	const uint32_t tableSize = tbl.size();
	for (SlotStateInfo& slot : m_slots)
	{
		if (slot.isHuman && slot.connected && slot.conn != k_HSteamNetConnection_Invalid)
		{
			if (sendFrame(slot.conn, LANE_CONTROL, frame, true))
				slot.snap.lastSentStringId = tableSize;
		}
	}
}

// TheSuperHackers @feature S3B-01 Write full server event log in -eventDump <from>-<to> range.
void NetServerManager::appendEventDumpServerAll(const std::vector<CapturedNetEvent>& capturedEvents)
{
	if (!TheGlobalData || TheGlobalData->m_eventDumpFromFrame < 0 || TheGlobalData->m_eventDumpToFrame < 0)
		return;
	if (capturedEvents.empty())
		return;

	const uint32_t fromF = static_cast<uint32_t>(TheGlobalData->m_eventDumpFromFrame);
	const uint32_t toF = static_cast<uint32_t>(TheGlobalData->m_eventDumpToFrame);

	if (!m_eventDumpInitialized)
	{
		if (FILE* fInit = std::fopen((Net::netDumpDir("events") + "\\server_all.txt").c_str(), "w"))
			std::fclose(fInit);
		for (const SlotStateInfo& slot : m_slots)
		{
			if (!slot.isHuman)
				continue;
			char p[256];
			std::snprintf(p, sizeof(p), "%s\\server_sent_slot%d_p%d.txt", Net::netDumpDir("events").c_str(), slot.slotIndex, slot.playerIndex);
			if (FILE* fSlot = std::fopen(p, "w"))
				std::fclose(fSlot);
		}
		m_eventDumpInitialized = true;
	}

	FILE* f = nullptr;
	const NetStringTable& tbl = NetEventBus::getStringTable();
	for (const CapturedNetEvent& cap : capturedEvents)
	{
		if (cap.ev.frame < fromF || cap.ev.frame > toF)
			continue;
		if (!f)
		{
			f = std::fopen((Net::netDumpDir("events") + "\\server_all.txt").c_str(), "a");
			if (!f)
				return;
		}
		const std::string& name = tbl.lookup(cap.ev.nameId);
		std::fprintf(f, "f=%u kind=%s aud=%s p=%u obj=%u sec=%u pos=%d(%.1f,%.1f,%.1f) name=%s\n",
			static_cast<unsigned>(cap.ev.frame),
			netEventKindToString(cap.ev.kind),
			netEventAudienceToString(cap.ev.audience),
			static_cast<unsigned>(cap.ev.player),
			cap.ev.hasObjectId ? static_cast<unsigned>(cap.ev.objectId) : 0u,
			cap.ev.hasSecondaryId ? static_cast<unsigned>(cap.ev.secondaryId) : 0u,
			cap.ev.hasPosition ? 1 : 0,
			cap.ev.hasPosition ? cap.worldX : 0.0f,
			cap.ev.hasPosition ? cap.worldY : 0.0f,
			cap.ev.hasPosition ? cap.worldZ : 0.0f,
			name.c_str());
	}
	if (f)
		std::fclose(f);
}

// TheSuperHackers @feature S3B-01 Write per-client sent events in -eventDump <from>-<to> range.
void NetServerManager::appendEventDumpClientSent(const SlotStateInfo& slot, const std::vector<NetEvent>& sentEvents)
{
	if (!TheGlobalData || TheGlobalData->m_eventDumpFromFrame < 0 || TheGlobalData->m_eventDumpToFrame < 0)
		return;
	if (sentEvents.empty())
		return;

	const uint32_t fromF = static_cast<uint32_t>(TheGlobalData->m_eventDumpFromFrame);
	const uint32_t toF = static_cast<uint32_t>(TheGlobalData->m_eventDumpToFrame);

	char path[256];
	std::snprintf(path, sizeof(path), "%s\\server_sent_slot%d_p%d.txt", Net::netDumpDir("events").c_str(), slot.slotIndex, slot.playerIndex);

	FILE* f = nullptr;
	const NetStringTable& tbl = NetEventBus::getStringTable();
	for (const NetEvent& ev : sentEvents)
	{
		if (ev.frame < fromF || ev.frame > toF)
			continue;
		if (!f)
		{
			f = std::fopen(path, "a");
			if (!f)
				return;
		}
		const std::string& name = tbl.lookup(ev.nameId);
		std::fprintf(f, "f=%u kind=%s aud=%s p=%u obj=%u sec=%u pos=%d(%.1f,%.1f,%.1f) name=%s\n",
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
			name.c_str());
	}
	if (f)
		std::fclose(f);
}

// TheSuperHackers @feature S3B-01 Audience filter (Stage 4 viewers/scope) and Lane 2 event batch send.
void NetServerManager::filterAndSendEvents(
	SlotStateInfo& slot,
	const std::vector<NetObjectState>& clientObjects,
	const std::vector<CapturedNetEvent>& capturedEvents)
{
	if (capturedEvents.empty() || !ThePlayerList || !TheGameLogic || slot.playerIndex < 0)
		return;

	Player* selfPlayer = ThePlayerList->getNthPlayer(slot.playerIndex);
	if (!selfPlayer)
		return;

	// Reuse Stage 4 viewer set: self + all ALLIES players.
	Int viewerIndices[MAX_PLAYER_COUNT];
	int viewerCount = 0;
	uint32_t viewerMask = 0u;
	const Int totalPlayers = ThePlayerList->getPlayerCount();
	for (Int pi = 0; pi < totalPlayers && viewerCount < MAX_PLAYER_COUNT; ++pi)
	{
		Player* p = ThePlayerList->getNthPlayer(pi);
		if (!p)
			continue;
		if (pi == slot.playerIndex || selfPlayer->getRelationship(p->getDefaultTeam()) == ALLIES)
		{
			viewerIndices[viewerCount++] = pi;
			if (pi >= 0 && pi < 32)
				viewerMask |= (1u << pi);
		}
	}

	// Live (non-ghost) objects currently in this client's Stage 4 scope.
	std::unordered_set<uint32_t> liveScopeIds;
	liveScopeIds.reserve(clientObjects.size() * 2 + 1);
	for (const NetObjectState& s : clientObjects)
	{
		if (!s.isGhost)
			liveScopeIds.insert(s.objectID);
	}

	std::vector<NetEvent> filtered;
	filtered.reserve(capturedEvents.size());

	for (const CapturedNetEvent& cap : capturedEvents)
	{
		bool allow = false;
		switch (cap.ev.audience)
		{
		case NetEventAudience::GLOBAL:
			allow = true;
			break;
		case NetEventAudience::OWNER: // the whole-map observer is nobody's side
			allow = !slot.observeAll && (static_cast<int>(cap.ev.player) == slot.playerIndex);
			break;
		case NetEventAudience::ALLIES:
			allow = slot.observeAll ? cap.ev.kind == NetEventKind::FX : (cap.ev.player < 32u && (viewerMask & (1u << cap.ev.player)) != 0u);
			break;
		case NetEventAudience::POSITIONAL:
		{
			// The whole-map observer sees every place, whatever the fog of the seat it watches from.
			if (slot.observeAll || (cap.ev.hasObjectId && liveScopeIds.count(cap.ev.objectId) > 0u))
			{
				allow = true;
				break;
			}
			// A shot from a shooter the viewer cannot see stays hidden: its position is the target,
			// which may well be in view. Projectile detonations keep the old cell test below.
			// A bomb that destroys its own carrier is seen by whoever sees the place.
			if (cap.ev.kind == NetEventKind::WEAPON_FIRE)
			{
				const WeaponFireInfo shot = unpackWeaponFire(cap.ev.hasSecondaryId ? cap.ev.secondaryId : 0u);
				if (!shot.detonation && !(shot.atSelf && !TheGameLogic->findObjectByID(static_cast<ObjectID>(cap.ev.objectId))))
					break;
			}
			// If tied to a live enemy stealthed+undetected object, never leak via position.
			if (cap.ev.hasObjectId)
			{
				const Object* liveObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(cap.ev.objectId));
				if (liveObj)
				{
					const Player* owner = liveObj->getControllingPlayer();
					const int ownerIdx = owner ? static_cast<int>(owner->getPlayerIndex()) : -1;
					const bool ownedByViewer = (ownerIdx >= 0 && ownerIdx < 32 && (viewerMask & (1u << ownerIdx)) != 0u);
					if (!ownedByViewer && liveObj->testStatus(OBJECT_STATUS_STEALTHED) && !liveObj->testStatus(OBJECT_STATUS_DETECTED))
					{
						allow = false;
						break;
					}
				}
			}
			if (cap.ev.hasPosition)
			{
				Coord3D pos;
				pos.x = cap.worldX;
				pos.y = cap.worldY;
				pos.z = cap.worldZ;
				for (int vi = 0; vi < viewerCount; ++vi)
				{
					if (Net_GetCellShroudStatusForPlayer(viewerIndices[vi], &pos) == CELLSHROUD_CLEAR)
					{
						allow = true;
						break;
					}
				}
			}
			break;
		}
		}

		// TheSuperHackers @feature CTO2 2026-12-13 S6-03 test-only visibility evidence.
		// Recompute every player's cell independently of the team filter. The
		// offline verifier uses the fixture's declared teams, not viewerMask.
		if (TheGlobalData && TheGlobalData->m_eventDumpFromFrame>=0 && !slot.spectator &&
			cap.ev.audience==NetEventAudience::POSITIONAL &&
			cap.ev.frame>=static_cast<uint32_t>(TheGlobalData->m_eventDumpFromFrame) &&
			cap.ev.frame<=static_cast<uint32_t>(TheGlobalData->m_eventDumpToFrame)) {
			uint32_t clear=0;
			if (cap.ev.hasPosition) {
				Coord3D point;
				point.x=cap.worldX; point.y=cap.worldY; point.z=cap.worldZ;
				for (int pi=0;pi<totalPlayers && pi<32;++pi) {
					if (ThePlayerList->getNthPlayer(pi) && Net_GetCellShroudStatusForPlayer(pi,&point)==CELLSHROUD_CLEAR)
						clear|=1u<<pi;
				}
			}
			bool live=false;
			if (cap.ev.hasObjectId) {
				for (const auto& row : clientObjects) {
					if (row.objectID==cap.ev.objectId && !row.isGhost) { live=true; break; }
				}
			}
			std::printf("[EventView] slot=%d f=%u kind=%s obj=%u clear=%u live=%d allow=%d\n",
				slot.slotIndex,unsigned(cap.ev.frame),netEventKindToString(cap.ev.kind),
				cap.ev.hasObjectId ? unsigned(cap.ev.objectId) : 0u,unsigned(clear),int(live),int(allow));
		}
		if (allow)
			filtered.push_back(cap.ev);
	}

	if (filtered.empty())
		return;

	const NetStringTable& tbl = NetEventBus::getStringTable();
	std::vector<NetStringDef> newDefs;
	tbl.exportRange(slot.snap.lastSentStringId, newDefs);
	const uint32_t newTableSize = tbl.size();

	std::vector<uint8_t> payload;
	std::vector<uint8_t> frame;
	if (!encodeEventBatchPayload(newDefs, filtered, payload) ||
		!encodeFrame(WireMsgType::EventBatch, payload, frame))
	{
		return;
	}

	if (sendFrame(slot.conn, LANE_EVENTS, frame, true))
	{
		slot.snap.lastSentStringId = newTableSize;
		slot.snap.windowEventCount += static_cast<uint32_t>(filtered.size());
		slot.snap.windowEventBytes += frame.size();
		++slot.snap.windowEventBatches;
		slot.snap.totalEventsSent += filtered.size();
		slot.snap.totalEventBytesSent += frame.size();
		if (!slot.spectator) appendEventDumpClientSent(slot, filtered);
	}
}

// TheSuperHackers @feature S3-02 Extract own-player state block (docs/STAGE3_SNAPSHOTS.md §5).
void NetServerManager::extractPlayerState(int playerIndex, NetPlayerState& outState) const
{
	outState = NetPlayerState{};
	if (!ThePlayerList || playerIndex < 0)
		return;

	const Player* player = ThePlayerList->getNthPlayer(playerIndex);
	if (!player)
		return;

	if (const Money* money = player->getMoney())
		outState.money = static_cast<uint32_t>(money->countMoney());

	if (const Energy* energy = player->getEnergy())
	{
		const Int prod = energy->getProduction();
		const Int cons = energy->getConsumption();
		outState.powerProduced = (prod > 0) ? static_cast<uint32_t>(prod) : 0u;
		outState.powerConsumed = (cons > 0) ? static_cast<uint32_t>(cons) : 0u;
	}

	// TheSuperHackers @fix CTO2 2026-12-13 Mirror remote power and temporary outages.
	static_assert(MAX_PLAYER_COUNT<=MAX_GRIDS,"Player table exceeds power protocol");
	outState.grids.resize(ThePlayerList->getPlayerCount());
	for (Int i=0;i<ThePlayerList->getPlayerCount();++i) {
		const auto* p=ThePlayerList->getNthPlayer(i);
		const auto* e=p ? p->getEnergy() : nullptr;
		if (!e) continue;
		auto& grid=outState.grids[i];
		if (e->getProduction()>0) grid.produced=e->getProduction();
		if (e->getConsumption()>0) grid.consumed=e->getConsumption();
		grid.outageUntil=e->getPowerSabotagedTillFrame();
	}
	const Int rank = player->getRankLevel();
	outState.hasRadar = player->hasRadar();
	// Owner-only data: never put production plans in shared object snapshots.
	for (Object* obj=TheGameLogic->getFirstObject(); obj && outState.queues.size()<MAX_QUEUE_ITEMS; obj=obj->getNextObject())
	{
		if (obj->getControllingPlayer()!=player) continue;
		auto* pu=obj->getProductionUpdateInterface();
		if (!pu) continue;
		for (auto* e=pu->firstProduction(); e && outState.queues.size()<MAX_QUEUE_ITEMS; e=pu->nextProduction(e))
		{
			QueueItem q;
			q.producer=static_cast<uint32_t>(obj->getID());
			q.productionID=static_cast<uint32_t>(e->getProductionID());
			q.upgrade=e->getProductionType()==PRODUCTION_UPGRADE;
			if (q.upgrade && e->getProductionUpgrade()) q.key=static_cast<uint32_t>(e->getProductionUpgrade()->getUpgradeNameKey());
			else if (e->getProductionType()==PRODUCTION_UNIT && e->getProductionObject()) q.key=e->getProductionObject()->getTemplateID();
			else continue;
			q.percent=quantizeConstructionPercent(e->getPercentComplete());
			const int remaining=e->getProductionQuantityRemaining();
			q.remaining=static_cast<uint8_t>(remaining<0 ? 0 : remaining>255 ? 255 : remaining);
			outState.queues.push_back(q);
		}
	}
	outState.rankLevel = (rank <= 0) ? 0u : ((rank > 15) ? 15u : static_cast<uint8_t>(rank));

	const Int sp = player->getSkillPoints();
	outState.skillPoints = (sp > 0) ? static_cast<uint32_t>(sp) : 0u;

	const Int spp = player->getSciencePurchasePoints();
	outState.sciencePurchasePoints = (spp > 0) ? static_cast<uint32_t>(spp) : 0u;

	const ScienceVec& scis = player->getSciences();
	outState.sciences.reserve(scis.size());
	for (ScienceType st : scis)
	{
		if (static_cast<Int>(st) >= 0)
			outState.sciences.push_back(static_cast<uint32_t>(st));
	}
	std::sort(outState.sciences.begin(), outState.sciences.end());

	// TheSuperHackers @feature S5-06 CTO Completed upgrades, sent sparsely so the client ControlBar shows
	// purchased upgrades. The mask is 512 bits but only a handful are ever set.
	{
		const UpgradeMaskType& completed = player->getCompletedUpgradeMask();
		for (Int i = 0; i < UPGRADE_MAX_COUNT; ++i)
		{
			if (completed.test(i))
				outState.upgrades.push_back(static_cast<uint32_t>(i));
		}
	}
}

// TheSuperHackers @feature S3-02/S4-02 Send fog-filtered full/delta snapshots to each connected human client on Lane 3.
bool NetServerManager::anyClientWithoutBaseline() const
{
	for (const SlotStateInfo& slot : m_slots)
		if ((slot.isHuman || slot.spectator) && slot.connected && slot.conn != k_HSteamNetConnection_Invalid &&
			slot.playerIndex >= 0 && slot.snap.newestAckedFrame == 0)
			return true;
	return false;
}

void NetServerManager::sendSnapshots(uint32_t serverFrame, bool onlyWithoutBaseline)
{
	if (!onlyWithoutBaseline)
		sendObserverStats(serverFrame);
	// Spectators keep watching when no player is connected (the last one dropped, or only bots play).
	const bool anyoneListens = std::any_of(m_slots.begin(), m_slots.end(), [](const SlotStateInfo& s) { return (s.isHuman || s.spectator) && s.connected; });
	if (!m_matchStarted || !anyoneListens || !TheGameLogic)
		return;

	// TheSuperHackers @feature S3B-01 Drain simulation events accumulated since last snapshot tick.
	std::vector<CapturedNetEvent> capturedEvents;
	NetEventBus::drainEvents(capturedEvents);
	appendEventDumpServerAll(capturedEvents);

	std::vector<Object*> worldObjs;
	for (Object* obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject())
		worldObjs.push_back(obj);

	std::vector<uint8_t> extractedFlags(worldObjs.size(), 0u);
	std::vector<NetObjectState> extractedCache(worldObjs.size());
	const double nowSec = getMonotonicSec();

	const bool wantScopeDump = !m_scopeDumped && TheGlobalData &&
		TheGlobalData->m_dedicatedScopeDumpFrame >= 0 &&
		serverFrame >= static_cast<uint32_t>(TheGlobalData->m_dedicatedScopeDumpFrame);
	if (wantScopeDump)
	{
		writeScopeDumpAll(serverFrame, worldObjs);
		m_scopeDumped = true;
	}

	// TheSuperHackers @performance 2026-12-22 Three steps: read the game state for every client, encode all snapshots on
	// the job pool, then send. Encoding only reads the client's own view and its acked baseline.
	struct PendingSnapshot
	{
		SlotStateInfo* slot = nullptr;
		std::vector<NetObjectState> objects;
		NetPlayerState playerState;
		const SnapshotRingEntry* baseline = nullptr;
		uint32_t serverFrame = 0u;
		bool hasHash = false;
		bool payloadOk = false;
		bool frameOk = false;
		std::vector<uint8_t> payload;
		std::vector<uint8_t> frame;
	};
	std::vector<PendingSnapshot> pending;
	std::vector<NetObjectState> clientObjects;

	for (SlotStateInfo& slot : m_slots)
	{
		if ((!slot.isHuman && !slot.spectator) || !slot.connected || slot.conn == k_HSteamNetConnection_Invalid || slot.playerIndex < 0)
			continue;
		if (onlyWithoutBaseline && slot.snap.newestAckedFrame != 0)
			continue;

		// Always evaluate per-client interest filter so ghost state stays accurate across throttled frames.
		double filterMs = 0.0;
		buildClientView(slot, worldObjs, extractedFlags, extractedCache, clientObjects, filterMs);
		for (auto& view : clientObjects)
		{
			if (view.isGhost)
			{
				view.shroudClearingRange = 0u;
				view.visionSpied = false;
				view.overridableActive = false;
			}
			if (view.isGhost || view.ownerPlayerIndex != slot.playerIndex)
			{
				view.objectUpgrades.clear();
				if (view.isGhost) view.control = NetControl();
				else view.control.clearPrivate();
				view.rally = {};
				view.overridableActive = false;
				if (view.isGhost || !TheSpecialPowerStore)
				{
					view.timers.clear();
				}
				else
				{
					// Keep only public superweapon countdowns for enemy/allied HUD timers; strip private powers.
					view.timers.erase(std::remove_if(view.timers.begin(), view.timers.end(), [](const PowerTimer& t) {
						const SpecialPowerTemplate* def = TheSpecialPowerStore->findSpecialPowerTemplateByID(t.id);
						return !def || !def->hasPublicTimer();
					}), view.timers.end());
				}
			}
		}
		++slot.snap.windowFilterCount;
		slot.snap.windowFilterMsSum += filterMs;
		if (filterMs > slot.snap.windowFilterMsMax)
			slot.snap.windowFilterMsMax = filterMs;

		if (wantScopeDump && !slot.spectator)
			writeScopeDumpClient(serverFrame, slot, clientObjects);

		// TheSuperHackers @feature S3B-01 Filter & send Lane 2 event batch using this client's Stage 4 scope.
		filterAndSendEvents(slot, clientObjects, capturedEvents);

		NetPlayerState playerState;
		extractPlayerState(slot.playerIndex, playerState);

		// Find newest acked baseline still in the 64-entry ring.
		const SnapshotRingEntry* baseline = nullptr;
		if (slot.snap.newestAckedFrame != 0u)
		{
			for (const SnapshotRingEntry& entry : slot.snap.ring)
			{
				if (entry.valid && entry.frame == slot.snap.newestAckedFrame)
				{
					baseline = &entry;
					break;
				}
			}
		}

		const bool isFull = (baseline == nullptr);
		// TheSuperHackers @feature S3-03 Prevent full-snapshot storm: at most one FULL per 500 ms per unacked client.
		if (isFull && slot.snap.lastFullSentSec >= 0.0 &&
			(nowSec - slot.snap.lastFullSentSec) < FULL_SNAPSHOT_MIN_INTERVAL_SEC)
		{
			continue;
		}

		++slot.snap.snapshotsSent;

		pending.emplace_back();
		PendingSnapshot& snap = pending.back();
		snap.slot = &slot;
		snap.objects.swap(clientObjects);
		snap.playerState = std::move(playerState);
		snap.baseline = baseline;
		snap.serverFrame = serverFrame;
		snap.hasHash = ((slot.snap.snapshotsSent % 15u) == 0u);
	}

	JobPool::Parallel_For(static_cast<int>(pending.size()), 1, [](void* context, int begin, int end)
	{
		auto& snaps = *static_cast<std::vector<PendingSnapshot>*>(context);
		for (int i = begin; i < end; ++i)
		{
			PendingSnapshot& snap = snaps[i];
			const uint32_t stateHash = snap.hasHash ? computeSnapshotStateHash(snap.objects, snap.playerState) : 0u;
			snap.payloadOk = encodeSnapshotPayload(
				snap.serverFrame,
				snap.baseline ? snap.baseline->frame : 0u,
				snap.hasHash,
				stateHash,
				snap.objects,
				snap.playerState,
				snap.baseline ? &snap.baseline->objects : nullptr,
				snap.baseline ? &snap.baseline->playerState : nullptr,
				snap.payload);
			snap.frameOk = snap.payloadOk && encodeFrame(WireMsgType::Snapshot, snap.payload, snap.frame);
		}
	}, &pending);

	for (PendingSnapshot& snap : pending)
	{
		if (!snap.payloadOk)
			continue;

		SlotStateInfo& slot = *snap.slot;
		const std::vector<uint8_t>& payload = snap.payload;
		const std::vector<uint8_t>& frame = snap.frame;
		const size_t objectCount = snap.objects.size();
		const bool isFull = (snap.baseline == nullptr);
		const uint32_t baselineFrame = isFull ? 0u : snap.baseline->frame;

		if (!snap.frameOk)
		{
			std::printf("[NetServer] ERROR: snapshot frame=%u player=%d payload=%u B exceeds MAX_SNAPSHOT_PAYLOAD_BYTES (%u B)\n",
				static_cast<unsigned>(serverFrame),
				slot.playerIndex,
				static_cast<unsigned>(payload.size()),
				static_cast<unsigned>(MAX_SNAPSHOT_PAYLOAD_BYTES));
			std::fflush(stdout);
			continue;
		}

		if (frame.size() > SNAPSHOT_WARN_BYTES)
		{
			std::printf("[NetServer] WARNING: snapshot frame=%u player=%d size=%u B exceeds 64 KB (full=%d objects=%u)\n",
				static_cast<unsigned>(serverFrame),
				slot.playerIndex,
				static_cast<unsigned>(frame.size()),
				isFull ? 1 : 0,
				static_cast<unsigned>(objectCount));
			std::fflush(stdout);
		}

		sendFrame(slot.conn, LANE_SNAPSHOTS, frame, false);
		if (isFull)
			slot.snap.lastFullSentSec = nowSec;

		// Record sent snapshot in per-client 64-entry ring (stores exactly what this client was sent).
		SnapshotRingEntry& dst = slot.snap.ring[slot.snap.ringHead];
		dst.frame = serverFrame;
		dst.valid = true;
		dst.objects.swap(snap.objects);
		dst.playerState = std::move(snap.playerState);
		slot.snap.ringHead = (slot.snap.ringHead + 1u) % SNAPSHOT_RING_SIZE;

		// Update totals and 300-frame window stats.
		if (isFull)
		{
			++slot.snap.fullSnapshotsSent;
			++slot.snap.windowFullCount;
		}
		else
		{
			++slot.snap.deltaSnapshotsSent;
			++slot.snap.windowDeltaCount;
		}
		++slot.snap.windowSnapCount;
		slot.snap.windowBytesSum += frame.size();
		if (frame.size() > slot.snap.windowBytesMax)
			slot.snap.windowBytesMax = frame.size();

		// Log mode transitions (first full, first delta, and any full fallback).
		if (slot.snap.snapshotsSent == 1u)
		{
			std::printf("[NetServer] Snap frame=%u player=%d FULL (%u B, objects=%u/%u ghosts=%u)\n",
				static_cast<unsigned>(serverFrame),
				slot.playerIndex,
				static_cast<unsigned>(frame.size()),
				static_cast<unsigned>(objectCount),
				static_cast<unsigned>(worldObjs.size()),
				static_cast<unsigned>(slot.snap.ghosts.size()));
			std::fflush(stdout);
		}
		else if (!isFull && !slot.snap.lastWasDelta)
		{
			std::printf("[NetServer] Snap frame=%u player=%d DELTA base=%u (%u B, objects=%u/%u ghosts=%u)\n",
				static_cast<unsigned>(serverFrame),
				slot.playerIndex,
				static_cast<unsigned>(baselineFrame),
				static_cast<unsigned>(frame.size()),
				static_cast<unsigned>(objectCount),
				static_cast<unsigned>(worldObjs.size()),
				static_cast<unsigned>(slot.snap.ghosts.size()));
			std::fflush(stdout);
		}
		else if (isFull && slot.snap.lastWasDelta)
		{
			std::printf("[NetServer] Snap frame=%u player=%d FULL FALLBACK (lastAck=%u not in ring, %u B, objects=%u/%u ghosts=%u)\n",
				static_cast<unsigned>(serverFrame),
				slot.playerIndex,
				static_cast<unsigned>(slot.snap.newestAckedFrame),
				static_cast<unsigned>(frame.size()),
				static_cast<unsigned>(objectCount),
				static_cast<unsigned>(worldObjs.size()),
				static_cast<unsigned>(slot.snap.ghosts.size()));
			std::fflush(stdout);
		}
		slot.snap.lastWasDelta = !isFull;
	}
}

// TheSuperHackers @feature S3-02 Per-client snapshot bandwidth telemetry every 300 frames (docs/STAGE3_SNAPSHOTS.md §7).
void NetServerManager::logSnapshotStats(uint32_t currentFrame, uint32_t windowLogicFrames)
{
	const double simSec = (windowLogicFrames > 0u)
		? (static_cast<double>(windowLogicFrames) / static_cast<double>(LOGICFRAMES_PER_SECOND))
		: 10.0;

	for (SlotStateInfo& slot : m_slots)
	{
		if (!slot.isHuman || (!slot.connected && slot.snap.windowSnapCount == 0u))
			continue;

		const uint32_t count = slot.snap.windowSnapCount;
		const double rate = static_cast<double>(count) / simSec;
		const uint32_t avgBytes = (count > 0u)
			? static_cast<uint32_t>(slot.snap.windowBytesSum / count)
			: 0u;
		const double kbps = (static_cast<double>(slot.snap.windowBytesSum) / 1024.0) / simSec;

		const double filterAvgMs = (slot.snap.windowFilterCount > 0u)
			? (slot.snap.windowFilterMsSum / static_cast<double>(slot.snap.windowFilterCount))
			: 0.0;
		std::printf("[NetServer] SnapStats frame=%u player=%d slot=%d snaps=%u (full=%u delta=%u) rate=%.1f/s avg=%u B max=%u B bw=%.2f KB/s acks=%llu lastAck=%u filterAvg=%.3f ms filterMax=%.3f ms ghosts=%u\n",
			static_cast<unsigned>(currentFrame),
			slot.playerIndex,
			slot.slotIndex,
			static_cast<unsigned>(count),
			static_cast<unsigned>(slot.snap.windowFullCount),
			static_cast<unsigned>(slot.snap.windowDeltaCount),
			rate,
			static_cast<unsigned>(avgBytes),
			static_cast<unsigned>(slot.snap.windowBytesMax),
			kbps,
			static_cast<unsigned long long>(slot.snap.acksReceived),
			static_cast<unsigned>(slot.snap.newestAckedFrame),
			filterAvgMs,
			slot.snap.windowFilterMsMax,
			static_cast<unsigned>(slot.snap.ghosts.size()));
		// TheSuperHackers @feature S3B-01 Log per-client Lane 2 event rate (events/s) and bandwidth (bytes/s).
		const double evRate = static_cast<double>(slot.snap.windowEventCount) / simSec;
		const double evBps = static_cast<double>(slot.snap.windowEventBytes) / simSec;
		std::printf("[NetServer] EventStats frame=%u player=%d slot=%d events=%u (%.1f events/s) bytes=%llu (%.1f B/s) batches=%u totalEv=%llu totalB=%llu\n",
			static_cast<unsigned>(currentFrame),
			slot.playerIndex,
			slot.slotIndex,
			static_cast<unsigned>(slot.snap.windowEventCount),
			evRate,
			static_cast<unsigned long long>(slot.snap.windowEventBytes),
			evBps,
			static_cast<unsigned>(slot.snap.windowEventBatches),
			static_cast<unsigned long long>(slot.snap.totalEventsSent),
			static_cast<unsigned long long>(slot.snap.totalEventBytesSent));
		slot.snap.resetWindow();
	}
	std::fflush(stdout);
}

// TheSuperHackers @feature S3-03 Report object count, null Drawable count, and nonzero model-condition count.
void NetServerManager::logDrawableDiagnostics(uint32_t frame) const
{
	uint32_t totalObjects = 0;
	uint32_t nullDrawables = 0;
	uint32_t nonzeroModelCond = 0;

	if (TheGameLogic)
	{
		for (Object* obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject())
		{
			++totalObjects;
			const Drawable* drawable = obj->getDrawable();
			if (!drawable)
			{
				++nullDrawables;
				continue;
			}
			const ModelConditionFlags& mc = drawable->getModelConditionFlags();
			bool anyBit = false;
			for (Int bit = 0; bit < static_cast<Int>(MODELCONDITION_COUNT); ++bit)
			{
				if (mc.test(bit))
				{
					anyBit = true;
					break;
				}
			}
			if (anyBit)
				++nonzeroModelCond;
		}
	}

	std::printf("[NetServer] DrawableDiag frame=%u objects=%u nullDrawable=%u nonzeroModelCond=%u\n",
		static_cast<unsigned>(frame),
		static_cast<unsigned>(totalObjects),
		static_cast<unsigned>(nullDrawables),
		static_cast<unsigned>(nonzeroModelCond));
	std::fflush(stdout);
}

#ifdef RTS_TEST_API
bool testApiGetServerSummary(const NetServerManager* mgr, TestApiServerSummary& out)
{
	if (!mgr)
		return false;
	out.matchStarted = mgr->m_matchStarted;
	out.humanSlotCount = mgr->humanSlotCount();
	out.connectedHumanCount = mgr->connectedHumanCount();
	out.receivedCmds = mgr->m_receivedUserCmdCount;
	out.acceptedCmds = mgr->m_acceptedUserCmdCount;
	out.rejectedCmds = mgr->m_rejectedUserCmdCount;
	out.pausePhase = static_cast<int>(mgr->m_pausePhase);
	out.pauseBySlot = (mgr->m_pauseBySlotIdx >= 0 && mgr->m_pauseBySlotIdx < static_cast<int>(mgr->m_slots.size()))
		? mgr->m_slots[mgr->m_pauseBySlotIdx].slotIndex : -1;
	out.slots.clear();
	out.slots.reserve(mgr->m_slots.size());
	for (const auto& s : mgr->m_slots)
	{
		TestApiSlotInfo info;
		info.slotIndex = s.slotIndex;
		info.playerIndex = s.playerIndex;
		info.isHuman = s.isHuman;
		info.spectator = s.spectator;
		info.connected = s.connected;
		info.playerName = s.playerName;
		info.snapshotsSent = s.snap.snapshotsSent;
		info.fullSnapshotsSent = s.snap.fullSnapshotsSent;
		info.deltaSnapshotsSent = s.snap.deltaSnapshotsSent;
		info.newestAckedFrame = s.snap.newestAckedFrame;
		info.totalEventsSent = s.snap.totalEventsSent;
		info.pausesUsed = s.pausesUsed;
		out.slots.push_back(std::move(info));
	}
	return true;
}

bool testApiDropServerSlot(NetServerManager* mgr, int slotIndex, const char* reason)
{
	if (!mgr || slotIndex < 0 || slotIndex >= static_cast<int>(mgr->m_slots.size()))
		return false;
	auto& slot = mgr->m_slots[slotIndex];
	if (!slot.connected || slot.conn == k_HSteamNetConnection_Invalid)
		return false;
	const HSteamNetConnection oldConn = slot.conn;
	const char* why = (reason && reason[0]) ? reason : "dropped by test api";
	std::printf("[NetServer] TestApi force-dropping slot=%d player=%d conn=%u name=\"%s\" reason=\"%s\"\n",
		slot.slotIndex, slot.playerIndex, static_cast<unsigned>(oldConn), slot.playerName.c_str(), why);
	std::fflush(stdout);
	mgr->m_connToSlotIdx.erase(oldConn);
	slot.connected = false;
	slot.conn = k_HSteamNetConnection_Invalid;
	slot.snap.reset();
	if (mgr->m_sockets)
		mgr->m_sockets->CloseConnection(oldConn, 0, why, false);
	return true;
}
#endif

} // namespace Net
