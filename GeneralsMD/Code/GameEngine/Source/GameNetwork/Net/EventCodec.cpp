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

// TheSuperHackers @feature S3B-01 Simulation event stream codec and per-match string table (docs/STAGE3B_EVENTS.md §3).

#include "GameNetwork/Net/EventCodec.h"

namespace Net
{

const char* netEventKindToString(NetEventKind kind)
{
	switch (kind)
	{
	case NetEventKind::FX:    return "FX";
	case NetEventKind::AUDIO: return "AUDIO";
	case NetEventKind::EVA:   return "EVA";
	case NetEventKind::RADAR: return "RADAR";
	case NetEventKind::TEXT:  return "TEXT";
	case NetEventKind::WEAPON_FIRE: return "WEAPON_FIRE";
	default:                  return "UNKNOWN";
	}
}

const char* netEventAudienceToString(NetEventAudience audience)
{
	switch (audience)
	{
	case NetEventAudience::POSITIONAL: return "POS";
	case NetEventAudience::OWNER:      return "OWNER";
	case NetEventAudience::ALLIES:     return "ALLIES";
	case NetEventAudience::GLOBAL:     return "GLOBAL";
	default:                           return "UNKNOWN";
	}
}

void NetStringTable::clear()
{
	m_idToName.clear();
	m_nameToId.clear();
}

uint32_t NetStringTable::intern(const std::string& name)
{
	if (name.empty())
		return 0u;

	std::string clipped = (name.size() > MAX_EVENT_STRING_BYTES)
		? name.substr(0, MAX_EVENT_STRING_BYTES)
		: name;

	auto it = m_nameToId.find(clipped);
	if (it != m_nameToId.end())
		return it->second;

	if (m_idToName.size() >= MAX_EVENT_STRING_TABLE)
		return 0u;

	const uint32_t id = static_cast<uint32_t>(m_idToName.size()) + 1u;
	m_idToName.push_back(clipped);
	m_nameToId.emplace(std::move(clipped), id);
	return id;
}

bool NetStringTable::define(uint32_t id, const std::string& name)
{
	if (id == 0u || id > MAX_EVENT_STRING_TABLE || name.size() > MAX_EVENT_STRING_BYTES)
		return false;
	if (id > m_idToName.size())
		m_idToName.resize(id);
	m_idToName[id - 1u] = name;
	m_nameToId[name] = id;
	return true;
}

const std::string& NetStringTable::lookup(uint32_t id) const
{
	static const std::string kEmpty;
	if (id == 0u || id > m_idToName.size())
		return kEmpty;
	return m_idToName[id - 1u];
}

void NetStringTable::exportRange(uint32_t afterId, std::vector<NetStringDef>& outDefs) const
{
	outDefs.clear();
	const uint32_t total = static_cast<uint32_t>(m_idToName.size());
	if (afterId >= total)
		return;
	outDefs.reserve(total - afterId);
	for (uint32_t id = afterId + 1u; id <= total; ++id)
	{
		NetStringDef def;
		def.id = id;
		def.name = m_idToName[id - 1u];
		outDefs.push_back(std::move(def));
	}
}

namespace
{

void writeStringDefs(BitWriter& bw, const std::vector<NetStringDef>& defs)
{
	bw.writeVarUint(static_cast<uint32_t>(defs.size()));
	for (const NetStringDef& d : defs)
	{
		bw.writeVarUint(d.id);
		const uint32_t len = static_cast<uint32_t>(d.name.size() <= MAX_EVENT_STRING_BYTES ? d.name.size() : MAX_EVENT_STRING_BYTES);
		bw.writeVarUint(len);
		for (uint32_t i = 0; i < len; ++i)
			bw.writeBits(static_cast<uint8_t>(d.name[i]), 8);
	}
}

bool readStringDefs(BitReader& br, std::vector<NetStringDef>& outDefs)
{
	outDefs.clear();
	uint32_t count = 0;
	if (!br.readVarUint(count) || count > MAX_EVENT_STRING_TABLE)
		return false;
	outDefs.reserve(count);
	for (uint32_t i = 0; i < count; ++i)
	{
		NetStringDef d;
		uint32_t len = 0;
		if (!br.readVarUint(d.id) || !br.readVarUint(len))
			return false;
		if (d.id == 0u || d.id > MAX_EVENT_STRING_TABLE || len > MAX_EVENT_STRING_BYTES)
			return false;
		d.name.resize(len);
		for (uint32_t c = 0; c < len; ++c)
		{
			uint64_t ch = 0;
			if (!br.readBits(8, ch))
				return false;
			d.name[c] = static_cast<char>(ch);
		}
		outDefs.push_back(std::move(d));
	}
	return true;
}

} // namespace

bool encodeStringTablePayload(const std::vector<NetStringDef>& defs, std::vector<uint8_t>& outPayload)
{
	outPayload.clear();
	if (defs.size() > MAX_EVENT_STRING_TABLE)
		return false;
	BitWriter bw(outPayload);
	writeStringDefs(bw, defs);
	return true;
}

bool decodeStringTablePayload(const uint8_t* payload, size_t len, std::vector<NetStringDef>& outDefs)
{
	outDefs.clear();
	if (!payload && len > 0)
		return false;
	BitReader br(payload, len);
	if (!readStringDefs(br, outDefs))
	{
		outDefs.clear();
		return false;
	}
	return !br.failed();
}

bool encodeEventBatchPayload(
	const std::vector<NetStringDef>& stringDefs,
	const std::vector<NetEvent>& events,
	std::vector<uint8_t>& outPayload)
{
	outPayload.clear();
	if (stringDefs.size() > MAX_EVENT_STRING_TABLE || events.size() > MAX_EVENTS_PER_BATCH)
		return false;

	BitWriter bw(outPayload);
	writeStringDefs(bw, stringDefs);

	bw.writeVarUint(static_cast<uint32_t>(events.size()));
	uint32_t prevFrame = 0u;
	for (const NetEvent& ev : events)
	{
		const uint32_t frameDelta = (ev.frame >= prevFrame) ? (ev.frame - prevFrame) : 0u;
		prevFrame = (ev.frame >= prevFrame) ? ev.frame : prevFrame;

		bw.writeVarUint(frameDelta);
		bw.writeBits(static_cast<uint64_t>(ev.kind) & 0x7u, 3);
		bw.writeVarUint(ev.nameId);

		bw.writeBit(ev.hasPosition);
		if (ev.hasPosition)
		{
			bw.writeSigned(ev.posX, 18);
			bw.writeSigned(ev.posY, 18);
			bw.writeSigned(ev.posZ, 14);
		}

		bw.writeBit(ev.hasObjectId);
		if (ev.hasObjectId)
			bw.writeVarUint(ev.objectId);

		bw.writeBit(ev.hasSecondaryId);
		if (ev.hasSecondaryId)
			bw.writeVarUint(ev.secondaryId);

		bw.writeBits(static_cast<uint64_t>(ev.audience) & 0x3u, 2);
		if (ev.audience == NetEventAudience::OWNER || ev.audience == NetEventAudience::ALLIES)
			bw.writeBits(static_cast<uint64_t>(ev.player) & 0xFu, 4);
	}
	return true;
}

bool decodeEventBatchPayload(
	const uint8_t* payload,
	size_t len,
	std::vector<NetStringDef>& outStringDefs,
	std::vector<NetEvent>& outEvents)
{
	outStringDefs.clear();
	outEvents.clear();
	if (!payload && len > 0)
		return false;

	BitReader br(payload, len);
	if (!readStringDefs(br, outStringDefs))
	{
		outStringDefs.clear();
		return false;
	}

	uint32_t count = 0;
	if (!br.readVarUint(count) || count > MAX_EVENTS_PER_BATCH)
	{
		outStringDefs.clear();
		return false;
	}

	outEvents.reserve(count);
	uint32_t prevFrame = 0u;
	for (uint32_t i = 0; i < count; ++i)
	{
		NetEvent ev;
		uint32_t frameDelta = 0;
		uint64_t kindBits = 0;
		if (!br.readVarUint(frameDelta) || !br.readBits(3, kindBits) || !br.readVarUint(ev.nameId))
		{
			outStringDefs.clear();
			outEvents.clear();
			return false;
		}
		if (kindBits >= static_cast<uint64_t>(NetEventKind::COUNT))
		{
			outStringDefs.clear();
			outEvents.clear();
			return false;
		}
		prevFrame += frameDelta;
		ev.frame = prevFrame;
		ev.kind = static_cast<NetEventKind>(kindBits);

		if (!br.readBit(ev.hasPosition))
		{
			outStringDefs.clear();
			outEvents.clear();
			return false;
		}
		if (ev.hasPosition)
		{
			if (!br.readSigned(18, ev.posX) || !br.readSigned(18, ev.posY) || !br.readSigned(14, ev.posZ))
			{
				outStringDefs.clear();
				outEvents.clear();
				return false;
			}
		}

		if (!br.readBit(ev.hasObjectId))
		{
			outStringDefs.clear();
			outEvents.clear();
			return false;
		}
		if (ev.hasObjectId && !br.readVarUint(ev.objectId))
		{
			outStringDefs.clear();
			outEvents.clear();
			return false;
		}

		if (!br.readBit(ev.hasSecondaryId))
		{
			outStringDefs.clear();
			outEvents.clear();
			return false;
		}
		if (ev.hasSecondaryId && !br.readVarUint(ev.secondaryId))
		{
			outStringDefs.clear();
			outEvents.clear();
			return false;
		}

		uint64_t audBits = 0;
		if (!br.readBits(2, audBits))
		{
			outStringDefs.clear();
			outEvents.clear();
			return false;
		}
		ev.audience = static_cast<NetEventAudience>(audBits);
		if (ev.audience == NetEventAudience::OWNER || ev.audience == NetEventAudience::ALLIES)
		{
			uint64_t playerBits = 0;
			if (!br.readBits(4, playerBits))
			{
				outStringDefs.clear();
				outEvents.clear();
				return false;
			}
			ev.player = static_cast<uint8_t>(playerBits);
		}

		outEvents.push_back(ev);
	}

	return !br.failed();
}

} // namespace Net
