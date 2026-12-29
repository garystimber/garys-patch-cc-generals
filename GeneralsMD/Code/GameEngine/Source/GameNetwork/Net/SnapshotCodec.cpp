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

// TheSuperHackers @feature S3-01 BitWriter/BitReader, field quantizers, and Stage 3 snapshot codec.

#include "GameNetwork/Net/SnapshotCodec.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Net
{

namespace
{
static constexpr double kTwoPi = 6.283185307179586476925286766559;
static constexpr uint32_t kFnvOffsetBasis = 2166136261u;
static constexpr uint32_t kFnvPrime       = 16777619u;
static constexpr uint32_t kMaxSnapshotRecords = 16384u;
static constexpr uint32_t kMaxSciences        = 512u;
static constexpr uint32_t kMaxUpgrades        = 512u;  // UPGRADE_MAX_COUNT

inline void fnvHashBytes(uint32_t& h, const uint8_t* data, size_t len)
{
	for (size_t i = 0; i < len; ++i)
	{
		h ^= static_cast<uint32_t>(data[i]);
		h *= kFnvPrime;
	}
}

inline void fnvHashU8(uint32_t& h, uint8_t v)
{
	h ^= static_cast<uint32_t>(v);
	h *= kFnvPrime;
}

inline void fnvHashU16(uint32_t& h, uint16_t v)
{
	const uint8_t b[2] = {
		static_cast<uint8_t>(v & 0xFFu),
		static_cast<uint8_t>((v >> 8) & 0xFFu)
	};
	fnvHashBytes(h, b, 2);
}

inline void fnvHashU32(uint32_t& h, uint32_t v)
{
	const uint8_t b[4] = {
		static_cast<uint8_t>(v & 0xFFu),
		static_cast<uint8_t>((v >> 8) & 0xFFu),
		static_cast<uint8_t>((v >> 16) & 0xFFu),
		static_cast<uint8_t>((v >> 24) & 0xFFu)
	};
	fnvHashBytes(h, b, 4);
}

inline void fnvHashI32(uint32_t& h, int32_t v)
{
	fnvHashU32(h, static_cast<uint32_t>(v));
}

inline void fnvHashU64(uint32_t& h, uint64_t v)
{
	fnvHashU32(h, static_cast<uint32_t>(v & 0xFFFFFFFFull));
	fnvHashU32(h, static_cast<uint32_t>((v >> 32) & 0xFFFFFFFFull));
}

struct PendingRecord
{
	uint32_t              objectID = 0;
	SnapshotOp            op = SnapshotOp::Update;
	uint32_t              groupMask = 0;
	bool                  maxHealthChanged = false;
	bool                  ghostHasFullState = false;
	const NetObjectState* state = nullptr;
};

// v18: rarely used parts are behind one bit each.
bool writeControl(BitWriter& w, const NetControl& c)
{
	if (c.locoSet > 15u || c.loco > 15u || c.curWeapon > 3u || c.commandSet.size() > MAX_CONTROL_NAME_BYTES || c.executed.size() > MAX_CONTROL_EXECUTED_BYTES)
		return false;
	auto optional = [&w](uint32_t v) { w.writeBit(v != 0u); if (v != 0u) w.writeVarUint(v); };
	optional(c.disabled);
	optional(c.weaponSet);
	optional(c.locoSet | (c.loco << 4));
	optional(c.weaponBonus);
	const bool priv = !c.samePrivate(NetControl());
	w.writeBit(priv);
	if (!priv) return true;
	w.writeBits(c.commandSet.size(), 7);
	for (char ch : c.commandSet) w.writeBits(static_cast<uint8_t>(ch), 8);
	w.writeBits(c.executed.size(), 5);
	for (char ch : c.executed) w.writeBits(static_cast<uint8_t>(ch), 8);
	w.writeBits(c.curWeapon, 2);
	optional(c.armorSet);
	optional(c.script);
	optional(c.blocked);
	optional(c.active);
	for (const NetWeapon& g : c.weapons)
	{
		w.writeBit(g.sent);
		if (!g.sent) continue;
		if (g.status > 7u || g.startFrame > g.readyFrame) return false;
		w.writeBits(g.status, 3);
		w.writeBit(g.ammo == 0xFFFFu);
		if (g.ammo != 0xFFFFu) w.writeVarUint(g.ammo);
		optional(g.readyFrame);
		if (g.readyFrame != 0u) w.writeVarUint(g.readyFrame - g.startFrame);
	}
	return true;
}

bool readControl(BitReader& r, NetControl& c)
{
	c = NetControl();
	auto optional = [&r](uint32_t& v, uint32_t max) {
		bool set = false;
		v = 0u;
		return r.readBit(set) && (!set || (r.readVarUint(v) && v != 0u && v <= max));
	};
	auto text = [&r](std::string& s, int lengthBits) {
		uint64_t len = 0, ch = 0;
		if (!r.readBits(lengthBits, len) || r.remainingBits() < len * 8u) return false;
		s.reserve(static_cast<size_t>(len));
		for (uint64_t i = 0; i < len; ++i) { if (!r.readBits(8, ch)) return false; s += static_cast<char>(ch); }
		return true;
	};
	uint32_t disabled = 0, loco = 0, armor = 0, script = 0;
	bool priv = false;
	if (!optional(disabled, 0xFFFFu) || !optional(c.weaponSet, 0xFFFFFFFFu) || !optional(loco, 0xFFu) || !optional(c.weaponBonus, 0xFFFFFFFFu) || !r.readBit(priv)) return false;
	c.disabled = static_cast<uint16_t>(disabled);
	c.locoSet = static_cast<uint8_t>(loco & 15u);
	c.loco = static_cast<uint8_t>(loco >> 4);
	if (!priv) return true;
	uint64_t cur = 0;
	if (!text(c.commandSet, 7) || !text(c.executed, 5) || !r.readBits(2, cur) || !optional(armor, 0xFFu) || !optional(script, 0xFFu) ||
		!optional(c.blocked, 0xFFFFFFFFu) || !optional(c.active, 0xFFFFFFFFu)) return false;
	c.curWeapon = static_cast<uint8_t>(cur);
	c.armorSet = static_cast<uint8_t>(armor);
	c.script = static_cast<uint8_t>(script);
	for (NetWeapon& g : c.weapons)
	{
		if (!r.readBit(g.sent)) return false;
		if (!g.sent) continue;
		uint64_t status = 0;
		bool noClip = false;
		uint32_t ammo = 0xFFFFu, length = 0;
		if (!r.readBits(3, status) || !r.readBit(noClip) || (!noClip && (!r.readVarUint(ammo) || ammo >= 0xFFFFu)) || !optional(g.readyFrame, 0xFFFFFFFFu)) return false;
		if (g.readyFrame != 0u && (!r.readVarUint(length) || length > g.readyFrame)) return false;
		g.status = static_cast<uint8_t>(status);
		g.ammo = static_cast<uint16_t>(ammo);
		g.startFrame = g.readyFrame - length;
	}
	return true;
}

} // namespace

// -------------------------------------------------------------------------------------------------
// BitWriter
// -------------------------------------------------------------------------------------------------
BitWriter::BitWriter(std::vector<uint8_t>& buf)
	: m_buf(buf)
	, m_bitPos(buf.size() * 8u)
{
}

void BitWriter::writeBits(uint64_t value, int numBits)
{
	if (numBits <= 0)
		return;
	if (numBits > 64)
		numBits = 64;

	while (numBits > 0)
	{
		const size_t byteIdx = m_bitPos >> 3u;
		const int bitOff = static_cast<int>(m_bitPos & 7u);
		if (byteIdx >= m_buf.size())
			m_buf.push_back(0u);

		const int avail = 8 - bitOff;
		const int take = (numBits < avail) ? numBits : avail;
		const uint8_t mask = static_cast<uint8_t>((1u << take) - 1u);
		m_buf[byteIdx] |= static_cast<uint8_t>((static_cast<uint8_t>(value) & mask) << bitOff);

		value >>= take;
		m_bitPos += static_cast<size_t>(take);
		numBits -= take;
	}
}

void BitWriter::writeBit(bool value)
{
	writeBits(value ? 1ull : 0ull, 1);
}

void BitWriter::writeU16(uint16_t value)
{
	writeBits(static_cast<uint64_t>(value), 16);
}

void BitWriter::writeU32(uint32_t value)
{
	writeBits(static_cast<uint64_t>(value), 32);
}

void BitWriter::writeU64(uint64_t value)
{
	writeBits(value, 64);
}

void BitWriter::writeSigned(int32_t value, int numBits)
{
	if (numBits <= 0)
		return;
	if (numBits > 32)
		numBits = 32;
	writeBits(static_cast<uint64_t>(static_cast<uint32_t>(value)), numBits);
}

void BitWriter::writeVarUint(uint32_t value)
{
	do
	{
		uint8_t group = static_cast<uint8_t>(value & 0x7Fu);
		value >>= 7u;
		if (value != 0u)
			group |= 0x80u;
		writeBits(static_cast<uint64_t>(group), 8);
	} while (value != 0u);
}

// -------------------------------------------------------------------------------------------------
// BitReader
// -------------------------------------------------------------------------------------------------
BitReader::BitReader(const uint8_t* data, size_t sizeBytes)
	: m_data(data)
	, m_totalBits(0)
	, m_bitPos(0)
	, m_failed(false)
{
	if (!data && sizeBytes > 0)
	{
		m_failed = true;
		return;
	}
	if (sizeBytes > (std::numeric_limits<size_t>::max() / 8u))
	{
		m_failed = true;
		return;
	}
	m_totalBits = sizeBytes * 8u;
}

bool BitReader::readBits(int numBits, uint64_t& out)
{
	out = 0;
	if (m_failed || numBits < 0 || numBits > 64)
	{
		m_failed = true;
		return false;
	}
	if (numBits == 0)
		return true;
	if (static_cast<size_t>(numBits) > (m_totalBits - m_bitPos))
	{
		m_failed = true;
		return false;
	}

	uint64_t result = 0;
	int shift = 0;
	while (numBits > 0)
	{
		const size_t byteIdx = m_bitPos >> 3u;
		const int bitOff = static_cast<int>(m_bitPos & 7u);
		const int avail = 8 - bitOff;
		const int take = (numBits < avail) ? numBits : avail;
		const uint8_t mask = static_cast<uint8_t>((1u << take) - 1u);
		const uint64_t chunk = static_cast<uint64_t>((m_data[byteIdx] >> bitOff) & mask);

		result |= (chunk << shift);
		shift += take;
		m_bitPos += static_cast<size_t>(take);
		numBits -= take;
	}
	out = result;
	return true;
}

bool BitReader::readBit(bool& out)
{
	uint64_t v = 0;
	if (!readBits(1, v))
	{
		out = false;
		return false;
	}
	out = (v != 0);
	return true;
}

bool BitReader::readU16(uint16_t& out)
{
	uint64_t v = 0;
	if (!readBits(16, v))
	{
		out = 0;
		return false;
	}
	out = static_cast<uint16_t>(v);
	return true;
}

bool BitReader::readU32(uint32_t& out)
{
	uint64_t v = 0;
	if (!readBits(32, v))
	{
		out = 0;
		return false;
	}
	out = static_cast<uint32_t>(v);
	return true;
}

bool BitReader::readU64(uint64_t& out)
{
	return readBits(64, out);
}

bool BitReader::readSigned(int numBits, int32_t& out)
{
	out = 0;
	if (numBits <= 0 || numBits > 32)
	{
		m_failed = true;
		return false;
	}
	uint64_t raw = 0;
	if (!readBits(numBits, raw))
		return false;
	if (numBits < 32)
	{
		const uint64_t signBit = 1ull << (numBits - 1);
		if ((raw & signBit) != 0)
			raw |= (~0ull << numBits);
	}
	out = static_cast<int32_t>(static_cast<uint32_t>(raw));
	return true;
}

bool BitReader::readVarUint(uint32_t& out)
{
	out = 0;
	uint32_t result = 0;
	for (int groupIdx = 0; groupIdx < 5; ++groupIdx)
	{
		uint64_t byteVal = 0;
		if (!readBits(8, byteVal))
			return false;

		const uint8_t b = static_cast<uint8_t>(byteVal);
		const int shift = groupIdx * 7;
		if (groupIdx == 4)
		{
			// 5th group can carry only 4 bits (bits 28..31) and must not have continuation bit set.
			if ((b & 0xF0u) != 0u)
			{
				m_failed = true;
				return false;
			}
		}
		result |= static_cast<uint32_t>(b & 0x7Fu) << shift;
		if ((b & 0x80u) == 0u)
		{
			out = result;
			return true;
		}
	}
	m_failed = true;
	return false;
}

// -------------------------------------------------------------------------------------------------
// Quantizers (docs/STAGE3_SNAPSHOTS.md §4)
// -------------------------------------------------------------------------------------------------
int32_t quantizePosXY(float v, bool* clamped)
{
	if (!std::isfinite(v))
	{
		if (clamped) *clamped = true;
		return 0;
	}
	const double scaled = std::floor(static_cast<double>(v) * 8.0 + 0.5);
	if (scaled < static_cast<double>(POS_XY_MIN_Q))
	{
		if (clamped) *clamped = true;
		return POS_XY_MIN_Q;
	}
	if (scaled > static_cast<double>(POS_XY_MAX_Q))
	{
		if (clamped) *clamped = true;
		return POS_XY_MAX_Q;
	}
	return static_cast<int32_t>(scaled);
}

float dequantizePosXY(int32_t q)
{
	return static_cast<float>(q) * 0.125f;
}

int32_t quantizePosZ(float v, bool* clamped)
{
	if (!std::isfinite(v))
	{
		if (clamped) *clamped = true;
		return 0;
	}
	const double scaled = std::floor(static_cast<double>(v) * 4.0 + 0.5);
	if (scaled < static_cast<double>(POS_Z_MIN_Q))
	{
		if (clamped) *clamped = true;
		return POS_Z_MIN_Q;
	}
	if (scaled > static_cast<double>(POS_Z_MAX_Q))
	{
		if (clamped) *clamped = true;
		return POS_Z_MAX_Q;
	}
	return static_cast<int32_t>(scaled);
}

float dequantizePosZ(int32_t q)
{
	return static_cast<float>(q) * 0.25f;
}

uint16_t quantizeAngle(float radians, bool* clamped)
{
	if (!std::isfinite(radians))
	{
		if (clamped) *clamped = true;
		return 0u;
	}
	// Wrap into [0, 2*pi) first so huge angles never overflow int64.
	double norm = std::fmod(static_cast<double>(radians), kTwoPi);
	if (norm < 0.0)
		norm += kTwoPi;
	int64_t q = static_cast<int64_t>(std::floor((norm / kTwoPi) * 512.0 + 0.5));
	q %= 512;
	if (q < 0)
		q += 512;
	return static_cast<uint16_t>(q);
}

float dequantizeAngle(uint16_t q)
{
	return static_cast<float>((static_cast<double>(q & 511u) / 512.0) * kTwoPi);
}

uint32_t quantizeHealth(float v, bool* clamped)
{
	if (!std::isfinite(v))
	{
		if (clamped) *clamped = true;
		return 0u;
	}
	const double r = std::floor(static_cast<double>(v) + 0.5);
	if (r < 0.0)
	{
		if (clamped) *clamped = true;
		return 0u;
	}
	if (r > static_cast<double>(std::numeric_limits<uint32_t>::max()))
	{
		if (clamped) *clamped = true;
		return std::numeric_limits<uint32_t>::max();
	}
	return static_cast<uint32_t>(r);
}

float dequantizeHealth(uint32_t q)
{
	return static_cast<float>(q);
}

uint8_t quantizeConstructionPercent(float v, bool* clamped)
{
	if (!std::isfinite(v))
	{
		if (clamped) *clamped = true;
		return 0u;
	}
	const double r = std::floor(static_cast<double>(v) + 0.5);
	if (r < 0.0)
	{
		if (clamped) *clamped = true;
		return 0u;
	}
	if (r > static_cast<double>(CONSTRUCTION_MAX))
	{
		if (clamped) *clamped = true;
		return CONSTRUCTION_MAX;
	}
	return static_cast<uint8_t>(r);
}

uint8_t quantizeOwner(int32_t playerIndex, bool* clamped)
{
	if (playerIndex < 0)
	{
		if (clamped) *clamped = true;
		return 0u;
	}
	if (playerIndex > static_cast<int32_t>(OWNER_MAX))
	{
		if (clamped) *clamped = true;
		return OWNER_MAX;
	}
	return static_cast<uint8_t>(playerIndex);
}

uint8_t quantizeVeterancy(int32_t level, bool* clamped)
{
	if (level < 0)
	{
		if (clamped) *clamped = true;
		return 0u;
	}
	if (level > static_cast<int32_t>(VETERANCY_MAX))
	{
		if (clamped) *clamped = true;
		return VETERANCY_MAX;
	}
	return static_cast<uint8_t>(level);
}

// -------------------------------------------------------------------------------------------------
// Snapshot state comparison, hashing, and bit-packed codec
// -------------------------------------------------------------------------------------------------
bool NetPlayerState::operator==(const NetPlayerState& o) const
{
	return money == o.money &&
		powerProduced == o.powerProduced &&
		powerConsumed == o.powerConsumed && grids == o.grids &&
		rankLevel == o.rankLevel &&
		skillPoints == o.skillPoints &&
		hasRadar == o.hasRadar &&
		queues == o.queues &&
		sciencePurchasePoints == o.sciencePurchasePoints &&
		upgrades == o.upgrades &&
		sciences == o.sciences;
}

uint32_t diffObjectGroups(const NetObjectState& base, const NetObjectState& cur)
{
	uint32_t mask = 0;
	if (!(base.look == cur.look)) mask |= GROUP_LOOK;
	if (!(base.control == cur.control)) mask |= GROUP_CONTROL;
	if (base.posX != cur.posX || base.posY != cur.posY || base.posZ != cur.posZ)
		mask |= GROUP_POSITION;
	if (base.orientation != cur.orientation)
		mask |= GROUP_ORIENTATION;
	if (base.health != cur.health || base.maxHealth != cur.maxHealth)
		mask |= GROUP_HEALTH;
	if (base.statusBits != cur.statusBits)
		mask |= GROUP_STATUS;
	if (base.modelCondLo != cur.modelCondLo || base.modelCondHi != cur.modelCondHi)
		mask |= GROUP_MODEL_CONDITION;
	if (base.constructionPercent != cur.constructionPercent)
		mask |= GROUP_CONSTRUCTION;
	if (base.ownerPlayerIndex != cur.ownerPlayerIndex)
		mask |= GROUP_OWNER;
	if (base.veterancy != cur.veterancy)
		mask |= GROUP_VETERANCY;
	if (base.containedBy != cur.containedBy)
		mask |= GROUP_CONTAINER;
	if (base.supplyBoxes != cur.supplyBoxes)
		mask |= GROUP_SUPPLY;
	if (!(base.rally == cur.rally)) mask |= GROUP_RALLY;
	if (base.timers != cur.timers) mask |= GROUP_TIMERS;
	if (base.objectUpgrades != cur.objectUpgrades) mask |= GROUP_UPGRADES;
	if (base.artPose != cur.artPose) mask |= GROUP_ART_POSE;
	if (base.motion != cur.motion)
		mask |= GROUP_MOTION;
	if (base.shroudClearingRange != cur.shroudClearingRange ||
		base.visionSpied != cur.visionSpied ||
		base.overridableActive != cur.overridableActive)
		mask |= GROUP_VISION;
	return mask;
}

uint32_t computeSnapshotStateHash(const std::vector<NetObjectState>& sortedObjects, const NetPlayerState& playerState)
{
	uint32_t h = kFnvOffsetBasis;
	fnvHashU32(h, static_cast<uint32_t>(sortedObjects.size()));
	for (const NetObjectState& obj : sortedObjects)
	{
		fnvHashU32(h, obj.objectID);
		fnvHashU16(h, obj.templateID);
		fnvHashI32(h, obj.posX);
		fnvHashI32(h, obj.posY);
		fnvHashI32(h, obj.posZ);
		fnvHashU16(h, obj.orientation);
		fnvHashU32(h, obj.health);
		fnvHashU32(h, obj.maxHealth);
		fnvHashU64(h, obj.statusBits);
		fnvHashU64(h, obj.modelCondLo);
		fnvHashU64(h, obj.modelCondHi);
		fnvHashU8(h, obj.constructionPercent);
		fnvHashU8(h, obj.ownerPlayerIndex);
		fnvHashU8(h, obj.veterancy);
		fnvHashU32(h, obj.containedBy);
		fnvHashI32(h, obj.supplyBoxes);
		fnvHashU64(h, obj.motion);
		fnvHashU64(h, obj.artPose);
		fnvHashU32(h, static_cast<uint32_t>(obj.look.tint | (obj.look.decal << 8) | (obj.look.healing ? 1u << 14 : 0u) | (obj.look.hidden ? 1u << 15 : 0u) | (static_cast<uint32_t>(obj.look.scale) << 16)));
		for (int i = 0; i < 3; ++i) fnvHashI32(h, obj.look.move[i]);
		for (int i = 0; i < 2; ++i) fnvHashI32(h, obj.look.tilt[i]);
		for (int i = 0; i < 6; ++i) fnvHashU16(h, obj.look.clip[i]);
		fnvHashU32(h, static_cast<uint32_t>(obj.look.parts.size()));
		for (char ch : obj.look.parts) fnvHashU8(h, static_cast<uint8_t>(ch));
		const NetControl& c = obj.control;
		fnvHashU32(h, c.disabled | (static_cast<uint32_t>(c.locoSet) << 16) | (static_cast<uint32_t>(c.loco) << 24));
		fnvHashU32(h, c.weaponSet);
		fnvHashU32(h, static_cast<uint32_t>(c.commandSet.size() | (c.executed.size() << 8)));
		for (char ch : c.commandSet) fnvHashU8(h, static_cast<uint8_t>(ch));
		for (char ch : c.executed) fnvHashU8(h, static_cast<uint8_t>(ch));
		fnvHashU32(h, c.armorSet | (static_cast<uint32_t>(c.script) << 8) | (static_cast<uint32_t>(c.curWeapon) << 16));
		fnvHashU32(h, c.blocked); fnvHashU32(h, c.active); fnvHashU32(h, c.weaponBonus);
		for (const NetWeapon& g : c.weapons) {
			fnvHashU32(h, (g.sent ? 1u : 0u) | (static_cast<uint32_t>(g.status) << 1) | (static_cast<uint32_t>(g.ammo) << 8));
			fnvHashU32(h, g.readyFrame); fnvHashU32(h, g.startFrame);
		}
		fnvHashU32(h,obj.rally.set ? 1u : 0u);
		if (obj.rally.set) {
			fnvHashI32(h,obj.rally.x); fnvHashI32(h,obj.rally.y); fnvHashI32(h,obj.rally.z);
		}
		fnvHashU32(h, static_cast<uint32_t>(obj.timers.size()));
		for (auto t : obj.timers) {
			fnvHashU32(h,t.id); fnvHashU32(h,t.readyFrame); fnvHashU32(h,t.progress);
		}
		fnvHashU32(h, static_cast<uint32_t>(obj.objectUpgrades.size()));
		for (auto idx : obj.objectUpgrades) fnvHashU32(h,idx);
		// TheSuperHackers @feature S4-02 Include ghost flag in stateHash so server and client agree on live vs ghost.
		fnvHashU8(h, obj.isGhost ? 1u : 0u);
		fnvHashU16(h, obj.shroudClearingRange);
		fnvHashU8(h, static_cast<uint8_t>((obj.visionSpied ? 1u : 0u) | (obj.overridableActive ? 2u : 0u)));
	}

	fnvHashU32(h, playerState.money);
	fnvHashU32(h, playerState.powerProduced);
	fnvHashU32(h, playerState.powerConsumed);
	// TheSuperHackers @fix CTO2 2026-12-13 Mirror remote power and temporary outages.
	fnvHashU32(h,static_cast<uint32_t>(playerState.grids.size()));
	for (const auto& g : playerState.grids) {
		fnvHashU32(h,g.produced); fnvHashU32(h,g.consumed); fnvHashU32(h,g.outageUntil);
	}
	fnvHashU8(h, playerState.rankLevel);
	fnvHashU32(h, playerState.skillPoints);
	fnvHashU8(h, playerState.hasRadar ? 1 : 0);
	fnvHashU32(h, static_cast<uint32_t>(playerState.queues.size()));
	for (const auto& q : playerState.queues)
	{
		fnvHashU32(h,q.producer); fnvHashU32(h,q.key); fnvHashU32(h,q.productionID);
		fnvHashU8(h,q.percent); fnvHashU8(h,q.remaining); fnvHashU8(h,q.upgrade ? 1 : 0);
	}
	fnvHashU32(h, playerState.sciencePurchasePoints);
	fnvHashU32(h, static_cast<uint32_t>(playerState.sciences.size()));
	for (uint32_t sci : playerState.sciences)
		fnvHashU32(h, sci);
	fnvHashU32(h, static_cast<uint32_t>(playerState.upgrades.size()));
	for (uint32_t up : playerState.upgrades)
		fnvHashU32(h, up);

	return h;
}

bool encodeSnapshotPayload(
	uint32_t serverFrame,
	uint32_t baselineFrame,
	bool hasHash,
	uint32_t stateHash,
	const std::vector<NetObjectState>& currentObjects,
	const NetPlayerState& currentPlayer,
	const std::vector<NetObjectState>* baselineObjects,
	const NetPlayerState* baselinePlayer,
	std::vector<uint8_t>& outPayload)
{
	const bool isFull = (baselineFrame == 0u || baselineObjects == nullptr);
	const uint32_t wireBaselineFrame = isFull ? 0u : baselineFrame;

	// Build sorted record list.
	std::vector<PendingRecord> records;
	// TheSuperHackers @feature S4-02 Encode live Create/Update/Remove and Ghost (op 3) transitions.
	auto emitCreateOrFullGhost = [&records](const NetObjectState& cur)
	{
		PendingRecord rec;
		rec.objectID = cur.objectID;
		rec.op = cur.isGhost ? SnapshotOp::Ghost : SnapshotOp::Create;
		rec.ghostHasFullState = cur.isGhost;
		rec.groupMask = GROUP_MASK_BASE | (cur.motion ? GROUP_MOTION : 0) | (cur.artPose ? GROUP_ART_POSE : 0) |
			(cur.objectUpgrades.empty() ? 0 : GROUP_UPGRADES) | (cur.timers.empty() ? 0 : GROUP_TIMERS) |
			(cur.rally.set ? GROUP_RALLY : 0) | (cur.supplyBoxes != -1 ? GROUP_SUPPLY : 0) |
			((cur.shroudClearingRange != 0u || cur.visionSpied || cur.overridableActive) ? GROUP_VISION : 0) |
			(cur.look == NetLook() ? 0 : GROUP_LOOK) | (cur.control == NetControl() ? 0 : GROUP_CONTROL);
		rec.maxHealthChanged = true;
		rec.state = &cur;
		records.push_back(rec);
	};

	if (isFull)
	{
		records.reserve(currentObjects.size());
		for (const NetObjectState& cur : currentObjects)
		{
			emitCreateOrFullGhost(cur);
		}
	}
	else
	{
		// O(N + M) merge-walk over sorted baseline and current vectors.
		const std::vector<NetObjectState>& baseVec = *baselineObjects;
		size_t bi = 0;
		size_t ci = 0;
		while (bi < baseVec.size() && ci < currentObjects.size())
		{
			const NetObjectState& b = baseVec[bi];
			const NetObjectState& c = currentObjects[ci];
			if (c.objectID < b.objectID)
			{
				emitCreateOrFullGhost(c);
				++ci;
			}
			else if (b.objectID < c.objectID)
			{
				PendingRecord rec;
				rec.objectID = b.objectID;
				rec.op = SnapshotOp::Remove;
				records.push_back(rec);
				++bi;
			}
			else
			{
				if (c.isGhost)
				{
					const bool sameState = (b.templateID == c.templateID) && (diffObjectGroups(b, c) == 0u);
					if (!b.isGhost)
					{
						if (sameState)
						{
							// Freeze existing baseline state into a ghost (op 3, 1-bit flag = 0).
							PendingRecord rec;
							rec.objectID = c.objectID;
							rec.op = SnapshotOp::Ghost;
							rec.ghostHasFullState = false;
							records.push_back(rec);
						}
						else
						{
							// Baseline predates last-seen state (e.g. packet loss): send full frozen ghost state.
							emitCreateOrFullGhost(c);
						}
					}
					else if (!sameState)
					{
						emitCreateOrFullGhost(c);
					}
					// Else: already a ghost with identical frozen state -> omit record.
				}
				else if (b.templateID != c.templateID)
				{
					// Template changed on same ID (rare): re-create with all groups.
					emitCreateOrFullGhost(c);
				}
				else
				{
					const uint32_t mask = diffObjectGroups(b, c);
					// If transitioning from ghost -> live, emit Update even if groupMask == 0 so client unfreezes it.
					if (mask != 0u || b.isGhost)
					{
						PendingRecord rec;
						rec.objectID = c.objectID;
						rec.op = SnapshotOp::Update;
						rec.groupMask = mask;
						rec.maxHealthChanged = (b.maxHealth != c.maxHealth);
						rec.state = &c;
						records.push_back(rec);
					}
				}
				++bi;
				++ci;
			}
		}
		while (ci < currentObjects.size())
		{
			emitCreateOrFullGhost(currentObjects[ci++]);
		}
		while (bi < baseVec.size())
		{
			const NetObjectState& b = baseVec[bi++];
			PendingRecord rec;
			rec.objectID = b.objectID;
			rec.op = SnapshotOp::Remove;
			records.push_back(rec);
		}
	}

	const bool playerStateChanged = isFull || (baselinePlayer == nullptr) || (*baselinePlayer != currentPlayer);
	const bool sciencesChanged = isFull || (baselinePlayer == nullptr) || (baselinePlayer->sciences != currentPlayer.sciences);
	const bool upgradesChanged = isFull || (baselinePlayer == nullptr) || (baselinePlayer->upgrades != currentPlayer.upgrades);

	outPayload.clear();
	outPayload.reserve(64u + records.size() * (isFull ? 44u : 16u));

	BitWriter w(outPayload);

	// Header (docs/STAGE3_SNAPSHOTS.md §3)
	w.writeU32(serverFrame);
	w.writeU32(wireBaselineFrame);
	w.writeBit(hasHash);
	if (hasHash)
		w.writeU32(stateHash);

	w.writeBit(playerStateChanged);
	if (playerStateChanged)
	{
		w.writeVarUint(currentPlayer.money);
		w.writeVarUint(currentPlayer.powerProduced);
		w.writeVarUint(currentPlayer.powerConsumed);
		const bool changedGrid=isFull || !baselinePlayer || currentPlayer.grids!=baselinePlayer->grids;
		w.writeBit(changedGrid);
		if (changedGrid) {
			if (currentPlayer.grids.size()>MAX_GRIDS) return false;
			w.writeVarUint(static_cast<uint32_t>(currentPlayer.grids.size()));
			for (const auto& g : currentPlayer.grids) {
				if (g.produced>0x7fffffffu || g.consumed>0x7fffffffu) return false;
				w.writeVarUint(g.produced); w.writeVarUint(g.consumed); w.writeVarUint(g.outageUntil);
			}
		}
		w.writeBits(static_cast<uint64_t>(currentPlayer.rankLevel & 0x0Fu), 4);
		w.writeVarUint(currentPlayer.skillPoints);
		w.writeBit(currentPlayer.hasRadar);
		const bool queueChanged = isFull || !baselinePlayer || currentPlayer.queues != baselinePlayer->queues;
		w.writeBit(queueChanged);
		if (queueChanged)
		{
			if (currentPlayer.queues.size() > MAX_QUEUE_ITEMS) return false;
			w.writeVarUint(static_cast<uint32_t>(currentPlayer.queues.size()));
			for (const auto& q : currentPlayer.queues)
			{
				if (!q.producer || q.percent > 100) return false;
				w.writeVarUint(q.producer); w.writeVarUint(q.key); w.writeVarUint(q.productionID);
				w.writeBits(q.percent,7); w.writeBits(q.remaining,8); w.writeBit(q.upgrade);
			}
		}
		w.writeVarUint(currentPlayer.sciencePurchasePoints);
		w.writeBit(sciencesChanged);
		if (sciencesChanged)
		{
			w.writeVarUint(static_cast<uint32_t>(currentPlayer.sciences.size()));
			for (uint32_t sci : currentPlayer.sciences)
				w.writeVarUint(sci);
		}
		w.writeBit(upgradesChanged);
		if (upgradesChanged)
		{
			w.writeVarUint(static_cast<uint32_t>(currentPlayer.upgrades.size()));
			for (uint32_t up : currentPlayer.upgrades)
				w.writeVarUint(up);
		}
	}

	w.writeVarUint(static_cast<uint32_t>(records.size()));

	uint32_t prevID = 0;
	for (size_t i = 0; i < records.size(); ++i)
	{
		const PendingRecord& rec = records[i];
		const uint32_t idDelta = (i == 0) ? rec.objectID : (rec.objectID - prevID);
		prevID = rec.objectID;

		w.writeVarUint(idDelta);
		w.writeBits(static_cast<uint64_t>(rec.op), 2);

		if (rec.op == SnapshotOp::Remove)
			continue;

		if (rec.op == SnapshotOp::Ghost)
		{
			w.writeBit(rec.ghostHasFullState);
			if (!rec.ghostHasFullState)
				continue;
		}

		const NetObjectState& s = *rec.state;
		if (rec.op == SnapshotOp::Create || (rec.op == SnapshotOp::Ghost && rec.ghostHasFullState))
			w.writeU16(s.templateID);

		w.writeBits(static_cast<uint64_t>(rec.groupMask), 18);

		if (rec.groupMask & GROUP_POSITION)
		{
			w.writeSigned(s.posX, 18);
			w.writeSigned(s.posY, 18);
			w.writeSigned(s.posZ, 14);
		}
		if (rec.groupMask & GROUP_ORIENTATION)
		{
			w.writeBits(static_cast<uint64_t>(s.orientation & 0x1FFu), 9);
		}
		if (rec.groupMask & GROUP_HEALTH)
		{
			w.writeVarUint(s.health);
			const bool writeMax = (rec.op == SnapshotOp::Create) || (rec.op == SnapshotOp::Ghost && rec.ghostHasFullState) || rec.maxHealthChanged;
			w.writeBit(writeMax);
			if (writeMax)
				w.writeVarUint(s.maxHealth);
		}
		if (rec.groupMask & GROUP_STATUS)
		{
			w.writeU64(s.statusBits);
		}
		if (rec.groupMask & GROUP_MODEL_CONDITION)
		{
			w.writeU64(s.modelCondLo);
			w.writeU64(s.modelCondHi);
		}
		if (rec.groupMask & GROUP_CONSTRUCTION)
		{
			w.writeBits(static_cast<uint64_t>(s.constructionPercent & 0x7Fu), 7);
		}
		if (rec.groupMask & GROUP_OWNER)
		{
			w.writeBits(static_cast<uint64_t>(s.ownerPlayerIndex & 0x0Fu), 4);
		}
		if (rec.groupMask & GROUP_VETERANCY)
		{
			w.writeBits(static_cast<uint64_t>(s.veterancy & 0x03u), 2);
		}
		if (rec.groupMask & GROUP_CONTAINER)
		{
			w.writeVarUint(s.containedBy);
		}
		if (rec.groupMask & GROUP_MOTION) w.writeU64(s.motion);
		if (rec.groupMask & GROUP_ART_POSE) w.writeU64(s.artPose);
		if (rec.groupMask & GROUP_SUPPLY) {
			if (s.supplyBoxes < -1 || s.supplyBoxes > 0x00ffffff) return false;
			w.writeVarUint(static_cast<uint32_t>(s.supplyBoxes + 1));
		}
		if (rec.groupMask & GROUP_RALLY) {
			w.writeBit(s.rally.set);
			if (s.rally.set) {
				w.writeSigned(s.rally.x,18); w.writeSigned(s.rally.y,18); w.writeSigned(s.rally.z,14);
			}
		}
		if (rec.groupMask & GROUP_TIMERS) {
			if (s.timers.size()>MAX_POWER_TIMERS) return false;
			w.writeVarUint(static_cast<uint32_t>(s.timers.size()));
			for (size_t n=0;n<s.timers.size();++n) {
				const auto& t=s.timers[n];
				if (n && t.id<=s.timers[n-1].id) return false;
				w.writeVarUint(t.id); w.writeVarUint(t.readyFrame); w.writeBits(t.progress,8);
			}
		}
		if (rec.groupMask & GROUP_UPGRADES) {
			if (s.objectUpgrades.size()>kMaxUpgrades) return false;
			w.writeVarUint(static_cast<uint32_t>(s.objectUpgrades.size()));
			int prev=-1;
			for (auto idx : s.objectUpgrades) {
				if (idx>=kMaxUpgrades || idx<=prev) return false;
				w.writeBits(idx,9);
				prev=idx;
			}
		}
		if (rec.groupMask & GROUP_VISION) {
			const uint16_t range = s.shroudClearingRange > 8191u ? 8191u : s.shroudClearingRange;
			w.writeBits(static_cast<uint64_t>(range), 13);
			w.writeBit(s.visionSpied);
			w.writeBit(s.overridableActive);
		}
		if ((rec.groupMask & GROUP_CONTROL) && !writeControl(w, s.control)) return false;
		if (rec.groupMask & GROUP_LOOK) {
			const NetLook& k = s.look;
			if (k.tint > 31u || k.decal > 15u || k.parts.size() > MAX_LOOK_PARTS_BYTES) return false;
			w.writeBits(k.tint, 5);
			w.writeBits(k.decal, 4);
			w.writeBit(k.hidden);
			w.writeBit(k.healing);
			w.writeBit(k.scale != 0u);
			if (k.scale != 0u) w.writeBits(k.scale, 16);
			w.writeBit(k.moved());
			if (k.moved()) {
				for (int i = 0; i < 3; ++i) w.writeSigned(k.move[i], 16);
				for (int i = 0; i < 2; ++i) w.writeSigned(k.tilt[i], 8);
			}
			w.writeBit(k.hasClip());
			if (k.hasClip()) for (int i = 0; i < 6; ++i) w.writeVarUint(k.clip[i]);
			w.writeVarUint(static_cast<uint32_t>(k.parts.size()));
			for (char ch : k.parts) w.writeBits(static_cast<uint8_t>(ch), 8);
		}
	}

	return true;
}

bool peekSnapshotFrames(const uint8_t* payload, size_t len, uint32_t& outServerFrame, uint32_t& outBaselineFrame)
{
	outServerFrame = 0;
	outBaselineFrame = 0;
	BitReader r(payload, len);
	return r.readU32(outServerFrame) && r.readU32(outBaselineFrame);
}

bool decodeAndApplySnapshotPayload(
	const uint8_t* payload,
	size_t len,
	SnapshotHeader& outHeader,
	std::vector<NetObjectState>& ioObjects,
	NetPlayerState& ioPlayer)
{
	outHeader = SnapshotHeader{};
	BitReader r(payload, len);

	if (!r.readU32(outHeader.serverFrame) ||
		!r.readU32(outHeader.baselineFrame) ||
		!r.readBit(outHeader.hasHash))
		return false;

	if (outHeader.hasHash)
	{
		if (!r.readU32(outHeader.stateHash))
			return false;
	}

	bool playerStateChanged = false;
	if (!r.readBit(playerStateChanged))
		return false;

	NetPlayerState nextPlayer = ioPlayer;
	if (playerStateChanged)
	{
		uint64_t rankBits = 0;
		bool sciencesChanged = false;
		if (!r.readVarUint(nextPlayer.money) ||
			!r.readVarUint(nextPlayer.powerProduced) ||
			!r.readVarUint(nextPlayer.powerConsumed)) return false;
		bool changedGrid=false;
		if (!r.readBit(changedGrid)) return false;
		if (changedGrid) {
			uint32_t count=0;
			if (!r.readVarUint(count) || count>MAX_GRIDS) return false;
			nextPlayer.grids.resize(count);
			for (auto& g : nextPlayer.grids) {
				if (!r.readVarUint(g.produced) || !r.readVarUint(g.consumed) || !r.readVarUint(g.outageUntil) ||
					g.produced>0x7fffffffu || g.consumed>0x7fffffffu) return false;
			}
		}
		if (!r.readBits(4, rankBits) ||
			!r.readVarUint(nextPlayer.skillPoints) ||
			!r.readBit(nextPlayer.hasRadar)) return false;
		bool queueChanged = false;
		if (!r.readBit(queueChanged)) return false;
		if (queueChanged)
		{
			uint32_t count = 0;
			if (!r.readVarUint(count) || count > MAX_QUEUE_ITEMS) return false;
			nextPlayer.queues.resize(count);
			for (auto& q : nextPlayer.queues)
			{
				uint64_t percent=0, remaining=0;
				if (!r.readVarUint(q.producer) || !q.producer || !r.readVarUint(q.key) || !r.readVarUint(q.productionID) ||
					!r.readBits(7,percent) || percent>100 || !r.readBits(8,remaining) || !r.readBit(q.upgrade)) return false;
				q.percent=static_cast<uint8_t>(percent); q.remaining=static_cast<uint8_t>(remaining);
			}
		}
		if (!r.readVarUint(nextPlayer.sciencePurchasePoints) ||
			!r.readBit(sciencesChanged))
			return false;

		nextPlayer.rankLevel = static_cast<uint8_t>(rankBits);
		if (sciencesChanged)
		{
			uint32_t sciCount = 0;
			if (!r.readVarUint(sciCount) || sciCount > kMaxSciences)
				return false;
			nextPlayer.sciences.clear();
			nextPlayer.sciences.reserve(sciCount);
			for (uint32_t i = 0; i < sciCount; ++i)
			{
				uint32_t sid = 0;
				if (!r.readVarUint(sid))
					return false;
				nextPlayer.sciences.push_back(sid);
			}
		}

		bool upgradesChanged = false;
		if (!r.readBit(upgradesChanged))
			return false;
		if (upgradesChanged)
		{
			uint32_t upCount = 0;
			if (!r.readVarUint(upCount) || upCount > kMaxUpgrades)
				return false;
			nextPlayer.upgrades.clear();
			nextPlayer.upgrades.reserve(upCount);
			for (uint32_t i = 0; i < upCount; ++i)
			{
				uint32_t uid = 0;
				if (!r.readVarUint(uid) || uid >= kMaxUpgrades)
					return false;
				nextPlayer.upgrades.push_back(uid);
			}
		}
	}

	uint32_t recordCount = 0;
	if (!r.readVarUint(recordCount) || recordCount > kMaxSnapshotRecords)
		return false;

	// Work on a copy so any mid-stream parse error leaves caller state intact.
	std::vector<NetObjectState> working = (outHeader.baselineFrame == 0u) ? std::vector<NetObjectState>{} : ioObjects;
	if (outHeader.baselineFrame == 0u)
		working.reserve(recordCount);

	uint32_t prevID = 0;
	for (uint32_t i = 0; i < recordCount; ++i)
	{
		uint32_t idDelta = 0;
		uint64_t rawOp = 0;
		if (!r.readVarUint(idDelta) || !r.readBits(2, rawOp))
			return false;
		if (rawOp > 3u)
			return false;

		if (idDelta == 0u)
			return false; // ID 0 (INVALID_ID) is forbidden and IDs must be strictly ascending
		if (i > 0 && (std::numeric_limits<uint32_t>::max() - prevID) < idDelta)
			return false; // Overflow

		const uint32_t objID = (i == 0) ? idDelta : (prevID + idDelta);
		prevID = objID;

		const SnapshotOp op = static_cast<SnapshotOp>(rawOp);

		auto findPos = [&working](uint32_t id)
		{
			return std::lower_bound(working.begin(), working.end(), id,
				[](const NetObjectState& a, uint32_t target) { return a.objectID < target; });
		};

		if (op == SnapshotOp::Remove)
		{
			auto it = findPos(objID);
			if (it != working.end() && it->objectID == objID)
				working.erase(it);
			continue;
		}

		NetObjectState state;
		auto it = findPos(objID);
		const bool exists = (it != working.end() && it->objectID == objID);

		if (op == SnapshotOp::Ghost)
		{
			bool hasFullState = false;
			if (!r.readBit(hasFullState))
				return false;
			if (!hasFullState)
			{
				if (!exists)
					return false;
				it->isGhost = true;
				continue;
			}
			state.objectID = objID;
			state.isGhost = true;
			if (!r.readU16(state.templateID))
				return false;
		}
		else if (op == SnapshotOp::Create)
		{
			state.objectID = objID;
			state.isGhost = false;
			if (!r.readU16(state.templateID))
				return false;
		}
		else // Update
		{
			if (!exists)
				return false;
			state = *it;
			state.isGhost = false;
		}

		uint64_t groupMask = 0;
		if (!r.readBits(18, groupMask))
			return false;

		if (groupMask & GROUP_POSITION)
		{
			if (!r.readSigned(18, state.posX) ||
				!r.readSigned(18, state.posY) ||
				!r.readSigned(14, state.posZ))
				return false;
		}
		if (groupMask & GROUP_ORIENTATION)
		{
			uint64_t orient = 0;
			if (!r.readBits(9, orient))
				return false;
			state.orientation = static_cast<uint16_t>(orient);
		}
		if (groupMask & GROUP_HEALTH)
		{
			bool maxChanged = false;
			if (!r.readVarUint(state.health) || !r.readBit(maxChanged))
				return false;
			if (maxChanged)
			{
				if (!r.readVarUint(state.maxHealth))
					return false;
			}
		}
		if (groupMask & GROUP_STATUS)
		{
			if (!r.readU64(state.statusBits))
				return false;
		}
		if (groupMask & GROUP_MODEL_CONDITION)
		{
			if (!r.readU64(state.modelCondLo) || !r.readU64(state.modelCondHi))
				return false;
		}
		if (groupMask & GROUP_CONSTRUCTION)
		{
			uint64_t pct = 0;
			if (!r.readBits(7, pct))
				return false;
			if (pct > CONSTRUCTION_MAX)
				return false;
			state.constructionPercent = static_cast<uint8_t>(pct);
		}
		if (groupMask & GROUP_OWNER)
		{
			uint64_t owner = 0;
			if (!r.readBits(4, owner))
				return false;
			state.ownerPlayerIndex = static_cast<uint8_t>(owner);
		}
		if (groupMask & GROUP_VETERANCY)
		{
			uint64_t vet = 0;
			if (!r.readBits(2, vet))
				return false;
			state.veterancy = static_cast<uint8_t>(vet);
		}
		if (groupMask & GROUP_CONTAINER)
		{
			if (!r.readVarUint(state.containedBy))
				return false;
		}
		if ((groupMask & GROUP_MOTION) && !r.readU64(state.motion)) return false;
		if ((groupMask & GROUP_ART_POSE) && !r.readU64(state.artPose)) return false;
		if (groupMask & GROUP_SUPPLY) {
			uint32_t value = 0;
			if (!r.readVarUint(value) || value > 0x01000000u) return false;
			state.supplyBoxes = static_cast<int32_t>(value) - 1;
		}
		if (groupMask & GROUP_RALLY) {
			state.rally={};
			if (!r.readBit(state.rally.set)) return false;
			if (state.rally.set && (!r.readSigned(18,state.rally.x) || !r.readSigned(18,state.rally.y) ||
			    !r.readSigned(14,state.rally.z))) return false;
		}
		if (groupMask & GROUP_TIMERS) {
			uint32_t count=0;
			if (!r.readVarUint(count) || count>MAX_POWER_TIMERS) return false;
			state.timers.clear();
			for (uint32_t n=0;n<count;++n) {
				PowerTimer t{};
				uint64_t pct=0;
				if (!r.readVarUint(t.id) || !r.readVarUint(t.readyFrame) || !r.readBits(8,pct) ||
				    (n && t.id<=state.timers.back().id)) return false;
				t.progress=static_cast<uint8_t>(pct);
				state.timers.push_back(t);
			}
		}
		if (groupMask & GROUP_UPGRADES) {
			uint32_t count=0;
			if (!r.readVarUint(count) || count>kMaxUpgrades) return false;
			state.objectUpgrades.clear();
			for (uint32_t n=0; n<count; ++n) {
				uint64_t idx=0;
				if (!r.readBits(9,idx) || (!state.objectUpgrades.empty() && idx<=state.objectUpgrades.back())) return false;
				state.objectUpgrades.push_back(static_cast<uint16_t>(idx));
			}
		}
		if (groupMask & GROUP_VISION) {
			uint64_t range = 0;
			if (!r.readBits(13, range) || !r.readBit(state.visionSpied) || !r.readBit(state.overridableActive))
				return false;
			state.shroudClearingRange = static_cast<uint16_t>(range);
		}
		if ((groupMask & GROUP_CONTROL) && !readControl(r, state.control)) return false;
		if (groupMask & GROUP_LOOK) {
			NetLook k;
			uint64_t tint = 0, decal = 0;
			bool scaled = false, moved = false, clip = false;
			if (!r.readBits(5, tint) || !r.readBits(4, decal) || !r.readBit(k.hidden) || !r.readBit(k.healing) || !r.readBit(scaled)) return false;
			k.tint = static_cast<uint8_t>(tint);
			k.decal = static_cast<uint8_t>(decal);
			if (scaled) {
				uint64_t scale = 0;
				if (!r.readBits(16, scale)) return false;
				k.scale = static_cast<uint16_t>(scale);
			}
			if (!r.readBit(moved)) return false;
			if (moved) {
				int32_t v = 0;
				for (int i = 0; i < 3; ++i) { if (!r.readSigned(16, v)) return false; k.move[i] = static_cast<int16_t>(v); }
				for (int i = 0; i < 2; ++i) { if (!r.readSigned(8, v)) return false; k.tilt[i] = static_cast<int8_t>(v); }
			}
			if (!r.readBit(clip)) return false;
			if (clip) for (int i = 0; i < 6; ++i) {
				uint32_t v = 0;
				if (!r.readVarUint(v) || v > 0xFFFFu) return false;
				k.clip[i] = static_cast<uint16_t>(v);
			}
			uint32_t len = 0;
			if (!r.readVarUint(len) || len > MAX_LOOK_PARTS_BYTES || r.remainingBits() < static_cast<size_t>(len) * 8u) return false;
			k.parts.reserve(len);
			for (uint32_t i = 0; i < len; ++i) {
				uint64_t ch = 0;
				if (!r.readBits(8, ch)) return false;
				k.parts += static_cast<char>(ch);
			}
			state.look = std::move(k);
		}

		if (exists)
			*it = state;
		else
			working.insert(it, state);
	}

	// Remaining bits must only be zero-padding within the final byte (< 8 bits).
	if (r.remainingBits() >= 8u)
		return false;

	ioObjects = std::move(working);
	ioPlayer = std::move(nextPlayer);
	return true;
}

} // namespace Net
