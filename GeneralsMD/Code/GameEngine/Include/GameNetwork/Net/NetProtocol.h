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

// TheSuperHackers @feature S2-02 Wire protocol v1 framing, handshake, and UserCmd parser.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Net
{

// TheSuperHackers @feature QA 2026-12-16 v14 adds the match pause control messages (PauseRequest/PauseState).
// TheSuperHackers @feature QA 2026-12-17 v15 adds MatchResult (victory/defeat/elimination) and PauseNotice::Defeated.
static constexpr uint16_t PROTOCOL_VERSION = 16;

// Transport lanes per ARCHITECTURE.md §4.
enum Lane : uint16_t
{
	LANE_CONTROL   = 0, // reliable, ordered: handshake, slot assignment, match start/end
	LANE_COMMANDS  = 1, // reliable, ordered: UserCmd (C->S), CommandReject (S->C)
	LANE_EVENTS    = 2, // reliable, ordered: one-shot effect events
	LANE_SNAPSHOTS = 3, // unreliable: delta snapshots
	LANE_COUNT     = 4
};

// Framing and hard protocol limits (S2-02).
static constexpr size_t   FRAME_HEADER_BYTES          = 3;          // u8 type + u16 length
// TheSuperHackers @feature S3-03 Snapshot wire type uses u32 length (5-byte header) with 512 KB hard cap.
static constexpr size_t   SNAPSHOT_FRAME_HEADER_BYTES = 5;          // u8 type + u32 length
static constexpr size_t   MAX_PAYLOAD_BYTES           = 4096;       // 4 KB hard limit for control/commands
static constexpr size_t   MAX_SNAPSHOT_PAYLOAD_BYTES  = 512 * 1024; // 512 KB hard cap for Snapshot frames
static constexpr size_t   MAX_FRAME_BYTES             = FRAME_HEADER_BYTES + MAX_PAYLOAD_BYTES;
static constexpr uint8_t  MAX_USERCMD_ARGS        = 64;
static constexpr size_t   MAX_PLAYER_NAME_BYTES   = 64;
static constexpr size_t   MAX_REASON_BYTES        = 128;
static constexpr size_t   MAX_MAP_NAME_BYTES      = 256;

// Network GameMessage::Type allowed range: [MSG_BEGIN_NETWORK_MESSAGES + 1, MSG_BEGIN_DEBUG_NETWORK_MESSAGES).
// Debug network messages (>= 1900) are ALWAYS rejected.
static constexpr uint16_t NET_MSG_TYPE_MIN           = 1001;
static constexpr uint16_t NET_MSG_TYPE_MAX_EXCLUSIVE = 1900;

enum class WireMsgType : uint8_t
{
	Invalid          = 0,
	HandshakeRequest = 1,  // C->S (Lane 0)
	HandshakeAccept  = 2,  // S->C (Lane 0)
	HandshakeReject  = 3,  // S->C (Lane 0)
	MatchStart       = 4,  // S->C (Lane 0)
	DebugObjectList  = 5,  // S->C (Lane 0, temporary Stage 2 debug list)
	// TheSuperHackers @feature QA 2026-12-16 Dota-style match pause (Lane 0, reliable).
	PauseRequest     = 6,  // C->S (Lane 0)
	PauseState       = 7,  // S->C (Lane 0)
	MatchResult      = 8,  // S->C (Lane 0) end of match / elimination
	MatchScores      = 9,  // S->C (Lane 0) per-player score screen totals at match end (older clients ignore it)
	PlayerNames      = 10, // S->C (Lane 0) human nicknames at match start, MatchScores layout with zero values (older clients ignore it)
	ObserverScores   = 11, // S->C (Lane 0) whole-map observers: score totals once a second, MatchScores layout
	ObserverEcon     = 12, // S->C (Lane 0) whole-map observers: values[0..2] = money, rank, skill points
	// TheSuperHackers @feature QA 2026-12-22 Match replay (.rep) for the players; older peers ignore both types.
	ReplayData       = 13, // S->C (Lane 0) one piece of the server-recorded replay
	ReplayRequest    = 14, // C->S (Lane 0) empty payload: player leaves early and wants the replay so far
	UserCmd          = 10, // C->S (Lane 1)
	CommandReject    = 11, // S->C (Lane 1)
	// TheSuperHackers @feature S3-02 Snapshot stream and client acks on Lane 3 (unreliable).
	Snapshot         = 20, // S->C (Lane 3)
	SnapshotAck      = 21, // C->S (Lane 3)
	// TheSuperHackers @feature S3B-01 Simulation event string table (Lane 0) and event batch (Lane 2).
	EventStringTable = 22, // S->C (Lane 0)
	EventBatch       = 23, // S->C (Lane 2)
};

enum class RejectReason : uint8_t
{
	None              = 0,
	VersionMismatch   = 1,
	NoAvailableSlot   = 2,
	InvalidSlot       = 3,
	AlreadyAssigned   = 4,
	MatchStarted      = 5,
	MalformedPacket   = 6,
	InvalidMsgType    = 7,
	Unauthorized      = 8,
	InvalidArgs       = 9,
	OutOfBounds       = 10,
	InvalidTarget     = 11,
	RateLimited       = 12,
	Paused            = 13, // gameplay command sent while the match is paused or resuming
};

enum class ParseError : uint8_t
{
	Ok = 0,
	NullInput,
	Truncated,
	OversizedPayload,
	TrailingBytes,
	InvalidMsgType,
	TooManyArgs,
	InvalidArgType,
	InvalidBoolValue,
	OversizedString,
	InvalidFieldValue,
};

const char* parseErrorToString(ParseError err);
const char* rejectReasonToString(RejectReason code);
bool isValidNetworkMsgType(uint16_t msgType);

// Wire argument types matching GameMessageArgumentDataType (MessageStream.h).
enum class UserCmdArgType : uint8_t
{
	Integer     = 0,  // int32_t
	Real        = 1,  // float
	Boolean     = 2,  // uint8_t (0 or 1)
	ObjectID    = 3,  // uint32_t
	DrawableID  = 4,  // uint32_t
	TeamID      = 5,  // uint32_t
	Location    = 6,  // float x, y, z
	Pixel       = 7,  // int32_t x, y
	PixelRegion = 8,  // int32_t loX, loY, hiX, hiY
	Timestamp   = 9,  // uint32_t
	WideChar    = 10, // uint16_t
};

struct UserCmdArg
{
	UserCmdArgType type = UserCmdArgType::Integer;
	union
	{
		int32_t  integer;
		float    real;
		bool     boolean;
		uint32_t objectID;
		uint32_t drawableID;
		uint32_t teamID;
		struct { float x, y, z; } location;
		struct { int32_t x, y; } pixel;
		struct { int32_t loX, loY, hiX, hiY; } pixelRegion;
		uint32_t timestamp;
		uint16_t wideChar;
	} data{};

	static UserCmdArg makeInt(int32_t v);
	static UserCmdArg makeReal(float v);
	static UserCmdArg makeBool(bool v);
	static UserCmdArg makeObjectID(uint32_t v);
	static UserCmdArg makeDrawableID(uint32_t v);
	static UserCmdArg makeTeamID(uint32_t v);
	static UserCmdArg makeLocation(float x, float y, float z);
	static UserCmdArg makePixel(int32_t x, int32_t y);
	static UserCmdArg makePixelRegion(int32_t loX, int32_t loY, int32_t hiX, int32_t hiY);
	static UserCmdArg makeTimestamp(uint32_t v);
	static UserCmdArg makeWideChar(uint16_t v);
};

struct FrameView
{
	WireMsgType    type = WireMsgType::Invalid;
	// TheSuperHackers @feature S3-03 u32 length to support Snapshot frames up to 512 KB (other types remain u16).
	uint32_t       length = 0;
	const uint8_t* payload = nullptr;
};

struct HandshakeRequest
{
	uint16_t    protocolVersion = PROTOCOL_VERSION;
	int8_t      requestedSlot = -1; // -1 = any available human slot
	std::string playerName;
};

struct HandshakeAccept
{
	uint16_t protocolVersion = PROTOCOL_VERSION;
	uint8_t  assignedSlot = 0;
	uint8_t  playerIndex = 0;
	uint8_t  totalSlots = 0;
};

struct HandshakeReject
{
	uint16_t     serverProtocolVersion = PROTOCOL_VERSION;
	RejectReason reasonCode = RejectReason::None;
	std::string  reason;
};

// TheSuperHackers @feature S5-01 Per-slot setup sent in MatchStart so client builds identical GameInfo.
struct MatchStartSlot
{
	uint8_t slotState = 0;       // SlotState enum
	int16_t playerTemplate = -1; // PlayerTemplateStore index
	int8_t  teamNumber = -1;     // Normalized engine team (-1 = own team)
};

struct MatchStart
{
	uint32_t                    seed = 0;
	uint8_t                     slotCount = 0;
	uint32_t                    dataHash = 0; // FNV-1a 32 of ThingTemplate names (ID order) + mapCRC
	uint32_t                    mapCRC = 0;
	uint32_t                    mapSize = 0;
	std::string                 mapName;
	std::vector<MatchStartSlot> slots;
};

// TheSuperHackers @feature S2-04 Temporary per-player owned object list (replaced by Stage 3 snapshots).
struct DebugObjectEntry
{
	uint32_t    objectID = 0;
	std::string templateName;
	float       x = 0.0f;
	float       y = 0.0f;
	float       z = 0.0f;
};

struct DebugObjectList
{
	uint8_t                       playerIndex = 0;
	std::vector<DebugObjectEntry> objects;
};

struct UserCmd
{
	uint32_t                clientSeq = 0;
	uint32_t                clientFrameHint = 0;
	uint16_t                msgType = 0;
	std::vector<UserCmdArg> args;
};

struct CommandReject
{
	uint32_t     clientSeq = 0;
	uint16_t     msgType = 0;
	RejectReason reasonCode = RejectReason::None;
	std::string  reason;
};

// TheSuperHackers @feature S3-02 Client -> server unreliable snapshot acknowledgement (Lane 3).
struct SnapshotAck
{
	uint32_t frame = 0;
};

// TheSuperHackers @feature QA 2026-12-16 Dota-style match pause (Lane 0).
// The server owns all pause rules; a client only asks. Identity comes from the connection, never the packet.
enum class PauseAction : uint8_t
{
	Unpause = 0,
	Pause   = 1,
};

enum class PausePhase : uint8_t
{
	Running  = 0,
	Paused   = 1,
	Resuming = 2, // unpause countdown; logic still stopped
};

// Why a request of the receiving client was refused (sent in that client's PauseState only).
enum class PauseNotice : uint8_t
{
	None          = 0,
	NoPausesLeft  = 1,
	UnpauseLocked = 2, // only the pauser may unpause until the lock expires
	NotAPlayer    = 3, // spectators cannot pause
	NotStarted    = 4,
	Defeated      = 5, // eliminated players cannot pause (v15)
};

static constexpr uint8_t PAUSE_NOTICE_LAST = static_cast<uint8_t>(PauseNotice::Defeated);
static constexpr uint8_t PAUSE_NO_SLOT        = 0xFF;
static constexpr uint8_t PAUSE_UNLIMITED      = 0xFF;

// Selection / hotkey-squad messages (GameMessage MSG_CREATE_SELECTED_GROUP .. MSG_ADD_TEAM9) stay allowed
// while paused: they change no world state, and dropping them would desync the server-side selection.
static constexpr uint16_t NET_MSG_SELECTION_FIRST = 1001;
static constexpr uint16_t NET_MSG_SELECTION_LAST  = 1035; // static_assert'ed against GameMessage in GameEngine.cpp
inline bool isAllowedWhilePaused(uint16_t msgType)
{
	return msgType >= NET_MSG_SELECTION_FIRST && msgType <= NET_MSG_SELECTION_LAST;
}

struct PauseRequest
{
	PauseAction action = PauseAction::Pause;
};

struct PauseState
{
	PausePhase  phase = PausePhase::Running;
	uint8_t     bySlot = PAUSE_NO_SLOT;  // slot that paused (or unpaused, while Resuming)
	uint32_t    serverFrame = 0;
	uint32_t    pausedMs = 0;            // time since the current pause began
	uint32_t    unpauseLockMs = 0;       // time until anyone (not only the pauser) may unpause
	uint32_t    resumeInMs = 0;          // Resuming: time until logic restarts
	uint32_t    autoResumeMs = 0;        // Paused: time until the server unpauses on its own
	uint8_t     pausesLeft = 0;          // for the receiving client; PAUSE_UNLIMITED for none-limited/spectator
	PauseNotice notice = PauseNotice::None;
	std::string byName;
};

// TheSuperHackers @feature QA 2026-12-17 End of match (Lane 0, reliable). The server decides with the game's own
// VictoryConditions; each client gets its own outcome.
enum class MatchOutcome : uint8_t
{
	None       = 0,
	Victory    = 1, // match over, your alliance won
	Defeat     = 2, // match over, your alliance lost
	Eliminated = 3, // you were defeated, the match goes on (keep watching)
	Ended      = 4, // match over, you were a spectator
};
static constexpr uint8_t MATCH_OUTCOME_LAST = static_cast<uint8_t>(MatchOutcome::Ended);
static constexpr size_t MAX_MATCH_WINNERS_BYTES = 200;

struct MatchResult
{
	MatchOutcome outcome = MatchOutcome::None;
	uint32_t     serverFrame = 0;
	std::string  winners; // display names of the winning side, comma separated (may be empty)
};

// TheSuperHackers @feature QA 2026-12-20 Score screen totals, one entry per player (ScoreKeeper::NetTotals).
static constexpr size_t MATCH_SCORE_FIELDS = 12;
static constexpr size_t MAX_MATCH_SCORE_PLAYERS = 16;
static constexpr size_t MAX_MATCH_SCORE_NAME_BYTES = 48;
struct MatchScoreEntry
{
	uint8_t playerIndex = 0;
	int32_t values[MATCH_SCORE_FIELDS] = {};
	std::string name; // human nickname (empty: keep the client's own name, e.g. AI)
};
struct MatchScores
{
	std::vector<MatchScoreEntry> players;
};
bool encodeMatchScores(const MatchScores& msg, std::vector<uint8_t>& outFrame, WireMsgType type = WireMsgType::MatchScores);
bool parseMatchScores(const uint8_t* payload, size_t len, MatchScores& outMsg, ParseError& outErr);

// TheSuperHackers @feature QA 2026-12-22 Replay transfer. Payload: u32 total size, u32 offset, bytes. Pieces arrive in order.
static constexpr size_t MAX_REPLAY_BYTES       = 32 * 1024 * 1024;
static constexpr size_t MAX_REPLAY_CHUNK_BYTES = MAX_PAYLOAD_BYTES - 8;
struct ReplayChunk
{
	uint32_t             totalBytes = 0;
	uint32_t             offset = 0;
	std::vector<uint8_t> bytes;
};
bool encodeReplayChunk(const ReplayChunk& msg, std::vector<uint8_t>& outFrame);
bool parseReplayChunk(const uint8_t* payload, size_t len, ReplayChunk& outMsg, ParseError& outErr);

// Framing encode/parse (u8 type, u16 length, payload).
bool encodeFrame(WireMsgType type, const std::vector<uint8_t>& payload, std::vector<uint8_t>& outFrame);
bool parseFrame(const uint8_t* data, size_t size, FrameView& outFrame, ParseError& outErr);

// Handshake & control messages.
bool encodeHandshakeRequest(const HandshakeRequest& msg, std::vector<uint8_t>& outFrame);
bool parseHandshakeRequest(const uint8_t* payload, size_t len, HandshakeRequest& outMsg, ParseError& outErr);

bool encodeHandshakeAccept(const HandshakeAccept& msg, std::vector<uint8_t>& outFrame);
bool parseHandshakeAccept(const uint8_t* payload, size_t len, HandshakeAccept& outMsg, ParseError& outErr);

bool encodeHandshakeReject(const HandshakeReject& msg, std::vector<uint8_t>& outFrame);
bool parseHandshakeReject(const uint8_t* payload, size_t len, HandshakeReject& outMsg, ParseError& outErr);

bool encodeMatchStart(const MatchStart& msg, std::vector<uint8_t>& outFrame);
bool parseMatchStart(const uint8_t* payload, size_t len, MatchStart& outMsg, ParseError& outErr);

bool encodeDebugObjectList(const DebugObjectList& msg, std::vector<uint8_t>& outFrame);
bool parseDebugObjectList(const uint8_t* payload, size_t len, DebugObjectList& outMsg, ParseError& outErr);

// Command lane messages.
bool encodeUserCmd(const UserCmd& msg, std::vector<uint8_t>& outFrame);
// Raw encoder for test forging (skips msgType range check on encode; server parser still rejects).
bool encodeUserCmdRaw(const UserCmd& msg, std::vector<uint8_t>& outFrame);
bool parseUserCmd(const uint8_t* payload, size_t len, UserCmd& outMsg, ParseError& outErr);

bool encodeCommandReject(const CommandReject& msg, std::vector<uint8_t>& outFrame);
bool parseCommandReject(const uint8_t* payload, size_t len, CommandReject& outMsg, ParseError& outErr);

// Snapshot lane messages (Lane 3).
bool encodeSnapshotAck(const SnapshotAck& msg, std::vector<uint8_t>& outFrame);
bool parseSnapshotAck(const uint8_t* payload, size_t len, SnapshotAck& outMsg, ParseError& outErr);

// Pause control messages (Lane 0).
bool encodePauseRequest(const PauseRequest& msg, std::vector<uint8_t>& outFrame);
bool parsePauseRequest(const uint8_t* payload, size_t len, PauseRequest& outMsg, ParseError& outErr);
bool encodePauseState(const PauseState& msg, std::vector<uint8_t>& outFrame);
bool parsePauseState(const uint8_t* payload, size_t len, PauseState& outMsg, ParseError& outErr);
bool encodeMatchResult(const MatchResult& msg, std::vector<uint8_t>& outFrame);
bool parseMatchResult(const uint8_t* payload, size_t len, MatchResult& outMsg, ParseError& outErr);

} // namespace Net
