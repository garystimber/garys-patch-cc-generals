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

// TheSuperHackers @feature S2-02 Unit tests for wire protocol v1 parser (truncated, oversized, garbage).

#include "GameNetwork/Net/NetProtocol.h"
#include "GameNetwork/Net/PresentationTrack.h"
#include "GameNetwork/Net/PlaybackQueue.h"
#include "GameNetwork/Net/MotionSample.h"
#include "GameNetwork/Net/SnapshotCodec.h"
#include "GameNetwork/Net/EventCodec.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

namespace
{

int g_failures = 0;

#define EXPECT_TRUE(cond) 	do { 		if (!(cond)) { 			std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); 			++g_failures; 		} 	} while (0)

#define EXPECT_EQ(a, b) 	do { 		if (!((a) == (b))) { 			std::printf("FAIL %s:%d: %s != %s\n", __FILE__, __LINE__, #a, #b); 			++g_failures; 		} 	} while (0)

void testFrameBounds()
{
	Net::FrameView fv;
	Net::ParseError err = Net::ParseError::Ok;

	// Null / empty / short headers
	EXPECT_TRUE(!Net::parseFrame(nullptr, 0, fv, err));
	EXPECT_EQ(err, Net::ParseError::Truncated);

	EXPECT_TRUE(!Net::parseFrame(nullptr, 5, fv, err));
	EXPECT_EQ(err, Net::ParseError::NullInput);

	uint8_t short1[1] = { 1 };
	EXPECT_TRUE(!Net::parseFrame(short1, sizeof(short1), fv, err));
	EXPECT_EQ(err, Net::ParseError::Truncated);

	uint8_t short2[2] = { 1, 0 };
	EXPECT_TRUE(!Net::parseFrame(short2, sizeof(short2), fv, err));
	EXPECT_EQ(err, Net::ParseError::Truncated);

	// Valid empty payload frame
	uint8_t emptyFrame[3] = { static_cast<uint8_t>(Net::WireMsgType::HandshakeAccept), 0, 0 };
	EXPECT_TRUE(Net::parseFrame(emptyFrame, sizeof(emptyFrame), fv, err));
	EXPECT_EQ(err, Net::ParseError::Ok);
	EXPECT_EQ(fv.length, 0);

	// Oversized payload length (> 4096)
	uint8_t oversized[3] = { 10, 0x01, 0x10 }; // length = 4097
	EXPECT_TRUE(!Net::parseFrame(oversized, sizeof(oversized), fv, err));
	EXPECT_EQ(err, Net::ParseError::OversizedPayload);

	// Truncated payload (declares 10, only 4 bytes follow)
	uint8_t trunc[7] = { 10, 10, 0, 1, 2, 3, 4 };
	EXPECT_TRUE(!Net::parseFrame(trunc, sizeof(trunc), fv, err));
	EXPECT_EQ(err, Net::ParseError::Truncated);

	// Trailing garbage (declares 2, 3 bytes follow)
	uint8_t trailing[6] = { 10, 2, 0, 1, 2, 3 };
	EXPECT_TRUE(!Net::parseFrame(trailing, sizeof(trailing), fv, err));
	EXPECT_EQ(err, Net::ParseError::TrailingBytes);

	// Encoder rejects > 4096 payload for non-Snapshot types
	std::vector<uint8_t> big(Net::MAX_PAYLOAD_BYTES + 1, 0xAB);
	std::vector<uint8_t> out;
	EXPECT_TRUE(!Net::encodeFrame(Net::WireMsgType::UserCmd, big, out));

	// TheSuperHackers @feature S3-03 Snapshot wire type uses u32 length (5-byte header) up to 512 KB.
	uint8_t shortSnap[4] = { static_cast<uint8_t>(Net::WireMsgType::Snapshot), 0, 0, 0 };
	EXPECT_TRUE(!Net::parseFrame(shortSnap, sizeof(shortSnap), fv, err));
	EXPECT_EQ(err, Net::ParseError::Truncated);

	std::vector<uint8_t> snapPayload(70000, 0x5A); // > 64 KB, < 512 KB
	EXPECT_TRUE(Net::encodeFrame(Net::WireMsgType::Snapshot, snapPayload, out));
	EXPECT_EQ(out.size(), Net::SNAPSHOT_FRAME_HEADER_BYTES + snapPayload.size());
	EXPECT_TRUE(Net::parseFrame(out.data(), out.size(), fv, err));
	EXPECT_EQ(err, Net::ParseError::Ok);
	EXPECT_EQ(fv.type, Net::WireMsgType::Snapshot);
	EXPECT_EQ(fv.length, static_cast<uint32_t>(snapPayload.size()));
	EXPECT_EQ(fv.payload[0], 0x5A);
	EXPECT_EQ(fv.payload[snapPayload.size() - 1], 0x5A);

	std::vector<uint8_t> tooBigSnap(Net::MAX_SNAPSHOT_PAYLOAD_BYTES + 1, 0xCC);
	EXPECT_TRUE(!Net::encodeFrame(Net::WireMsgType::Snapshot, tooBigSnap, out));

	uint8_t oversizedSnapHdr[5] = {
		static_cast<uint8_t>(Net::WireMsgType::Snapshot),
		0x01, 0x00, 0x08, 0x00 // 524289 (> 512 KB)
	};
	EXPECT_TRUE(!Net::parseFrame(oversizedSnapHdr, sizeof(oversizedSnapHdr), fv, err));
	EXPECT_EQ(err, Net::ParseError::OversizedPayload);
}

void testHandshakeRoundTripAndErrors()
{
	// HandshakeRequest
	Net::HandshakeRequest req;
	req.protocolVersion = Net::PROTOCOL_VERSION;
	req.requestedSlot = 1;
	req.playerName = "CommanderAlpha";

	std::vector<uint8_t> frame;
	EXPECT_TRUE(Net::encodeHandshakeRequest(req, frame));

	Net::FrameView fv;
	Net::ParseError err = Net::ParseError::Ok;
	EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
	EXPECT_EQ(fv.type, Net::WireMsgType::HandshakeRequest);

	Net::HandshakeRequest parsed;
	EXPECT_TRUE(Net::parseHandshakeRequest(fv.payload, fv.length, parsed, err));
	EXPECT_EQ(parsed.protocolVersion, Net::PROTOCOL_VERSION);
	EXPECT_EQ(parsed.requestedSlot, 1);
	EXPECT_EQ(parsed.playerName, "CommanderAlpha");

	// Truncate every possible prefix of payload
	for (size_t cut = 0; cut < fv.length; ++cut)
	{
		Net::HandshakeRequest tmp;
		EXPECT_TRUE(!Net::parseHandshakeRequest(fv.payload, cut, tmp, err));
	}

	// Trailing byte rejected
	std::vector<uint8_t> withExtra(fv.payload, fv.payload + fv.length);
	withExtra.push_back(0x99);
	EXPECT_TRUE(!Net::parseHandshakeRequest(withExtra.data(), withExtra.size(), parsed, err));
	EXPECT_EQ(err, Net::ParseError::TrailingBytes);

	// Oversized name rejected
	Net::HandshakeRequest badName = req;
	badName.playerName.assign(Net::MAX_PLAYER_NAME_BYTES + 1, 'x');
	EXPECT_TRUE(!Net::encodeHandshakeRequest(badName, frame));

	// HandshakeAccept round-trip
	Net::HandshakeAccept acc{ Net::PROTOCOL_VERSION, 2, 2, 4 };
	EXPECT_TRUE(Net::encodeHandshakeAccept(acc, frame));
	EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
	Net::HandshakeAccept accOut;
	EXPECT_TRUE(Net::parseHandshakeAccept(fv.payload, fv.length, accOut, err));
	EXPECT_EQ(accOut.assignedSlot, 2);
	EXPECT_EQ(accOut.playerIndex, 2);
	EXPECT_EQ(accOut.totalSlots, 4);

	// HandshakeReject round-trip
	Net::HandshakeReject rej{ Net::PROTOCOL_VERSION, Net::RejectReason::VersionMismatch, "bad version" };
	EXPECT_TRUE(Net::encodeHandshakeReject(rej, frame));
	EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
	Net::HandshakeReject rejOut;
	EXPECT_TRUE(Net::parseHandshakeReject(fv.payload, fv.length, rejOut, err));
	EXPECT_EQ(rejOut.reasonCode, Net::RejectReason::VersionMismatch);
	EXPECT_EQ(rejOut.reason, "bad version");

	// MatchStart round-trip
	Net::MatchStart ms;
	ms.seed = 777u;
	ms.slotCount = 2u;
	ms.dataHash = 0x12345678u;
	ms.mapCRC = 0xAABBCCDDu;
	ms.mapSize = 4096u;
	ms.mapName = "Maps\\Tournament Desert\\Tournament Desert.map";
	ms.slots.push_back(Net::MatchStartSlot{ 1u, 3, 0 });
	ms.slots.push_back(Net::MatchStartSlot{ 5u, 2, -1 });
	EXPECT_TRUE(Net::encodeMatchStart(ms, frame));
	EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
	Net::MatchStart msOut;
	EXPECT_TRUE(Net::parseMatchStart(fv.payload, fv.length, msOut, err));
	EXPECT_EQ(msOut.seed, 777u);
	EXPECT_EQ(msOut.slotCount, 2u);
	EXPECT_EQ(msOut.dataHash, 0x12345678u);
	EXPECT_EQ(msOut.mapCRC, 0xAABBCCDDu);
	EXPECT_EQ(msOut.mapSize, 4096u);
	EXPECT_EQ(msOut.mapName, ms.mapName);
	EXPECT_EQ(msOut.slots.size(), 2u);
	EXPECT_EQ(msOut.slots[0].playerTemplate, 3);
	EXPECT_EQ(msOut.slots[1].teamNumber, -1);
}

void testUserCmdAllArgTypesAndLimits()
{
	Net::UserCmd cmd;
	cmd.clientSeq = 42;
	cmd.clientFrameHint = 1234;
	cmd.msgType = Net::NET_MSG_TYPE_MIN; // 1001
	cmd.args.push_back(Net::UserCmdArg::makeInt(-123456));
	cmd.args.push_back(Net::UserCmdArg::makeReal(3.25f));
	cmd.args.push_back(Net::UserCmdArg::makeBool(true));
	cmd.args.push_back(Net::UserCmdArg::makeObjectID(9001u));
	cmd.args.push_back(Net::UserCmdArg::makeDrawableID(77u));
	cmd.args.push_back(Net::UserCmdArg::makeTeamID(3u));
	cmd.args.push_back(Net::UserCmdArg::makeLocation(100.5f, 200.25f, 12.0f));
	cmd.args.push_back(Net::UserCmdArg::makePixel(640, 480));
	cmd.args.push_back(Net::UserCmdArg::makePixelRegion(10, 20, 300, 400));
	cmd.args.push_back(Net::UserCmdArg::makeTimestamp(999999u));
	cmd.args.push_back(Net::UserCmdArg::makeWideChar(0x0041u));

	std::vector<uint8_t> frame;
	EXPECT_TRUE(Net::encodeUserCmd(cmd, frame));

	Net::FrameView fv;
	Net::ParseError err = Net::ParseError::Ok;
	EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
	EXPECT_EQ(fv.type, Net::WireMsgType::UserCmd);

	Net::UserCmd out;
	EXPECT_TRUE(Net::parseUserCmd(fv.payload, fv.length, out, err));
	EXPECT_EQ(out.clientSeq, 42u);
	EXPECT_EQ(out.clientFrameHint, 1234u);
	EXPECT_EQ(out.msgType, Net::NET_MSG_TYPE_MIN);
	EXPECT_EQ(out.args.size(), 11u);
	EXPECT_EQ(out.args[0].data.integer, -123456);
	EXPECT_TRUE(std::fabs(out.args[1].data.real - 3.25f) < 1e-6f);
	EXPECT_EQ(out.args[2].data.boolean, true);
	EXPECT_EQ(out.args[3].data.objectID, 9001u);
	EXPECT_EQ(out.args[4].data.drawableID, 77u);
	EXPECT_EQ(out.args[5].data.teamID, 3u);
	EXPECT_TRUE(std::fabs(out.args[6].data.location.x - 100.5f) < 1e-6f);
	EXPECT_TRUE(std::fabs(out.args[6].data.location.y - 200.25f) < 1e-6f);
	EXPECT_TRUE(std::fabs(out.args[6].data.location.z - 12.0f) < 1e-6f);
	EXPECT_EQ(out.args[7].data.pixel.x, 640);
	EXPECT_EQ(out.args[7].data.pixel.y, 480);
	EXPECT_EQ(out.args[8].data.pixelRegion.loX, 10);
	EXPECT_EQ(out.args[8].data.pixelRegion.hiY, 400);
	EXPECT_EQ(out.args[9].data.timestamp, 999999u);
	EXPECT_EQ(out.args[10].data.wideChar, 0x0041u);

	// Truncate every single prefix length of UserCmd payload
	for (size_t cut = 0; cut < fv.length; ++cut)
	{
		Net::UserCmd tmp;
		EXPECT_TRUE(!Net::parseUserCmd(fv.payload, cut, tmp, err));
		EXPECT_EQ(err, Net::ParseError::Truncated);
	}

	// Trailing byte rejected
	std::vector<uint8_t> withExtra(fv.payload, fv.payload + fv.length);
	withExtra.push_back(0x00);
	EXPECT_TRUE(!Net::parseUserCmd(withExtra.data(), withExtra.size(), out, err));
	EXPECT_EQ(err, Net::ParseError::TrailingBytes);

	// Message type boundaries: debug range ALWAYS rejected
	const uint16_t badTypes[] = { 0, 1, 999, 1000, 1900, 1901, 1950, 1999, 2000, 65535 };
	for (uint16_t bt : badTypes)
	{
		Net::UserCmd badCmd;
		badCmd.msgType = bt;
		EXPECT_TRUE(!Net::encodeUserCmd(badCmd, frame));

		// Also craft raw payload to ensure parser rejects it
		std::vector<uint8_t> raw(11, 0);
		raw[8] = static_cast<uint8_t>(bt & 0xFFu);
		raw[9] = static_cast<uint8_t>((bt >> 8) & 0xFFu);
		raw[10] = 0; // argCount = 0
		EXPECT_TRUE(!Net::parseUserCmd(raw.data(), raw.size(), out, err));
		EXPECT_EQ(err, Net::ParseError::InvalidMsgType);
	}

	// Valid boundary msgTypes
	for (uint16_t gt : { uint16_t(1001), uint16_t(1899) })
	{
		Net::UserCmd okCmd;
		okCmd.msgType = gt;
		EXPECT_TRUE(Net::encodeUserCmd(okCmd, frame));
		EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
		EXPECT_TRUE(Net::parseUserCmd(fv.payload, fv.length, out, err));
		EXPECT_EQ(out.msgType, gt);
	}

	// argCount == 64 succeeds, argCount == 65 rejected
	Net::UserCmd maxArgs;
	maxArgs.msgType = 1001;
	for (int i = 0; i < 64; ++i)
		maxArgs.args.push_back(Net::UserCmdArg::makeInt(i));
	EXPECT_TRUE(Net::encodeUserCmd(maxArgs, frame));
	EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
	EXPECT_TRUE(Net::parseUserCmd(fv.payload, fv.length, out, err));
	EXPECT_EQ(out.args.size(), 64u);

	maxArgs.args.push_back(Net::UserCmdArg::makeInt(64));
	EXPECT_TRUE(!Net::encodeUserCmd(maxArgs, frame));

	// Raw argCount = 65 rejected by parser
	std::vector<uint8_t> rawTooMany(11, 0);
	rawTooMany[8] = static_cast<uint8_t>(1001 & 0xFFu);
	rawTooMany[9] = static_cast<uint8_t>((1001 >> 8) & 0xFFu);
	rawTooMany[10] = 65;
	EXPECT_TRUE(!Net::parseUserCmd(rawTooMany.data(), rawTooMany.size(), out, err));
	EXPECT_EQ(err, Net::ParseError::TooManyArgs);

	// Invalid argType rejected
	std::vector<uint8_t> rawBadArg = { 0,0,0,0, 0,0,0,0, static_cast<uint8_t>(1001 & 0xFFu), static_cast<uint8_t>(1001 >> 8), 1, 99 };
	EXPECT_TRUE(!Net::parseUserCmd(rawBadArg.data(), rawBadArg.size(), out, err));
	EXPECT_EQ(err, Net::ParseError::InvalidArgType);

	// Invalid boolean value (2) rejected
	std::vector<uint8_t> rawBadBool = { 0,0,0,0, 0,0,0,0, static_cast<uint8_t>(1001 & 0xFFu), static_cast<uint8_t>(1001 >> 8), 1, static_cast<uint8_t>(Net::UserCmdArgType::Boolean), 2 };
	EXPECT_TRUE(!Net::parseUserCmd(rawBadBool.data(), rawBadBool.size(), out, err));
	EXPECT_EQ(err, Net::ParseError::InvalidBoolValue);

	// Oversized raw UserCmd payload rejected
	std::vector<uint8_t> oversizedPayload(Net::MAX_PAYLOAD_BYTES + 1, 0);
	EXPECT_TRUE(!Net::parseUserCmd(oversizedPayload.data(), oversizedPayload.size(), out, err));
	EXPECT_EQ(err, Net::ParseError::OversizedPayload);
}

void testGarbageFuzz()
{
	uint32_t rng = 0x12345678u;
	auto nextU32 = [&rng]() -> uint32_t {
		rng ^= rng << 13;
		rng ^= rng >> 17;
		rng ^= rng << 5;
		return rng;
	};

	std::vector<uint8_t> buf;
	for (int iter = 0; iter < 5000; ++iter)
	{
		const size_t len = nextU32() % 512;
		buf.resize(len);
		for (size_t i = 0; i < len; ++i)
			buf[i] = static_cast<uint8_t>(nextU32() & 0xFFu);

		Net::FrameView fv;
		Net::ParseError err = Net::ParseError::Ok;
		if (Net::parseFrame(buf.data(), buf.size(), fv, err))
		{
			EXPECT_EQ(fv.length + Net::FRAME_HEADER_BYTES, buf.size());
			Net::UserCmd uc;
			if (Net::parseUserCmd(fv.payload, fv.length, uc, err))
			{
				EXPECT_TRUE(Net::isValidNetworkMsgType(uc.msgType));
				EXPECT_TRUE(uc.args.size() <= Net::MAX_USERCMD_ARGS);
			}
			Net::HandshakeRequest hr;
			Net::parseHandshakeRequest(fv.payload, fv.length, hr, err);
		}
	}
}

} // namespace

