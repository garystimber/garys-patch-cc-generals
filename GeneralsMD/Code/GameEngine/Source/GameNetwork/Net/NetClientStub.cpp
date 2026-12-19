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

// TheSuperHackers @feature S2-04/S5-01 Headless -netclient test runner backed by NetClient.

#include "GameNetwork/Net/NetClientStub.h"
#include "GameNetwork/Net/NetClient.h"
#include "GameNetwork/Net/NetProtocol.h"

#include "Common/GameEngine.h"
#include "Common/MessageStream.h"
#include "Common/SpecialPower.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameNetwork/Net/ProgressionMirror.h"
#include "GameLogic/Module/ProductionUpdate.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace Net
{
namespace
{

void pumpForMs(NetClient& client, DWORD durationMs)
{
	const DWORD start = GetTickCount();
	while (!client.isDisconnected() && (GetTickCount() - start) < durationMs)
	{
		client.poll();
		Sleep(10);
	}
}

std::string toLowerCopy(const std::string& s)
{
	std::string out = s;
	for (char& c : out)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return out;
}

float parseFloatToken(const std::string& tok)
{
	const std::string lo = toLowerCopy(tok);
	if (lo == "nan")
		return std::numeric_limits<float>::quiet_NaN();
	if (lo == "inf" || lo == "+inf")
		return std::numeric_limits<float>::infinity();
	if (lo == "-inf")
		return -std::numeric_limits<float>::infinity();
	return static_cast<float>(std::strtod(tok.c_str(), nullptr));
}

bool resolveObjectToken(const NetClient& client, const std::string& tok, uint32_t& outID)
{
	const std::vector<DebugObjectEntry>& ownObjects = client.ownDebugObjects();
	const std::string lo = toLowerCopy(tok);
	if (lo == "$barracks" && TheThingFactory) {
		const auto* tpl=TheThingFactory->findTemplate("ChinaBarracks",FALSE);
		if (!tpl) return false;
		for (const auto& state : client.worldObjects())
			if (!state.isGhost && state.ownerPlayerIndex==client.realPlayerIndex() && state.templateID==tpl->getTemplateID()) {
				outID=state.objectID; return true;
			}
		return false;
	}
	if (lo == "$hq")
	{
		for (const auto& e : ownObjects)
			if (toLowerCopy(e.templateName).find("commandcenter") != std::string::npos)
			{ outID=e.objectID; return true; }
		return false;
	}
	if (lo == "$dozer")
	{
		for (const DebugObjectEntry& e : ownObjects)
		{
			const std::string tlo = toLowerCopy(e.templateName);
			if (tlo.find("dozer") != std::string::npos || tlo.find("worker") != std::string::npos)
			{
				outID = e.objectID;
				return true;
			}
		}
		if (!ownObjects.empty())
		{
			outID = ownObjects[0].objectID;
			return true;
		}
		return false;
	}
	if (lo.rfind("$obj", 0) == 0 && lo.size() > 4)
	{
		const size_t idx = static_cast<size_t>(std::strtoul(lo.c_str() + 4, nullptr, 10));
		if (idx < ownObjects.size())
		{
			outID = ownObjects[idx].objectID;
			return true;
		}
		return false;
	}
	char* endp = nullptr;
	const unsigned long val = std::strtoul(tok.c_str(), &endp, 10);
	if (endp && endp != tok.c_str())
	{
		outID = static_cast<uint32_t>(val);
		return true;
	}
	return false;
}

bool parseMsgTypeToken(const std::string& tok, uint16_t& outType)
{
	char* endp = nullptr;
	const unsigned long num = std::strtoul(tok.c_str(), &endp, 10);
	if (endp && *endp == '\0' && endp != tok.c_str())
	{
		outType = static_cast<uint16_t>(num);
		return true;
	}

	if (tok == "MSG_CREATE_SELECTED_GROUP")          { outType = static_cast<uint16_t>(GameMessage::MSG_CREATE_SELECTED_GROUP); return true; }
	if (tok == "MSG_CREATE_SELECTED_GROUP_NO_SOUND") { outType = static_cast<uint16_t>(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND); return true; }
	if (tok == "MSG_DESTROY_SELECTED_GROUP")         { outType = static_cast<uint16_t>(GameMessage::MSG_DESTROY_SELECTED_GROUP); return true; }
	if (tok == "MSG_DO_MOVETO")                      { outType = static_cast<uint16_t>(GameMessage::MSG_DO_MOVETO); return true; }
	if (tok == "MSG_DO_STOP")                        { outType = static_cast<uint16_t>(GameMessage::MSG_DO_STOP); return true; }
	if (tok == "MSG_DO_ATTACK_OBJECT")               { outType = static_cast<uint16_t>(GameMessage::MSG_DO_ATTACK_OBJECT); return true; }
	if (tok == "MSG_LOGIC_CRC")                      { outType = static_cast<uint16_t>(GameMessage::MSG_LOGIC_CRC); return true; }
	if (tok == "MSG_SET_REPLAY_CAMERA")              { outType = static_cast<uint16_t>(GameMessage::MSG_SET_REPLAY_CAMERA); return true; }
	if (tok == "MSG_DEBUG_KILL_SELECTION")           { outType = static_cast<uint16_t>(NET_MSG_TYPE_MAX_EXCLUSIVE + 1); return true; }
	if (tok == "MSG_DEBUG_HURT_OBJECT")              { outType = static_cast<uint16_t>(NET_MSG_TYPE_MAX_EXCLUSIVE + 2); return true; }
	if (tok == "MSG_DEBUG_KILL_OBJECT")              { outType = static_cast<uint16_t>(NET_MSG_TYPE_MAX_EXCLUSIVE + 3); return true; }
	if (tok == "MSG_EVACUATE")                       { outType = static_cast<uint16_t>(GameMessage::MSG_EVACUATE); return true; }
	return false;
}

bool parseRawArg(const NetClient& client, const std::string& tok, UserCmdArg& outArg)
{
	const size_t colon = tok.find(':');
	if (colon == std::string::npos)
		return false;
	const std::string kind = toLowerCopy(tok.substr(0, colon));
	const std::string val = tok.substr(colon + 1);

	if (kind == "int")
	{
		outArg = UserCmdArg::makeInt(static_cast<int32_t>(std::strtol(val.c_str(), nullptr, 10)));
		return true;
	}
	if (kind == "real")
	{
		outArg = UserCmdArg::makeReal(parseFloatToken(val));
		return true;
	}
	if (kind == "bool")
	{
		outArg = UserCmdArg::makeBool(val == "1" || toLowerCopy(val) == "true");
		return true;
	}
	if (kind == "obj")
	{
		uint32_t oid = 0;
		if (!resolveObjectToken(client, val, oid))
			return false;
		outArg = UserCmdArg::makeObjectID(oid);
		return true;
	}
	if (kind == "loc")
	{
		const size_t c1 = val.find(',');
		if (c1 == std::string::npos)
			return false;
		const size_t c2 = val.find(',', c1 + 1);
		const float x = parseFloatToken(val.substr(0, c1));
		const float y = (c2 == std::string::npos)
			? parseFloatToken(val.substr(c1 + 1))
			: parseFloatToken(val.substr(c1 + 1, c2 - c1 - 1));
		const float z = (c2 == std::string::npos) ? 0.0f : parseFloatToken(val.substr(c2 + 1));
		outArg = UserCmdArg::makeLocation(x, y, z);
		return true;
	}
	if (kind == "wchar")
	{
		outArg = UserCmdArg::makeWideChar(static_cast<uint16_t>(std::strtoul(val.c_str(), nullptr, 10)));
		return true;
	}
	return false;
}

bool executeScriptCommand(NetClient& client, const std::string& line, bool quietLog, bool& outWantExit)
{
	std::istringstream iss(line);
	std::string verb;
	if (!(iss >> verb))
		return true;
	if (verb[0] == '#')
		return true;

	const std::string v = toLowerCopy(verb);
	if (v == "exit")
	{
		outWantExit = true;
		return true;
	}
	if (v == "wait")
	{
		int frames = 0;
		iss >> frames;
		if (frames > 0)
		{
			if (!quietLog)
			{
				std::printf("[NetClient] Script: wait %d frames\n", frames);
				std::fflush(stdout);
			}
			pumpForMs(client, static_cast<DWORD>(frames) * 33u);
		}
		return true;
	}
	// TheSuperHackers @feature QA 2026-12-16 Headless pause control: "pause" / "unpause".
	if (v == "pause" || v == "unpause")
	{
		client.requestPause(v == "pause");
		return true;
	}
	if (v == "repeat")
	{
		int count = 0;
		iss >> count;
		std::string rest;
		std::getline(iss, rest);
		std::printf("[NetClient] Script: repeat %d -> %s\n", count, rest.c_str());
		std::fflush(stdout);
		for (int i = 0; i < count && !client.isDisconnected() && !outWantExit; ++i)
		{
			executeScriptCommand(client, rest, true, outWantExit);
			if ((i & 31) == 31)
				client.poll();
		}
		return true;
	}
	if (v == "select")
	{
		UserCmd cmd;
		cmd.msgType = static_cast<uint16_t>(GameMessage::MSG_CREATE_SELECTED_GROUP);
		cmd.args.push_back(UserCmdArg::makeBool(true));
		std::string tok;
		while (iss >> tok)
		{
			uint32_t oid = 0;
			if (resolveObjectToken(client, tok, oid))
				cmd.args.push_back(UserCmdArg::makeObjectID(oid));
		}
		client.sendUserCmd(cmd, false);
		if (!quietLog)
		{
			std::printf("[NetClient] Script: select (seq=%u ids=%u)\n",
				static_cast<unsigned>(cmd.clientSeq),
				static_cast<unsigned>(cmd.args.size() > 0 ? cmd.args.size() - 1 : 0));
			std::fflush(stdout);
		}
		return true;
	}
	if (v == "upgrade" || v == "cancelupgrade")
	{
		std::string name;
		if (!(iss >> name) || !TheUpgradeCenter) return false;
		const UpgradeTemplate* tpl = TheUpgradeCenter->findUpgrade(name.c_str());
		if (!tpl) return false;
		UserCmd cmd;
		if (v == "upgrade")
		{
			std::string producer;
			uint32_t id = 0;
			if (!(iss >> producer) || !resolveObjectToken(client,producer,id)) return false;
			cmd.msgType = static_cast<uint16_t>(GameMessage::MSG_QUEUE_UPGRADE);
			cmd.args.push_back(UserCmdArg::makeObjectID(id));
		}
		else cmd.msgType = static_cast<uint16_t>(GameMessage::MSG_CANCEL_UPGRADE);
		cmd.args.push_back(UserCmdArg::makeInt(static_cast<int32_t>(tpl->getUpgradeNameKey())));
		return client.sendUserCmd(cmd);
	}
	if (v=="buy-science" || v=="check-science")
	{
		std::string name;
		if (!(iss>>name) || !TheScienceStore) return false;
		const ScienceType id=TheScienceStore->getScienceFromInternalName(name.c_str());
		if (!TheScienceStore->isValidScience(id)) return false;
		if (v=="buy-science") {
			UserCmd cmd;
			cmd.msgType=static_cast<uint16_t>(GameMessage::MSG_PURCHASE_SCIENCE);
			cmd.args.push_back(UserCmdArg::makeInt(static_cast<Int>(id)));
			return client.sendUserCmd(cmd);
		}
		Int rank=-1,skill=-1,points=-1;
		ScienceVec known;
		const auto& ps=client.playerState();
		bool ok=mirrorProgression(ps,rank,skill,points,known) && !mirrorProgression(ps,rank,skill,points,known);
		const auto count=std::count(known.begin(),known.end(),id);
		// Exercise rank changes, partial XP, and an authoritative reset on the same mirror.
		auto promoted=ps;
		promoted.rankLevel=2;
		promoted.skillPoints=950;
		promoted.sciencePurchasePoints=3;
		promoted.sciences.clear();
		ok=ok && mirrorProgression(promoted,rank,skill,points,known) && rank==2 && skill==950 && points==3 && known.empty();
		ok=ok && mirrorProgression(ps,rank,skill,points,known) && rank==ps.rankLevel && skill==static_cast<Int>(ps.skillPoints) && std::count(known.begin(),known.end(),id)==count;
		auto invalid=ps;
		invalid.sciences.push_back(UINT32_MAX);
		invalid.sciencePurchasePoints+=1;
		const auto before=known;
		ok=ok && !mirrorProgression(invalid,rank,skill,points,known) && known==before && points==static_cast<Int>(ps.sciencePurchasePoints);
		auto invalidXp=ps;
		invalidXp.skillPoints=0x80000000u;
		ok=ok && !mirrorProgression(invalidXp,rank,skill,points,known) && skill==static_cast<Int>(ps.skillPoints);
		std::printf("[BuildTest] science rank=%d points=%d owned=%u mirror=%s xp=%d\n",rank,points,unsigned(count),ok?"ok":"FAILED",skill);
		return ok;
	}
	if (v == "check-eva")
	{
		std::string name;
		if (!(iss >> name)) return false;
		std::printf("[BuildTest] eva name=%s count=%u frame=%u\n", name.c_str(), unsigned(client.eventCountByName(name.c_str())), unsigned(client.appliedFrame()));
		return true;
	}
	if (v == "check-timer" || v == "power-at")
	{
		if (!TheSpecialPowerStore) return false;
		std::string spName;
		if (!(iss >> spName)) return false;
		const SpecialPowerTemplate* sp = TheSpecialPowerStore->findSpecialPowerTemplate(spName.c_str());
		if (!sp) return false;
		if (v == "check-timer")
		{
			std::string token;
			uint32_t id = 0;
			if (!(iss >> token) || !resolveObjectToken(client, token, id)) return false;
			for (const auto& obj : client.worldObjects())
			{
				if (obj.objectID != id) continue;
				for (const auto& t : obj.timers)
				{
					if (t.id == sp->getID())
					{
						std::printf("[BuildTest] timer sp=%s readyFrame=%u progress=%u frame=%u\n",
							spName.c_str(), unsigned(t.readyFrame), unsigned(t.progress), unsigned(client.appliedFrame()));
						return true;
					}
				}
				std::printf("[BuildTest] timer sp=%s missing frame=%u\n", spName.c_str(), unsigned(client.appliedFrame()));
				return true;
			}
			return false;
		}
		float x = 0.0f, y = 0.0f, z = 0.0f;
		std::string token;
		uint32_t srcId = 0;
		if (!(iss >> x >> y >> z >> token) || !resolveObjectToken(client, token, srcId)) return false;
		UserCmd cmd;
		cmd.msgType = static_cast<uint16_t>(GameMessage::MSG_DO_SPECIAL_POWER_AT_LOCATION);
		cmd.args = {
			UserCmdArg::makeInt(static_cast<int32_t>(sp->getID())),
			UserCmdArg::makeLocation(x, y, z),
			UserCmdArg::makeReal(INVALID_ANGLE),
			UserCmdArg::makeObjectID(0u),
			UserCmdArg::makeInt(0),
			UserCmdArg::makeObjectID(srcId)
		};
		return client.sendUserCmd(cmd);
	}
	if (v=="sell" || v=="cancelbuild" || v=="rally" || v=="inspectrally") {
		UserCmd cmd;
		if (v=="rally" || v=="inspectrally") {
			std::string token; uint32_t id=0;
			if (!(iss>>token) || !resolveObjectToken(client,token,id)) return false;
			if (v=="inspectrally") {
				for (const auto& obj:client.worldObjects()) if (obj.objectID==id) {
					std::printf("[BuildTest] rally=%d xy=%.2f,%.2f\n",int(obj.rally.set),dequantizePosXY(obj.rally.x),dequantizePosXY(obj.rally.y));
					return true;
				}
				return false;
			}
			float x,y,z;
			if (!(iss>>x>>y>>z)) return false;
			cmd.msgType=static_cast<uint16_t>(GameMessage::MSG_SET_RALLY_POINT);
			cmd.args={UserCmdArg::makeObjectID(id),UserCmdArg::makeLocation(x,y,z)};
		} else cmd.msgType=static_cast<uint16_t>(v=="sell" ? GameMessage::MSG_SELL : GameMessage::MSG_DOZER_CANCEL_CONSTRUCT);
		return client.sendUserCmd(cmd);
	}
	if (v == "stocks")
	{
		for (const auto& s : client.worldObjects())
		{
			if (!s.isGhost && s.supplyBoxes >= 0)
				std::printf("[BuildTest] stock id=%u boxes=%d frame=%u\n", unsigned(s.objectID), int(s.supplyBoxes), unsigned(client.appliedFrame()));
		}
		return true;
	}
	// TheSuperHackers @fix CTO2 2026-12-13 Mirror remote power and temporary outages.
	if (v == "grids") {
		const auto& grids=client.playerState().grids;
		for (size_t i=0;i<grids.size();++i) {
			const auto& g=grids[i];
			std::printf("[Grid] player=%u power=%u/%u until=%u frame=%u\n",unsigned(i),g.produced,g.consumed,g.outageUntil,unsigned(client.appliedFrame()));
		}
		return true;
	}
	if (v == "economy")
	{
		const auto& ps = client.playerState();
		// Exercise the real control-bar entries without initializing Direct3D.
		ProductionQueueMirror mirror;
		bool match=true;
		for (size_t i=0; i<ps.queues.size(); )
		{
			size_t end=i+1;
			while (end<ps.queues.size() && ps.queues[end].producer==ps.queues[i].producer) ++end;
			const unsigned count=static_cast<unsigned>(end-i);
			mirror.apply(&ps.queues[i],count);
			const auto* entry=mirror.first();
			match &= mirror.size()==count;
			for (size_t j=i; j<end && entry; ++j,entry=mirror.next(entry))
			{
				const auto& q=ps.queues[j];
				const bool upgrade=entry->getProductionType()==PRODUCTION_UPGRADE;
				const uint32_t key=upgrade ? static_cast<uint32_t>(entry->getProductionUpgrade()->getUpgradeNameKey()) : entry->getProductionObject()->getTemplateID();
				match &= upgrade==q.upgrade && key==q.key && entry->getPercentComplete()==q.percent &&
					static_cast<uint32_t>(entry->getProductionID())==q.productionID && entry->getProductionQuantityRemaining()==q.remaining;
			}
			const auto* head=mirror.first();
			auto changed=std::vector<QueueItem>(ps.queues.begin()+i,ps.queues.begin()+end);
			changed.front().percent=static_cast<uint8_t>((changed.front().percent+1)%101);
			match &= !mirror.apply(changed.data(),count) && head && head==mirror.first() && head->getPercentComplete()==changed.front().percent;
			mirror.apply(nullptr,0);
			match &= !mirror.first() && !mirror.size();
			i=end;
		}
		std::printf("[BuildTest] mirror=%s\n",match ? "ok" : "FAILED");
		std::printf("[BuildTest] queue=%u",unsigned(ps.queues.size()));
		for (const auto& q : ps.queues)
			std::printf(" producer=%u kind=%s id=%u percent=%u",unsigned(q.producer),q.upgrade?"upgrade":"unit",unsigned(q.productionID),unsigned(q.percent));
		std::printf("\n");
		std::printf("[BuildTest] radar=%d frame=%u\n",int(ps.hasRadar),unsigned(client.appliedFrame()));
		std::printf("[BuildTest] money=%u power=%u/%u frame=%u\n",unsigned(ps.money),unsigned(ps.powerProduced),unsigned(ps.powerConsumed),unsigned(client.appliedFrame()));
		return true;
	}
	if (v == "produce" || v == "cancelunit")
	{
		UserCmd cmd;
		if (v == "produce")
		{
			std::string name;
			if (!(iss >> name) || !TheThingFactory) return false;
			const ThingTemplate* tpl = TheThingFactory->findTemplate(name.c_str(), FALSE);
			if (!tpl) return false;
			cmd.msgType = static_cast<uint16_t>(GameMessage::MSG_QUEUE_UNIT_CREATE);
			cmd.args.push_back(UserCmdArg::makeInt(tpl->getTemplateID()));
		}
		else cmd.msgType = static_cast<uint16_t>(GameMessage::MSG_CANCEL_UNIT_CREATE);
		int productionID;
		if (!(iss >> productionID)) return false;
		cmd.args.push_back(UserCmdArg::makeInt(productionID));
		return client.sendUserCmd(cmd);
	}
	if (v == "build" || v == "inspect")
	{
		std::string name;
		if (!(iss >> name) || !TheThingFactory) return false;
		const ThingTemplate* tpl = TheThingFactory->findTemplate(name.c_str(), FALSE);
		if (!tpl) { std::printf("[BuildTest] unknown template %s\n", name.c_str()); return false; }
		if (v == "inspect")
		{
			unsigned matches=0;
			for (const auto& state : client.worldObjects())
				if (state.templateID==tpl->getTemplateID() && state.ownerPlayerIndex==client.realPlayerIndex() && !state.isGhost)
				{
					++matches;
					std::printf("[BuildTest] %s id=%u progress=%u frame=%u vision=%u\n",name.c_str(),unsigned(state.objectID),unsigned(state.constructionPercent),unsigned(client.appliedFrame()),unsigned(state.shroudClearingRange));
				}
			if (!matches) std::printf("[BuildTest] no owned %s\n",name.c_str());
			return true;
		}
		float x,y,z,angle;
		if (!(iss >> x >> y >> z >> angle)) return false;
		UserCmd cmd;
		cmd.msgType=static_cast<uint16_t>(GameMessage::MSG_DOZER_CONSTRUCT);
		cmd.args={UserCmdArg::makeInt(tpl->getTemplateID()),UserCmdArg::makeLocation(x,y,z),UserCmdArg::makeReal(angle)};
		return client.sendUserCmd(cmd);
	}
	if (v == "move")
	{
		std::string sx, sy, sz;
		if (!(iss >> sx >> sy))
			return false;
		const float x = parseFloatToken(sx);
		const float y = parseFloatToken(sy);
		const float z = (iss >> sz) ? parseFloatToken(sz) : 0.0f;

		UserCmd cmd;
		cmd.msgType = static_cast<uint16_t>(GameMessage::MSG_DO_MOVETO);
		cmd.args.push_back(UserCmdArg::makeLocation(x, y, z));
		client.sendUserCmd(cmd, false);
		if (!quietLog)
		{
			std::printf("[NetClient] Script: move (%.1f, %.1f, %.1f) seq=%u\n",
				x, y, z, static_cast<unsigned>(cmd.clientSeq));
			std::fflush(stdout);
		}
		return true;
	}
	if (v == "raw")
	{
		std::string typeTok;
		if (!(iss >> typeTok))
			return false;
		uint16_t msgType = 0;
		if (!parseMsgTypeToken(typeTok, msgType))
		{
			std::printf("[NetClient] Script: unknown raw msgType \"%s\"\n", typeTok.c_str());
			std::fflush(stdout);
			return false;
		}

		UserCmd cmd;
		cmd.msgType = msgType;
		std::string argTok;
		while (iss >> argTok)
		{
			UserCmdArg arg;
			if (parseRawArg(client, argTok, arg))
				cmd.args.push_back(arg);
		}
		client.sendUserCmd(cmd, true);
		if (!quietLog)
		{
			std::printf("[NetClient] Script: raw type=%u args=%u seq=%u\n",
				static_cast<unsigned>(cmd.msgType),
				static_cast<unsigned>(cmd.args.size()),
				static_cast<unsigned>(cmd.clientSeq));
			std::fflush(stdout);
		}
		return true;
	}

	std::printf("[NetClient] Script: unknown verb \"%s\"\n", verb.c_str());
	std::fflush(stdout);
	return false;
}

void runDefaultStub(NetClient& client)
{
	UserCmd c1;
	c1.msgType = static_cast<uint16_t>(GameMessage::MSG_CREATE_SELECTED_GROUP);
	c1.args.push_back(UserCmdArg::makeBool(true));
	uint32_t dozerId = 101u;
	resolveObjectToken(client, "$dozer", dozerId);
	c1.args.push_back(UserCmdArg::makeObjectID(dozerId));
	client.sendUserCmd(c1, false);

	UserCmd c2;
	c2.msgType = static_cast<uint16_t>(GameMessage::MSG_DO_MOVETO);
	c2.args.push_back(UserCmdArg::makeLocation(120.0f, 240.0f, 10.0f));
	client.sendUserCmd(c2, false);

	UserCmd c3;
	c3.msgType = static_cast<uint16_t>(GameMessage::MSG_DO_STOP);
	client.sendUserCmd(c3, false);

	std::printf("[NetClient] Sent 3 default UserCmds on LANE_COMMANDS\n");
	std::fflush(stdout);
}

} // namespace

int NetClientStub::run(
	const char* addrPort,
	const char* playerName,
	int requestedSlot,
	const char* scriptPath,
	float fakeLossPct,
	int fakeLagMs,
	int dumpTableFrame,
	int eventDumpFrom,
	int eventDumpTo)
{
	std::vector<std::string> scriptLines;
	const bool hasScript = (scriptPath && scriptPath[0] != '\0');
	if (hasScript)
	{
		std::ifstream fin(scriptPath);
		if (!fin.is_open())
		{
			std::printf("[NetClient] Failed to open script file \"%s\"\n", scriptPath);
			std::fflush(stdout);
			return 1;
		}
		std::string line;
		while (std::getline(fin, line))
			scriptLines.push_back(line);
		std::printf("[NetClient] Loaded script \"%s\" (%u lines)\n",
			scriptPath, static_cast<unsigned>(scriptLines.size()));
		std::fflush(stdout);
	}

	NetClient client;
	if (!client.connect(addrPort, playerName, requestedSlot, fakeLossPct, fakeLagMs, dumpTableFrame, eventDumpFrom, eventDumpTo, true))
		return 1;

	const DWORD startMs = GetTickCount();
	const DWORD maxRunMs = 3600000;
	bool scriptExecuted = false;
	DWORD matchStartMs = 0;

	while (!client.isDisconnected() && (!TheGameEngine || !TheGameEngine->getQuitting()))
	{
		client.poll();

		if (client.isMatchStarted() && matchStartMs == 0)
			matchStartMs = GetTickCount();

		if (client.isMatchStarted() && !scriptExecuted &&
			(client.gotDebugObjectList() || (GetTickCount() - matchStartMs) >= 500u))
		{
			scriptExecuted = true;
			if (hasScript)
			{
				bool wantExit = false;
				for (const std::string& line : scriptLines)
				{
					if (client.isDisconnected() || wantExit)
						break;
					executeScriptCommand(client, line, false, wantExit);
					client.poll();
				}
				pumpForMs(client, 500u);
				std::printf("[NetClient] Script finished: sent=%u rejects=%u\n",
					static_cast<unsigned>(client.sentCmdCount()),
					static_cast<unsigned>(client.rejectCount()));
				std::fflush(stdout);
				break;
			}
			else
			{
				runDefaultStub(client);
			}
		}

		if ((GetTickCount() - startMs) >= maxRunMs)
		{
			std::printf("[NetClient] Safety timeout reached, exiting\n");
			std::fflush(stdout);
			break;
		}

		Sleep(10);
	}

	client.logSummary();
	client.disconnect();
	return client.exitCode();
}

} // namespace Net
