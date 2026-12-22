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

// TheSuperHackers @feature S2-02 Wire protocol v1 bounds-checked serializer and parser.

#include "GameNetwork/Net/NetProtocol.h"

#include <cstring>

namespace Net
{
namespace
{

class ByteWriter
{
public:
	explicit ByteWriter(std::vector<uint8_t>& buf) : m_buf(buf) {}

	void writeU8(uint8_t v)
	{
		m_buf.push_back(v);
	}

	void writeI8(int8_t v)
	{
		m_buf.push_back(static_cast<uint8_t>(v));
	}

	void writeU16(uint16_t v)
	{
		m_buf.push_back(static_cast<uint8_t>(v & 0xFFu));
		m_buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
	}

	void writeU32(uint32_t v)
	{
		m_buf.push_back(static_cast<uint8_t>(v & 0xFFu));
		m_buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
		m_buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
		m_buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
	}

	void writeI32(int32_t v)
	{
		uint32_t u = 0;
		std::memcpy(&u, &v, sizeof(u));
		writeU32(u);
	}

	void writeF32(float v)
	{
		uint32_t u = 0;
		std::memcpy(&u, &v, sizeof(u));
		writeU32(u);
	}

	void writeBytes(const void* data, size_t len)
	{
		if (len == 0)
			return;
		const uint8_t* p = static_cast<const uint8_t*>(data);
		m_buf.insert(m_buf.end(), p, p + len);
	}

private:
	std::vector<uint8_t>& m_buf;
};

class ByteReader
{
public:
	ByteReader(const uint8_t* data, size_t size) : m_data(data), m_size(size), m_pos(0) {}

	size_t remaining() const { return m_size - m_pos; }

	bool readU8(uint8_t& out)
	{
		if (remaining() < 1)
			return false;
		out = m_data[m_pos++];
		return true;
	}

	bool readI8(int8_t& out)
	{
		uint8_t u = 0;
		if (!readU8(u))
			return false;
		out = static_cast<int8_t>(u);
		return true;
	}

	bool readU16(uint16_t& out)
	{
		if (remaining() < 2)
			return false;
		out = static_cast<uint16_t>(m_data[m_pos]) |
			(static_cast<uint16_t>(m_data[m_pos + 1]) << 8);
		m_pos += 2;
		return true;
	}

	bool readU32(uint32_t& out)
	{
		if (remaining() < 4)
			return false;
		out = static_cast<uint32_t>(m_data[m_pos]) |
			(static_cast<uint32_t>(m_data[m_pos + 1]) << 8) |
			(static_cast<uint32_t>(m_data[m_pos + 2]) << 16) |
			(static_cast<uint32_t>(m_data[m_pos + 3]) << 24);
		m_pos += 4;
		return true;
	}

	bool readI32(int32_t& out)
	{
		uint32_t u = 0;
		if (!readU32(u))
			return false;
		std::memcpy(&out, &u, sizeof(out));
		return true;
	}

	bool readF32(float& out)
	{
		uint32_t u = 0;
		if (!readU32(u))
			return false;
		std::memcpy(&out, &u, sizeof(out));
		return true;
	}

	bool readStringU8(std::string& out, size_t maxLen, ParseError& err)
	{
		uint8_t len = 0;
		if (!readU8(len))
		{
			err = ParseError::Truncated;
			return false;
		}
		if (len > maxLen)
		{
			err = ParseError::OversizedString;
			return false;
		}
		if (remaining() < len)
		{
			err = ParseError::Truncated;
			return false;
		}
		out.assign(reinterpret_cast<const char*>(m_data + m_pos), len);
		m_pos += len;
		return true;
	}