// TheSuperHackers @feature S3-01 Unit tests for BitWriter/BitReader, quantizers, and snapshot codec.
void testBitWriterReaderRoundTrip()
{
	std::vector<uint8_t> buf;
	Net::BitWriter w(buf);
	w.writeBit(true);
	w.writeBit(false);
	w.writeBits(0x15u, 5);
	w.writeBits(0x1FFu, 9);
	w.writeU16(0xBEEFu);
	w.writeU32(0xDEADBEEFu);
	w.writeU64(0x0123456789ABCDEFull);
	w.writeSigned(0, 18);
	w.writeSigned(-1, 18);
	w.writeSigned(Net::POS_XY_MIN_Q, 18);
	w.writeSigned(Net::POS_XY_MAX_Q, 18);
	w.writeSigned(Net::POS_Z_MIN_Q, 14);
	w.writeSigned(Net::POS_Z_MAX_Q, 14);
	w.writeSigned(-1, 1);
	w.writeSigned(0, 1);
	w.writeSigned(std::numeric_limits<int32_t>::min(), 32);
	w.writeSigned(std::numeric_limits<int32_t>::max(), 32);

	const uint32_t varVals[] = { 0u, 1u, 127u, 128u, 16383u, 16384u, 2097151u, 2097152u, 268435455u, 268435456u, 0xFFFFFFFFu };
	for (uint32_t v : varVals)
		w.writeVarUint(v);

	Net::BitReader r(buf.data(), buf.size());
	bool b0 = false, b1 = true;
	uint64_t u5 = 0, u9 = 0, u64 = 0;
	uint16_t u16 = 0;
	uint32_t u32 = 0;
	int32_t s = 0;

	EXPECT_TRUE(r.readBit(b0) && b0 == true);
	EXPECT_TRUE(r.readBit(b1) && b1 == false);
	EXPECT_TRUE(r.readBits(5, u5) && u5 == 0x15u);
	EXPECT_TRUE(r.readBits(9, u9) && u9 == 0x1FFu);
	EXPECT_TRUE(r.readU16(u16) && u16 == 0xBEEFu);
	EXPECT_TRUE(r.readU32(u32) && u32 == 0xDEADBEEFu);
	EXPECT_TRUE(r.readU64(u64) && u64 == 0x0123456789ABCDEFull);
	EXPECT_TRUE(r.readSigned(18, s) && s == 0);
	EXPECT_TRUE(r.readSigned(18, s) && s == -1);
	EXPECT_TRUE(r.readSigned(18, s) && s == Net::POS_XY_MIN_Q);
	EXPECT_TRUE(r.readSigned(18, s) && s == Net::POS_XY_MAX_Q);
	EXPECT_TRUE(r.readSigned(14, s) && s == Net::POS_Z_MIN_Q);
	EXPECT_TRUE(r.readSigned(14, s) && s == Net::POS_Z_MAX_Q);
	EXPECT_TRUE(r.readSigned(1, s) && s == -1);
	EXPECT_TRUE(r.readSigned(1, s) && s == 0);
	EXPECT_TRUE(r.readSigned(32, s) && s == std::numeric_limits<int32_t>::min());
	EXPECT_TRUE(r.readSigned(32, s) && s == std::numeric_limits<int32_t>::max());

	for (uint32_t expected : varVals)
	{
		uint32_t got = 0;
		EXPECT_TRUE(r.readVarUint(got));
		EXPECT_EQ(got, expected);
	}
	EXPECT_TRUE(!r.failed());
	EXPECT_TRUE(r.remainingBits() < 8u);
}

