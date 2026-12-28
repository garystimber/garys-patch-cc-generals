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

// TheSuperHackers @feature S3B-01 Simulation event stream codec and per-match string table (docs/STAGE3B_EVENTS.md §3).

#include "GameNetwork/Net/SnapshotCodec.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace Net
{

// 3-bit event kind (docs/STAGE3B_EVENTS.md §3).
enum class NetEventKind : uint8_t
{
	FX    = 0,
	AUDIO = 1,
	EVA   = 2,
	RADAR = 3,
	TEXT  = 4,
	WEAPON_FIRE = 5, // v16: shooter objectId, target position, secondaryId = packWeaponFire()
	COUNT = 6
};

// 2-bit event audience (docs/STAGE3B_EVENTS.md §3, §4).
enum class NetEventAudience : uint8_t
{
	POSITIONAL = 0,
	OWNER      = 1,
	ALLIES     = 2,
	GLOBAL     = 3
};

// v16 WEAPON_FIRE secondaryId: bits 0-1 weapon slot, 2-7 barrel, 8 projectile detonation,
// 9 fire FX suppressed, 10-11 veterancy.
struct WeaponFireInfo
{
	uint32_t slot = 0;
	uint32_t barrel = 0;
	bool detonation = false;
	bool fxSuppressed = false;
	uint32_t veterancy = 0;
	bool active = false; // fired by the unit's selected weapon: only that one shows the FIRING pose (not auras, point defence)
	bool emptiesClip = false; // the clip is empty after it: RELOADING follows, not BETWEEN_FIRING_SHOTS
	bool atSelf = false; // fired at the shooter's own place (bomb trucks, death weapons): shown even when the shooter is already gone
};

inline uint32_t packWeaponFire(const WeaponFireInfo& w)
{
	return (w.slot & 0x3u) | ((w.barrel < 64u ? w.barrel : 63u) << 2) | (w.detonation ? 0x100u : 0u) |
		(w.fxSuppressed ? 0x200u : 0u) | ((w.veterancy & 0x3u) << 10) | (w.active ? 0x1000u : 0u) | (w.emptiesClip ? 0x2000u : 0u) | (w.atSelf ? 0x4000u : 0u);
}

inline WeaponFireInfo unpackWeaponFire(uint32_t bits)
{
	WeaponFireInfo w;
	w.slot = bits & 0x3u;
	w.barrel = (bits >> 2) & 0x3Fu;
	w.detonation = (bits & 0x100u) != 0u;
	w.fxSuppressed = (bits & 0x200u) != 0u;
	w.veterancy = (bits >> 10) & 0x3u;
	w.active = (bits & 0x1000u) != 0u;
	w.emptiesClip = (bits & 0x2000u) != 0u;
	w.atSelf = (bits & 0x4000u) != 0u;
	return w;
}

const char* netEventKindToString(NetEventKind kind);
const char* netEventAudienceToString(NetEventAudience audience);

static constexpr size_t   MAX_EVENT_STRING_BYTES    = 256;
static constexpr uint32_t MAX_EVENT_STRING_TABLE    = 65535;
static constexpr uint32_t MAX_EVENTS_PER_BATCH      = 4096;

struct NetEvent
{
	uint32_t         frame         = 0;
	NetEventKind     kind          = NetEventKind::FX;
	uint32_t         nameId        = 0;
	bool             hasPosition   = false;
	int32_t          posX          = 0; // quantized like snapshot group 0 (18b signed)
	int32_t          posY          = 0; // quantized like snapshot group 0 (18b signed)
	int32_t          posZ          = 0; // quantized like snapshot group 0 (14b signed)
	bool             hasObjectId   = false;
	uint32_t         objectId      = 0;
	bool             hasSecondaryId = false;
	uint32_t         secondaryId   = 0;
	NetEventAudience audience      = NetEventAudience::POSITIONAL;
	uint8_t          player        = 0; // 4 bits when audience is OWNER or ALLIES
};

struct NetStringDef
{
	uint32_t    id = 0;
	std::string name;
};

// Per-match string table mapping event names (FXList / AudioEvent / EVA / Radar / Text) to compact varint IDs (1..N).
class NetStringTable
{
public:
	void clear();

	// Intern a string and return its 1-based ID (0 if empty or truncated/full).
	uint32_t intern(const std::string& name);

	// Define an explicit id -> name entry (client-side decode).
	bool define(uint32_t id, const std::string& name);

	// Look up name by ID (empty string if unknown).
	const std::string& lookup(uint32_t id) const;

	uint32_t size() const { return static_cast<uint32_t>(m_idToName.size()); }

	// Export entries with id > afterId (for initial table send or incremental string defs).
	void exportRange(uint32_t afterId, std::vector<NetStringDef>& outDefs) const;

private:
	std::vector<std::string>                 m_idToName; // 0-indexed storage for 1-based IDs
	std::unordered_map<std::string, uint32_t> m_nameToId;
};

// Lane 0: initial per-match string table payload.
bool encodeStringTablePayload(const std::vector<NetStringDef>& defs, std::vector<uint8_t>& outPayload);
bool decodeStringTablePayload(const uint8_t* payload, size_t len, std::vector<NetStringDef>& outDefs);

// Lane 2: batched events per snapshot tick, with optional incremental string defs prepended.
bool encodeEventBatchPayload(
	const std::vector<NetStringDef>& stringDefs,
	const std::vector<NetEvent>& events,
	std::vector<uint8_t>& outPayload);

bool decodeEventBatchPayload(
	const uint8_t* payload,
	size_t len,
	std::vector<NetStringDef>& outStringDefs,
	std::vector<NetEvent>& outEvents);

} // namespace Net