	bool readStringU16(std::string& out, size_t maxLen, ParseError& err)
	{
		uint16_t len = 0;
		if (!readU16(len))
		{
			err = ParseError::Truncated;
			return false;
		}
		if (len > maxLen)
		{
			err = ParseError::OversizedString;
			return false;
		}
		if (remaining() < len)
		{
			err = ParseError::Truncated;
			return false;
		}
		out.assign(reinterpret_cast<const char*>(m_data + m_pos), len);
		m_pos += len;
		return true;
	}

private:
	const uint8_t* m_data;
	size_t         m_size;
	size_t         m_pos;
};

} // namespace

const char* parseErrorToString(ParseError err)
{
	switch (err)
	{
	case ParseError::Ok:                return "Ok";
	case ParseError::NullInput:         return "NullInput";
	case ParseError::Truncated:         return "Truncated";
	case ParseError::OversizedPayload:  return "OversizedPayload";
	case ParseError::TrailingBytes:     return "TrailingBytes";
	case ParseError::InvalidMsgType:    return "InvalidMsgType";
	case ParseError::TooManyArgs:       return "TooManyArgs";
	case ParseError::InvalidArgType:    return "InvalidArgType";
	case ParseError::InvalidBoolValue:  return "InvalidBoolValue";
	case ParseError::OversizedString:   return "OversizedString";
	case ParseError::InvalidFieldValue: return "InvalidFieldValue";
	}
	return "Unknown";
}

const char* rejectReasonToString(RejectReason code)
{
	switch (code)
	{
	case RejectReason::None:            return "None";
	case RejectReason::VersionMismatch: return "VersionMismatch";
	case RejectReason::NoAvailableSlot: return "NoAvailableSlot";
	case RejectReason::InvalidSlot:     return "InvalidSlot";
	case RejectReason::AlreadyAssigned: return "AlreadyAssigned";
	case RejectReason::MatchStarted:    return "MatchStarted";
	case RejectReason::MalformedPacket: return "MalformedPacket";
	case RejectReason::InvalidMsgType:  return "InvalidMsgType";
	case RejectReason::Unauthorized:    return "Unauthorized";
	case RejectReason::InvalidArgs:     return "InvalidArgs";
	case RejectReason::OutOfBounds:     return "OutOfBounds";
	case RejectReason::InvalidTarget:   return "InvalidTarget";
	case RejectReason::RateLimited:     return "RateLimited";
	case RejectReason::Paused:          return "Paused";
	}
	return "Unknown";
}

bool isValidNetworkMsgType(uint16_t msgType)
{
	return msgType >= NET_MSG_TYPE_MIN && msgType < NET_MSG_TYPE_MAX_EXCLUSIVE;
}

UserCmdArg UserCmdArg::makeInt(int32_t v)
{
	UserCmdArg a;
	a.type = UserCmdArgType::Integer;
	a.data.integer = v;
	return a;
}

UserCmdArg UserCmdArg::makeReal(float v)
{
	UserCmdArg a;
	a.type = UserCmdArgType::Real;
	a.data.real = v;
	return a;
}

UserCmdArg UserCmdArg::makeBool(bool v)
{
	UserCmdArg a;
	a.type = UserCmdArgType::Boolean;
	a.data.boolean = v;
	return a;
}

UserCmdArg UserCmdArg::makeObjectID(uint32_t v)
{
	UserCmdArg a;
	a.type = UserCmdArgType::ObjectID;
	a.data.objectID = v;
	return a;
}

UserCmdArg UserCmdArg::makeDrawableID(uint32_t v)
{
	UserCmdArg a;
	a.type = UserCmdArgType::DrawableID;
	a.data.drawableID = v;
	return a;
}

UserCmdArg UserCmdArg::makeTeamID(uint32_t v)
{
	UserCmdArg a;
	a.type = UserCmdArgType::TeamID;
	a.data.teamID = v;
	return a;
}

UserCmdArg UserCmdArg::makeLocation(float x, float y, float z)
{
	UserCmdArg a;
	a.type = UserCmdArgType::Location;
	a.data.location = { x, y, z };
	return a;
}

UserCmdArg UserCmdArg::makePixel(int32_t x, int32_t y)
{
	UserCmdArg a;
	a.type = UserCmdArgType::Pixel;
	a.data.pixel = { x, y };
	return a;
}

UserCmdArg UserCmdArg::makePixelRegion(int32_t loX, int32_t loY, int32_t hiX, int32_t hiY)
{
	UserCmdArg a;
	a.type = UserCmdArgType::PixelRegion;
	a.data.pixelRegion = { loX, loY, hiX, hiY };
	return a;
}

UserCmdArg UserCmdArg::makeTimestamp(uint32_t v)
{
	UserCmdArg a;
	a.type = UserCmdArgType::Timestamp;
	a.data.timestamp = v;
	return a;
}

UserCmdArg UserCmdArg::makeWideChar(uint16_t v)
{
	UserCmdArg a;
	a.type = UserCmdArgType::WideChar;
	a.data.wideChar = v;
	return a;
}

static bool usesLargeFrameHeader(WireMsgType type)
{
	// TheSuperHackers @feature S3-03/S3B-01 Snapshot, EventStringTable, and EventBatch use u32 length (512 KB cap).
	return type == WireMsgType::Snapshot ||
		type == WireMsgType::EventStringTable ||
		type == WireMsgType::EventBatch;
}

bool encodeFrame(WireMsgType type, const std::vector<uint8_t>& payload, std::vector<uint8_t>& outFrame)
{
	const bool isLarge = usesLargeFrameHeader(type);
	const size_t maxAllowed = isLarge ? MAX_SNAPSHOT_PAYLOAD_BYTES : MAX_PAYLOAD_BYTES;
	if (payload.size() > maxAllowed)
		return false;

	const size_t headerBytes = isLarge ? SNAPSHOT_FRAME_HEADER_BYTES : FRAME_HEADER_BYTES;
	outFrame.clear();
	outFrame.reserve(headerBytes + payload.size());
	ByteWriter w(outFrame);
	w.writeU8(static_cast<uint8_t>(type));
	if (isLarge)
		w.writeU32(static_cast<uint32_t>(payload.size()));
	else
		w.writeU16(static_cast<uint16_t>(payload.size()));
	w.writeBytes(payload.data(), payload.size());
	return true;
}

bool parseFrame(const uint8_t* data, size_t size, FrameView& outFrame, ParseError& outErr)
{
	outFrame = FrameView{};
	if (!data && size > 0)
	{
		outErr = ParseError::NullInput;
		return false;
	}
	if (!data || size < 1)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(data, size);
	uint8_t rawType = 0;
	r.readU8(rawType);

	const bool isLarge = usesLargeFrameHeader(static_cast<WireMsgType>(rawType));
	const size_t headerBytes = isLarge ? SNAPSHOT_FRAME_HEADER_BYTES : FRAME_HEADER_BYTES;
	if (size < headerBytes)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	uint32_t length = 0;
	if (isLarge)
	{
		r.readU32(length);
	}
	else
	{
		uint16_t len16 = 0;
		r.readU16(len16);
		length = len16;
	}

	const size_t maxAllowed = isLarge ? MAX_SNAPSHOT_PAYLOAD_BYTES : MAX_PAYLOAD_BYTES;
	if (length > maxAllowed)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (r.remaining() < length)
	{
		outErr = ParseError::Truncated;
		return false;
	}
	if (r.remaining() > length)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}