void testBitReaderTruncationAndOverflow()
{
	// Null input with nonzero size fails
	Net::BitReader rNull(nullptr, 4);
	EXPECT_TRUE(rNull.failed());
	uint64_t tmp = 0;
	EXPECT_TRUE(!rNull.readBits(1, tmp));

	// Empty buffer fails on any non-zero read
	uint8_t dummy = 0;
	Net::BitReader rEmpty(&dummy, 0);
	EXPECT_TRUE(!rEmpty.readBits(1, tmp));
	EXPECT_TRUE(rEmpty.failed());

	// Invalid bit counts fail
	uint8_t bytes8[8] = {};
	{
		Net::BitReader r(bytes8, sizeof(bytes8));
		EXPECT_TRUE(!r.readBits(-1, tmp));
	}
	{
		Net::BitReader r(bytes8, sizeof(bytes8));
		EXPECT_TRUE(!r.readBits(65, tmp));
	}
	{
		Net::BitReader r(bytes8, sizeof(bytes8));
		int32_t s = 0;
		EXPECT_TRUE(!r.readSigned(0, s));
	}
	{
		Net::BitReader r(bytes8, sizeof(bytes8));
		int32_t s = 0;
		EXPECT_TRUE(!r.readSigned(33, s));
	}

	// Varint truncation (continuation bit set with no next byte)
	{
		uint8_t truncVar[2] = { 0x80u, 0x80u };
		Net::BitReader r(truncVar, sizeof(truncVar));
		uint32_t v = 0;
		EXPECT_TRUE(!r.readVarUint(v));
		EXPECT_TRUE(r.failed());
	}

	// Varint 32-bit overflow: 5th byte has value 0x10 (bit 32 set)
	{
		uint8_t overVar[5] = { 0x80u, 0x80u, 0x80u, 0x80u, 0x10u };
		Net::BitReader r(overVar, sizeof(overVar));
		uint32_t v = 0;
		EXPECT_TRUE(!r.readVarUint(v));
		EXPECT_TRUE(r.failed());
	}

	// Varint 32-bit overflow: 6 bytes (continuation bit set on 5th byte)
	{
		uint8_t sixVar[6] = { 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0x8Fu, 0x01u };
		Net::BitReader r(sixVar, sizeof(sixVar));
		uint32_t v = 0;
		EXPECT_TRUE(!r.readVarUint(v));
		EXPECT_TRUE(r.failed());
	}
}

void testQuantizersAndClamping()
{
	// PosXY: 0.125 resolution, [-16384, +16383.875]
	bool clamped = false;
	int32_t q = Net::quantizePosXY(1234.5f, &clamped);
	EXPECT_TRUE(!clamped);
	EXPECT_TRUE(std::fabs(Net::dequantizePosXY(q) - 1234.5f) < 0.001f);

	clamped = false;
	q = Net::quantizePosXY(-50000.0f, &clamped);
	EXPECT_TRUE(clamped);
	EXPECT_EQ(q, Net::POS_XY_MIN_Q);

	clamped = false;
	q = Net::quantizePosXY(50000.0f, &clamped);
	EXPECT_TRUE(clamped);
	EXPECT_EQ(q, Net::POS_XY_MAX_Q);

	clamped = false;
	q = Net::quantizePosXY(std::numeric_limits<float>::quiet_NaN(), &clamped);
	EXPECT_TRUE(clamped);
	EXPECT_EQ(q, 0);

	// PosZ: 0.25 resolution, [-2048, +2047.75]
	clamped = false;
	q = Net::quantizePosZ(42.25f, &clamped);
	EXPECT_TRUE(!clamped);
	EXPECT_TRUE(std::fabs(Net::dequantizePosZ(q) - 42.25f) < 0.001f);

	clamped = false;
	q = Net::quantizePosZ(-9999.0f, &clamped);
	EXPECT_TRUE(clamped);
	EXPECT_EQ(q, Net::POS_Z_MIN_Q);

	clamped = false;
	q = Net::quantizePosZ(9999.0f, &clamped);
	EXPECT_TRUE(clamped);
	EXPECT_EQ(q, Net::POS_Z_MAX_Q);

	// Orientation: 0..511
	clamped = false;
	const float pi = 3.14159265358979323846f;
	EXPECT_EQ(Net::quantizeAngle(0.0f, &clamped), 0u);
	EXPECT_TRUE(!clamped);
	EXPECT_EQ(Net::quantizeAngle(pi, &clamped), 256u);
	EXPECT_EQ(Net::quantizeAngle(-pi * 0.5f, &clamped), 384u);
	EXPECT_EQ(Net::quantizeAngle(2.0f * pi, &clamped), 0u);
	clamped = false;
	EXPECT_EQ(Net::quantizeAngle(std::numeric_limits<float>::infinity(), &clamped), 0u);
	EXPECT_TRUE(clamped);

	// Health
	clamped = false;
	EXPECT_EQ(Net::quantizeHealth(450.6f, &clamped), 451u);
	EXPECT_TRUE(!clamped);
	clamped = false;
	EXPECT_EQ(Net::quantizeHealth(-10.0f, &clamped), 0u);
	EXPECT_TRUE(clamped);

	// Construction 0..100
	clamped = false;
	EXPECT_EQ(Net::quantizeConstructionPercent(75.4f, &clamped), 75u);
	EXPECT_TRUE(!clamped);
	clamped = false;
	EXPECT_EQ(Net::quantizeConstructionPercent(-5.0f, &clamped), 0u);
	EXPECT_TRUE(clamped);
	clamped = false;
	EXPECT_EQ(Net::quantizeConstructionPercent(150.0f, &clamped), 100u);
	EXPECT_TRUE(clamped);

	// Owner 0..15 & Veterancy 0..3
	clamped = false;
	EXPECT_EQ(Net::quantizeOwner(15, &clamped), 15u);
	EXPECT_TRUE(!clamped);
	clamped = false;
	EXPECT_EQ(Net::quantizeOwner(16, &clamped), 15u);
	EXPECT_TRUE(clamped);
	clamped = false;
	EXPECT_EQ(Net::quantizeOwner(-1, &clamped), 0u);
	EXPECT_TRUE(clamped);

	clamped = false;
	EXPECT_EQ(Net::quantizeVeterancy(3, &clamped), 3u);
	EXPECT_TRUE(!clamped);
	clamped = false;
	EXPECT_EQ(Net::quantizeVeterancy(4, &clamped), 3u);
	EXPECT_TRUE(clamped);
}

