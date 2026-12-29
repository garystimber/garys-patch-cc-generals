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

// TheSuperHackers @feature S3-01 BitWriter/BitReader, field quantizers, and Stage 3 snapshot codec.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Net
{

// -------------------------------------------------------------------------------------------------
// LSB-first bit-packed writer and bounds-checked reader (docs/STAGE3_SNAPSHOTS.md §3).
// -------------------------------------------------------------------------------------------------
class BitWriter
{
public:
	explicit BitWriter(std::vector<uint8_t>& buf);

	void writeBits(uint64_t value, int numBits);
	void writeBit(bool value);
	void writeU16(uint16_t value);
	void writeU32(uint32_t value);
	void writeU64(uint64_t value);
	void writeSigned(int32_t value, int numBits);
	void writeVarUint(uint32_t value);

	size_t bitCount() const { return m_bitPos; }
	size_t byteCount() const { return (m_bitPos + 7u) >> 3u; }

private:
	std::vector<uint8_t>& m_buf;
	size_t                m_bitPos = 0;
};

class BitReader
{
public:
	BitReader(const uint8_t* data, size_t sizeBytes);

	bool readBits(int numBits, uint64_t& out);
	bool readBit(bool& out);
	bool readU16(uint16_t& out);
	bool readU32(uint32_t& out);
	bool readU64(uint64_t& out);
	bool readSigned(int numBits, int32_t& out);
	bool readVarUint(uint32_t& out);

	size_t bitsRead() const { return m_bitPos; }
	size_t remainingBits() const { return m_failed ? 0u : (m_totalBits - m_bitPos); }
	bool   failed() const { return m_failed; }

private:
	const uint8_t* m_data = nullptr;
	size_t         m_totalBits = 0;
	size_t         m_bitPos = 0;
	bool           m_failed = false;
};

// -------------------------------------------------------------------------------------------------
// Field quantizers (docs/STAGE3_SNAPSHOTS.md §4).
// -------------------------------------------------------------------------------------------------
static constexpr int32_t  POS_XY_MIN_Q = -(1 << 17);       // -131072 (-16384.0 world units)
static constexpr int32_t  POS_XY_MAX_Q =  (1 << 17) - 1;   //  131071 (+16383.875 world units)
static constexpr int32_t  POS_Z_MIN_Q  = -(1 << 13);       //   -8192 (-2048.0 world units)
static constexpr int32_t  POS_Z_MAX_Q  =  (1 << 13) - 1;   //    8191 (+2047.75 world units)
static constexpr uint16_t ANGLE_STEPS  = 512u;             // 9 bits: 0..511
static constexpr uint8_t  CONSTRUCTION_MAX = 100u;         // 7 bits: 0..100
static constexpr uint8_t  OWNER_MAX        = 15u;          // 4 bits: 0..15
static constexpr uint8_t  VETERANCY_MAX    = 3u;           // 2 bits: 0..3

int32_t  quantizePosXY(float v, bool* clamped = nullptr);
float    dequantizePosXY(int32_t q);

int32_t  quantizePosZ(float v, bool* clamped = nullptr);
float    dequantizePosZ(int32_t q);

uint16_t quantizeAngle(float radians, bool* clamped = nullptr);
float    dequantizeAngle(uint16_t q);

uint32_t quantizeHealth(float v, bool* clamped = nullptr);
float    dequantizeHealth(uint32_t q);

uint8_t  quantizeConstructionPercent(float v, bool* clamped = nullptr);
uint8_t  quantizeOwner(int32_t playerIndex, bool* clamped = nullptr);
uint8_t  quantizeVeterancy(int32_t level, bool* clamped = nullptr);

// -------------------------------------------------------------------------------------------------
// Quantized snapshot state structures (docs/STAGE3_SNAPSHOTS.md §3, §4, §5, §6).
// -------------------------------------------------------------------------------------------------
enum SnapshotGroupBit : uint32_t
{
	GROUP_POSITION        = 1u << 0,
	GROUP_ORIENTATION     = 1u << 1,
	GROUP_HEALTH          = 1u << 2,
	GROUP_STATUS          = 1u << 3,
	GROUP_MODEL_CONDITION = 1u << 4,
	GROUP_CONSTRUCTION    = 1u << 5,
	GROUP_OWNER           = 1u << 6,
	GROUP_VETERANCY       = 1u << 7,
	GROUP_CONTAINER       = 1u << 8,
	GROUP_MOTION          = 1u << 9,
	GROUP_ART_POSE        = 1u << 10,
	GROUP_UPGRADES        = 1u << 11,
	GROUP_TIMERS          = 1u << 12,
	GROUP_RALLY           = 1u << 13,
	GROUP_SUPPLY          = 1u << 14,
	GROUP_VISION          = 1u << 15,
	GROUP_LOOK            = 1u << 16, // v17
	GROUP_CONTROL         = 1u << 17, // v18
	GROUP_MASK_BASE       = 0x01FFu // Motion defaults to zero on create.
};

// TheSuperHackers @feature S4-02 Added Ghost (op 3) for fogged last-seen structures (docs/STAGE4_FOG.md §2).
enum class SnapshotOp : uint8_t
{
	Update = 0,
	Create = 1,
	Remove = 2,
	Ghost  = 3,
};

struct PowerTimer {
    uint32_t id, readyFrame;
    uint8_t progress; // 255 exclusively means available; paused values stay below it.
    bool operator==(const PowerTimer& o) const { return id==o.id && readyFrame==o.readyFrame && progress==o.progress; }
    // GameLogic adopts the applied server frame immediately after proxy updates.
    // Ready timers must stay strictly < snapshot so Player::doCountSpecialPowersReady() counts them.
    uint32_t deadlineAt(uint32_t snapshot) const {
        if (progress == 255)
            return readyFrame < snapshot ? readyFrame : (snapshot > 0u ? snapshot - 1u : 0u);
        return readyFrame > snapshot ? readyFrame : snapshot;
    }
};
static constexpr unsigned MAX_POWER_TIMERS=256;
// TheSuperHackers @feature QA 2026-12-20 Status bit 63 is not an ObjectStatus: the server sets it for an idle dozer/worker
// (DozerPrimaryIdleState) so the client can fill the idle-worker button.
static constexpr unsigned NET_STATUS_IDLE_WORKER_BIT=63;
// TheSuperHackers @feature QA 2026-12-19 Reserved PowerTimer ids carrying an OCLUpdate countdown (Supply Drop Zone
// "next drop in"): readyFrame holds the next creation frame / the timer start frame. Real special power ids are small.
static constexpr uint32_t OCL_TIMER_NEXT_ID=0xFFFFFFF0u;
static constexpr uint32_t OCL_TIMER_START_ID=0xFFFFFFF1u;

struct RallyPoint {
    bool set=false;
    int32_t x=0,y=0,z=0;
    bool operator==(const RallyPoint& b) const {
        return set==b.set && (!set || (x==b.x && y==b.y && z==b.z));
    }
};

// TheSuperHackers @feature QA 2026-12-28 v17: what game logic does to the picture of an object apart from its model state.
// The client runs no logic, so without this disabled units kept their color, launchers kept the missiles they had fired, upgrades
// did not change the model, and horde circles, EMP balls growing, parachutes swaying and buildings sinking were not shown.
struct NetLook
{
	uint8_t  tint = 0;                  // TintStatus bits (5)
	uint8_t  decal = 0;                 // circle on the ground: TerrainDecalType + 1, 0 = none
	bool     hidden = false;            // hidden by logic (not by a container)
	bool     healing = false;           // healed or repaired in the last 3 seconds, also while fire takes more than that
	uint16_t scale = 0;                 // instance scale * 256, 0 = the scale of the template
	int16_t  move[3] = {0, 0, 0};       // instance matrix: offset * 8
	int8_t   tilt[2] = {0, 0};          // object (missiles, debris) and instance matrix after the heading: lowest row x, y * 127
	uint16_t clip[6] = {0, 0, 0, 0, 0, 0}; // per weapon slot: shots left, clip size (only models that show their missiles)
	std::string parts;                  // parts of the model switched by logic: "+NAME;-NAME;"

	bool operator==(const NetLook& b) const {
		if (tint != b.tint || decal != b.decal || hidden != b.hidden || healing != b.healing || scale != b.scale || tilt[0] != b.tilt[0] || tilt[1] != b.tilt[1]) return false;
		for (int i = 0; i < 3; ++i) if (move[i] != b.move[i]) return false;
		for (int i = 0; i < 6; ++i) if (clip[i] != b.clip[i]) return false;
		return parts == b.parts;
	}
	bool moved() const { return move[0] || move[1] || move[2] || tilt[0] || tilt[1]; }
	void angles(float& pitch, float& roll) const {
		pitch = std::asin(std::max(-1.0f, std::min(1.0f, -tilt[0] / 127.0f)));
		const float c = std::cos(pitch);
		roll = std::asin(c > 0.001f ? std::max(-1.0f, std::min(1.0f, tilt[1] / 127.0f / c)) : 0.0f);
	}
	bool hasClip() const { return clip[1] || clip[3] || clip[5]; }
};
static constexpr size_t MAX_LOOK_PARTS_BYTES = 1024;

// TheSuperHackers @feature QA 2026-12-29 v18: what game logic decides about an object and the command bar, the health bar and the
// mouse cursor ask for. The client runs no logic, so an Overlord kept its first buttons after buying a turret, a bunker
// got no exit buttons, reload clocks, ammunition pips, busy abilities and disabled or unmanned vehicles were not shown.
struct NetWeapon
{
	bool     sent = false;     // only weapons with a button or ammunition pips
	uint8_t  status = 0;       // WeaponStatus (3)
	uint16_t ammo = 0;         // shots left, 0xFFFF = no clip
	uint32_t readyFrame = 0;   // 0 = ready
	uint32_t startFrame = 0;   // when the reload began
	bool operator==(const NetWeapon& b) const {
		return sent == b.sent && status == b.status && ammo == b.ammo && readyFrame == b.readyFrame && startFrame == b.startFrame;
	}
};
struct NetControl
{
	// Weapon bonuses everybody sees as an icon over the unit: WEAPONBONUSCONDITION_ENTHUSIASTIC and _SUBLIMINAL (see ControlState.cpp).
	static constexpr uint32_t ICON_BONUSES = (1u << 8) | (1u << 15);

	// Everyone who sees the object.
	uint16_t disabled = 0;     // DisabledType bits
	uint32_t weaponSet = 0;    // WeaponSetType bits
	uint8_t  locoSet = 0;      // LocomotorSetType
	uint8_t  loco = 0;         // which locomotor of the set (4)
	uint32_t weaponBonus = 0;  // WeaponBonusConditionType bits (range, reload time); others only get those with an icon
	// Only the owner.
	std::string commandSet;    // command set given by logic, empty = the one of the template
	std::string executed;      // one bit per upgrade module that has run, without trailing zero bytes
	uint8_t  armorSet = 0;     // ArmorSetType bits
	uint8_t  script = 0;       // ObjectScriptStatusBit
	uint8_t  curWeapon = 0;    // WeaponSlotType (2)
	uint32_t blocked = 0;      // buttons of the command set the object cannot use because of what it is doing
	uint32_t active = 0;       // buttons that are switched on
	NetWeapon weapons[3];

	bool operator==(const NetControl& b) const {
		return disabled == b.disabled && weaponSet == b.weaponSet && locoSet == b.locoSet && loco == b.loco && weaponBonus == b.weaponBonus && samePrivate(b);
	}
	bool samePrivate(const NetControl& b) const {
		return commandSet == b.commandSet && executed == b.executed && armorSet == b.armorSet && script == b.script && curWeapon == b.curWeapon &&
			blocked == b.blocked && active == b.active && weapons[0] == b.weapons[0] && weapons[1] == b.weapons[1] && weapons[2] == b.weapons[2];
	}
	void clearPrivate() {
		NetControl pub;
		pub.disabled = disabled; pub.weaponSet = weaponSet; pub.locoSet = locoSet; pub.loco = loco; pub.weaponBonus = weaponBonus & ICON_BONUSES;
		*this = pub;
	}
};
static constexpr size_t MAX_CONTROL_NAME_BYTES = 127;
static constexpr size_t MAX_CONTROL_EXECUTED_BYTES = 31;

struct NetObjectState
{
	NetLook look;
	NetControl control;
	RallyPoint rally;
	int32_t supplyBoxes = -1; // -1: not a warehouse. Empty warehouses send zero.
	std::vector<PowerTimer> timers;
	uint32_t objectID = 0;
	uint16_t templateID = 0;

	// Group 0: Position
	int32_t  posX = 0;
	int32_t  posY = 0;
	int32_t  posZ = 0;

	// Group 1: Orientation
	uint16_t orientation = 0;

	// Group 2: Health
	uint32_t health = 0;
	uint32_t maxHealth = 0;

	// Group 3: Status bits (64 bits)
	uint64_t statusBits = 0;

	// Group 4: Model condition bits (128 bits)
	uint64_t modelCondLo = 0;
	uint64_t modelCondHi = 0;

	// Group 5: Construction (0..100)
	uint8_t  constructionPercent = 100;

	// Group 6: Owner player index (0..15)
	uint8_t  ownerPlayerIndex = 0;

	// Group 7: Veterancy (0..3)
	uint8_t  veterancy = 0;

	// Group 8: Container ObjectID (0 = none)
	uint32_t containedBy = 0;
	std::vector<uint16_t> objectUpgrades; // v6 sorted owner-only upgrade bit indices
	uint64_t artPose = 0; // v5: two independent animated joint angles per slot
	uint64_t motion = 0; // v2: quantized velocity, acceleration, turn and motive

	// TheSuperHackers @feature S4-02 True when this record is a frozen fogged-structure ghost (op 3).
	bool     isGhost = false;

	// Group 15 (v13): Dynamic shroud-clearing range (0..8191), spied enemy vision, and overridable special-power steering.
	uint16_t shroudClearingRange = 0;
	bool     visionSpied = false;
	bool     overridableActive = false;
};

constexpr uint32_t MAX_QUEUE_ITEMS = 256;
struct QueueItem
{
	uint32_t producer = 0, key = 0, productionID = 0;
	uint8_t percent = 0, remaining = 0;
	bool upgrade = false;
	bool operator==(const QueueItem& b) const {
		return producer==b.producer && key==b.key && productionID==b.productionID &&
			percent==b.percent && remaining==b.remaining && upgrade==b.upgrade;
	}
};

// TheSuperHackers @fix CTO2 2026-12-13 Mirror remote power and temporary outages.
struct GridPower {
	uint32_t produced=0, consumed=0, outageUntil=0;
	bool operator==(const GridPower& o) const {
		return produced==o.produced && consumed==o.consumed && outageUntil==o.outageUntil;
	}
};
static constexpr size_t MAX_GRIDS=16;
struct NetPlayerState
{
	std::vector<GridPower> grids; // Engine player indices, not connection slots.
	std::vector<QueueItem> queues;
	uint32_t              money = 0;
	uint32_t              powerProduced = 0;
	uint32_t              powerConsumed = 0;
	uint8_t               rankLevel = 0;             // 4 bits: 0..15
	uint32_t              skillPoints = 0;           // General XP (protocol v11)
	bool                  hasRadar = false;          // effective owner state, protocol v3
	uint32_t              sciencePurchasePoints = 0;
	std::vector<uint32_t> sciences;                  // sorted ascending
	// TheSuperHackers @feature S5-06 CTO Completed player upgrade bit indices (sorted ascending, sparse).
	// Drives ControlBar upgrade buttons on the thin client.
	std::vector<uint32_t> upgrades;

	bool operator==(const NetPlayerState& o) const;
	bool operator!=(const NetPlayerState& o) const { return !(*this == o); }
};

// Compute bitmask of changed groups (bits 0..9) between baseline and current quantized object states.
uint32_t diffObjectGroups(const NetObjectState& base, const NetObjectState& cur);

// FNV-1a 32-bit state hash over sorted objects + player state (docs/STAGE3_SNAPSHOTS.md §6).
uint32_t computeSnapshotStateHash(const std::vector<NetObjectState>& sortedObjects, const NetPlayerState& playerState);

// Encode a full (baseline == nullptr) or delta (baseline != nullptr) snapshot into a bit-packed payload.
// currentObjects and baselineObjects MUST be sorted by objectID ascending.
bool encodeSnapshotPayload(
	uint32_t serverFrame,
	uint32_t baselineFrame,
	bool hasHash,
	uint32_t stateHash,
	const std::vector<NetObjectState>& currentObjects,
	const NetPlayerState& currentPlayer,
	const std::vector<NetObjectState>* baselineObjects,
	const NetPlayerState* baselinePlayer,
	std::vector<uint8_t>& outPayload);

struct SnapshotHeader
{
	uint32_t serverFrame = 0;
	uint32_t baselineFrame = 0;
	bool     hasHash = false;
	uint32_t stateHash = 0;
};

// Peek the first 8 bytes (serverFrame + baselineFrame) of a snapshot payload without full decode.
bool peekSnapshotFrames(const uint8_t* payload, size_t len, uint32_t& outServerFrame, uint32_t& outBaselineFrame);

// Decode and apply a snapshot payload onto an existing sorted object table + player state.
// If baselineFrame == 0 (full), ioObjects is replaced; otherwise delta ops are applied in place.
// On any bounds/format error returns false and leaves ioObjects/ioPlayer unmodified.
bool decodeAndApplySnapshotPayload(
	const uint8_t* payload,
	size_t len,
	SnapshotHeader& outHeader,
	std::vector<NetObjectState>& ioObjects,
	NetPlayerState& ioPlayer);

} // namespace Net
