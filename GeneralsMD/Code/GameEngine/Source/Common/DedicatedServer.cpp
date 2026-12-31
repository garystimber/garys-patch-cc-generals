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

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/DedicatedServer.h"

#include "Common/GameEngine.h"
#include "Common/GlobalData.h"
#include "Common/DedicatedTickProbe.h"

#include "Common/KindOf.h"
#include "Common/MessageStream.h"
#include "Common/MultiplayerSettings.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/RandomValue.h"
#include "GameClient/ChallengeGenerals.h"
#include "GameClient/MapUtil.h"
#include "GameLogic/GameLogic.h"
#ifdef RTS_HAS_NETCODE
#include "GameLogic/Object.h"
#include "GameLogic/Module/AIUpdate.h"
#include "Common/ThingTemplate.h"
#endif
#include "GameNetwork/GameInfo.h"
#ifdef RTS_HAS_NETCODE
#include "GameNetwork/Net/NetServerManager.h"
#include "GameNetwork/Net/ClientSnapshotApplier.h"
#ifdef RTS_TEST_API
#include "GameNetwork/Net/TestApi.h"
#endif
extern bool g_testSupplyDepletion;
#endif

#include <mmsystem.h>
#include <psapi.h>
#include <random>
#include <set>

// TheSuperHackers @feature Headless dedicated server skirmish launcher and simulation loop.
namespace
{

#ifdef RTS_TEST_API
// QA: ZH_QA_ORDERS=file gives the orders of a recorded match (scripts/inventory/replay-orders.pl) to the live server at the same frames.
void playRecordedOrders()
{
	static FILE* file = getenv("ZH_QA_ORDERS") ? fopen(getenv("ZH_QA_ORDERS"), "r") : nullptr;
	static char line[4096];
	static unsigned frame = 0;
	static bool pending = false;
	while (file)
	{
		if (!pending)
		{
			if (!fgets(line, sizeof(line), file)) { fclose(file); file = nullptr; return; }
			frame = strtoul(line, nullptr, 10);
			pending = true;
		}
		if (frame > TheGameLogic->getFrame()) return;
		pending = false;
		strtok(line, " \r\n");
		const int type = atoi(strtok(nullptr, " \r\n")), player = atoi(strtok(nullptr, " \r\n"));
		if (type == GameMessage::MSG_LOGIC_CRC) continue;
		GameMessage* msg = newInstance(GameMessage)(static_cast<GameMessage::Type>(type));
		msg->friend_setPlayerIndex(player);
		int parts = 0;
		while (const char* arg = strtok(nullptr, " \r\n"))
		{
			Coord3D at;
			ICoord2D px;
			IRegion2D area;
			switch (arg[0])
			{
				case 'i': msg->appendIntegerArgument(static_cast<Int>(strtoul(arg + 1, nullptr, 10))); break;
				case 'r': msg->appendRealArgument(static_cast<Real>(atof(arg + 1))); break;
				case 'b': msg->appendBooleanArgument(arg[1] != '0'); break;
				case 'o': msg->appendObjectIDArgument(static_cast<ObjectID>(strtoul(arg + 1, nullptr, 10))); break;
				case 'd': msg->appendDrawableIDArgument(static_cast<DrawableID>(strtoul(arg + 1, nullptr, 10))); break;
				case 't': msg->appendTeamIDArgument(strtoul(arg + 1, nullptr, 10)); break;
				case 'l': sscanf(arg + 1, "%f,%f,%f", &at.x, &at.y, &at.z); msg->appendLocationArgument(at); break;
				case 'p': sscanf(arg + 1, "%d,%d", &px.x, &px.y); msg->appendPixelArgument(px); break;
				case 'g': sscanf(arg + 1, "%d,%d,%d,%d", &area.lo.x, &area.lo.y, &area.hi.x, &area.hi.y); msg->appendPixelRegionArgument(area); break;
				case 's': msg->appendTimestampArgument(strtoul(arg + 1, nullptr, 10)); break;
				case 'w': msg->appendWideCharArgument(static_cast<WideChar>(atoi(arg + 1))); break;
			}
			++parts;
		}
		// The recorder keeps only the mark of a checked building order (NetServerManager::dispatchValidatedCmd).
		if (type == GameMessage::MSG_DOZER_CONSTRUCT && parts == 4) msg->setPlacementSequence(1);
		TheCommandList->appendMessage(msg);
	}
}
#endif


// TheSuperHackers @feature S4-01 Parsed player slot spec supporting kind:faction[@team].
struct ParsedPlayerSpec
{
	SlotState state;
	Int playerTemplate;
	Int team;       ///< User-specified team label (-1 = own team / FFA)
	Int engineTeam; ///< Normalized 0..MAX_SLOTS-1 team index for SkirmishGameInfo (-1 = own team)
	Int startPos;   ///< TheSuperHackers @feature QA 2026-12-20 1-based start position from "#N" (0 = random)
	AsciiString rawSpec;
};

Bool parseTeamNumber(const AsciiString& token, Int& outTeam)
{
	AsciiString trimmed = token;
	trimmed.trim();
	const char* str = trimmed.str();
	if (!str || str[0] == '\0')
		return FALSE;
	for (const char* p = str; *p != '\0'; ++p)
	{
		if (*p < '0' || *p > '9')
			return FALSE;
	}
	outTeam = atoi(str);
	return TRUE;
}

// TheSuperHackers @feature Query process working set (KB) for dedicated soak telemetry.
unsigned long long getPeakWorkingSetKB()
{
	PROCESS_MEMORY_COUNTERS pmc;
	memset(&pmc, 0, sizeof(pmc));
	pmc.cb = sizeof(pmc);
	if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
		return static_cast<unsigned long long>(pmc.PeakWorkingSetSize / 1024u);
	return 0ull;
}

AsciiString trimAscii(const AsciiString& input)
{
	AsciiString s = input;
	s.trim();
	return s;
}

AsciiString stripTrailingPlayerCount(const AsciiString& displayName)
{
	// MapCache appends " (N)" to multiplayer display names, e.g. "Tournament Desert (2)".
	const char* str = displayName.str();
	const int len = displayName.getLength();
	if (len < 4 || str[len - 1] != ')')
		return displayName;

	int openParen = len - 2;
	while (openParen >= 0 && str[openParen] >= '0' && str[openParen] <= '9')
		--openParen;

	if (openParen >= 1 && openParen < len - 2 && str[openParen] == '(' && str[openParen - 1] == ' ')
	{
		AsciiString trimmed = displayName;
		trimmed.truncateBy(len - (openParen - 1));
		return trimmed;
	}
	return displayName;
}

AsciiString extractLeafNameNoExt(const AsciiString& path)
{
	const char* str = path.str();
	const char* lastSlash = strrchr(str, '\\');
	const char* lastFwd = strrchr(str, '/');
	const char* leaf = str;
	if (lastSlash && lastSlash + 1 > leaf)
		leaf = lastSlash + 1;
	if (lastFwd && lastFwd + 1 > leaf)
		leaf = lastFwd + 1;

	AsciiString name(leaf);
	if (name.endsWithNoCase(".map"))
		name.truncateBy(4);
	return name;
}

Bool resolveMapName(const AsciiString& requested, AsciiString& outCanonicalMap, const MapMetaData*& outMeta)
{
	outCanonicalMap.clear();
	outMeta = nullptr;

	if (!TheMapCache || requested.isEmpty())
		return FALSE;

	// 1. Direct lookup (full relative path such as "Maps\\Tournament Desert\\Tournament Desert.map").
	if (const MapMetaData* md = TheMapCache->findMap(requested))
	{
		outCanonicalMap = md->m_fileName;
		outMeta = md;
		return TRUE;
	}

	// 2. Standard official map layout: "Maps\\<name>\\<name>.map".
	AsciiString candidate;
	candidate.format("Maps\\%s\\%s.map", requested.str(), requested.str());
	if (const MapMetaData* md = TheMapCache->findMap(candidate))
	{
		outCanonicalMap = md->m_fileName;
		outMeta = md;
		return TRUE;
	}

	// 3. Scan MapCache by display name (with or without trailing " (N)") or leaf filename.
	for (MapCache::const_iterator it = TheMapCache->begin(); it != TheMapCache->end(); ++it)
	{
		const MapMetaData& md = it->second;
		if (!md.m_doesExist)
			continue;

		AsciiString displayAscii;
		displayAscii.translate(md.m_displayName);
		if (displayAscii.compareNoCase(requested) == 0 ||
			stripTrailingPlayerCount(displayAscii).compareNoCase(requested) == 0)
		{
			outCanonicalMap = it->first;
			outMeta = &md;
			return TRUE;
		}

		AsciiString leaf = extractLeafNameNoExt(it->first);
		if (leaf.compareNoCase(requested) == 0)
		{
			outCanonicalMap = it->first;
			outMeta = &md;
			return TRUE;
		}
	}

	return FALSE;
}

Bool parseSlotState(const AsciiString& token, SlotState& outState)
{
	if (token.compareNoCase("ai_easy") == 0 || token.compareNoCase("easy") == 0)
	{
		outState = SLOT_EASY_AI;
		return TRUE;
	}
	if (token.compareNoCase("ai_med") == 0 || token.compareNoCase("ai_medium") == 0 ||
		token.compareNoCase("med") == 0 || token.compareNoCase("medium") == 0)
	{
		outState = SLOT_MED_AI;
		return TRUE;
	}
	if (token.compareNoCase("ai_hard") == 0 || token.compareNoCase("ai_brutal") == 0 ||
		token.compareNoCase("hard") == 0 || token.compareNoCase("brutal") == 0)
	{
		outState = SLOT_BRUTAL_AI;
		return TRUE;
	}
	if (token.compareNoCase("human") == 0 || token.compareNoCase("player") == 0)
	{
		outState = SLOT_PLAYER;
		return TRUE;
	}
	return FALSE;
}

Int findPlayableTemplateByName(const char* name)
{
	if (!ThePlayerTemplateStore || !name)
		return -999;

	const Int count = ThePlayerTemplateStore->getPlayerTemplateCount();
	for (Int i = 0; i < count; ++i)
	{
		const PlayerTemplate* pt = ThePlayerTemplateStore->getNthPlayerTemplate(i);
		if (pt && pt->getName().compareNoCase(name) == 0)
			return i;
	}
	return -999;
}

Bool parseFactionTemplate(const AsciiString& token, Int& outTemplate)
{
	if (token.compareNoCase("random") == 0)
	{
		outTemplate = PLAYERTEMPLATE_RANDOM;
		return TRUE;
	}
	if (token.compareNoCase("observer") == 0 || token.compareNoCase("obs") == 0)
	{
		outTemplate = PLAYERTEMPLATE_OBSERVER;
		return TRUE;
	}

	struct FactionAlias
	{
		const char* alias;
		const char* templateName;
	};
	static const FactionAlias aliases[] =
	{
		{ "usa", "FactionAmerica" },
		{ "america", "FactionAmerica" },
		{ "china", "FactionChina" },
		{ "gla", "FactionGLA" },
		{ "usa_superweapon", "FactionAmericaSuperWeaponGeneral" },
		{ "superweapon", "FactionAmericaSuperWeaponGeneral" },
		{ "swg", "FactionAmericaSuperWeaponGeneral" },
		{ "usa_laser", "FactionAmericaLaserGeneral" },
		{ "laser", "FactionAmericaLaserGeneral" },
		{ "usa_airforce", "FactionAmericaAirForceGeneral" },
		{ "airforce", "FactionAmericaAirForceGeneral" },
		{ "afg", "FactionAmericaAirForceGeneral" },
		{ "china_tank", "FactionChinaTankGeneral" },
		{ "tank", "FactionChinaTankGeneral" },
		{ "china_infantry", "FactionChinaInfantryGeneral" },
		{ "infantry", "FactionChinaInfantryGeneral" },
		{ "inf", "FactionChinaInfantryGeneral" },
		{ "china_nuke", "FactionChinaNukeGeneral" },
		{ "nuke", "FactionChinaNukeGeneral" },
		{ "gla_toxin", "FactionGLAToxinGeneral" },
		{ "toxin", "FactionGLAToxinGeneral" },
		{ "tox", "FactionGLAToxinGeneral" },
		{ "gla_demo", "FactionGLADemolitionGeneral" },
		{ "demolition", "FactionGLADemolitionGeneral" },
		{ "demo", "FactionGLADemolitionGeneral" },
		{ "gla_stealth", "FactionGLAStealthGeneral" },
		{ "stealth", "FactionGLAStealthGeneral" },
	};

	const char* resolvedName = token.str();
	for (size_t i = 0; i < ARRAY_SIZE(aliases); ++i)
	{
		if (token.compareNoCase(aliases[i].alias) == 0)
		{
			resolvedName = aliases[i].templateName;
			break;
		}
	}

	const Int idx = findPlayableTemplateByName(resolvedName);
	if (idx >= 0)
	{
		outTemplate = idx;
		return TRUE;
	}
	return FALSE;
}

Bool parsePlayersSpec(const AsciiString& spec, std::vector<ParsedPlayerSpec>& outPlayers)
{
	outPlayers.clear();
	if (spec.isEmpty())
		return FALSE;

	AsciiString remaining = spec;
	AsciiString entry;
	while (remaining.nextToken(&entry, ","))
	{
		entry = trimAscii(entry);
		if (entry.isEmpty())
			continue;

		AsciiString entryCopy = entry;
		AsciiString roleTok;
		AsciiString factionTok;
		AsciiString teamTok;

		if (!entryCopy.nextToken(&roleTok, ":") || !entryCopy.nextToken(&factionTok, ":"))
		{
			printf("[Dedicated] Invalid player spec '%s' (expected <type>:<faction>[@<team>])\n", entry.str());
			fflush(stdout);
			return FALSE;
		}

		ParsedPlayerSpec parsed;
		parsed.rawSpec = entry;
		parsed.team = -1;
		parsed.engineTeam = -1;
		parsed.startPos = 0;

		if (!parseSlotState(trimAscii(roleTok), parsed.state))
		{
			printf("[Dedicated] Unknown player slot type '%s' in '%s'\n", roleTok.str(), entry.str());
			fflush(stdout);
			return FALSE;
		}

		// TheSuperHackers @feature S4-01 Parse optional @team suffix on faction token (kind:faction[@team]).
		AsciiString factionPart = trimAscii(factionTok);

		// TheSuperHackers @feature QA 2026-12-20 Optional "#N" start position (1-based), like picking a spot on the
		// map preview in the original lobby: kind:faction[@team][#pos].
		const char* hashPos = strchr(factionPart.str(), '#');
		if (hashPos)
		{
			const Int keepLen = static_cast<Int>(hashPos - factionPart.str());
			const Int pos = atoi(hashPos + 1);
			if (pos < 0 || pos > MAX_SLOTS)
			{
				printf("[Dedicated] Invalid start position '%s' in '%s' (expected 1..%d)\n", hashPos, entry.str(), MAX_SLOTS);
				fflush(stdout);
				return FALSE;
			}
			parsed.startPos = pos;
			factionPart.truncateBy(factionPart.getLength() - keepLen);
			factionPart = trimAscii(factionPart);
		}

		const char* atPos = strchr(factionPart.str(), '@');
		if (atPos)
		{
			const Int prefixLen = static_cast<Int>(atPos - factionPart.str());
			AsciiString teamPart(atPos + 1);
			factionPart.truncateBy(factionPart.getLength() - prefixLen);
			factionPart = trimAscii(factionPart);
			if (!parseTeamNumber(teamPart, parsed.team))
			{
				printf("[Dedicated] Invalid team '@%s' in '%s' (expected non-negative integer)\n", teamPart.str(), entry.str());
				fflush(stdout);
				return FALSE;
			}
		}

		if (!parseFactionTemplate(factionPart, parsed.playerTemplate))
		{
			printf("[Dedicated] Unknown faction '%s' in '%s'\n", factionPart.str(), entry.str());
			fflush(stdout);
			return FALSE;
		}

		// Legacy fallback: kind:faction:team if @team was not provided.
		if (parsed.team < 0 && entryCopy.nextToken(&teamTok, ":"))
		{
			if (!parseTeamNumber(teamTok, parsed.team))
			{
				printf("[Dedicated] Invalid team ':%s' in '%s' (expected non-negative integer)\n", teamTok.str(), entry.str());
				fflush(stdout);
				return FALSE;
			}
		}

		outPlayers.push_back(parsed);
	}

	// TheSuperHackers @feature S4-01 Normalize distinct team labels into 0..MAX_SLOTS-1 so GameLogic teamPosIdx[] never overflows.
	std::vector<Int> uniqueTeams;
	for (ParsedPlayerSpec& p : outPlayers)
	{
		if (p.team < 0)
		{
			p.engineTeam = -1;
			continue;
		}
		Int mapped = -1;
		for (size_t i = 0; i < uniqueTeams.size(); ++i)
		{
			if (uniqueTeams[i] == p.team)
			{
				mapped = static_cast<Int>(i);
				break;
			}
		}
		if (mapped < 0)
		{
			mapped = static_cast<Int>(uniqueTeams.size());
			uniqueTeams.push_back(p.team);
		}
		p.engineTeam = mapped;
	}

	return !outPlayers.empty();
}

} // namespace