void testSnapshotCodecRoundTripAndTruncation()
{
	// Build frame 10 (full)
	std::vector<Net::NetObjectState> f10;
	Net::NetObjectState o1;
	o1.objectID = 10;
	o1.templateID = 42;
	o1.posX = Net::quantizePosXY(500.25f);
	o1.posY = Net::quantizePosXY(1200.5f);
	o1.posZ = Net::quantizePosZ(15.0f);
	o1.orientation = 128;
	o1.health = 500;
	o1.maxHealth = 500;
	o1.statusBits = 0x0000100000000005ull;
	o1.modelCondLo = 0x1122334455667788ull;
	o1.modelCondHi = 0x0000000000AABBCCull;
	o1.constructionPercent = 100;
	o1.ownerPlayerIndex = 2;
	o1.veterancy = 1;
	o1.containedBy = 0;
	o1.rally={true,-345,0,129};
	o1.supplyBoxes = 400;
	o1.timers={{0,130,100},{78,0,255},{99,UINT32_MAX,254}};
	EXPECT_EQ(o1.timers[0].deadlineAt(100),130u);
	EXPECT_EQ(o1.timers[1].deadlineAt(100),0u);
	EXPECT_EQ((Net::PowerTimer{78,100,255}.deadlineAt(100)),99u);
	EXPECT_EQ(o1.timers[2].deadlineAt(100),UINT32_MAX);
	o1.objectUpgrades = {0, 31, 32, 511};
	o1.artPose = Net::packJoint(1, -1.25f, .5f);
	o1.motion = Net::MotionSample{-2.5f,3,0,0.125f,-0.25f,0,-1,true}.pack();
	const auto motion = Net::MotionSample::unpack(o1.motion);
	EXPECT_TRUE(motion.vx == -2.5f && motion.vy == 3 && motion.turn == -1 && motion.motive);
	EXPECT_TRUE(motion.ax == 0.125f && motion.ay == -0.25f);
	EXPECT_EQ(motion.pack(), o1.motion);
	EXPECT_EQ(Net::MotionSample{}.pack(), 0u);
	const auto bounds = Net::MotionSample::unpack(Net::MotionSample{999,-999,0,0,0,0,1,false}.pack());
	EXPECT_TRUE(bounds.vx==31.9375f && bounds.vy==-32 && bounds.turn==1 && !bounds.motive);

	Net::NetObjectState o2 = o1;
	o2.objectID = 25;
	o2.templateID = 99;
	o2.posX = Net::quantizePosXY(600.0f);
	o2.containedBy = 10;
	f10.push_back(o1);
	f10.push_back(o2);

	Net::NetPlayerState p10;
	p10.money = 10000;
	p10.powerProduced = 20;
	p10.powerConsumed = 12;
	// TheSuperHackers @fix CTO2 2026-12-13 Mirror remote power and temporary outages.
	p10.grids={{},{},{20,12,0},{0,5,0}};
	auto outage=p10;
	outage.grids[2].outageUntil=100;
	EXPECT_TRUE(outage!=p10);
	EXPECT_TRUE(Net::computeSnapshotStateHash(f10,outage)!=Net::computeSnapshotStateHash(f10,p10));
	p10.rankLevel = 2;
	p10.skillPoints = 925;
	{
		auto xpChanged = p10;
		xpChanged.skillPoints = 926;
		EXPECT_TRUE(xpChanged != p10);
		EXPECT_TRUE(Net::computeSnapshotStateHash(f10, xpChanged) != Net::computeSnapshotStateHash(f10, p10));
	}
	p10.hasRadar = true;
	p10.queues={{10,22,101,43,1,false},{10,0xffff1234u,0,0,0,true}};
	Net::NetPlayerState withoutQueue=p10;
	withoutQueue.queues.clear();
	EXPECT_TRUE(withoutQueue!=p10);
	EXPECT_TRUE(Net::computeSnapshotStateHash(f10,withoutQueue)!=Net::computeSnapshotStateHash(f10,p10));
	Net::NetPlayerState radarOff = p10;
	radarOff.hasRadar = false;
	EXPECT_TRUE(radarOff != p10);
	EXPECT_TRUE(Net::computeSnapshotStateHash(f10,radarOff) != Net::computeSnapshotStateHash(f10,p10));
	p10.sciencePurchasePoints = 1;
	p10.sciences = { 5u, 12u, 33u };

	const uint32_t hash10 = Net::computeSnapshotStateHash(f10, p10);
	std::vector<uint8_t> payload10;
	EXPECT_TRUE(Net::encodeSnapshotPayload(10u, 0u, true, hash10, f10, p10, nullptr, nullptr, payload10));

	uint32_t peekSrv = 0, peekBase = 999;
	EXPECT_TRUE(Net::peekSnapshotFrames(payload10.data(), payload10.size(), peekSrv, peekBase));
	EXPECT_EQ(peekSrv, 10u);
	EXPECT_EQ(peekBase, 0u);

	// Full decode
	std::vector<Net::NetObjectState> clientObjs;
	Net::NetPlayerState clientPlayer;
	Net::SnapshotHeader hdr;
	EXPECT_TRUE(Net::decodeAndApplySnapshotPayload(payload10.data(), payload10.size(), hdr, clientObjs, clientPlayer));
	EXPECT_EQ(hdr.serverFrame, 10u);
	EXPECT_EQ(hdr.baselineFrame, 0u);
	EXPECT_TRUE(hdr.hasHash);
	EXPECT_EQ(hdr.stateHash, hash10);
	EXPECT_EQ(clientPlayer.skillPoints, 925u);
	EXPECT_TRUE(clientPlayer.hasRadar);
	EXPECT_TRUE(clientPlayer.grids==p10.grids);
	EXPECT_TRUE(clientPlayer.queues==p10.queues);
	Net::NetPlayerState invalidQueue=p10;
	invalidQueue.queues[0].percent=101;
	std::vector<uint8_t> invalidPayload;
	EXPECT_TRUE(!Net::encodeSnapshotPayload(10u,0u,true,hash10,f10,invalidQueue,nullptr,nullptr,invalidPayload));
	invalidQueue.queues.resize(Net::MAX_QUEUE_ITEMS+1);
	invalidQueue.queues[0].percent=0;
	EXPECT_TRUE(!Net::encodeSnapshotPayload(10u,0u,true,hash10,f10,invalidQueue,nullptr,nullptr,invalidPayload));
	EXPECT_EQ(Net::computeSnapshotStateHash(clientObjs, clientPlayer), hash10);

	// Truncating any prefix of full snapshot must fail and preserve caller state
	for (size_t cut = 0; cut < payload10.size(); ++cut)
	{
		std::vector<Net::NetObjectState> tmpObjs = clientObjs;
		Net::NetPlayerState tmpPlayer = clientPlayer;
		Net::SnapshotHeader tmpHdr;
		EXPECT_TRUE(!Net::decodeAndApplySnapshotPayload(payload10.data(), cut, tmpHdr, tmpObjs, tmpPlayer));
		EXPECT_EQ(tmpObjs.size(), clientObjs.size());
	}

	// Build frame 12 (delta: update o1, remove o2, create o3, change money)
	std::vector<Net::NetObjectState> f12;
	Net::NetObjectState o1b = o1;
	o1b.motion = 0;
	EXPECT_EQ(Net::diffObjectGroups(o1,o1b),Net::GROUP_MOTION);
	o1b = o1;
	o1b.artPose = 0;
	EXPECT_EQ(Net::diffObjectGroups(o1,o1b),Net::GROUP_ART_POSE);
	o1b.motion = 0;
	EXPECT_EQ(Net::diffObjectGroups(o1,o1b),Net::GROUP_MOTION | Net::GROUP_ART_POSE);
	o1b.objectUpgrades.clear();
	EXPECT_EQ(Net::diffObjectGroups(o1,o1b),Net::GROUP_MOTION | Net::GROUP_ART_POSE | Net::GROUP_UPGRADES);
	auto timerOnly=o1;
	timerOnly.timers[0].progress=254;
	EXPECT_EQ(Net::diffObjectGroups(o1,timerOnly),Net::GROUP_TIMERS);
	auto supplyOnly = o1;
	supplyOnly.supplyBoxes = 0;
	EXPECT_EQ(Net::diffObjectGroups(o1, supplyOnly), Net::GROUP_SUPPLY);
	o1b.supplyBoxes = 0;
	auto rallyOnly=o1;
	rallyOnly.rally={true,0,0,0};
	EXPECT_EQ(Net::diffObjectGroups(o1,rallyOnly),Net::GROUP_RALLY);
	o1b.rally={};
	EXPECT_EQ(Net::diffObjectGroups(o1b,rallyOnly) & Net::GROUP_RALLY,Net::GROUP_RALLY);
	o1b.timers.clear();
	o1b.posX = Net::quantizePosXY(510.0f);
	o1b.health = 450;
	Net::NetObjectState o3 = o1;
	o3.objectID = 40;
	o3.templateID = 7;
	o3.constructionPercent = 50;
	f12.push_back(o1b);
	f12.push_back(o3);

	Net::NetPlayerState p12 = p10;
	p12.grids[3]={10,5,99};
	p12.money = 9500;
	p12.rankLevel = 3;
	p12.skillPoints = 1640;
	p12.sciencePurchasePoints = 0;
	p12.sciences.push_back(42u);
	p12.hasRadar = false;
	p12.queues.clear();

	const uint32_t hash12 = Net::computeSnapshotStateHash(f12, p12);
	std::vector<uint8_t> payload12;
	EXPECT_TRUE(Net::encodeSnapshotPayload(12u, 10u, true, hash12, f12, p12, &f10, &p10, payload12));
	EXPECT_TRUE(payload12.size() < payload10.size());

	EXPECT_TRUE(Net::decodeAndApplySnapshotPayload(payload12.data(), payload12.size(), hdr, clientObjs, clientPlayer));
	EXPECT_EQ(hdr.serverFrame, 12u);
	EXPECT_EQ(hdr.baselineFrame, 10u);
	EXPECT_EQ(clientObjs.size(), 2u);
	EXPECT_EQ(clientObjs[0].objectID, 10u);
	EXPECT_EQ(clientObjs[0].health, 450u);
	EXPECT_EQ(clientObjs[0].supplyBoxes, 0);
	EXPECT_EQ(clientObjs[1].supplyBoxes, 400);
	EXPECT_TRUE(!clientObjs[0].rally.set && clientObjs[1].rally==o1.rally);
	{
		std::vector<uint8_t> scratch;
		auto invalidSupply = f12;
		invalidSupply[0].supplyBoxes = -2;
		EXPECT_TRUE(!Net::encodeSnapshotPayload(12u, 10u, true, hash12, invalidSupply, p12, &f10, &p10, scratch));
		invalidSupply[0].supplyBoxes = 0x01000000;
		EXPECT_TRUE(!Net::encodeSnapshotPayload(12u, 10u, true, hash12, invalidSupply, p12, &f10, &p10, scratch));
	}
	EXPECT_TRUE(clientObjs[0].timers.empty() && clientObjs[1].timers==o1.timers);
	{
		// Mod command centers (e.g. Contra X) carry ~96 SpecialPowerModules; verify >64 timers round-trip cleanly.
		auto many = f12;
		many[0].timers.clear();
		for (uint32_t k = 1; k <= 96; ++k)
			many[0].timers.push_back({k * 2u, k == 96 ? 0u : 500u + k, k == 96 ? uint8_t(255) : uint8_t(k % 255)});
		std::vector<uint8_t> buf;
		const uint32_t hMany = Net::computeSnapshotStateHash(many, p12);
		EXPECT_TRUE(Net::encodeSnapshotPayload(13u, 0u, false, hMany, many, p12, nullptr, nullptr, buf));
		Net::SnapshotHeader hdrMany{};
		std::vector<Net::NetObjectState> decObjs;
		Net::NetPlayerState decPs;
		EXPECT_TRUE(Net::decodeAndApplySnapshotPayload(buf.data(), buf.size(), hdrMany, decObjs, decPs));
		EXPECT_EQ(decObjs[0].timers.size(), 96u);
		EXPECT_TRUE(decObjs[0].timers == many[0].timers);
	}
	{
		auto invalid=f12;
		std::vector<uint8_t> scratch;
		invalid[0].timers={{7,0,0},{7,100,254}};
		EXPECT_TRUE(!Net::encodeSnapshotPayload(12u,10u,true,hash12,invalid,p12,&f10,&p10,scratch));
		invalid[0].timers.resize(Net::MAX_POWER_TIMERS+1);
		EXPECT_TRUE(!Net::encodeSnapshotPayload(12u,10u,true,hash12,invalid,p12,&f10,&p10,scratch));
	}
	EXPECT_TRUE(clientObjs[0].objectUpgrades.empty());
	EXPECT_TRUE(clientObjs[1].objectUpgrades==o1.objectUpgrades);
	for (auto bad : {512, 31}) {
		auto invalid=f12;
		invalid[0].objectUpgrades={31,static_cast<uint16_t>(bad)};
		std::vector<uint8_t> scratch;
		EXPECT_TRUE(!Net::encodeSnapshotPayload(12u,10u,true,hash12,invalid,p12,&f10,&p10,scratch));
	}
	EXPECT_EQ(clientObjs[0].artPose, 0ull);
	EXPECT_EQ(clientObjs[1].artPose, o1.artPose);
	EXPECT_EQ(clientObjs[0].motion, 0u);
	EXPECT_EQ(clientObjs[1].motion, o1.motion);
	EXPECT_EQ(clientObjs[1].objectID, 40u);
	EXPECT_EQ(clientObjs[1].constructionPercent, 50u);
	EXPECT_EQ(clientPlayer.money, 9500u);
	EXPECT_TRUE(clientPlayer.grids==p12.grids);
	EXPECT_EQ(clientPlayer.rankLevel,3u);
	EXPECT_EQ(clientPlayer.skillPoints,1640u);
	EXPECT_EQ(clientPlayer.sciencePurchasePoints,0u);
	EXPECT_TRUE(clientPlayer.sciences==p12.sciences);
	EXPECT_TRUE(!clientPlayer.hasRadar);
	EXPECT_TRUE(clientPlayer.queues.empty());
	EXPECT_EQ(Net::computeSnapshotStateHash(clientObjs, clientPlayer), hash12);

	// SnapshotAck roundtrip + errors
	Net::SnapshotAck ack{ 12345u };
	std::vector<uint8_t> ackFrame;
	EXPECT_TRUE(Net::encodeSnapshotAck(ack, ackFrame));
	Net::FrameView fv;
	Net::ParseError err = Net::ParseError::Ok;
	EXPECT_TRUE(Net::parseFrame(ackFrame.data(), ackFrame.size(), fv, err));
	EXPECT_EQ(fv.type, Net::WireMsgType::SnapshotAck);
	Net::SnapshotAck ackOut;
	EXPECT_TRUE(Net::parseSnapshotAck(fv.payload, fv.length, ackOut, err));
	EXPECT_EQ(ackOut.frame, 12345u);
	EXPECT_TRUE(!Net::parseSnapshotAck(fv.payload, 3, ackOut, err));
	EXPECT_EQ(err, Net::ParseError::Truncated);

	// Snapshot framing allows > 4096 bytes (up to MAX_SNAPSHOT_PAYLOAD_BYTES)
	std::vector<uint8_t> bigSnap(8192, 0x5Au);
	std::vector<uint8_t> bigFrame;
	EXPECT_TRUE(Net::encodeFrame(Net::WireMsgType::Snapshot, bigSnap, bigFrame));
	EXPECT_TRUE(Net::parseFrame(bigFrame.data(), bigFrame.size(), fv, err));
	EXPECT_EQ(fv.type, Net::WireMsgType::Snapshot);
	EXPECT_EQ(fv.length, 8192u);

	// Reject objectID == 0 (INVALID_ID) on the first snapshot record.
	{
		Net::NetObjectState zeroObj = o1;
		zeroObj.objectID = 0;
		std::vector<Net::NetObjectState> zeroList = { zeroObj };
		std::vector<uint8_t> badPayload;
		EXPECT_TRUE(Net::encodeSnapshotPayload(1u, 0u, false, 0u, zeroList, p10, nullptr, nullptr, badPayload));
		std::vector<Net::NetObjectState> decoded;
		Net::NetPlayerState decodedP;
		Net::SnapshotHeader outH{};
		EXPECT_TRUE(!Net::decodeAndApplySnapshotPayload(badPayload.data(), badPayload.size(), outH, decoded, decodedP));
	}

	// Verify -snapRate 30 (1-tick interval) interpolation across the 4-tick render delay window.
	{
		Net::PresentationTrack hiRate;
		for (uint32_t f = 100; f <= 106; ++f)
			hiRate.push(f, {static_cast<float>(f * 10), 0.f, 0.f, 0.f}, false);
		Net::RenderPose p{}, r{};
		EXPECT_TRUE(hiRate.sample(102.5, p, r));
		EXPECT_TRUE(std::fabs(p.x - 1025.f) < 0.01f && std::fabs(r.x - 10.f) < 0.01f);
	}

	// Verify multi-barrel FlashPulses cycles barrel index across rising edges.
	{
		Net::FlashPulses fp;
		fp.observe(1u);
		EXPECT_EQ(fp.activeBarrel(0, 2), 0);
		fp.observe(0u);
		fp.observe(1u);
		EXPECT_EQ(fp.activeBarrel(0, 2), 1);
		fp.observe(0u);
		fp.observe(1u);
		EXPECT_EQ(fp.activeBarrel(0, 2), 0);
	}
}

