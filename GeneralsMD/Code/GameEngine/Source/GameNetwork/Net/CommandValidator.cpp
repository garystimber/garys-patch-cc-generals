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
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "PreRTS.h" // Must be first in every GameEngine cpp

// TheSuperHackers @feature S2-05 Server-side CommandValidator v1 implementation.

#include "GameNetwork/Net/CommandValidator.h"

#include "Common/MessageStream.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/TerrainLogic.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Net
{
namespace
{

enum class ObjCheck : uint8_t
{
	None = 0,
	OwnedRequired,  // Must exist and be controlled by sender
	OwnedOptional,  // If != INVALID_ID, must exist and be controlled by sender
	TargetRequired, // Must exist (any owner)
	TargetOptional, // If != INVALID_ID, must exist
	Unused,         // Ignored by handler (e.g. MSG_ENTER arg 0)
};

struct ArgRule
{
	UserCmdArgType type = UserCmdArgType::Integer;
	ObjCheck       objCheck = ObjCheck::None;
};

struct FixedMsgSchema
{
	GameMessage::Type msgType;
	uint8_t           argCount;
	ArgRule           rules[4];
};

static constexpr ArgRule R_INT       = { UserCmdArgType::Integer,  ObjCheck::None };
static constexpr ArgRule R_REAL      = { UserCmdArgType::Real,     ObjCheck::None };
static constexpr ArgRule R_BOOL      = { UserCmdArgType::Boolean,  ObjCheck::None };
static constexpr ArgRule R_LOC       = { UserCmdArgType::Location, ObjCheck::None };
static constexpr ArgRule R_OWN_REQ   = { UserCmdArgType::ObjectID, ObjCheck::OwnedRequired };
static constexpr ArgRule R_OWN_OPT   = { UserCmdArgType::ObjectID, ObjCheck::OwnedOptional };
static constexpr ArgRule R_TGT_REQ   = { UserCmdArgType::ObjectID, ObjCheck::TargetRequired };
static constexpr ArgRule R_OBJ_UNUSED = { UserCmdArgType::ObjectID, ObjCheck::Unused };

// Fixed-schema whitelist derived from docs/audit/gamemessage_args.md and GameLogicDispatch.cpp.
// Excluded from the 92 dispatched messages:
//   - MSG_LOGIC_CRC (lockstep sync only)
//   - MSG_SET_REPLAY_CAMERA (replay only)
//   - MSG_CLEAR_INGAME_POPUP_MESSAGE (replay popup sync only)
//   - MSG_DEBUG_KILL_SELECTION, MSG_DEBUG_HURT_OBJECT, MSG_DEBUG_KILL_OBJECT (debug cheats >= 1900)
// Hand-written variable-length cases handled separately:
//   - MSG_CREATE_SELECTED_GROUP, MSG_CREATE_SELECTED_GROUP_NO_SOUND
//   - MSG_REMOVE_FROM_SELECTED_GROUP
//   - MSG_CREATE_TEAM0 .. MSG_CREATE_TEAM9
//   - MSG_SET_BEACON_TEXT
//   - MSG_DO_SPECIAL_POWER_AT_LOCATION
//   - MSG_EVACUATE
static const FixedMsgSchema kFixedSchemas[] =
{
	// Selection & team hotkeys (0 args)
	{ GameMessage::MSG_DESTROY_SELECTED_GROUP, 0, {} },
	{ GameMessage::MSG_SELECTED_GROUP_COMMAND, 0, {} },
	{ GameMessage::MSG_SELECT_TEAM0, 0, {} },
	{ GameMessage::MSG_SELECT_TEAM1, 0, {} },
	{ GameMessage::MSG_SELECT_TEAM2, 0, {} },
	{ GameMessage::MSG_SELECT_TEAM3, 0, {} },
	{ GameMessage::MSG_SELECT_TEAM4, 0, {} },
	{ GameMessage::MSG_SELECT_TEAM5, 0, {} },
	{ GameMessage::MSG_SELECT_TEAM6, 0, {} },
	{ GameMessage::MSG_SELECT_TEAM7, 0, {} },
	{ GameMessage::MSG_SELECT_TEAM8, 0, {} },
	{ GameMessage::MSG_SELECT_TEAM9, 0, {} },
	{ GameMessage::MSG_ADD_TEAM0, 0, {} },
	{ GameMessage::MSG_ADD_TEAM1, 0, {} },
	{ GameMessage::MSG_ADD_TEAM2, 0, {} },
	{ GameMessage::MSG_ADD_TEAM3, 0, {} },
	{ GameMessage::MSG_ADD_TEAM4, 0, {} },
	{ GameMessage::MSG_ADD_TEAM5, 0, {} },
	{ GameMessage::MSG_ADD_TEAM6, 0, {} },
	{ GameMessage::MSG_ADD_TEAM7, 0, {} },
	{ GameMessage::MSG_ADD_TEAM8, 0, {} },
	{ GameMessage::MSG_ADD_TEAM9, 0, {} },

	// Weapons & special powers
	{ GameMessage::MSG_DO_WEAPON,              2, { R_INT, R_INT } },
	{ GameMessage::MSG_DO_WEAPON_AT_OBJECT,    3, { R_INT, R_TGT_REQ, R_INT } },
	{ GameMessage::MSG_DO_SPECIAL_POWER,       3, { R_INT, R_INT, R_OWN_OPT } },
	{ GameMessage::MSG_DO_SPECIAL_POWER_AT_OBJECT, 4, { R_INT, R_TGT_REQ, R_INT, R_OWN_OPT } },
	{ GameMessage::MSG_DO_SPECIAL_POWER_OVERRIDE_DESTINATION, 3, { R_LOC, R_INT, R_OWN_OPT } },
	{ GameMessage::MSG_SWITCH_WEAPONS,         1, { R_INT } },

	// Economy, production, construction
	{ GameMessage::MSG_SET_RALLY_POINT,        2, { R_OWN_REQ, R_LOC } },
	{ GameMessage::MSG_PURCHASE_SCIENCE,       1, { R_INT } },
	{ GameMessage::MSG_QUEUE_UPGRADE,          2, { R_OWN_OPT, R_INT } },
	{ GameMessage::MSG_CANCEL_UPGRADE,         1, { R_INT } },
	{ GameMessage::MSG_QUEUE_UNIT_CREATE,      2, { R_INT, R_INT } },
	{ GameMessage::MSG_CANCEL_UNIT_CREATE,     1, { R_INT } },
	{ GameMessage::MSG_DOZER_CONSTRUCT,        3, { R_INT, R_LOC, R_REAL } },
	{ GameMessage::MSG_DOZER_CONSTRUCT_LINE,   4, { R_INT, R_LOC, R_REAL, R_LOC } },
	{ GameMessage::MSG_DOZER_CANCEL_CONSTRUCT, 0, {} },
	{ GameMessage::MSG_SELL,                   0, {} },
	{ GameMessage::MSG_TOGGLE_OVERCHARGE,      0, {} },

	// Transport, garrison, combat drop
	{ GameMessage::MSG_ENTER,                  2, { R_OBJ_UNUSED, R_TGT_REQ } },
	{ GameMessage::MSG_EXIT,                   1, { R_OWN_REQ } },
	{ GameMessage::MSG_EXECUTE_RAILED_TRANSPORT, 0, {} },
	{ GameMessage::MSG_COMBATDROP_AT_LOCATION, 1, { R_LOC } },
	{ GameMessage::MSG_COMBATDROP_AT_OBJECT,   1, { R_TGT_REQ } },

	// Combat, repair, dock, hack
	{ GameMessage::MSG_DO_ATTACK_OBJECT,       1, { R_TGT_REQ } },
	{ GameMessage::MSG_DO_FORCE_ATTACK_OBJECT, 1, { R_TGT_REQ } },
	{ GameMessage::MSG_DO_FORCE_ATTACK_GROUND, 1, { R_LOC } },
	{ GameMessage::MSG_GET_REPAIRED,           1, { R_TGT_REQ } },
	{ GameMessage::MSG_GET_HEALED,             1, { R_TGT_REQ } },
	{ GameMessage::MSG_DO_REPAIR,              1, { R_TGT_REQ } },
	{ GameMessage::MSG_RESUME_CONSTRUCTION,    1, { R_TGT_REQ } },
	{ GameMessage::MSG_DOCK,                   1, { R_TGT_REQ } },
	{ GameMessage::MSG_INTERNET_HACK,          0, {} }, // Uses the current selection, not a target.

	// Movement, guard, formation, misc unit commands
	{ GameMessage::MSG_DO_MOVETO,              1, { R_LOC } },
	{ GameMessage::MSG_DO_ATTACKMOVETO,        1, { R_LOC } },
	{ GameMessage::MSG_DO_FORCEMOVETO,         1, { R_LOC } },
	{ GameMessage::MSG_ADD_WAYPOINT,           1, { R_LOC } },
	{ GameMessage::MSG_DO_GUARD_POSITION,      2, { R_LOC, R_INT } },
	{ GameMessage::MSG_DO_GUARD_OBJECT,        2, { R_TGT_REQ, R_INT } },
	{ GameMessage::MSG_DO_STOP,                0, {} },
	{ GameMessage::MSG_DO_SCATTER,             0, {} },
	{ GameMessage::MSG_DO_CHEER,               0, {} },
	{ GameMessage::MSG_DO_SALVAGE,             1, { R_LOC } },
	{ GameMessage::MSG_CREATE_FORMATION,       0, {} },
	{ GameMessage::MSG_SET_MINE_CLEARING_DETAIL, 0, {} },

	// Beacons, self-destruct, retaliation
	{ GameMessage::MSG_PLACE_BEACON,           1, { R_LOC } },
	{ GameMessage::MSG_REMOVE_BEACON,          0, {} },
	{ GameMessage::MSG_SELF_DESTRUCT,          1, { R_BOOL } },
#if RETAIL_COMPATIBLE_CRC
	{ GameMessage::MSG_ENABLE_RETALIATION_MODE, 2, { R_INT, R_BOOL } },
#else
	{ GameMessage::MSG_ENABLE_RETALIATION_MODE, 1, { R_BOOL } },
#endif
};

const FixedMsgSchema* findFixedSchema(GameMessage::Type msgType)
{
	for (const FixedMsgSchema& s : kFixedSchemas)
	{
		if (s.msgType == msgType)
			return &s;
	}
	return nullptr;
}

bool isHandWrittenWhitelisted(GameMessage::Type msgType)
{
	switch (msgType)
	{
	case GameMessage::MSG_CREATE_SELECTED_GROUP:
	case GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND:
	case GameMessage::MSG_REMOVE_FROM_SELECTED_GROUP:
	case GameMessage::MSG_CREATE_TEAM0:
	case GameMessage::MSG_CREATE_TEAM1:
	case GameMessage::MSG_CREATE_TEAM2:
	case GameMessage::MSG_CREATE_TEAM3:
	case GameMessage::MSG_CREATE_TEAM4:
	case GameMessage::MSG_CREATE_TEAM5:
	case GameMessage::MSG_CREATE_TEAM6:
	case GameMessage::MSG_CREATE_TEAM7:
	case GameMessage::MSG_CREATE_TEAM8:
	case GameMessage::MSG_CREATE_TEAM9:
	case GameMessage::MSG_SET_BEACON_TEXT:
	case GameMessage::MSG_DO_WEAPON_AT_LOCATION:
	case GameMessage::MSG_DO_SPECIAL_POWER_AT_LOCATION:
	case GameMessage::MSG_EVACUATE:
		return true;
	default:
		return false;
	}
}

ValidationResult makeReject(RejectReason code, const std::string& reason)
{
	ValidationResult r;
	r.accepted = false;
	r.reasonCode = code;
	r.reason = reason;
	return r;
}

bool checkObjectArg(uint32_t rawId, ObjCheck check, Player* player, RejectReason& outCode, std::string& outReason)
{
	if (check == ObjCheck::None || check == ObjCheck::Unused)
		return true;

	const ObjectID oid = static_cast<ObjectID>(rawId);
	if (oid == INVALID_ID)
	{
		if (check == ObjCheck::OwnedOptional || check == ObjCheck::TargetOptional)
			return true;
		outCode = (check == ObjCheck::OwnedRequired) ? RejectReason::Unauthorized : RejectReason::InvalidTarget;
		outReason = "missing required objectID (INVALID_ID)";
		return false;
	}

	Object* obj = TheGameLogic ? TheGameLogic->findObjectByID(oid) : nullptr;
	if (!obj)
	{
		outCode = (check == ObjCheck::OwnedRequired || check == ObjCheck::OwnedOptional)
			? RejectReason::Unauthorized
			: RejectReason::InvalidTarget;
		outReason = "objectID does not exist";
		return false;
	}

	if (check == ObjCheck::OwnedRequired || check == ObjCheck::OwnedOptional)
	{
		if (obj->getControllingPlayer() != player)
		{
			outCode = RejectReason::Unauthorized;
			outReason = "object not controlled by sender";
			return false;
		}
	}
	return true;
}

} // namespace

void CommandValidator::reset()
{
	m_buckets.clear();
}

bool CommandValidator::consumeRateToken(int playerIndex, double nowSec)
{
	TokenBucket& b = m_buckets[playerIndex];
	if (!b.initialized)
	{
		b.tokens = RATE_LIMIT_BURST;
		b.lastUpdateSec = nowSec;
		b.initialized = true;
	}
	else
	{
		const double dt = std::max(0.0, nowSec - b.lastUpdateSec);
		b.tokens = std::min(RATE_LIMIT_BURST, b.tokens + dt * RATE_LIMIT_CMDS_PER_SEC);
		b.lastUpdateSec = nowSec;
	}

	if (b.tokens < 1.0)
		return false;

	b.tokens -= 1.0;
	return true;
}

ValidationResult CommandValidator::validate(int playerIndex, const UserCmd& cmd, double nowSec)
{
	// 1. Rate limit (token bucket: 60 cmds/s, burst 120).
	if (!consumeRateToken(playerIndex, nowSec))
	{
		return makeReject(RejectReason::RateLimited, "rate limit exceeded (60 cmd/s, burst 120)");
	}

	// 2. Authenticated player lookup.
	if (!TheGameLogic || !ThePlayerList || playerIndex < 0 || playerIndex >= ThePlayerList->getPlayerCount())
	{
		return makeReject(RejectReason::Unauthorized, "invalid player index");
	}
	Player* player = ThePlayerList->getNthPlayer(playerIndex);
	if (!player)
	{
		return makeReject(RejectReason::Unauthorized, "player not found");
	}

	// 3. Whitelist check (reject debug range, lockstep/replay-only, and undispatched types).
	if (!isValidNetworkMsgType(cmd.msgType))
	{
		return makeReject(RejectReason::InvalidMsgType, "message type outside allowed network range");
	}

	const GameMessage::Type msgType = static_cast<GameMessage::Type>(cmd.msgType);
	const FixedMsgSchema* fixedSchema = findFixedSchema(msgType);
	if (!fixedSchema && !isHandWrittenWhitelisted(msgType))
	{
		return makeReject(RejectReason::InvalidMsgType, "message type not whitelisted for clients");
	}

	// 4. Finite Real/Location and map extent check on all arguments.
	Region3D mapExtent;
	bool hasExtent = false;
	if (TheTerrainLogic)
	{
		TheTerrainLogic->getExtent(&mapExtent);
		hasExtent = (mapExtent.hi.x > mapExtent.lo.x && mapExtent.hi.y > mapExtent.lo.y);
	}

	for (const UserCmdArg& arg : cmd.args)
	{
		if (arg.type == UserCmdArgType::Real)
		{
			if (!std::isfinite(arg.data.real))
				return makeReject(RejectReason::InvalidArgs, "non-finite real argument");
		}
		else if (arg.type == UserCmdArgType::Location)
		{
			const float x = arg.data.location.x;
			const float y = arg.data.location.y;
			const float z = arg.data.location.z;
			if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
				return makeReject(RejectReason::InvalidArgs, "non-finite location component");

			if (hasExtent)
			{
				if (x < mapExtent.lo.x - MAP_EXTENT_MARGIN || x > mapExtent.hi.x + MAP_EXTENT_MARGIN ||
					y < mapExtent.lo.y - MAP_EXTENT_MARGIN || y > mapExtent.hi.y + MAP_EXTENT_MARGIN ||
					z < -1000.0f || z > 10000.0f)
				{
					return makeReject(RejectReason::OutOfBounds, "location outside map extent");
				}
			}
		}
	}

	// 5. Variable-length / hand-written schemas.
	if (!fixedSchema)
	{
		if (msgType == GameMessage::MSG_CREATE_SELECTED_GROUP ||
			msgType == GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND)
		{
			if (cmd.args.size() < 2 || cmd.args[0].type != UserCmdArgType::Boolean)
				return makeReject(RejectReason::InvalidArgs, "CREATE_SELECTED_GROUP requires bool + >=1 objectID");

			ValidationResult ok;
			ok.sanitizedCmd.clientSeq = cmd.clientSeq;
			ok.sanitizedCmd.clientFrameHint = cmd.clientFrameHint;
			ok.sanitizedCmd.msgType = cmd.msgType;
			ok.sanitizedCmd.args.reserve(cmd.args.size());
			ok.sanitizedCmd.args.push_back(cmd.args[0]);

			for (size_t i = 1; i < cmd.args.size(); ++i)
			{
				if (cmd.args[i].type != UserCmdArgType::ObjectID)
					return makeReject(RejectReason::InvalidArgs, "CREATE_SELECTED_GROUP arg must be objectID");

				const ObjectID oid = static_cast<ObjectID>(cmd.args[i].data.objectID);
				Object* obj = TheGameLogic->findObjectByID(oid);
				if (!obj || obj->getControllingPlayer() != player)
				{
					std::printf("[CommandValidator] Dropped non-owned/missing objID=%u from player=%d in CREATE_SELECTED_GROUP\n",
						static_cast<unsigned>(oid), playerIndex);
					std::fflush(stdout);
					continue;
				}
				ok.sanitizedCmd.args.push_back(cmd.args[i]);
			}

			if (ok.sanitizedCmd.args.size() <= 1)
				return makeReject(RejectReason::Unauthorized, "no owned objects remain in selection");

			ok.accepted = true;
			return ok;
		}

		if (msgType == GameMessage::MSG_REMOVE_FROM_SELECTED_GROUP)
		{
			if (cmd.args.empty())
				return makeReject(RejectReason::InvalidArgs, "REMOVE_FROM_SELECTED_GROUP requires >=1 objectID");

			ValidationResult ok;
			ok.sanitizedCmd.clientSeq = cmd.clientSeq;
			ok.sanitizedCmd.clientFrameHint = cmd.clientFrameHint;
			ok.sanitizedCmd.msgType = cmd.msgType;
			ok.sanitizedCmd.args.reserve(cmd.args.size());

			for (size_t i = 0; i < cmd.args.size(); ++i)
			{
				if (cmd.args[i].type != UserCmdArgType::ObjectID)
					return makeReject(RejectReason::InvalidArgs, "REMOVE_FROM_SELECTED_GROUP arg must be objectID");

				const ObjectID oid = static_cast<ObjectID>(cmd.args[i].data.objectID);
				Object* obj = TheGameLogic->findObjectByID(oid);
				if (!obj || obj->getControllingPlayer() != player)
				{
					std::printf("[CommandValidator] Dropped non-owned/missing objID=%u from player=%d in REMOVE_FROM_SELECTED_GROUP\n",
						static_cast<unsigned>(oid), playerIndex);
					std::fflush(stdout);
					continue;
				}
				ok.sanitizedCmd.args.push_back(cmd.args[i]);
			}

			if (ok.sanitizedCmd.args.empty())
				return makeReject(RejectReason::Unauthorized, "no owned objects remain to deselect");

			ok.accepted = true;
			return ok;
		}

		if (msgType >= GameMessage::MSG_CREATE_TEAM0 && msgType <= GameMessage::MSG_CREATE_TEAM9)
		{
			ValidationResult ok;
			ok.sanitizedCmd.clientSeq = cmd.clientSeq;
			ok.sanitizedCmd.clientFrameHint = cmd.clientFrameHint;
			ok.sanitizedCmd.msgType = cmd.msgType;
			ok.sanitizedCmd.args.reserve(cmd.args.size());

			for (size_t i = 0; i < cmd.args.size(); ++i)
			{
				if (cmd.args[i].type != UserCmdArgType::ObjectID)
					return makeReject(RejectReason::InvalidArgs, "CREATE_TEAM arg must be objectID");

				const ObjectID oid = static_cast<ObjectID>(cmd.args[i].data.objectID);
				Object* obj = TheGameLogic->findObjectByID(oid);
				if (!obj || obj->getControllingPlayer() != player)
				{
					std::printf("[CommandValidator] Dropped non-owned/missing objID=%u from player=%d in CREATE_TEAM\n",
						static_cast<unsigned>(oid), playerIndex);
					std::fflush(stdout);
					continue;
				}
				ok.sanitizedCmd.args.push_back(cmd.args[i]);
			}

			// 0 args clears the hotkey group; if >=1 args were sent, at least one must be owned.
			if (!cmd.args.empty() && ok.sanitizedCmd.args.empty())
				return makeReject(RejectReason::Unauthorized, "no owned objects remain in control group");

			ok.accepted = true;
			return ok;
		}

		if (msgType == GameMessage::MSG_SET_BEACON_TEXT)
		{
			if (cmd.args.size() > MAX_BEACON_TEXT_CHARS)
				return makeReject(RejectReason::InvalidArgs, "SET_BEACON_TEXT exceeds 64 wideChars");
			for (const UserCmdArg& arg : cmd.args)
			{
				if (arg.type != UserCmdArgType::WideChar)
					return makeReject(RejectReason::InvalidArgs, "SET_BEACON_TEXT args must be wideChar");
			}
			ValidationResult ok;
			ok.accepted = true;
			ok.sanitizedCmd = cmd;
			return ok;
		}

		if (msgType == GameMessage::MSG_DO_WEAPON_AT_LOCATION)
		{
			// Per GUICommandTranslator & CommandXlat:
			//   3 args: (int weaponSlot, location targetPos, int maxShots)
			//   4 args: (int weaponSlot, location targetPos, int maxShots, objectID objectInWay)
			if (cmd.args.size() != 3 && cmd.args.size() != 4)
				return makeReject(RejectReason::InvalidArgs, "DO_WEAPON_AT_LOCATION expects 3 or 4 args");
			if (cmd.args[0].type != UserCmdArgType::Integer ||
				cmd.args[1].type != UserCmdArgType::Location ||
				cmd.args[2].type != UserCmdArgType::Integer)
				return makeReject(RejectReason::InvalidArgs, "DO_WEAPON_AT_LOCATION arg type mismatch");
			if (cmd.args.size() == 4)
			{
				if (cmd.args[3].type != UserCmdArgType::ObjectID)
					return makeReject(RejectReason::InvalidArgs, "DO_WEAPON_AT_LOCATION arg 3 must be objectID");
				RejectReason rc = RejectReason::None;
				std::string reason;
				if (!checkObjectArg(cmd.args[3].data.objectID, ObjCheck::TargetOptional, player, rc, reason))
					return makeReject(rc, reason);
			}
			ValidationResult ok;
			ok.accepted = true;
			ok.sanitizedCmd = cmd;
			return ok;
		}

		if (msgType == GameMessage::MSG_DO_SPECIAL_POWER_AT_LOCATION)
		{
			// Per GameLogic::onDoSpecialPowerAtLocation:
			//   5 args: (int spID, location dest, objectID objectInWay, int options, objectID sourceID)
			//   6 args: (int spID, location dest, real angle, objectID objectInWay, int options, objectID sourceID)
			const bool hasAngle = (cmd.args.size() == 6);
			if (cmd.args.size() != 5 && !hasAngle)
				return makeReject(RejectReason::InvalidArgs, "DO_SPECIAL_POWER_AT_LOCATION expects 5 or 6 args");

			size_t idx = 0;
			if (cmd.args[idx++].type != UserCmdArgType::Integer)
				return makeReject(RejectReason::InvalidArgs, "DO_SPECIAL_POWER_AT_LOCATION arg 0 must be int");
			if (cmd.args[idx++].type != UserCmdArgType::Location)
				return makeReject(RejectReason::InvalidArgs, "DO_SPECIAL_POWER_AT_LOCATION arg 1 must be location");
			if (hasAngle && cmd.args[idx++].type != UserCmdArgType::Real)
				return makeReject(RejectReason::InvalidArgs, "DO_SPECIAL_POWER_AT_LOCATION angle arg must be real");

			const size_t objInWayIdx = idx++;
			if (cmd.args[objInWayIdx].type != UserCmdArgType::ObjectID)
				return makeReject(RejectReason::InvalidArgs, "DO_SPECIAL_POWER_AT_LOCATION objectInWay must be objectID");
			if (cmd.args[idx++].type != UserCmdArgType::Integer)
				return makeReject(RejectReason::InvalidArgs, "DO_SPECIAL_POWER_AT_LOCATION options must be int");

			const size_t sourceIdx = idx++;
			if (cmd.args[sourceIdx].type != UserCmdArgType::ObjectID)
				return makeReject(RejectReason::InvalidArgs, "DO_SPECIAL_POWER_AT_LOCATION sourceID must be objectID");

			RejectReason rc = RejectReason::None;
			std::string reason;
			if (!checkObjectArg(cmd.args[objInWayIdx].data.objectID, ObjCheck::TargetOptional, player, rc, reason))
				return makeReject(rc, reason);
			if (!checkObjectArg(cmd.args[sourceIdx].data.objectID, ObjCheck::OwnedOptional, player, rc, reason))
				return makeReject(rc, reason);

			ValidationResult ok;
			ok.accepted = true;
			ok.sanitizedCmd = cmd;
			return ok;
		}

		if (msgType == GameMessage::MSG_EVACUATE)
		{
			// Per GameLogic::onEvacuate: location arg is commented out; handler reads 0 args.
			if (!cmd.args.empty())
				return makeReject(RejectReason::InvalidArgs, "EVACUATE expects 0 args");
			ValidationResult ok;
			ok.accepted = true;
			ok.sanitizedCmd = cmd;
			return ok;
		}

		return makeReject(RejectReason::InvalidMsgType, "unhandled whitelisted message type");
	}

	// 6. Fixed-schema argument count, type, and ownership/target validation.
	if (cmd.args.size() != fixedSchema->argCount)
	{
		return makeReject(RejectReason::InvalidArgs, "argument count mismatch");
	}

	for (uint8_t i = 0; i < fixedSchema->argCount; ++i)
	{
		const ArgRule& rule = fixedSchema->rules[i];
		if (cmd.args[i].type != rule.type)
			return makeReject(RejectReason::InvalidArgs, "argument type mismatch");

		if (rule.type == UserCmdArgType::ObjectID)
		{
			RejectReason rc = RejectReason::None;
			std::string reason;
			if (!checkObjectArg(cmd.args[i].data.objectID, rule.objCheck, player, rc, reason))
				return makeReject(rc, reason);
		}
	}

	ValidationResult ok;
	ok.accepted = true;
	ok.sanitizedCmd = cmd;
	return ok;
}

} // namespace Net