int DedicatedServer::run()
{
	if (TheGlobalData->m_dedicatedMap.isEmpty())
	{
		printf("[Dedicated] Missing required -map <name> argument\n");
		fflush(stdout);
		return 1;
	}

	AsciiString resolvedMap;
	const MapMetaData* mapMeta = nullptr;
	if (!resolveMapName(TheGlobalData->m_dedicatedMap, resolvedMap, mapMeta))
	{
		printf("[Dedicated] Map not found: \"%s\" (MapCache has %u entries)\n",
			TheGlobalData->m_dedicatedMap.str(),
			TheMapCache ? static_cast<unsigned>(TheMapCache->size()) : 0u);
		fflush(stdout);
		return 1;
	}

	std::vector<ParsedPlayerSpec> players;
	if (!parsePlayersSpec(TheGlobalData->m_dedicatedPlayers, players))
	{
		printf("[Dedicated] Missing or invalid -players <spec> argument (e.g. ai_hard:china,ai_hard:usa)\n");
		fflush(stdout);
		return 1;
	}

	if (static_cast<Int>(players.size()) > MAX_SLOTS)
	{
		printf("[Dedicated] Too many players (%u > MAX_SLOTS %d)\n",
			static_cast<unsigned>(players.size()), MAX_SLOTS);
		fflush(stdout);
		return 1;
	}

	if (mapMeta->m_numPlayers > 0 && static_cast<Int>(players.size()) > mapMeta->m_numPlayers)
	{
		printf("[Dedicated] Too many players (%u) for map \"%s\" (max %d)\n",
			static_cast<unsigned>(players.size()), resolvedMap.str(), mapMeta->m_numPlayers);
		fflush(stdout);
		return 1;
	}

	const Int seed = (TheGlobalData->m_fixedSeed >= 0)
		? TheGlobalData->m_fixedSeed
		: static_cast<Int>(GetTickCount());

	// TheSuperHackers @bugfix QA 2026-12-19 Resolve "random" here with a real RNG. GameLogic resolved it with the
	// first logic random values after seeding, which cluster, so random players kept landing on the same faction.
	// Candidates follow the original lobby list (GUIUtil.cpp): playable, not locked, one entry per side.
	{
		std::vector<Int> candidates;
		std::set<AsciiString> seenSides;
		for (Int t = 0; t < ThePlayerTemplateStore->getPlayerTemplateCount(); ++t)
		{
			const PlayerTemplate* pt = ThePlayerTemplateStore->getNthPlayerTemplate(t);
			if (!pt || pt->getStartingBuilding().isEmpty())
				continue;
			const GeneralPersona* general = TheChallengeGenerals ? TheChallengeGenerals->getGeneralByTemplateName(pt->getName()) : nullptr;
			if (general && !general->isStartingEnabled())
				continue;
			if (!seenSides.insert(pt->getSide()).second)
				continue;
			candidates.push_back(t);
		}
		std::mt19937 rng(static_cast<UnsignedInt>(seed) ^ 0x9E3779B9u);
		for (size_t p = 0; p < players.size() && !candidates.empty(); ++p)
		{
			if (players[p].playerTemplate != PLAYERTEMPLATE_RANDOM)
				continue;
			players[p].playerTemplate = candidates[std::uniform_int_distribution<size_t>(0, candidates.size() - 1)(rng)];
			printf("[Dedicated] Random general for slot %u -> %s (%u candidates)\n", static_cast<unsigned>(p),
				ThePlayerTemplateStore->getNthPlayerTemplate(players[p].playerTemplate)->getSide().str(), static_cast<unsigned>(candidates.size()));
		}
		fflush(stdout);
	}
	const UnsignedInt targetTicks = static_cast<UnsignedInt>(TheGlobalData->m_dedicatedTicks);
	const Bool fastMode = TheGlobalData->m_dedicatedFast;

#ifdef RTS_HAS_NETCODE
	// TheSuperHackers @feature S2-03 Server connection manager for human:<faction> slots.
	Net::NetServerManager netServer;
	Bool netServerActive = FALSE;
	std::vector<Net::ServerSlotConfig> netSlots;
	netSlots.reserve(players.size());
	Int humanSlotCount = 0;
	for (Int i = 0; i < static_cast<Int>(players.size()); ++i)
	{
		Net::ServerSlotConfig cfg;
		cfg.slotIndex = i;
		cfg.playerIndex = -1; // Resolved after GameLogic::startNewGame via bindPlayersFromGameLogic()
		cfg.isHuman = (players[i].state == SLOT_PLAYER);
		cfg.slotState = static_cast<uint8_t>(players[i].state);
		cfg.playerTemplate = static_cast<int16_t>(players[i].playerTemplate);
		cfg.teamNumber = static_cast<int8_t>(players[i].engineTeam);
		if (cfg.isHuman)
			++humanSlotCount;
		netSlots.push_back(cfg);
	}

	if (humanSlotCount > 0)
	{
		const uint16_t port = static_cast<uint16_t>(TheGlobalData->m_dedicatedPort);
		if (!netServer.startListening(port, netSlots))
		{
			printf("[Dedicated] Failed to start net server on port %u\n", static_cast<unsigned>(port));
			fflush(stdout);
			return 1;
		}
		netServerActive = TRUE;
	}
#ifdef RTS_TEST_API
	struct ScopedTestApiStop { ~ScopedTestApiStop() { Net::TestApi::instance().stop(); } } testApiGuard;
	if (TheGlobalData->m_testApiPort > 0)
	{
		if (!Net::TestApi::instance().start(TheGlobalData->m_testApiPort, TheGlobalData->m_testApiToken.str(), true, netServerActive ? &netServer : nullptr))
		{
			printf("[TestApi] Failed to bind dedicated TestApi on 127.0.0.1:%d\n", TheGlobalData->m_testApiPort);
			fflush(stdout);
			return 1;
		}
	}
#endif
	if (netServerActive)
	{
		const uint16_t port = static_cast<uint16_t>(TheGlobalData->m_dedicatedPort);
		const Int startTimeoutSec = TheGlobalData->m_dedicatedStartTimeoutSec;

		printf("[Dedicated] Waiting for %d human player(s) on port %u (startTimeout=%d s)...\n",
			humanSlotCount, static_cast<unsigned>(port), startTimeoutSec);
		fflush(stdout);

		const DWORD waitStartMs = GetTickCount();
		const DWORD timeoutMs = (startTimeoutSec > 0) ? static_cast<DWORD>(startTimeoutSec) * 1000u : 0u;
		while (!TheGameEngine->getQuitting() && !netServer.allHumanSlotsFilled())
		{
			netServer.poll();
#ifdef RTS_TEST_API
			if (Net::TestApi::instance().isActive())
				Net::TestApi::instance().pump(0u);
#endif
			if (netServer.allHumanSlotsFilled())
				break;
			if (startTimeoutSec == 0 || (timeoutMs > 0 && (GetTickCount() - waitStartMs) >= timeoutMs))
			{
				printf("[Dedicated] Start timeout reached (%d/%d human slots filled); unfilled slots will be idle\n",
					netServer.connectedHumanCount(), humanSlotCount);
				fflush(stdout);
				break;
			}
			Sleep(10);
		}

		if (netServer.allHumanSlotsFilled())
		{
			printf("[Dedicated] All human slots filled (%d/%d), starting match\n",
				netServer.connectedHumanCount(), humanSlotCount);
			fflush(stdout);
		}
	}
#endif

	printf("[Dedicated] Starting skirmish: map=\"%s\" players=%u seed=%d ticks=%u fast=%d\n",
		resolvedMap.str(), static_cast<unsigned>(players.size()), seed, targetTicks, fastMode ? 1 : 0);
	fflush(stdout);

	// Reuse the standard SkirmishGameInfo + MSG_NEW_GAME startup path (same pattern as ReplaySimulation).
	if (TheGameLogic->isInGame())
		TheGameLogic->clearGameData(FALSE);

	if (!TheSkirmishGameInfo)
		TheSkirmishGameInfo = NEW SkirmishGameInfo;
	else if (TheSkirmishGameInfo->isInGame())
		TheSkirmishGameInfo->endGame();

	TheSkirmishGameInfo->init();
	TheSkirmishGameInfo->clearSlotList();
	TheSkirmishGameInfo->reset();
	TheSkirmishGameInfo->enterGame();
	TheSkirmishGameInfo->setLocalIP(0);

	for (Int i = 0; i < MAX_SLOTS; ++i)
	{
		GameSlot slot;
		slot.reset();
		if (i < static_cast<Int>(players.size()))
		{
#ifdef RTS_HAS_NETCODE
			if (players[i].state == SLOT_PLAYER)
			{
				// TheSuperHackers @feature QA 2026-12-22 Nicknames for the replay. , : ; separate fields in its header.
				const std::string utf8 = netServer.slotPlayerName(i);
				WideChar wide[Net::MAX_PLAYER_NAME_BYTES + 1] = {};
				const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), wide, Net::MAX_PLAYER_NAME_BYTES);
				UnicodeString name;
				for (int c = 0; c < n; ++c)
					if (wide[c] >= L' ' && wide[c] != L',' && wide[c] != L':' && wide[c] != L';')
						name.concat(wide[c]);
				slot.setState(SLOT_PLAYER, name.isEmpty() ? UnicodeString(L"Player") : name);
			}
			else
#endif
			slot.setState(players[i].state);
			slot.setPlayerTemplate(players[i].playerTemplate);
			slot.setColor(-1);
			slot.setStartPos(players[i].startPos > 0 ? players[i].startPos - 1 : -1);
			slot.setTeamNumber(players[i].engineTeam);
		}
		else
		{
			slot.setState(SLOT_CLOSED);
		}
		TheSkirmishGameInfo->setSlot(i, slot);
	}

	TheSkirmishGameInfo->setSeed(seed);
	TheSkirmishGameInfo->setStartingCash(TheMultiplayerSettings->getDefaultStartingMoney());
	TheSkirmishGameInfo->setSuperweaponRestriction(0);
	TheSkirmishGameInfo->setMap(resolvedMap);
	TheSkirmishGameInfo->setMapCRC(mapMeta->m_CRC);
	TheSkirmishGameInfo->setMapSize(mapMeta->m_filesize);
	TheSkirmishGameInfo->startGame(0);

	TheWritableGlobalData->m_mapName = resolvedMap;
	TheWritableGlobalData->m_pendingFile = resolvedMap;

	TheCommandList->reset();
	InitRandom(seed);

	GameMessage* msg = newInstance(GameMessage)(GameMessage::MSG_NEW_GAME);
	msg->appendIntegerArgument(GAME_SKIRMISH);
	msg->appendIntegerArgument(DIFFICULTY_NORMAL);
	msg->appendIntegerArgument(0);
	msg->appendIntegerArgument(LOGICFRAMES_PER_SECOND);
	TheCommandList->appendMessage(msg);

	// Bootstrap: first UPDATE dispatches MSG_NEW_GAME (sets m_startNewGame and gameMode), second runs startNewGame() and loads the map/players.
	for (Int bootStep = 0; bootStep < 4 && (!TheGameLogic->isInGame() || TheGameLogic->getFrame() == 0); ++bootStep)
	{
		TheGameLogic->UPDATE();
	}

	if (!TheGameLogic->isInGame())
	{
		printf("[Dedicated] Failed to start skirmish game on map \"%s\"\n", resolvedMap.str());
		fflush(stdout);
		return 1;
	}

	#ifdef RTS_HAS_NETCODE
	// Isolated AI-only fixture. Never shorten stock in network or interactive games.
	char supplyProbe[2] = {};
	g_testSupplyDepletion = !netServerActive && humanSlotCount == 0 && fastMode &&
		GetEnvironmentVariableA("ZH_TEST_SUPPLY_DEPLETION", supplyProbe, sizeof(supplyProbe)) == 1 && supplyProbe[0] == '1';
	// Test-only process: use the normal headless map bootstrap, never a live match.
	char probe[2]={};
	if (!netServerActive && humanSlotCount==0 && targetTicks==1 &&
	    GetEnvironmentVariableA("ZH_TEST_PROXY_LIFECYCLE",probe,sizeof(probe))==1 && probe[0]=='1') {
		auto& test=Net::ClientSnapshotApplier::instance();
		test.reset();
		const bool ok=test.runLifecycleRegression();
		test.reset();
		printf("[ProxyTest] %s\n",ok?"PASS":"FAIL"); fflush(stdout);
		TheGameLogic->clearGameData(FALSE);
		return ok ? 0 : 3;
	}