// TheSuperHackers @feature S3B-01 Unit test for EventCodec and NetStringTable.
void testEventCodecRoundTripAndTruncation()
{
	Net::NetStringTable tbl;
	const uint32_t idFx = tbl.intern("FX_TankExplosion");
	const uint32_t idAudio = tbl.intern("ChinaDozerVoiceMove");
	const uint32_t idEva = tbl.intern("EVA_UnitLost");
	EXPECT_EQ(idFx, 1u);
	EXPECT_EQ(idAudio, 2u);
	EXPECT_EQ(idEva, 3u);
	EXPECT_EQ(tbl.intern("FX_TankExplosion"), 1u);

	std::vector<Net::NetStringDef> initDefs;
	tbl.exportRange(0u, initDefs);
	EXPECT_EQ(initDefs.size(), 3u);

	std::vector<uint8_t> tblPayload;
	EXPECT_TRUE(Net::encodeStringTablePayload(initDefs, tblPayload));
	std::vector<Net::NetStringDef> decodedDefs;
	EXPECT_TRUE(Net::decodeStringTablePayload(tblPayload.data(), tblPayload.size(), decodedDefs));
	EXPECT_EQ(decodedDefs.size(), 3u);
	EXPECT_EQ(decodedDefs[0].name, std::string("FX_TankExplosion"));
	EXPECT_EQ(decodedDefs[2].name, std::string("EVA_UnitLost"));

	// Incremental string def + batch of events
	const uint32_t idRadar = tbl.intern("RADAR_EVENT_UNDER_ATTACK");
	std::vector<Net::NetStringDef> incDefs;
	tbl.exportRange(3u, incDefs);
	EXPECT_EQ(incDefs.size(), 1u);

	std::vector<Net::NetEvent> evs;
	Net::NetEvent e1;
	e1.frame = 120;
	e1.kind = Net::NetEventKind::FX;
	e1.nameId = idFx;
	e1.hasPosition = true;
	e1.posX = Net::quantizePosXY(512.25f);
	e1.posY = Net::quantizePosXY(1024.5f);
	e1.posZ = Net::quantizePosZ(12.0f);
	e1.hasObjectId = true;
	e1.objectId = 42;
	e1.audience = Net::NetEventAudience::POSITIONAL;
	evs.push_back(e1);

	Net::NetEvent e2;
	e2.frame = 122;
	e2.kind = Net::NetEventKind::EVA;
	e2.nameId = idEva;
	e2.audience = Net::NetEventAudience::OWNER;
	e2.player = 3;
	evs.push_back(e2);

	Net::NetEvent e3;
	e3.frame = 122;
	e3.kind = Net::NetEventKind::RADAR;
	e3.nameId = idRadar;
	e3.hasPosition = true;
	e3.posX = Net::quantizePosXY(100.0f);
	e3.posY = Net::quantizePosXY(200.0f);
	e3.posZ = Net::quantizePosZ(0.0f);
	e3.audience = Net::NetEventAudience::ALLIES;
	e3.player = 2;
	evs.push_back(e3);

	std::vector<uint8_t> batchPayload;
	EXPECT_TRUE(Net::encodeEventBatchPayload(incDefs, evs, batchPayload));
	std::vector<uint8_t> batchFrame;
	EXPECT_TRUE(Net::encodeFrame(Net::WireMsgType::EventBatch, batchPayload, batchFrame));
	Net::FrameView fv;
	Net::ParseError err = Net::ParseError::Ok;
	EXPECT_TRUE(Net::parseFrame(batchFrame.data(), batchFrame.size(), fv, err));
	EXPECT_EQ(fv.type, Net::WireMsgType::EventBatch);

	std::vector<Net::NetStringDef> outIncDefs;
	std::vector<Net::NetEvent> outEvs;
	EXPECT_TRUE(Net::decodeEventBatchPayload(fv.payload, fv.length, outIncDefs, outEvs));
	EXPECT_EQ(outIncDefs.size(), 1u);
	EXPECT_EQ(outIncDefs[0].id, idRadar);
	EXPECT_EQ(outEvs.size(), 3u);
	EXPECT_EQ(outEvs[0].frame, 120u);
	EXPECT_EQ(outEvs[0].objectId, 42u);
	EXPECT_EQ(outEvs[1].frame, 122u);
	EXPECT_EQ(outEvs[1].player, 3u);
	EXPECT_EQ(outEvs[2].frame, 122u);
	EXPECT_EQ(outEvs[2].audience, Net::NetEventAudience::ALLIES);
	EXPECT_EQ(outEvs[2].player, 2u);

	// Truncation must fail cleanly
	for (size_t cut = 0; cut < batchPayload.size(); ++cut)
	{
		std::vector<Net::NetStringDef> td;
		std::vector<Net::NetEvent> te;
		// Some cuts may happen to end on a valid boundary only if count==0, never when full batch is truncated
		if (cut > 0)
			EXPECT_TRUE(!Net::decodeEventBatchPayload(batchPayload.data(), cut, td, te));
	}
}

static void testPresentationTiming()
{
	for (int fps : {30,60,120,144}) {
		Net::FlashPulses pulses;
		pulses.observe(1);
		EXPECT_TRUE(pulses.visible(0) && !pulses.visible(1));
		for (int i=0; i<fps/10; ++i) { pulses.advance(1.f/fps); pulses.observe(1); }
		EXPECT_TRUE(!pulses.visible(0));
		pulses.observe(5);
		EXPECT_TRUE(!pulses.visible(0) && pulses.visible(2));
		pulses.advance(.5f);
		EXPECT_TRUE(!pulses.visible(2));
		pulses.observe(0); pulses.observe(3);
		EXPECT_TRUE(pulses.visible(0) && pulses.visible(1) && !pulses.visible(3));
	}
	Net::PresentationTrack history;
	history.push(20,{10,0,0,0},false,0);
	history.push(22,{14,0,0,0},false,1);
	history.push(26,{22,0,0,0},false,0);
	Net::FlashPulses brief;
	auto observe=[&](const Net::PresentationTrack::Sample& s){ brief.observe(unsigned(s.lo)); };
	history.visitChanges(20,true,26,observe);
	EXPECT_TRUE(brief.visible(0) && brief.held==0);
	brief.advance(.1f);
	history.visitChanges(26,true,26,observe);
	history.visitChanges(0,false,26,observe);
	history.visitChanges(10,true,26,observe);
	EXPECT_TRUE(!brief.visible(0));
	Net::RecentEventOrigins origins;
	origins.remember(7,28,history);
	Net::RenderPose at{};
	EXPECT_TRUE(origins.find(7,23,at) && at.x==16);
	EXPECT_TRUE(origins.find(7,28,at) && at.x==22);
	EXPECT_TRUE(!origins.find(7,29,at) && !origins.find(7,19,at) && !origins.find(8,25,at));
	Net::PlaybackQueue delayed;
	Net::NetEvent cue; cue.hasObjectId=true; cue.objectId=7; cue.frame=24; cue.nameId=1;
	cue.kind=Net::NetEventKind::AUDIO; EXPECT_TRUE(delayed.push(cue));
	cue.kind=Net::NetEventKind::FX; EXPECT_TRUE(delayed.push(cue));
	EXPECT_TRUE(!delayed.pop(23.9,cue));
	for (int i=0;i<2;++i) {
		EXPECT_TRUE(delayed.pop(30,cue));
		EXPECT_TRUE(origins.find(cue.objectId,cue.frame,at) && at.x==18);
	}
	EXPECT_TRUE(!delayed.pop(30,cue));
	// Variable arrival time across lanes, snapshot 24 missing. A late cue must
	// still use tick 24, not the source's last position or the arrival tick.
	for (unsigned delay : {0u, 1u, 3u, 8u, 15u, 30u, 31u}) {
		Net::PlaybackQueue jitter;
		unsigned delivered=0;
		for (unsigned now=20;now<=56;++now) {
			for (unsigned kind=0;kind<2;++kind) {
				if (now!=24+(kind ? delay : 2u)) continue;
				cue.kind=kind ? Net::NetEventKind::AUDIO : Net::NetEventKind::FX;
				EXPECT_TRUE(jitter.push(cue));
			}
			Net::NetEvent out;
			while (jitter.pop(now,out)) {
				EXPECT_TRUE(now>=24 && origins.find(out.objectId,out.frame,at) && at.x==18);
				delivered++;
			}
		}
		EXPECT_EQ(delivered,delay>30 ? 1u : 2u);
	}
	origins.expire(59); EXPECT_TRUE(!origins.find(7,24,at));
	for (unsigned i=0;i<513;++i) origins.remember(i,28,history);
	EXPECT_TRUE(!origins.find(0,24,at) && origins.find(512,24,at));
	Net::PresentationTrack building;
	float pct=0;
	EXPECT_TRUE(!building.construction(0,pct));
	building.push(10,{},false,0,0,0,0,90);
	building.push(14,{},false,0,0,0,0,98);
	building.push(16,{},false,0,0,0,0,100);
	EXPECT_TRUE(building.construction(9,pct) && pct==90);
	EXPECT_TRUE(building.construction(12.5,pct) && pct==95);
	EXPECT_TRUE(building.construction(15,pct) && pct==99);
	EXPECT_TRUE(building.construction(16,pct) && pct==-1);
	building.push(18,{},false,0,0,0,0,10);
	EXPECT_TRUE(building.construction(17,pct) && pct==-1);
	building.push(20,{},false,0,0,0,0,0);
	EXPECT_TRUE(building.construction(19,pct) && pct==10);
	EXPECT_TRUE(Net::strideSpeed({3,4,0,0},4)==5);
	EXPECT_TRUE(Net::strideSpeed({0,0,0,1},2)==2);
	EXPECT_TRUE(Net::strideSpeed({40,0,0,0},2)==2);
	EXPECT_TRUE(Net::strideSpeed({0,1,0,0},0)==1);
	Net::PresentationTrack joints;
	float y=0,p=0;
	joints.push(1,{},false,0,0,0,Net::packJoint(0,3.12f,-.2f) | Net::packJoint(1,-.5f,.25f));
	joints.push(5,{},false,0,0,0,Net::packJoint(0,-3.12f,.4f));
	EXPECT_TRUE(joints.joint(3,0,y,p) && std::abs(y-3.14159f)<.001f && std::abs(p-.1f)<.001f);
	EXPECT_TRUE(joints.joint(3,1,y,p) && y==-.5f && p==.25f);
	EXPECT_TRUE(!joints.joint(5,1,y,p));
	EXPECT_TRUE(joints.joint(8,0,y,p) && y==-3.12f);
	{
		// A missile that goes over the top: straight up on the tick between two snapshots.
		Net::PresentationTrack arc;
		Net::RenderPose at{};
		arc.push(2,{0,0,0,0.f},false,0,0,0,Net::packFlight(0.f,-1.2f,false,0,0));
		arc.push(4,{0,0,0,3.14159f},false,0,0,0,Net::packFlight(3.14159f,-1.2f,true,0.f,-1.5f));
		EXPECT_TRUE(arc.flight(2,at) && std::abs(at.pitch+1.2f)<.001f && std::abs(at.yaw)<.001f);
		EXPECT_TRUE(arc.flight(3,at) && std::abs(at.pitch+1.5f)<.002f);
		EXPECT_TRUE(arc.flight(2.5,at) && std::abs(at.pitch+1.35f)<.01f);
		EXPECT_TRUE(arc.flight(4,at) && std::abs(at.pitch+1.2f)<.001f && std::abs(std::abs(at.yaw)-3.14159f)<.001f);
		Net::PresentationTrack level;
		level.push(2,{0,0,0,1.f},false);
		EXPECT_TRUE(!level.flight(2,at));
	}
	Net::PresentationTrack track;
	Net::RenderPose pose{}, rate{};
	EXPECT_TRUE(!track.stateAt(0));
	track.push(10, {0,0,0,3.12f}, false, 0, 0);
	track.push(12, {0,0,0,3.12f}, false, 1, 1ull<<63);
	track.push(14, {4,0,0,-3.12f}, false, 0, 0);
	EXPECT_EQ(track.stateAt(11.99)->lo, 0u);
	EXPECT_EQ(track.stateAt(12)->hi, 1ull<<63);
	EXPECT_EQ(track.stateAt(13.99)->lo, 1u);
	EXPECT_EQ(track.stateAt(14)->lo, 0u);
	EXPECT_TRUE(track.sample(13, pose, rate));
	EXPECT_TRUE(pose.x==2 && rate.x==2 && rate.yaw>0 && rate.yaw<0.03f);
	EXPECT_TRUE(track.sample(19, pose, rate) && pose.x==4 && rate.x==0);
	track.push(20, {16,0,0,0}, false, 2, 0);
	EXPECT_EQ(track.stateAt(19)->lo, 0u);
	EXPECT_EQ(track.stateAt(20)->lo, 2u);
	track.push(22, {500,0,0,0}, false, 4, 0);
	EXPECT_EQ(track.count, 1);
	EXPECT_EQ(track.stateAt(18)->lo, 4u);
	for (int fps : {30,60,120})
	{
		Net::PresentationTrack stream;
		for (int i=0; i<=fps; ++i)
		{
			const double t=30.0*i/fps;
			if (i%(fps/15)==0) stream.push(uint32_t(t), {float(t*2),0,0,0}, false, uint64_t(t), 0);
			const double play=t>4 ? t-4 : 0;
			EXPECT_TRUE(stream.sample(play,pose,rate));
			EXPECT_EQ(pose.x, play*2);
			EXPECT_EQ(stream.stateAt(play)->lo, uint64_t(play/2)*2);
		}
	}
}