	outFrame.type = static_cast<WireMsgType>(rawType);
	outFrame.length = length;
	outFrame.payload = (length > 0) ? (data + headerBytes) : nullptr;
	outErr = ParseError::Ok;
	return true;
}

bool encodeHandshakeRequest(const HandshakeRequest& msg, std::vector<uint8_t>& outFrame)
{
	if (msg.playerName.size() > MAX_PLAYER_NAME_BYTES)
		return false;

	std::vector<uint8_t> payload;
	payload.reserve(4 + msg.playerName.size());
	ByteWriter w(payload);
	w.writeU16(msg.protocolVersion);
	w.writeI8(msg.requestedSlot);
	w.writeU8(static_cast<uint8_t>(msg.playerName.size()));
	w.writeBytes(msg.playerName.data(), msg.playerName.size());
	return encodeFrame(WireMsgType::HandshakeRequest, payload, outFrame);
}

bool parseHandshakeRequest(const uint8_t* payload, size_t len, HandshakeRequest& outMsg, ParseError& outErr)
{
	outMsg = HandshakeRequest{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(payload, len);
	if (!r.readU16(outMsg.protocolVersion) || !r.readI8(outMsg.requestedSlot))
	{
		outErr = ParseError::Truncated;
		return false;
	}
	if (!r.readStringU8(outMsg.playerName, MAX_PLAYER_NAME_BYTES, outErr))
		return false;
	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}

	outErr = ParseError::Ok;
	return true;
}

bool encodeHandshakeAccept(const HandshakeAccept& msg, std::vector<uint8_t>& outFrame)
{
	std::vector<uint8_t> payload;
	payload.reserve(5);
	ByteWriter w(payload);
	w.writeU16(msg.protocolVersion);
	w.writeU8(msg.assignedSlot);
	w.writeU8(msg.playerIndex);
	w.writeU8(msg.totalSlots);
	return encodeFrame(WireMsgType::HandshakeAccept, payload, outFrame);
}

bool parseHandshakeAccept(const uint8_t* payload, size_t len, HandshakeAccept& outMsg, ParseError& outErr)
{
	outMsg = HandshakeAccept{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(payload, len);
	if (!r.readU16(outMsg.protocolVersion) ||
		!r.readU8(outMsg.assignedSlot) ||
		!r.readU8(outMsg.playerIndex) ||
		!r.readU8(outMsg.totalSlots))
	{
		outErr = ParseError::Truncated;
		return false;
	}
	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}

	outErr = ParseError::Ok;
	return true;
}

bool encodeHandshakeReject(const HandshakeReject& msg, std::vector<uint8_t>& outFrame)
{
	if (msg.reason.size() > MAX_REASON_BYTES)
		return false;

	std::vector<uint8_t> payload;
	payload.reserve(4 + msg.reason.size());
	ByteWriter w(payload);
	w.writeU16(msg.serverProtocolVersion);
	w.writeU8(static_cast<uint8_t>(msg.reasonCode));
	w.writeU8(static_cast<uint8_t>(msg.reason.size()));
	w.writeBytes(msg.reason.data(), msg.reason.size());
	return encodeFrame(WireMsgType::HandshakeReject, payload, outFrame);
}