#endif

	// TheSuperHackers @feature S4-01 Log each player's team and diplomatic relationships at match start.
	if (ThePlayerList)
	{
		printf("[Dedicated] Match start teams & relationships:\n");
		for (Int i = 0; i < static_cast<Int>(players.size()); ++i)
		{
			Player* p = ThePlayerList->getPlayerFromSlotIndex(i);
			if (!p)
				continue;
			AsciiString alliesStr;
			AsciiString enemiesStr;
			for (Int j = 0; j < static_cast<Int>(players.size()); ++j)
			{
				if (i == j)
					continue;
				Player* other = ThePlayerList->getPlayerFromSlotIndex(j);
				if (!other)
					continue;
				const Relationship rel = p->getRelationship(other->getDefaultTeam());
				AsciiString tag;
				tag.format("slot%d(p%d)", j, other->getPlayerIndex());
				if (rel == ALLIES)
				{
					if (!alliesStr.isEmpty()) alliesStr.concat(",");
					alliesStr.concat(tag);
				}
				else if (rel == ENEMIES)
				{
					if (!enemiesStr.isEmpty()) enemiesStr.concat(",");
					enemiesStr.concat(tag);
				}
			}
			printf("[Dedicated]   slot=%d player=%d side=\"%s\" team=%d (engineTeam=%d) allies=[%s] enemies=[%s]\n",
				i,
				p->getPlayerIndex(),
				p->getSide().str(),
				players[i].team,
				players[i].engineTeam,
				alliesStr.isEmpty() ? "none" : alliesStr.str(),
				enemiesStr.isEmpty() ? "none" : enemiesStr.str());
		}
		fflush(stdout);
	}