// TheSuperHackers @fix CTO2 2026-12-13 Align proxy playback with the native frozen/halted clock.
static void testPresentationClock()
{
	for (const int fps : {30,120}) {
		const double step=30.0/fps;
		double play=Net::nextPresentationFrame(-1,104,0,true,false);
		EXPECT_EQ(play,100.0);
		Net::PresentationTrack track;
		track.push(100,{0,0,0,0},false,1);
		track.push(102,{4,0,0,0},false,1);
		track.push(104,{8,0,0,0},false,0);
		track.push(106,{8,0,0,0},false,0);
		Net::RenderPose pose,rate;
		for (int i=0;i<fps;++i) {
			play=Net::nextPresentationFrame(play,104,step,false,true);
			EXPECT_EQ(play,100.0);
		}
		EXPECT_EQ(Net::nextPresentationFrame(play,106,step,true,true),100.0);
		EXPECT_EQ(Net::nextPresentationFrame(play,140,step,true,true),100.0);
		EXPECT_EQ(Net::nextPresentationFrame(play,140,step,false,false),136.0);
		for (int i=1;i<=fps/5;++i) {
			play=Net::nextPresentationFrame(play,106,step,false,false);
			EXPECT_TRUE(track.sample(play,pose,rate));
			EXPECT_EQ(pose.x, i*step<4 ? i*step*2 : 8);
			EXPECT_EQ(rate.x, i*step<4 ? 2 : 0);
			EXPECT_EQ(track.stateAt(play)->lo,i*step<4 ? 1u : 0u);
		}
		EXPECT_EQ(Net::nextPresentationFrame(play,106,step,false,false),106.0);
		EXPECT_EQ(Net::nextPresentationFrame(play,106,step,true,false),106.0);
		EXPECT_EQ(Net::nextPresentationFrame(play,2,step,true,false),0.0);
	}
}