bool parseHandshakeReject(const uint8_t* payload, size_t len, HandshakeReject& outMsg, ParseError& outErr)
{
	outMsg = HandshakeReject{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(payload, len);
	uint8_t rawReason = 0;
	if (!r.readU16(outMsg.serverProtocolVersion) || !r.readU8(rawReason))
	{
		outErr = ParseError::Truncated;
		return false;
	}
	outMsg.reasonCode = static_cast<RejectReason>(rawReason);
	if (!r.readStringU8(outMsg.reason, MAX_REASON_BYTES, outErr))
		return false;
	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}

	outErr = ParseError::Ok;
	return true;
}

// TheSuperHackers @feature S5-01 Extended MatchStart with dataHash, mapCRC/mapSize, and slot descriptors.
bool encodeMatchStart(const MatchStart& msg, std::vector<uint8_t>& outFrame)
{
	if (msg.mapName.size() > MAX_MAP_NAME_BYTES || msg.slots.size() > 16u)
		return false;

	std::vector<uint8_t> payload;
	payload.reserve(20 + msg.mapName.size() + msg.slots.size() * 4u);
	ByteWriter w(payload);
	w.writeU32(msg.seed);
	w.writeU8(msg.slotCount);
	w.writeU32(msg.dataHash);
	w.writeU32(msg.mapCRC);
	w.writeU32(msg.mapSize);
	w.writeU16(static_cast<uint16_t>(msg.mapName.size()));
	w.writeBytes(msg.mapName.data(), msg.mapName.size());
	w.writeU8(static_cast<uint8_t>(msg.slots.size()));
	for (const MatchStartSlot& s : msg.slots)
	{
		w.writeU8(s.slotState);
		w.writeU16(static_cast<uint16_t>(s.playerTemplate));
		w.writeU8(static_cast<uint8_t>(s.teamNumber));
	}
	return encodeFrame(WireMsgType::MatchStart, payload, outFrame);
}

bool parseMatchStart(const uint8_t* payload, size_t len, MatchStart& outMsg, ParseError& outErr)
{
	outMsg = MatchStart{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(payload, len);
	if (!r.readU32(outMsg.seed) ||
		!r.readU8(outMsg.slotCount) ||
		!r.readU32(outMsg.dataHash) ||
		!r.readU32(outMsg.mapCRC) ||
		!r.readU32(outMsg.mapSize))
	{
		outErr = ParseError::Truncated;
		return false;
	}
	if (!r.readStringU16(outMsg.mapName, MAX_MAP_NAME_BYTES, outErr))
		return false;
	uint8_t numSlots = 0;
	if (!r.readU8(numSlots))
	{
		outErr = ParseError::Truncated;
		return false;
	}
	if (numSlots > 16u)
	{
		outErr = ParseError::InvalidFieldValue;
		return false;
	}
	outMsg.slots.reserve(numSlots);
	for (uint8_t i = 0; i < numSlots; ++i)
	{
		MatchStartSlot s;
		uint16_t rawTemplate = 0;
		uint8_t rawTeam = 0;
		if (!r.readU8(s.slotState) || !r.readU16(rawTemplate) || !r.readU8(rawTeam))
		{
			outErr = ParseError::Truncated;
			return false;
		}
		s.playerTemplate = static_cast<int16_t>(rawTemplate);
		s.teamNumber = static_cast<int8_t>(rawTeam);
		outMsg.slots.push_back(s);
	}
	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}

	outErr = ParseError::Ok;
	return true;
}

// TheSuperHackers @feature S2-04 Temporary per-player DebugObjectList codec.
bool encodeDebugObjectList(const DebugObjectList& msg, std::vector<uint8_t>& outFrame)
{
	std::vector<uint8_t> payload;
	payload.reserve(64 + msg.objects.size() * 40);
	ByteWriter w(payload);
	w.writeU8(msg.playerIndex);

	// Cap entries so total payload stays within MAX_PAYLOAD_BYTES.
	size_t count = 0;
	size_t estBytes = 3; // playerIndex(1) + count(2)
	for (const DebugObjectEntry& e : msg.objects)
	{
		const size_t nameLen = (e.templateName.size() > 64) ? 64 : e.templateName.size();
		const size_t entryBytes = 4 + 1 + nameLen + 12;
		if (estBytes + entryBytes > MAX_PAYLOAD_BYTES)
			break;
		estBytes += entryBytes;
		++count;
	}

	w.writeU16(static_cast<uint16_t>(count));
	for (size_t i = 0; i < count; ++i)
	{
		const DebugObjectEntry& e = msg.objects[i];
		const size_t nameLen = (e.templateName.size() > 64) ? 64 : e.templateName.size();
		w.writeU32(e.objectID);
		w.writeU8(static_cast<uint8_t>(nameLen));
		w.writeBytes(e.templateName.data(), nameLen);
		w.writeF32(e.x);
		w.writeF32(e.y);
		w.writeF32(e.z);
	}
	return encodeFrame(WireMsgType::DebugObjectList, payload, outFrame);
}