#ifdef RTS_HAS_NETCODE
	if (netServerActive)
	{
		netServer.onMatchStart(static_cast<uint32_t>(seed), resolvedMap.str(), static_cast<uint32_t>(mapMeta->m_CRC), static_cast<uint32_t>(mapMeta->m_filesize));
	}
#endif

	struct ScopedTimerPeriod
	{
		Bool active;
		explicit ScopedTimerPeriod(Bool enable) : active(enable && (timeBeginPeriod(1) == TIMERR_NOERROR)) {}
		~ScopedTimerPeriod() { if (active) timeEndPeriod(1); }
	};
	ScopedTimerPeriod timerPeriod(!fastMode);

	LARGE_INTEGER qpcFreqLi;
	QueryPerformanceFrequency(&qpcFreqLi);
	const double qpcFreq = static_cast<double>(qpcFreqLi.QuadPart);
#if defined(RTS_HAS_NETCODE) && defined(_WIN32)
	char probeSetting[2]={};
	const bool measureTicks=GetEnvironmentVariableA("ZH_TICK_PROBE",probeSetting,2)==1 && probeSetting[0]=='1';
	DedicatedProbe::Timings timing;
	// TheSuperHackers @feature CTO2 2026-12-14 Opt-in dedicated movement parity diagnostics.
	char routeMode[2]={};
	const bool routeTrace=GetEnvironmentVariableA("ZH_AI_ROUTE",routeMode,2)==1 &&
		(routeMode[0]=='1' || routeMode[0]=='2');
	DedicatedProbe::referenceMovement=routeTrace && fastMode && targetTicks>0 && routeMode[0]=='2';
	if (routeTrace) printf("[AIRoute] reference=%d\n",int(DedicatedProbe::referenceMovement));