int main()
{
	testPresentationClock();
	Net::PlaybackQueue queue;
	Net::NetEvent event;
	EXPECT_TRUE(!queue.push(event));
	event.frame=14; event.nameId=1; EXPECT_TRUE(queue.push(event));
	event.frame=12; event.nameId=2; EXPECT_TRUE(queue.push(event));
	event.frame=14; event.nameId=3; EXPECT_TRUE(queue.push(event));
	EXPECT_TRUE(!queue.pop(11.9,event));
	EXPECT_TRUE(queue.pop(12,event) && event.nameId==2);
	EXPECT_TRUE(!queue.pop(13.9,event));
	EXPECT_TRUE(queue.pop(14,event) && event.nameId==1);
	EXPECT_TRUE(queue.pop(14,event) && event.nameId==3);
	EXPECT_TRUE(!queue.pop(14,event));
	for (unsigned n=0; n<Net::MAX_EVENTS_PER_BATCH; ++n) EXPECT_TRUE(queue.push(event));
	EXPECT_TRUE(!queue.push(event));
	EXPECT_TRUE(!queue.pop(45,event));
	// A message still shows when it is late, unless it floats at a place in the world.
	event.kind=Net::NetEventKind::TEXT; event.hasPosition=true; event.frame=0; event.nameId=4; EXPECT_TRUE(queue.push(event));
	event.hasPosition=false; event.nameId=5; EXPECT_TRUE(queue.push(event));
	EXPECT_TRUE(queue.pop(200,event) && event.nameId==5);
	EXPECT_TRUE(!queue.pop(200,event));
	testPresentationTiming();
	testFrameBounds();
	testHandshakeRoundTripAndErrors();
	testUserCmdAllArgTypesAndLimits();
	testGarbageFuzz();
	testBitWriterReaderRoundTrip();
	testBitReaderTruncationAndOverflow();
	testQuantizersAndClamping();
	testSnapshotCodecRoundTripAndTruncation();
	testEventCodecRoundTripAndTruncation();

	// Protocol v13: GROUP_VISION round-trip, delta, clamping, and stateHash sensitivity.
	{
		Net::NetObjectState baseObj{};
		baseObj.objectID = 500u;
		baseObj.templateID = 42u;
		baseObj.posX = Net::quantizePosXY(1000.f);
		baseObj.posY = Net::quantizePosXY(800.f);
		baseObj.posZ = Net::quantizePosZ(40.f);
		baseObj.health = Net::quantizeHealth(100.f);
		baseObj.maxHealth = baseObj.health;
		baseObj.shroudClearingRange = 0u;
		baseObj.visionSpied = false;
		baseObj.overridableActive = false;

		Net::NetObjectState visObj = baseObj;
		visObj.shroudClearingRange = 250u;
		visObj.visionSpied = true;
		visObj.overridableActive = true;

		EXPECT_TRUE((Net::diffObjectGroups(baseObj, visObj) & Net::GROUP_VISION) != 0u);
		Net::NetPlayerState emptyP{};
		const uint32_t hBase = Net::computeSnapshotStateHash({ baseObj }, emptyP);
		const uint32_t hVis = Net::computeSnapshotStateHash({ visObj }, emptyP);
		EXPECT_TRUE(hBase != hVis);

		// Full snapshot with GROUP_VISION set
		std::vector<uint8_t> fullBuf;
		EXPECT_TRUE(Net::encodeSnapshotPayload(10u, 0u, true, hVis, { visObj }, emptyP, nullptr, nullptr, fullBuf));
		std::vector<Net::NetObjectState> clientObjs;
		Net::NetPlayerState clientP;
		Net::SnapshotHeader hdr{};
		EXPECT_TRUE(Net::decodeAndApplySnapshotPayload(fullBuf.data(), fullBuf.size(), hdr, clientObjs, clientP));
		EXPECT_EQ(clientObjs.size(), 1u);
		EXPECT_EQ(clientObjs[0].shroudClearingRange, 250u);
		EXPECT_EQ(clientObjs[0].visionSpied, true);
		EXPECT_EQ(clientObjs[0].overridableActive, true);
		EXPECT_EQ(Net::computeSnapshotStateHash(clientObjs, clientP), hVis);

		// Delta clearing GROUP_VISION back to zero
		std::vector<uint8_t> deltaBuf;
		std::vector<Net::NetObjectState> baseVec = { visObj };
		EXPECT_TRUE(Net::encodeSnapshotPayload(12u, 10u, true, hBase, { baseObj }, emptyP, &baseVec, &emptyP, deltaBuf));
		EXPECT_TRUE(Net::decodeAndApplySnapshotPayload(deltaBuf.data(), deltaBuf.size(), hdr, clientObjs, clientP));
		EXPECT_EQ(clientObjs[0].shroudClearingRange, 0u);
		EXPECT_EQ(clientObjs[0].visionSpied, false);
		EXPECT_EQ(clientObjs[0].overridableActive, false);
		EXPECT_EQ(Net::computeSnapshotStateHash(clientObjs, clientP), hBase);
	}

	// Protocol v17: GROUP_LOOK round-trip, delta, limits and stateHash sensitivity.
	{
		Net::NetObjectState plain{};
		plain.objectID = 501u;
		plain.maxHealth = plain.health = Net::quantizeHealth(100.f);
		Net::NetObjectState full = plain;
		full.look.tint = 17u; full.look.decal = 3u; full.look.hidden = true; full.look.healing = true; full.look.scale = 1280u;
		full.look.move[0] = -40; full.look.move[2] = 32767; full.look.tilt[1] = -127;
		full.look.clip[2] = 1u; full.look.clip[3] = 40u;
		full.look.parts = "+BRLGR;-BRLBL;";
		EXPECT_EQ(Net::diffObjectGroups(plain, full), Net::GROUP_LOOK);
		Net::NetPlayerState p{};
		const uint32_t hPlain = Net::computeSnapshotStateHash({ plain }, p), hFull = Net::computeSnapshotStateHash({ full }, p);
		EXPECT_TRUE(hPlain != hFull);
		std::vector<uint8_t> buf;
		std::vector<Net::NetObjectState> objs;
		Net::NetPlayerState outP;
		Net::SnapshotHeader hdr{};
		EXPECT_TRUE(Net::encodeSnapshotPayload(10u, 0u, true, hFull, { full }, p, nullptr, nullptr, buf));
		EXPECT_TRUE(Net::decodeAndApplySnapshotPayload(buf.data(), buf.size(), hdr, objs, outP));
		EXPECT_EQ(objs.size(), 1u);
		EXPECT_TRUE(objs[0].look == full.look);
		EXPECT_EQ(Net::computeSnapshotStateHash(objs, outP), hFull);
		const std::vector<Net::NetObjectState> base = { full };
		buf.clear();
		EXPECT_TRUE(Net::encodeSnapshotPayload(12u, 10u, true, hPlain, { plain }, p, &base, &p, buf));
		EXPECT_TRUE(Net::decodeAndApplySnapshotPayload(buf.data(), buf.size(), hdr, objs, outP));
		EXPECT_TRUE(objs[0].look == Net::NetLook());
		EXPECT_EQ(Net::computeSnapshotStateHash(objs, outP), hPlain);
		full.look.parts.assign(Net::MAX_LOOK_PARTS_BYTES + 1, 'x');
		buf.clear();
		EXPECT_TRUE(!Net::encodeSnapshotPayload(10u, 0u, true, 0u, { full }, p, nullptr, nullptr, buf));
	}

	// Protocol v18: GROUP_CONTROL round-trip, owner-only part, delta, limits, damaged data and stateHash sensitivity.
	{
		Net::NetObjectState plain{};
		plain.objectID = 502u;
		plain.maxHealth = plain.health = Net::quantizeHealth(100.f);
		Net::NetObjectState full = plain;
		Net::NetControl& c = full.control;
		c.disabled = 0x1024u; c.weaponSet = 1u << 14; c.locoSet = 7u; c.loco = 3u;
		c.commandSet = "Boss_ChinaTankEmperorBattleBunkerCommandSet"; c.executed = std::string("\x13\0\x80", 3);
		c.armorSet = 8u; c.script = 5u; c.curWeapon = 2u; c.blocked = 1u << 17; c.active = 3u; c.weaponBonus = 0x80000001u;
		c.weapons[0].sent = true; c.weapons[0].status = 1u; c.weapons[0].ammo = 2u; c.weapons[0].readyFrame = 5000u; c.weapons[0].startFrame = 4000u;
		c.weapons[2].sent = true; c.weapons[2].ammo = 0xFFFFu;
		EXPECT_EQ(Net::diffObjectGroups(plain, full), Net::GROUP_CONTROL);
		Net::NetPlayerState p{};
		const uint32_t hPlain = Net::computeSnapshotStateHash({ plain }, p), hFull = Net::computeSnapshotStateHash({ full }, p);
		EXPECT_TRUE(hPlain != hFull);
		std::vector<uint8_t> buf;
		std::vector<Net::NetObjectState> objs;
		Net::NetPlayerState outP;
		Net::SnapshotHeader hdr{};
		EXPECT_TRUE(Net::encodeSnapshotPayload(10u, 0u, true, hFull, { full }, p, nullptr, nullptr, buf));
		for (size_t cut = 0; cut < buf.size(); ++cut)
		{
			std::vector<Net::NetObjectState> partial;
			EXPECT_TRUE(!Net::decodeAndApplySnapshotPayload(buf.data(), cut, hdr, partial, outP));
		}
		EXPECT_TRUE(Net::decodeAndApplySnapshotPayload(buf.data(), buf.size(), hdr, objs, outP));
		EXPECT_EQ(objs.size(), 1u);
		EXPECT_TRUE(objs[0].control == c);
		EXPECT_EQ(Net::computeSnapshotStateHash(objs, outP), hFull);
		Net::NetObjectState seen = full; // what another player gets
		seen.control.clearPrivate();
		EXPECT_EQ(seen.control.disabled, c.disabled);
		EXPECT_EQ(seen.control.weaponSet, c.weaponSet);
		EXPECT_EQ(seen.control.weaponBonus, c.weaponBonus & Net::NetControl::ICON_BONUSES);
		EXPECT_TRUE(seen.control.samePrivate(Net::NetControl()));
		const std::vector<Net::NetObjectState> base = { full };
		buf.clear();
		EXPECT_TRUE(Net::encodeSnapshotPayload(12u, 10u, true, Net::computeSnapshotStateHash({ seen }, p), { seen }, p, &base, &p, buf));
		EXPECT_TRUE(Net::decodeAndApplySnapshotPayload(buf.data(), buf.size(), hdr, objs, outP));
		EXPECT_TRUE(objs[0].control == seen.control);
		auto refuses = [&p, &buf](const Net::NetObjectState& s) { buf.clear(); return !Net::encodeSnapshotPayload(10u, 0u, true, 0u, { s }, p, nullptr, nullptr, buf); };
		Net::NetObjectState bad = full; bad.control.commandSet.assign(Net::MAX_CONTROL_NAME_BYTES + 1, 'x'); EXPECT_TRUE(refuses(bad));
		bad = full; bad.control.executed.assign(Net::MAX_CONTROL_EXECUTED_BYTES + 1, '\1'); EXPECT_TRUE(refuses(bad));
		bad = full; bad.control.loco = 16u; EXPECT_TRUE(refuses(bad));
		bad = full; bad.control.weapons[0].startFrame = 5001u; EXPECT_TRUE(refuses(bad));
	}

	// Protocol v14: match pause control messages.
	{
		EXPECT_TRUE(Net::PROTOCOL_VERSION >= 14);
		EXPECT_TRUE(std::string(Net::rejectReasonToString(Net::RejectReason::Paused)) == "Paused");
		EXPECT_TRUE(Net::isAllowedWhilePaused(1001) && Net::isAllowedWhilePaused(1035));
		EXPECT_TRUE(!Net::isAllowedWhilePaused(1036) && !Net::isAllowedWhilePaused(1040) && !Net::isAllowedWhilePaused(1068) && !Net::isAllowedWhilePaused(1000));

		Net::FrameView fv;
		Net::ParseError err = Net::ParseError::Ok;
		std::vector<uint8_t> frame;

		Net::PauseRequest req;
		req.action = Net::PauseAction::Unpause;
		EXPECT_TRUE(Net::encodePauseRequest(req, frame));
		EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
		EXPECT_EQ(fv.type, Net::WireMsgType::PauseRequest);
		Net::PauseRequest preq;
		EXPECT_TRUE(Net::parsePauseRequest(fv.payload, fv.length, preq, err));
		EXPECT_EQ(preq.action, Net::PauseAction::Unpause);

		const uint8_t badAction[] = { 2 };
		EXPECT_TRUE(!Net::parsePauseRequest(badAction, sizeof(badAction), preq, err));
		EXPECT_EQ(err, Net::ParseError::InvalidFieldValue);
		const uint8_t trailing[] = { 1, 0 };
		EXPECT_TRUE(!Net::parsePauseRequest(trailing, sizeof(trailing), preq, err));
		EXPECT_EQ(err, Net::ParseError::TrailingBytes);
		EXPECT_TRUE(!Net::parsePauseRequest(nullptr, 0, preq, err));

		Net::PauseState ps;
		ps.phase = Net::PausePhase::Paused;
		ps.bySlot = 1;
		ps.serverFrame = 12345u;
		ps.pausedMs = 1500u;
		ps.unpauseLockMs = 28500u;
		ps.resumeInMs = 0u;
		ps.autoResumeMs = 298500u;
		ps.pausesLeft = 2;
		ps.notice = Net::PauseNotice::UnpauseLocked;
		ps.byName = "VM";
		EXPECT_TRUE(Net::encodePauseState(ps, frame));
		EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
		EXPECT_EQ(fv.type, Net::WireMsgType::PauseState);
		Net::PauseState out;
		EXPECT_TRUE(Net::parsePauseState(fv.payload, fv.length, out, err));
		EXPECT_EQ(out.phase, Net::PausePhase::Paused);
		EXPECT_EQ(out.bySlot, 1);
		EXPECT_EQ(out.serverFrame, 12345u);
		EXPECT_EQ(out.pausedMs, 1500u);
		EXPECT_EQ(out.unpauseLockMs, 28500u);
		EXPECT_EQ(out.autoResumeMs, 298500u);
		EXPECT_EQ(out.pausesLeft, 2);
		EXPECT_EQ(out.notice, Net::PauseNotice::UnpauseLocked);
		EXPECT_TRUE(out.byName == "VM");

		// Truncation at every length, bad phase, bad notice, trailing bytes.
		for (uint32_t cut = 0; cut < fv.length; ++cut)
			EXPECT_TRUE(!Net::parsePauseState(fv.payload, cut, out, err));
		std::vector<uint8_t> bad(fv.payload, fv.payload + fv.length);
		bad[0] = 3;
		EXPECT_TRUE(!Net::parsePauseState(bad.data(), bad.size(), out, err));
		EXPECT_EQ(err, Net::ParseError::InvalidFieldValue);
		bad[0] = 1;
		bad[23] = 9; // notice
		EXPECT_TRUE(!Net::parsePauseState(bad.data(), bad.size(), out, err));
		EXPECT_EQ(err, Net::ParseError::InvalidFieldValue);
		std::vector<uint8_t> extra(fv.payload, fv.payload + fv.length);
		extra.push_back(0);
		EXPECT_TRUE(!Net::parsePauseState(extra.data(), extra.size(), out, err));
		EXPECT_EQ(err, Net::ParseError::TrailingBytes);

		ps.byName.assign(Net::MAX_PLAYER_NAME_BYTES + 1, 'x');
		EXPECT_TRUE(!Net::encodePauseState(ps, frame));
	}

	// Protocol v15: end of match (MatchResult) and PauseNotice::Defeated.
	{
		EXPECT_TRUE(Net::PROTOCOL_VERSION >= 15);
		Net::FrameView fv;
		Net::ParseError err = Net::ParseError::Ok;
		std::vector<uint8_t> frame;

		// PauseNotice::Defeated round-trips; one past it is rejected.
		Net::PauseState ps;
		ps.notice = Net::PauseNotice::Defeated;
		EXPECT_TRUE(Net::encodePauseState(ps, frame));
		EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
		Net::PauseState pout;
		EXPECT_TRUE(Net::parsePauseState(fv.payload, fv.length, pout, err));
		EXPECT_EQ(pout.notice, Net::PauseNotice::Defeated);
		std::vector<uint8_t> badNotice(fv.payload, fv.payload + fv.length);
		badNotice[23] = static_cast<uint8_t>(Net::PAUSE_NOTICE_LAST + 1);
		EXPECT_TRUE(!Net::parsePauseState(badNotice.data(), badNotice.size(), pout, err));
		EXPECT_EQ(err, Net::ParseError::InvalidFieldValue);

		Net::MatchResult mr;
		mr.outcome = Net::MatchOutcome::Victory;
		mr.serverFrame = 54321u;
		mr.winners = "Alice, Bob";
		EXPECT_TRUE(Net::encodeMatchResult(mr, frame));
		EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
		EXPECT_EQ(fv.type, Net::WireMsgType::MatchResult);
		Net::MatchResult out;
		EXPECT_TRUE(Net::parseMatchResult(fv.payload, fv.length, out, err));
		EXPECT_EQ(out.outcome, Net::MatchOutcome::Victory);
		EXPECT_EQ(out.serverFrame, 54321u);
		EXPECT_TRUE(out.winners == "Alice, Bob");

		// Every outcome round-trips; None and out-of-range are refused both ways.
		for (uint8_t o = 1; o <= Net::MATCH_OUTCOME_LAST; ++o)
		{
			mr.outcome = static_cast<Net::MatchOutcome>(o);
			EXPECT_TRUE(Net::encodeMatchResult(mr, frame));
			EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
			EXPECT_TRUE(Net::parseMatchResult(fv.payload, fv.length, out, err));
			EXPECT_EQ(static_cast<uint8_t>(out.outcome), o);
		}
		mr.outcome = Net::MatchOutcome::None;
		EXPECT_TRUE(!Net::encodeMatchResult(mr, frame));
		mr.outcome = Net::MatchOutcome::Defeat;
		mr.winners = "";
		EXPECT_TRUE(Net::encodeMatchResult(mr, frame));
		EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
		EXPECT_TRUE(Net::parseMatchResult(fv.payload, fv.length, out, err));
		EXPECT_TRUE(out.winners.empty());

		std::vector<uint8_t> bad(fv.payload, fv.payload + fv.length);
		for (uint32_t cut = 0; cut < bad.size(); ++cut)
			EXPECT_TRUE(!Net::parseMatchResult(bad.data(), cut, out, err));
		bad[0] = 0;
		EXPECT_TRUE(!Net::parseMatchResult(bad.data(), bad.size(), out, err));
		EXPECT_EQ(err, Net::ParseError::InvalidFieldValue);
		bad[0] = static_cast<uint8_t>(Net::MATCH_OUTCOME_LAST + 1);
		EXPECT_TRUE(!Net::parseMatchResult(bad.data(), bad.size(), out, err));
		EXPECT_EQ(err, Net::ParseError::InvalidFieldValue);
		bad[0] = 2;
		bad.push_back(0);
		EXPECT_TRUE(!Net::parseMatchResult(bad.data(), bad.size(), out, err));
		EXPECT_EQ(err, Net::ParseError::TrailingBytes);
		EXPECT_TRUE(!Net::parseMatchResult(nullptr, 0, out, err));

		mr.winners.assign(Net::MAX_MATCH_WINNERS_BYTES + 1, 'x');
		EXPECT_TRUE(!Net::encodeMatchResult(mr, frame));
		mr.winners.assign(Net::MAX_MATCH_WINNERS_BYTES, 'x');
		EXPECT_TRUE(Net::encodeMatchResult(mr, frame));

		// Score screen totals round-trip, including negative values; bad counts and trailing bytes are refused.
		Net::MatchScores ms;
		ms.players.resize(2);
		ms.players[0].playerIndex = 2;
		ms.players[1].playerIndex = 3;
		ms.players[0].name = "Commander";
		for (size_t i = 0; i < Net::MATCH_SCORE_FIELDS; ++i) { ms.players[0].values[i] = static_cast<int32_t>(i * 1000); ms.players[1].values[i] = -static_cast<int32_t>(i); }
		EXPECT_TRUE(Net::encodeMatchScores(ms, frame));
		EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
		EXPECT_EQ(fv.type, Net::WireMsgType::MatchScores);
		Net::MatchScores msOut;
		EXPECT_TRUE(Net::parseMatchScores(fv.payload, fv.length, msOut, err));
		EXPECT_EQ(msOut.players.size(), static_cast<size_t>(2));
		EXPECT_EQ(msOut.players[1].playerIndex, 3u);
		EXPECT_EQ(msOut.players[0].values[11], 11000);
		EXPECT_EQ(msOut.players[1].values[5], -5);
		EXPECT_TRUE(msOut.players[0].name == "Commander" && msOut.players[1].name.empty());
		std::vector<uint8_t> badScores(fv.payload, fv.payload + fv.length);
		for (uint32_t cut = 0; cut < badScores.size(); ++cut)
			EXPECT_TRUE(!Net::parseMatchScores(badScores.data(), cut, msOut, err));
		badScores.push_back(0);
		EXPECT_TRUE(!Net::parseMatchScores(badScores.data(), badScores.size(), msOut, err));
		badScores[0] = static_cast<uint8_t>(Net::MAX_MATCH_SCORE_PLAYERS + 1);
		EXPECT_TRUE(!Net::parseMatchScores(badScores.data(), badScores.size(), msOut, err));
		ms.players.resize(Net::MAX_MATCH_SCORE_PLAYERS + 1);
		EXPECT_TRUE(!Net::encodeMatchScores(ms, frame));
	}

	// Replay transfer pieces: round trip, and every malformed size or offset is refused.
	{
		Net::ReplayChunk c;
		c.totalBytes = 10000; c.offset = 4088;
		c.bytes.assign(Net::MAX_REPLAY_CHUNK_BYTES, 0xAB);
		std::vector<uint8_t> frame;
		Net::FrameView fv;
		Net::ParseError err = Net::ParseError::Ok;
		EXPECT_TRUE(Net::encodeReplayChunk(c, frame));
		EXPECT_TRUE(Net::parseFrame(frame.data(), frame.size(), fv, err));
		EXPECT_EQ(fv.type, Net::WireMsgType::ReplayData);
		Net::ReplayChunk o;
		EXPECT_TRUE(Net::parseReplayChunk(fv.payload, fv.length, o, err));
		EXPECT_TRUE(o.totalBytes == 10000u && o.offset == 4088u && o.bytes == c.bytes);
		for (size_t cut = 0; cut <= 8; ++cut)
			EXPECT_TRUE(!Net::parseReplayChunk(fv.payload, cut, o, err));
		c.offset = 9999;
		EXPECT_TRUE(!Net::encodeReplayChunk(c, frame));
		c.offset = 0xFFFFFFFFu;
		EXPECT_TRUE(!Net::encodeReplayChunk(c, frame));
		std::vector<uint8_t> bad(fv.payload, fv.payload + fv.length);
		bad[4] = bad[5] = bad[6] = bad[7] = 0xFF;
		EXPECT_TRUE(!Net::parseReplayChunk(bad.data(), bad.size(), o, err));
		bad[4] = bad[5] = bad[6] = bad[7] = 0;
		bad[3] = 0xFF;
		EXPECT_TRUE(!Net::parseReplayChunk(bad.data(), bad.size(), o, err));
		c.offset = 0; c.bytes.push_back(0);
		EXPECT_TRUE(!Net::encodeReplayChunk(c, frame));
		c.bytes.clear();
		EXPECT_TRUE(!Net::encodeReplayChunk(c, frame));
	}

	// Protocol v16: WEAPON_FIRE events (client replays shots on its own drawable).
	{
		EXPECT_EQ(Net::PROTOCOL_VERSION, 18);
		EXPECT_EQ(static_cast<int>(Net::NetEventKind::WEAPON_FIRE), 5);
		EXPECT_EQ(std::string(Net::netEventKindToString(Net::NetEventKind::WEAPON_FIRE)), std::string("WEAPON_FIRE"));

		Net::WeaponFireInfo w;
		w.slot = 2; w.barrel = 5; w.detonation = true; w.fxSuppressed = false; w.veterancy = 3;
		const Net::WeaponFireInfo r = Net::unpackWeaponFire(Net::packWeaponFire(w));
		EXPECT_EQ(r.slot, 2u); EXPECT_EQ(r.barrel, 5u); EXPECT_TRUE(r.detonation);
		EXPECT_TRUE(!r.fxSuppressed); EXPECT_EQ(r.veterancy, 3u); EXPECT_TRUE(!r.active);
		w.active = true;
		EXPECT_TRUE(Net::unpackWeaponFire(Net::packWeaponFire(w)).active);
		EXPECT_TRUE(!Net::unpackWeaponFire(Net::packWeaponFire(w)).emptiesClip);
		w.emptiesClip = true;
		EXPECT_TRUE(Net::unpackWeaponFire(Net::packWeaponFire(w)).emptiesClip);
		EXPECT_TRUE(!Net::unpackWeaponFire(Net::packWeaponFire(w)).atSelf);
		w.atSelf = true;
		EXPECT_TRUE(Net::unpackWeaponFire(Net::packWeaponFire(w)).atSelf);
		EXPECT_EQ(Net::unpackWeaponFire(Net::packWeaponFire(w)).veterancy, 3u);
		EXPECT_EQ(Net::packWeaponFire(Net::WeaponFireInfo()), 0u);
		w = Net::WeaponFireInfo(); w.barrel = 200; w.fxSuppressed = true;
		const Net::WeaponFireInfo clamp = Net::unpackWeaponFire(Net::packWeaponFire(w));
		EXPECT_EQ(clamp.barrel, 63u); EXPECT_TRUE(clamp.fxSuppressed); EXPECT_EQ(clamp.slot, 0u);

		Net::NetEvent shot;
		shot.frame = 300;
		shot.kind = Net::NetEventKind::WEAPON_FIRE;
		shot.nameId = 1;
		shot.hasPosition = true;
		shot.posX = Net::quantizePosXY(1500.0f);
		shot.posY = Net::quantizePosXY(800.0f);
		shot.posZ = Net::quantizePosZ(20.0f);
		shot.hasObjectId = true;
		shot.objectId = 777;
		shot.hasSecondaryId = true;
		Net::WeaponFireInfo g; g.slot = 0; g.barrel = 1; g.veterancy = 1;
		shot.secondaryId = Net::packWeaponFire(g);
		std::vector<Net::NetEvent> shots(1, shot);
		std::vector<Net::NetStringDef> defs(1);
		defs[0].id = 1; defs[0].name = "GattlingTankGun";
		std::vector<uint8_t> payload;
		EXPECT_TRUE(Net::encodeEventBatchPayload(defs, shots, payload));
		std::vector<Net::NetStringDef> outDefs;
		std::vector<Net::NetEvent> outShots;
		EXPECT_TRUE(Net::decodeEventBatchPayload(payload.data(), payload.size(), outDefs, outShots));
		EXPECT_EQ(outShots.size(), 1u);
		if (outShots.size() == 1u)
		{
			EXPECT_TRUE(outShots[0].kind == Net::NetEventKind::WEAPON_FIRE);
			EXPECT_EQ(outShots[0].objectId, 777u);
			EXPECT_EQ(outShots[0].posX, shot.posX);
			const Net::WeaponFireInfo back = Net::unpackWeaponFire(outShots[0].secondaryId);
			EXPECT_EQ(back.barrel, 1u); EXPECT_EQ(back.veterancy, 1u);
		}
	}

	if (g_failures == 0)
	{
		std::printf("[NetProtocolTests] ALL TESTS PASSED\n");
		return 0;
	}
	std::printf("[NetProtocolTests] FAILED: %d assertions\n", g_failures);
	return 1;
}