bool parseDebugObjectList(const uint8_t* payload, size_t len, DebugObjectList& outMsg, ParseError& outErr)
{
	outMsg = DebugObjectList{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(payload, len);
	uint16_t count = 0;
	if (!r.readU8(outMsg.playerIndex) || !r.readU16(count))
	{
		outErr = ParseError::Truncated;
		return false;
	}

	outMsg.objects.reserve(count);
	for (uint16_t i = 0; i < count; ++i)
	{
		DebugObjectEntry e;
		if (!r.readU32(e.objectID))
		{
			outErr = ParseError::Truncated;
			return false;
		}
		if (!r.readStringU8(e.templateName, 64, outErr))
			return false;
		if (!r.readF32(e.x) || !r.readF32(e.y) || !r.readF32(e.z))
		{
			outErr = ParseError::Truncated;
			return false;
		}
		outMsg.objects.push_back(std::move(e));
	}

	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}
	outErr = ParseError::Ok;
	return true;
}

bool encodeUserCmd(const UserCmd& msg, std::vector<uint8_t>& outFrame)
{
	if (!isValidNetworkMsgType(msg.msgType))
		return false;
	return encodeUserCmdRaw(msg, outFrame);
}

bool encodeUserCmdRaw(const UserCmd& msg, std::vector<uint8_t>& outFrame)
{
	if (msg.args.size() > MAX_USERCMD_ARGS)
		return false;

	std::vector<uint8_t> payload;
	payload.reserve(11 + msg.args.size() * 8);
	ByteWriter w(payload);
	w.writeU32(msg.clientSeq);
	w.writeU32(msg.clientFrameHint);
	w.writeU16(msg.msgType);
	w.writeU8(static_cast<uint8_t>(msg.args.size()));

	for (const UserCmdArg& arg : msg.args)
	{
		w.writeU8(static_cast<uint8_t>(arg.type));
		switch (arg.type)
		{
		case UserCmdArgType::Integer:
			w.writeI32(arg.data.integer);
			break;
		case UserCmdArgType::Real:
			w.writeF32(arg.data.real);
			break;
		case UserCmdArgType::Boolean:
			w.writeU8(arg.data.boolean ? 1u : 0u);
			break;
		case UserCmdArgType::ObjectID:
			w.writeU32(arg.data.objectID);
			break;
		case UserCmdArgType::DrawableID:
			w.writeU32(arg.data.drawableID);
			break;
		case UserCmdArgType::TeamID:
			w.writeU32(arg.data.teamID);
			break;
		case UserCmdArgType::Location:
			w.writeF32(arg.data.location.x);
			w.writeF32(arg.data.location.y);
			w.writeF32(arg.data.location.z);
			break;
		case UserCmdArgType::Pixel:
			w.writeI32(arg.data.pixel.x);
			w.writeI32(arg.data.pixel.y);
			break;
		case UserCmdArgType::PixelRegion:
			w.writeI32(arg.data.pixelRegion.loX);
			w.writeI32(arg.data.pixelRegion.loY);
			w.writeI32(arg.data.pixelRegion.hiX);
			w.writeI32(arg.data.pixelRegion.hiY);
			break;
		case UserCmdArgType::Timestamp:
			w.writeU32(arg.data.timestamp);
			break;
		case UserCmdArgType::WideChar:
			w.writeU16(arg.data.wideChar);
			break;
		default:
			return false;
		}
	}

	if (payload.size() > MAX_PAYLOAD_BYTES)
		return false;

	return encodeFrame(WireMsgType::UserCmd, payload, outFrame);
}