#endif
	const double tickPeriodSec = 1.0 / static_cast<double>(LOGICFRAMES_PER_SECOND);
	const double tickPeriodMs = tickPeriodSec * 1000.0;
	const double tickPeriodQpc = qpcFreq * tickPeriodSec;
	const double maxCatchUpQpc = 3.0 * tickPeriodQpc;

	LARGE_INTEGER loopStartLi;
	QueryPerformanceCounter(&loopStartLi);
	double nextTickTargetQpc = static_cast<double>(loopStartLi.QuadPart);

	UnsignedInt windowTickCount = 0;
	double windowTickSumMs = 0.0;
	double windowTickMaxMs = 0.0;
	UnsignedInt windowOverruns = 0;
	UnsignedInt totalOverruns = 0;
	UnsignedInt lastLoggedFrame = 0;
#ifdef RTS_HAS_NETCODE
	// TheSuperHackers @feature S3-02 Snapshot send interval (default 15 Hz = every 2 logic frames).
	const Int snapRateHz = (TheGlobalData->m_dedicatedSnapRate > 0) ? TheGlobalData->m_dedicatedSnapRate : 15;
	const UnsignedInt snapIntervalFrames = (LOGICFRAMES_PER_SECOND / snapRateHz > 0)
		? static_cast<UnsignedInt>(LOGICFRAMES_PER_SECOND / snapRateHz)
		: 1u;