bool parseUserCmd(const uint8_t* payload, size_t len, UserCmd& outMsg, ParseError& outErr)
{
	outMsg = UserCmd{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(payload, len);
	uint8_t argCount = 0;
	if (!r.readU32(outMsg.clientSeq) ||
		!r.readU32(outMsg.clientFrameHint) ||
		!r.readU16(outMsg.msgType) ||
		!r.readU8(argCount))
	{
		outErr = ParseError::Truncated;
		return false;
	}

	if (!isValidNetworkMsgType(outMsg.msgType))
	{
		outErr = ParseError::InvalidMsgType;
		return false;
	}

	if (argCount > MAX_USERCMD_ARGS)
	{
		outErr = ParseError::TooManyArgs;
		return false;
	}

	outMsg.args.reserve(argCount);
	for (uint8_t i = 0; i < argCount; ++i)
	{
		uint8_t rawArgType = 0;
		if (!r.readU8(rawArgType))
		{
			outErr = ParseError::Truncated;
			return false;
		}

		UserCmdArg arg;
		arg.type = static_cast<UserCmdArgType>(rawArgType);
		switch (arg.type)
		{
		case UserCmdArgType::Integer:
			if (!r.readI32(arg.data.integer)) { outErr = ParseError::Truncated; return false; }
			break;
		case UserCmdArgType::Real:
			if (!r.readF32(arg.data.real)) { outErr = ParseError::Truncated; return false; }
			break;
		case UserCmdArgType::Boolean:
		{
			uint8_t b = 0;
			if (!r.readU8(b)) { outErr = ParseError::Truncated; return false; }
			if (b > 1) { outErr = ParseError::InvalidBoolValue; return false; }
			arg.data.boolean = (b != 0);
			break;
		}
		case UserCmdArgType::ObjectID:
			if (!r.readU32(arg.data.objectID)) { outErr = ParseError::Truncated; return false; }
			break;
		case UserCmdArgType::DrawableID:
			if (!r.readU32(arg.data.drawableID)) { outErr = ParseError::Truncated; return false; }
			break;
		case UserCmdArgType::TeamID:
			if (!r.readU32(arg.data.teamID)) { outErr = ParseError::Truncated; return false; }
			break;
		case UserCmdArgType::Location:
			if (!r.readF32(arg.data.location.x) ||
				!r.readF32(arg.data.location.y) ||
				!r.readF32(arg.data.location.z))
			{
				outErr = ParseError::Truncated;
				return false;
			}
			break;
		case UserCmdArgType::Pixel:
			if (!r.readI32(arg.data.pixel.x) || !r.readI32(arg.data.pixel.y))
			{
				outErr = ParseError::Truncated;
				return false;
			}
			break;
		case UserCmdArgType::PixelRegion:
			if (!r.readI32(arg.data.pixelRegion.loX) ||
				!r.readI32(arg.data.pixelRegion.loY) ||
				!r.readI32(arg.data.pixelRegion.hiX) ||
				!r.readI32(arg.data.pixelRegion.hiY))
			{
				outErr = ParseError::Truncated;
				return false;
			}
			break;
		case UserCmdArgType::Timestamp:
			if (!r.readU32(arg.data.timestamp)) { outErr = ParseError::Truncated; return false; }
			break;
		case UserCmdArgType::WideChar:
			if (!r.readU16(arg.data.wideChar)) { outErr = ParseError::Truncated; return false; }
			break;
		default:
			outErr = ParseError::InvalidArgType;
			return false;
		}
		outMsg.args.push_back(arg);
	}

	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}

	outErr = ParseError::Ok;
	return true;
}

bool encodeCommandReject(const CommandReject& msg, std::vector<uint8_t>& outFrame)
{
	if (msg.reason.size() > MAX_REASON_BYTES)
		return false;

	std::vector<uint8_t> payload;
	payload.reserve(8 + msg.reason.size());
	ByteWriter w(payload);
	w.writeU32(msg.clientSeq);
	w.writeU16(msg.msgType);
	w.writeU8(static_cast<uint8_t>(msg.reasonCode));
	w.writeU8(static_cast<uint8_t>(msg.reason.size()));
	w.writeBytes(msg.reason.data(), msg.reason.size());
	return encodeFrame(WireMsgType::CommandReject, payload, outFrame);
}

bool parseCommandReject(const uint8_t* payload, size_t len, CommandReject& outMsg, ParseError& outErr)
{
	outMsg = CommandReject{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(payload, len);
	uint8_t rawReason = 0;
	if (!r.readU32(outMsg.clientSeq) || !r.readU16(outMsg.msgType) || !r.readU8(rawReason))
	{
		outErr = ParseError::Truncated;
		return false;
	}
	outMsg.reasonCode = static_cast<RejectReason>(rawReason);
	if (!r.readStringU8(outMsg.reason, MAX_REASON_BYTES, outErr))
		return false;
	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}

	outErr = ParseError::Ok;
	return true;
}

// TheSuperHackers @feature S3-02 SnapshotAck codec (Lane 3).
bool encodeSnapshotAck(const SnapshotAck& msg, std::vector<uint8_t>& outFrame)
{
	std::vector<uint8_t> payload;
	payload.reserve(4);
	ByteWriter w(payload);
	w.writeU32(msg.frame);
	return encodeFrame(WireMsgType::SnapshotAck, payload, outFrame);
}

bool parseSnapshotAck(const uint8_t* payload, size_t len, SnapshotAck& outMsg, ParseError& outErr)
{
	outMsg = SnapshotAck{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(payload, len);
	if (!r.readU32(outMsg.frame))
	{
		outErr = ParseError::Truncated;
		return false;
	}
	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}

	outErr = ParseError::Ok;
	return true;
}

// TheSuperHackers @feature QA 2026-12-16 Pause control codecs (Lane 0). Strict: unknown enum values are rejected.
bool encodePauseRequest(const PauseRequest& msg, std::vector<uint8_t>& outFrame)
{
	if (msg.action != PauseAction::Pause && msg.action != PauseAction::Unpause)
		return false;
	std::vector<uint8_t> payload;
	ByteWriter w(payload);
	w.writeU8(static_cast<uint8_t>(msg.action));
	return encodeFrame(WireMsgType::PauseRequest, payload, outFrame);
}

bool parsePauseRequest(const uint8_t* payload, size_t len, PauseRequest& outMsg, ParseError& outErr)
{
	outMsg = PauseRequest{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(payload, len);
	uint8_t action = 0;
	if (!r.readU8(action))
	{
		outErr = ParseError::Truncated;
		return false;
	}
	if (action > static_cast<uint8_t>(PauseAction::Pause))
	{
		outErr = ParseError::InvalidFieldValue;
		return false;
	}
	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}
	outMsg.action = static_cast<PauseAction>(action);
	outErr = ParseError::Ok;
	return true;
}

bool encodePauseState(const PauseState& msg, std::vector<uint8_t>& outFrame)
{
	if (msg.byName.size() > MAX_PLAYER_NAME_BYTES)
		return false;
	if (static_cast<uint8_t>(msg.phase) > static_cast<uint8_t>(PausePhase::Resuming) ||
		static_cast<uint8_t>(msg.notice) > PAUSE_NOTICE_LAST)
		return false;

	std::vector<uint8_t> payload;
	payload.reserve(26 + msg.byName.size());
	ByteWriter w(payload);
	w.writeU8(static_cast<uint8_t>(msg.phase));
	w.writeU8(msg.bySlot);
	w.writeU32(msg.serverFrame);
	w.writeU32(msg.pausedMs);
	w.writeU32(msg.unpauseLockMs);
	w.writeU32(msg.resumeInMs);
	w.writeU32(msg.autoResumeMs);
	w.writeU8(msg.pausesLeft);
	w.writeU8(static_cast<uint8_t>(msg.notice));
	w.writeU8(static_cast<uint8_t>(msg.byName.size()));
	w.writeBytes(msg.byName.data(), msg.byName.size());
	return encodeFrame(WireMsgType::PauseState, payload, outFrame);
}

bool parsePauseState(const uint8_t* payload, size_t len, PauseState& outMsg, ParseError& outErr)
{
	outMsg = PauseState{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(payload, len);
	uint8_t phase = 0;
	uint8_t notice = 0;
	if (!r.readU8(phase) || !r.readU8(outMsg.bySlot) || !r.readU32(outMsg.serverFrame) ||
		!r.readU32(outMsg.pausedMs) || !r.readU32(outMsg.unpauseLockMs) || !r.readU32(outMsg.resumeInMs) ||
		!r.readU32(outMsg.autoResumeMs) || !r.readU8(outMsg.pausesLeft) || !r.readU8(notice))
	{
		outErr = ParseError::Truncated;
		return false;
	}
	if (phase > static_cast<uint8_t>(PausePhase::Resuming) || notice > PAUSE_NOTICE_LAST)
	{
		outErr = ParseError::InvalidFieldValue;
		return false;
	}
	if (!r.readStringU8(outMsg.byName, MAX_PLAYER_NAME_BYTES, outErr))
		return false;
	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}
	outMsg.phase = static_cast<PausePhase>(phase);
	outMsg.notice = static_cast<PauseNotice>(notice);
	outErr = ParseError::Ok;
	return true;
}

// TheSuperHackers @feature QA 2026-12-17 End of match (v15). Payload: u8 outcome, u32 serverFrame, u8-length winners.
bool encodeMatchResult(const MatchResult& msg, std::vector<uint8_t>& outFrame)
{
	if (msg.winners.size() > MAX_MATCH_WINNERS_BYTES)
		return false;
	if (msg.outcome == MatchOutcome::None || static_cast<uint8_t>(msg.outcome) > MATCH_OUTCOME_LAST)
		return false;

	std::vector<uint8_t> payload;
	payload.reserve(6 + msg.winners.size());
	ByteWriter w(payload);
	w.writeU8(static_cast<uint8_t>(msg.outcome));
	w.writeU32(msg.serverFrame);
	w.writeU8(static_cast<uint8_t>(msg.winners.size()));
	w.writeBytes(msg.winners.data(), msg.winners.size());
	return encodeFrame(WireMsgType::MatchResult, payload, outFrame);
}