#endif

	while (!TheGameEngine->getQuitting())
	{
		if (targetTicks > 0 && TheGameLogic->getFrame() >= targetTicks)
			break;
#ifdef RTS_HAS_NETCODE
		// TheSuperHackers @feature QA 2026-12-17 The world keeps running behind the clients' Victorious/Defeat
		// window for a while after the match is decided, then the server exits normally.
		if (netServerActive && netServer.matchEndLingerDone())
		{
			printf("[Dedicated] Match over at frame %u, leaving after the result linger\n", static_cast<unsigned>(TheGameLogic->getFrame()));
			fflush(stdout);
			break;
		}
#endif

#ifdef RTS_TEST_API
		// QA: ZH_QA_FASTTO=frame runs at full speed up to this frame, to watch a late part of a recorded match.
		static const UnsignedInt fastTo = getenv("ZH_QA_FASTTO") ? strtoul(getenv("ZH_QA_FASTTO"), nullptr, 10) : 0u;
		const Bool fastNow = fastMode || TheGameLogic->getFrame() < fastTo;
		if (fastNow)
		{
			LARGE_INTEGER fastLi;
			QueryPerformanceCounter(&fastLi);
			nextTickTargetQpc = static_cast<double>(fastLi.QuadPart);
		}
#else
		const Bool fastNow = fastMode;
#endif
		if (!fastNow)
		{
			LARGE_INTEGER nowLi;
			QueryPerformanceCounter(&nowLi);
			double remainingQpc = nextTickTargetQpc - static_cast<double>(nowLi.QuadPart);
			while (remainingQpc > 0.0)
			{
				const double remainingMs = (remainingQpc * 1000.0) / qpcFreq;
				if (remainingMs > 2.0)
				{
					Sleep(static_cast<DWORD>(remainingMs - 1.5));
				}
				else
				{
					SwitchToThread();
				}
				QueryPerformanceCounter(&nowLi);
				remainingQpc = nextTickTargetQpc - static_cast<double>(nowLi.QuadPart);
			}
		}

#if defined(RTS_HAS_NETCODE) && defined(_WIN32)
		if (measureTicks) {
			timing=DedicatedProbe::Timings{};
			timing.scale=1000.0/qpcFreq;
			DedicatedProbe::active=&timing;
			timing.last=timing.clockNow();
		}
#endif
#ifdef RTS_HAS_NETCODE
		if (netServerActive)
		{
			netServer.poll();
		}
#ifdef RTS_TEST_API
		if (Net::TestApi::instance().isActive())
			Net::TestApi::instance().pump(static_cast<uint32_t>(totalOverruns));
		playRecordedOrders();
#endif
		// TheSuperHackers @feature QA 2026-12-16 Match pause: keep polling at the tick rate, but do not
		// advance logic or send snapshots. The pacer target keeps moving so resume never "catches up".
		if (netServerActive && !netServer.updatePause())
		{
#if defined(_WIN32)
			DedicatedProbe::active=nullptr;
#endif
			// A client that (re)joins during the pause still needs the current world: send it a full
			// snapshot of the frozen frame every 0.5 s until it acks. Others get nothing while paused.
			static UnsignedInt s_pausedLoops = 0;
			if ((++s_pausedLoops % 15u) == 0u && netServer.anyClientWithoutBaseline())
				netServer.sendSnapshots(static_cast<uint32_t>(TheGameLogic->getFrame()), true);
			if (!fastNow)
				nextTickTargetQpc += tickPeriodQpc;
			else
				Sleep(1);
			continue;
		}
#endif
		LARGE_INTEGER tickStartLi, tickEndLi;
		ZH_MEASURE_STAGE(poll);
		QueryPerformanceCounter(&tickStartLi);
		TheGameLogic->UPDATE();
		QueryPerformanceCounter(&tickEndLi);
		ZH_MEASURE_STAGE(cleanup);

		const double tickMs = (static_cast<double>(tickEndLi.QuadPart - tickStartLi.QuadPart) * 1000.0) / qpcFreq;
		++windowTickCount;
		windowTickSumMs += tickMs;
		if (tickMs > windowTickMaxMs)
			windowTickMaxMs = tickMs;

		const UnsignedInt currentFrame = TheGameLogic->getFrame();
#if defined(RTS_HAS_NETCODE) && defined(_WIN32)
		if (routeTrace && currentFrame%30==0) {
			for (Object* obj=TheGameLogic->getFirstObject();obj;obj=obj->getNextObject()) {
				if (!obj->isKindOf(KINDOF_INFANTRY)) continue;
				const Player* owner=obj->getControllingPlayer();
				const auto* ai=obj->getAIUpdateInterface();
				if (!owner || owner->getPlayerType()!=PLAYER_COMPUTER || !ai) continue;
				const auto* pos=obj->getPosition();
				const auto* goal=ai->getGoalPosition();
				printf("[AIRoute] f=%u id=%u type=%s xy=%.2f,%.2f goal=%.2f,%.2f state=%d moving=%d path=%d\n",
					currentFrame,unsigned(obj->getID()),obj->getTemplate()->getName().str(),pos->x,pos->y,
					goal->x,goal->y,int(ai->getCurrentStateID()),int(ai->isMoving()),int(ai->getPath()!=nullptr));
			}
		}
#endif
#ifdef RTS_HAS_NETCODE
		if (netServerActive && currentFrame > 0 && (currentFrame % snapIntervalFrames) == 0)
		{
			netServer.sendSnapshots(static_cast<uint32_t>(currentFrame));
		}
		else if (netServerActive && ((currentFrame + 1) % snapIntervalFrames) == 0)
			netServer.rememberFlights(static_cast<uint32_t>(currentFrame));
		// TheSuperHackers @feature QA 2026-12-17 End of match: eliminations and victory/defeat, sent to the clients.
		if (netServerActive)
			netServer.checkMatchOutcome(static_cast<uint32_t>(currentFrame));
#endif
#if defined(RTS_HAS_NETCODE) && defined(_WIN32)
		if (measureTicks) {
			timing.stamp(timing.snapshot);
			DedicatedProbe::active=nullptr;
			if (tickMs+timing.snapshot+timing.poll>tickPeriodMs || currentFrame%300==0 || currentFrame==7953 || (currentFrame>=10534 && currentFrame<=10555))
				printf("[TickProbe] f=%u sim=%.3f poll=%.3f scripts=%.3f commands=%.3f modules=%.3f paths=%.3f players=%.3f build=%.3f partition=%.3f cleanup=%.3f snapshot=%.3f longest=%.3f obj=%u requests=%u cells=%u zones=%u\n",
					currentFrame,tickMs,timing.poll,timing.scripts,timing.commands,timing.modules,timing.paths,timing.players,timing.build,timing.partition,timing.cleanup,timing.snapshot,timing.longest,timing.object,timing.requests,timing.cells,timing.zones);
		}
#endif

		if (!fastNow)
		{
			nextTickTargetQpc += tickPeriodQpc;
			if (tickMs > tickPeriodMs)
			{
				++windowOverruns;
				++totalOverruns;
				printf("[Dedicated] Overrun at frame %u: tick=%.3f ms (budget=%.3f ms)\n",
					currentFrame, tickMs, tickPeriodMs);
				fflush(stdout);
			}

			const double behindQpc = static_cast<double>(tickEndLi.QuadPart) - nextTickTargetQpc;
			if (behindQpc > maxCatchUpQpc)
			{
				printf("[Dedicated] Catch-up clamped at frame %u: behind=%.2f ms (max 3 frames)\n",
					currentFrame, (behindQpc * 1000.0) / qpcFreq);
				fflush(stdout);
				nextTickTargetQpc = static_cast<double>(tickEndLi.QuadPart);
			}
		}

		if (currentFrame > lastLoggedFrame && (currentFrame % 300) == 0 && windowTickCount > 0)
		{
			const double avgMs = windowTickSumMs / static_cast<double>(windowTickCount);
			const double wallSec = static_cast<double>(tickEndLi.QuadPart - loopStartLi.QuadPart) / qpcFreq;
			// TheSuperHackers @feature Per-player simulation stats and peak working set on 300-frame dedicated tick log.
			printf("[Dedicated] Frame %u: avg=%.3f ms max=%.3f ms overruns=%u wall=%.2f s peak_ws_kb=%llu",
				currentFrame, avgMs, windowTickMaxMs, windowOverruns, wallSec, getPeakWorkingSetKB());
			if (ThePlayerList)
			{
				Int playableIdx = 0;
				const Int playerCount = ThePlayerList->getPlayerCount();
				for (Int pi = 0; pi < playerCount; ++pi)
				{
					Player* p = ThePlayerList->getNthPlayer(pi);
					if (!p || !p->isPlayableSide())
						continue;
					++playableIdx;
					AsciiString side = p->getSide();
					side.toLower();
					const Int objCount = p->countObjects(KINDOFMASK_NONE, KINDOFMASK_NONE);
					const Int bldCount = p->countBuildings();
					const UnsignedInt money = p->getMoney() ? p->getMoney()->countMoney() : 0u;
					printf(" | P%d %s obj=%d bld=%d $=%u",
						playableIdx, side.str(), objCount, bldCount, money);
				}
			}
			printf("\n");
			fflush(stdout);
#ifdef RTS_HAS_NETCODE
			if (netServerActive)
			{
				netServer.logSnapshotStats(static_cast<uint32_t>(currentFrame), 300u);
				// TheSuperHackers @feature S3-03 Log Drawable/model-condition diagnostic every 3000 frames.
				if ((currentFrame % 3000) == 0)
				{
					netServer.logDrawableDiagnostics(static_cast<uint32_t>(currentFrame));
				}
			}
#endif
			windowTickCount = 0;
			windowTickSumMs = 0.0;
			windowTickMaxMs = 0.0;
			windowOverruns = 0;
			lastLoggedFrame = currentFrame;
		}
	}

	LARGE_INTEGER loopEndLi;
	QueryPerformanceCounter(&loopEndLi);
	const double totalWallSec = static_cast<double>(loopEndLi.QuadPart - loopStartLi.QuadPart) / qpcFreq;
	const UnsignedInt finalFrame = TheGameLogic->getFrame();
	const UnsignedInt finalCRC = TheGameLogic->getCRC(CRC_RECALC);
	printf("[Dedicated] Completed: frame=%u crc=0x%08X wall=%.2f s peak_ws_kb=%llu\n",
		finalFrame, finalCRC, totalWallSec, getPeakWorkingSetKB());
	fflush(stdout);

#ifdef RTS_HAS_NETCODE
	if (netServerActive)
	{
		printf("[Dedicated] NetServer summary: received=%llu accepted=%llu rejected=%llu connectedHumans=%d/%d\n",
			static_cast<unsigned long long>(netServer.receivedUserCmdCount()),
			static_cast<unsigned long long>(netServer.acceptedUserCmdCount()),
			static_cast<unsigned long long>(netServer.rejectedUserCmdCount()),
			netServer.connectedHumanCount(),
			netServer.humanSlotCount());
		fflush(stdout);
		netServer.shutdown();
	}
#endif

	if (TheGameLogic->isInGame())
		TheGameLogic->clearGameData(FALSE);

	return 0;
}