bool parseMatchResult(const uint8_t* payload, size_t len, MatchResult& outMsg, ParseError& outErr)
{
	outMsg = MatchResult{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}

	ByteReader r(payload, len);
	uint8_t outcome = 0;
	if (!r.readU8(outcome) || !r.readU32(outMsg.serverFrame))
	{
		outErr = ParseError::Truncated;
		return false;
	}
	if (outcome == 0 || outcome > MATCH_OUTCOME_LAST)
	{
		outErr = ParseError::InvalidFieldValue;
		return false;
	}
	if (!r.readStringU8(outMsg.winners, MAX_MATCH_WINNERS_BYTES, outErr))
		return false;
	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}
	outMsg.outcome = static_cast<MatchOutcome>(outcome);
	outErr = ParseError::Ok;
	return true;
}

// TheSuperHackers @feature QA 2026-12-20 Score screen totals. Payload: u8 count, then per player u8 index, 12 x i32, u8-length name.
bool encodeMatchScores(const MatchScores& msg, std::vector<uint8_t>& outFrame, WireMsgType type)
{
	if (msg.players.size() > MAX_MATCH_SCORE_PLAYERS)
		return false;
	std::vector<uint8_t> payload;
	payload.reserve(1 + msg.players.size() * (1 + 4 * MATCH_SCORE_FIELDS));
	ByteWriter w(payload);
	w.writeU8(static_cast<uint8_t>(msg.players.size()));
	for (const MatchScoreEntry& e : msg.players)
		if (e.name.size() > MAX_MATCH_SCORE_NAME_BYTES)
			return false;
	for (const MatchScoreEntry& e : msg.players)
	{
		w.writeU8(e.playerIndex);
		for (size_t i = 0; i < MATCH_SCORE_FIELDS; ++i)
			w.writeU32(static_cast<uint32_t>(e.values[i]));
		w.writeU8(static_cast<uint8_t>(e.name.size()));
		w.writeBytes(e.name.data(), e.name.size());
	}
	return encodeFrame(type, payload, outFrame);
}

bool encodeReplayChunk(const ReplayChunk& msg, std::vector<uint8_t>& outFrame)
{
	if (msg.bytes.empty() || msg.bytes.size() > MAX_REPLAY_CHUNK_BYTES || msg.totalBytes > MAX_REPLAY_BYTES ||
		msg.offset > msg.totalBytes || msg.bytes.size() > msg.totalBytes - msg.offset)
		return false;
	std::vector<uint8_t> payload;
	payload.reserve(8 + msg.bytes.size());
	ByteWriter w(payload);
	w.writeU32(msg.totalBytes);
	w.writeU32(msg.offset);
	w.writeBytes(msg.bytes.data(), msg.bytes.size());
	return encodeFrame(WireMsgType::ReplayData, payload, outFrame);
}

bool parseReplayChunk(const uint8_t* payload, size_t len, ReplayChunk& outMsg, ParseError& outErr)
{
	outMsg = ReplayChunk{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload || len <= 8)
	{
		outErr = ParseError::Truncated;
		return false;
	}
	ByteReader r(payload, len);
	r.readU32(outMsg.totalBytes);
	r.readU32(outMsg.offset);
	const size_t count = len - 8;
	if (outMsg.totalBytes > MAX_REPLAY_BYTES || outMsg.offset > outMsg.totalBytes || count > outMsg.totalBytes - outMsg.offset)
	{
		outErr = ParseError::InvalidFieldValue;
		return false;
	}
	outMsg.bytes.assign(payload + 8, payload + len);
	outErr = ParseError::Ok;
	return true;
}

bool parseMatchScores(const uint8_t* payload, size_t len, MatchScores& outMsg, ParseError& outErr)
{
	outMsg = MatchScores{};
	if (len > MAX_PAYLOAD_BYTES)
	{
		outErr = ParseError::OversizedPayload;
		return false;
	}
	if (!payload)
	{
		outErr = ParseError::Truncated;
		return false;
	}
	ByteReader r(payload, len);
	uint8_t count = 0;
	if (!r.readU8(count))
	{
		outErr = ParseError::Truncated;
		return false;
	}
	if (count > MAX_MATCH_SCORE_PLAYERS)
	{
		outErr = ParseError::InvalidFieldValue;
		return false;
	}
	outMsg.players.resize(count);
	for (MatchScoreEntry& e : outMsg.players)
	{
		if (!r.readU8(e.playerIndex))
		{
			outErr = ParseError::Truncated;
			return false;
		}
		for (size_t i = 0; i < MATCH_SCORE_FIELDS; ++i)
		{
			uint32_t v = 0;
			if (!r.readU32(v))
			{
				outErr = ParseError::Truncated;
				return false;
			}
			e.values[i] = static_cast<int32_t>(v);
		}
		if (!r.readStringU8(e.name, MAX_MATCH_SCORE_NAME_BYTES, outErr))
			return false;
	}
	if (r.remaining() != 0)
	{
		outErr = ParseError::TrailingBytes;
		return false;
	}
	outErr = ParseError::Ok;
	return true;
}

} // namespace Net
