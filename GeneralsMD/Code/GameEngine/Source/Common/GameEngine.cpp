/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// GameEngine.cpp /////////////////////////////////////////////////////////////////////////////////
// Implementation of the Game Engine singleton
// Author: Michael S. Booth, April 2001

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/ActionManager.h"
#include "Common/AudioAffect.h"
#include "Common/BuildAssistant.h"
#include "Common/CRCDebug.h"
#include "Common/FramePacer.h"
#include "Common/Radar.h"
#include "Common/PlayerTemplate.h"
#include "Common/Team.h"
#include "Common/PlayerList.h"
#include "Common/GameAudio.h"
#include "Common/AudioEventRTS.h"
#include "Common/AudioHandleSpecialValues.h"
#include "Common/MiscAudio.h"
#include "Common/GameEngine.h"
#include "Common/INI.h"
#include "Common/INIException.h"
#include "Common/MessageStream.h"
#include "Common/ThingFactory.h"
#include "Common/file.h"
#include "Common/FileSystem.h"
#include "Common/ArchiveFileSystem.h"
#include "Common/LocalFileSystem.h"
#include "Common/GlobalData.h"
#include "Common/PerfTimer.h"
#include "Common/RandomValue.h"
#include "Common/NameKeyGenerator.h"
#include "Common/ModuleFactory.h"
#include "Common/Debug.h"
#include "Common/GameState.h"
#include "Common/GameStateMap.h"
#include "Common/Science.h"
#include "Common/FunctionLexicon.h"
#include "Common/CommandLine.h"
#include "Common/DamageFX.h"
#include "Common/MultiplayerSettings.h"
#include "Common/Recorder.h"
#include "Common/SpecialPower.h"
#include "Common/TerrainTypes.h"
#if defined(RTS_HAS_NETCODE) && defined(RTS_TEST_API)
#include "GameNetwork/Net/TestApi.h"
#endif
#include "Common/Upgrade.h"
#include "Common/OptionPreferences.h"
#include "Common/Xfer.h"
#include "Common/XferCRC.h"
#include "Common/GameLOD.h"
#include "Common/Registry.h"
#include "Common/GameCommon.h"	// FOR THE ALLOW_DEBUG_CHEATS_IN_RELEASE #define

#include "GameLogic/Armor.h"
#include "GameLogic/AI.h"
#include "GameLogic/CaveSystem.h"
#include "GameLogic/CrateSystem.h"
#include "GameLogic/Damage.h"
#include "GameLogic/VictoryConditions.h"
#include "GameLogic/ObjectCreationList.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Locomotor.h"
#include "GameLogic/RankInfo.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/ScriptActions.h"
#include <set>
#include "GameLogic/SidesList.h"

#include "GameClient/Anim2D.h"
#include "GameClient/ClientInstance.h"
#include "GameClient/FXList.h"
#include "GameClient/GameClient.h"
#include "GameClient/Keyboard.h"
#include "GameClient/Shell.h"
#include "GameClient/GameText.h"
#include "GameClient/ParticleSys.h"
#include <unordered_map>
#include "GameClient/Water.h"
#include "GameClient/TerrainRoads.h"
#include "GameClient/MetaEvent.h"
#include "GameClient/MapUtil.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GlobalLanguage.h"
#include "GameClient/Drawable.h"
#include "GameClient/GUICallbacks.h"

#include "GameNetwork/NetworkInterface.h"
#ifdef RTS_HAS_NETCODE
#include "Common/MultiplayerSettings.h"
#include "GameNetwork/GameInfo.h"
#include "GameNetwork/Net/ClientSnapshotApplier.h"
#include "GameNetwork/Net/NetEventBus.h"
#include "GameLogic/Module/LaserUpdate.h"
#include "Common/DrawModule.h"
#include "GameClient/Shadow.h"
#include "GameNetwork/Net/ClientTrace.h"
#include "Common/AudioEventInfo.h"
#include "Common/Player.h"
#include "Common/ScoreKeeper.h"
#include "Common/Money.h"
#include "Common/PlayerList.h"
#include "GameClient/Eva.h"
#include "GameClient/InGameUI.h"
#include "GameClient/ControlBar.h"
#include "GameLogic/Object.h"
#include "GameNetwork/Net/NetClient.h"
#include "GameNetwork/Net/ProductionInput.h"
#endif
#include "GameNetwork/LANAPI.h"
#include "GameNetwork/GameSpy/GameResultsThread.h"

#include "Common/version.h"


//-------------------------------------------------------------------------------------------------

#ifdef DEBUG_CRC
class DeepCRCSanityCheck : public SubsystemInterface
{
public:
	DeepCRCSanityCheck() {}
	virtual ~DeepCRCSanityCheck() {}

	virtual void init() {}
	virtual void reset();
	virtual void update() {}

protected:
};

DeepCRCSanityCheck *TheDeepCRCSanityCheck = nullptr;

void DeepCRCSanityCheck::reset()
{
	static Int timesThrough = 0;
	static UnsignedInt lastCRC = 0;

	AsciiString fname;
	fname.format("%sCRCAfter%dMaps.dat", TheGlobalData->getPath_UserData().str(), timesThrough);
	UnsignedInt thisCRC = TheGameLogic->getCRC( CRC_RECALC, fname );

	DEBUG_LOG(("DeepCRCSanityCheck: CRC is %X", thisCRC));
	DEBUG_ASSERTCRASH(timesThrough == 0 || thisCRC == lastCRC,
		("CRC after reset did not match beginning CRC!\nNetwork games won't work after this.\nOld: 0x%8.8X, New: 0x%8.8X",
		lastCRC, thisCRC));
	lastCRC = thisCRC;

	timesThrough++;
}
#endif // DEBUG_CRC

//-------------------------------------------------------------------------------------------------
/// The GameEngine singleton instance
GameEngine *TheGameEngine = nullptr;

//-------------------------------------------------------------------------------------------------
SubsystemInterfaceList* TheSubsystemList = nullptr;

//-------------------------------------------------------------------------------------------------
template<class SUBSYSTEM>
void initSubsystem(
	SUBSYSTEM*& sysref,
	AsciiString name,
	SUBSYSTEM* sys,
	Xfer *pXfer,
	const char* path1 = nullptr,
	const char* path2 = nullptr)
{
	sysref = sys;
	TheSubsystemList->initSubsystem(sys, path1, path2, pXfer, name);
}

//-------------------------------------------------------------------------------------------------
static void updateTGAtoDDS();

//-------------------------------------------------------------------------------------------------
static void updateWindowTitle()
{
	// TheSuperHackers @tweak Now prints product and version information in the Window title.

	DEBUG_ASSERTCRASH(TheVersion != nullptr, ("TheVersion is null"));
	DEBUG_ASSERTCRASH(TheGameText != nullptr, ("TheGameText is null"));

	UnicodeString title;

	if (rts::ClientInstance::getInstanceId() > 1u)
	{
		UnicodeString str;
		str.format(L"Instance:%.2u", rts::ClientInstance::getInstanceId());
		title.concat(str);
	}

	UnicodeString productString = TheVersion->getUnicodeProductString();

	if (!productString.isEmpty())
	{
		if (!title.isEmpty())
			title.concat(L" ");
		title.concat(productString);
	}

#if RTS_GENERALS
	UnicodeString gameTitle = TheGameText->FETCH_OR_SUBSTITUTE("GUI:Command&ConquerGenerals", L"Command and Conquer Generals");
#elif RTS_ZEROHOUR
	UnicodeString gameTitle = TheGameText->FETCH_OR_SUBSTITUTE("GUI:Command&ConquerGenerals", L"Command and Conquer Generals Zero Hour");
#endif

	if (!gameTitle.isEmpty())
	{
		UnicodeString gameTitleFinal;
		UnicodeString gameVersion = TheVersion->getUnicodeVersion();

		if (productString.isEmpty())
		{
			gameTitleFinal = gameTitle;
		}
		else
		{
			UnicodeString gameTitleFormat = TheGameText->FETCH_OR_SUBSTITUTE("Version:GameTitle", L"for %ls");
			gameTitleFinal.format(gameTitleFormat.str(), gameTitle.str());
		}

		if (!title.isEmpty())
			title.concat(L" ");
		title.concat(gameTitleFinal.str());
		title.concat(L" ");
		title.concat(gameVersion.str());
	}

	if (!title.isEmpty())
	{
		AsciiString titleA;
		titleA.translate(title);	//get ASCII version for Win 9x

		extern HWND ApplicationHWnd;  ///< our application window handle
		if (ApplicationHWnd) {
			//Set it twice because Win 9x does not support SetWindowTextW.
			::SetWindowText(ApplicationHWnd, titleA.str());
			::SetWindowTextW(ApplicationHWnd, title.str());
		}
	}
}

//-------------------------------------------------------------------------------------------------
GameEngine::GameEngine()
{
	// initialize to non garbage values
	m_logicTimeAccumulator = 0.0f;
	m_quitting = FALSE;
	m_isActive = FALSE;
}

//-------------------------------------------------------------------------------------------------
GameEngine::~GameEngine()
{
	//extern std::vector<std::string>	preloadTextureNamesGlobalHack;
	//preloadTextureNamesGlobalHack.clear();

	delete TheMapCache;
	TheMapCache = nullptr;

//	delete TheShell;
//	TheShell = nullptr;

	TheGameResultsQueue->endThreads();

	// TheSuperHackers @fix helmutbuhler 03/06/2025
	// Reset all subsystems before deletion to prevent crashing due to cross dependencies.
	reset();

	TheSubsystemList->shutdownAll();
	delete TheSubsystemList;
	TheSubsystemList = nullptr;

	delete TheSkirmishGameInfo;
	TheSkirmishGameInfo = nullptr;

	delete TheChallengeGameInfo;
	TheChallengeGameInfo = nullptr;

#ifdef RTS_HAS_NETCODE
#ifdef RTS_TEST_API
	Net::TestApi::instance().stop();
#endif
	if (TheNetClient)
	{
		TheNetClient->logSummary();
		TheNetClient->disconnect();
		delete TheNetClient;
		TheNetClient = nullptr;
	}
#endif

	delete TheNetwork;
	TheNetwork = nullptr;

	delete TheCommandList;
	TheCommandList = nullptr;

	delete TheNameKeyGenerator;
	TheNameKeyGenerator = nullptr;

	delete TheFileSystem;
	TheFileSystem = nullptr;

	delete TheGameLODManager;
	TheGameLODManager = nullptr;

	Drawable::killStaticImages();

#ifdef PERF_TIMERS
	PerfGather::termPerfDump();
#endif
}

//-------------------------------------------------------------------------------------------------
Bool GameEngine::isTimeFrozen()
{
	// TheSuperHackers @fix The time can no longer be frozen in Network games. It would disconnect the player.
	if (TheNetwork != nullptr)
		return false;

	if (TheTacticalView != nullptr)
	{
		if (TheTacticalView->isTimeFrozen() && !TheTacticalView->isCameraMovementFinished())
			return true;
	}

	if (TheScriptEngine != nullptr)
	{
		if (TheScriptEngine->isTimeFrozenDebug() || TheScriptEngine->isTimeFrozenScript())
			return true;
	}

	return false;
}

//-------------------------------------------------------------------------------------------------
Bool GameEngine::isGameHalted()
{
	if (TheNetwork != nullptr)
	{
		if (TheNetwork->isStalling())
			return true;
	}
	else
	{
		if (TheGameLogic != nullptr && TheGameLogic->isGamePaused())
			return true;
	}

	return false;
}

/** -----------------------------------------------------------------------------------------------
 * Initialize the game engine by initializing the GameLogic and GameClient.
 */
void GameEngine::init()
{
	try {
		//create an INI object to use for loading stuff
		INI ini;

#ifdef DEBUG_LOGGING
		if (TheVersion)
		{
			DEBUG_LOG(("================================================================================"));
			DEBUG_LOG(("Generals version %s", TheVersion->getAsciiVersion().str()));
			DEBUG_LOG(("Build date: %s", TheVersion->getAsciiBuildTime().str()));
			DEBUG_LOG(("Build location: %s", TheVersion->getAsciiBuildLocation().str()));
			DEBUG_LOG(("Build user: %s", TheVersion->getAsciiBuildUser().str()));
			DEBUG_LOG(("Build git revision: %s", TheVersion->getAsciiGitCommitCount().str()));
			DEBUG_LOG(("Build git version: %s", TheVersion->getAsciiGitTagOrHash().str()));
			DEBUG_LOG(("Build git commit time: %s", TheVersion->getAsciiGitCommitTime().str()));
			DEBUG_LOG(("Build git commit author: %s", Version::getGitCommitAuthorName()));
			DEBUG_LOG(("================================================================================"));
		}
#endif

	#if defined(PERF_TIMERS) || defined(DUMP_PERF_STATS)
		DEBUG_LOG(("Calculating CPU frequency for performance timers."));
		InitPrecisionTimer();
	#endif
	#ifdef PERF_TIMERS
		PerfGather::initPerfDump("AAAPerfStats", PerfGather::PERF_NETTIME);
	#endif




	#ifdef DUMP_PERF_STATS////////////////////////////////////////////////////////////
	__int64 startTime64;//////////////////////////////////////////////////////////////
	__int64 endTime64,freq64;///////////////////////////////////////////////////////////
	GetPrecisionTimerTicksPerSec(&freq64);///////////////////////////////////////////////
	GetPrecisionTimer(&startTime64);////////////////////////////////////////////////////
	#endif//////////////////////////////////////////////////////////////////////////////


		TheSubsystemList = MSGNEW("GameEngineSubsystem") SubsystemInterfaceList;

		TheSubsystemList->addSubsystem(this);

		// initialize the random number system
		InitRandom();

		// Create the low-level file system interface
		TheFileSystem = createFileSystem();

		// not part of the subsystem list, because it should normally never be reset!
		TheNameKeyGenerator = MSGNEW("GameEngineSubsystem") NameKeyGenerator;
		TheNameKeyGenerator->init();


    	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheNameKeyGenerator  = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		// not part of the subsystem list, because it should normally never be reset!
		TheCommandList = MSGNEW("GameEngineSubsystem") CommandList;
		TheCommandList->init();

    	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheCommandList  = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		XferCRC xferCRC;
		xferCRC.open("lightCRC");


		initSubsystem(TheLocalFileSystem, "TheLocalFileSystem", createLocalFileSystem(), nullptr);


    	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheLocalFileSystem  = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		initSubsystem(TheArchiveFileSystem, "TheArchiveFileSystem", createArchiveFileSystem(), nullptr); // this MUST come after TheLocalFileSystem creation

    	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheArchiveFileSystem  = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		DEBUG_ASSERTCRASH(TheWritableGlobalData,("TheWritableGlobalData expected to be created"));

		// TheSuperHackers @bugfix QA 2026-12-29 Mount the -mod archives before the first INI file is read. GameData.ini of the
		// original game was read first and that of the mod on top of it, so everything the mod had removed stayed active: with
		// Contra X propaganda towers and laser marked targets still gave the rate of fire bonuses of Zero Hour (25%, 25%, 50%)
		// besides the damage bonuses of the mod. The original with the mod in its folder only ever reads the file of the mod.
		CommandLine::parseCommandLineForEngineInit();
		TheArchiveFileSystem->loadMods();

		initSubsystem(TheWritableGlobalData, "TheWritableGlobalData", TheWritableGlobalData, &xferCRC, "Data\\INI\\Default\\GameData", "Data\\INI\\GameData");
		TheWritableGlobalData->parseCustomDefinition();


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After  TheWritableGlobalData = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////



	#if defined(RTS_DEBUG)
		// If we're in Debug, load the Debug settings as well.
		ini.loadFileDirectory( "Data\\INI\\GameDataDebug", INI_LOAD_OVERWRITE, nullptr );
	#endif

		// special-case: the command-line parameters go on top of the global data
		CommandLine::reapplyCommandLineForEngineInit();

		// TheSuperHackers @feature QA 2026-12-20 Client camera zoom-out from the launcher, on top of the final GameData.
		if (CommandLine::getCameraHeightScale() > 1.0f)
		{
			TheWritableGlobalData->m_maxCameraHeight *= CommandLine::getCameraHeightScale();
			DEBUG_LOG(("Camera height scale %.2f -> MaxCameraHeight %.1f", CommandLine::getCameraHeightScale(), TheGlobalData->m_maxCameraHeight));
		}

		// doesn't require resets so just create a single instance here.
		TheGameLODManager = MSGNEW("GameEngineSubsystem") GameLODManager;
		TheGameLODManager->init();

		// after parsing the command line, we may want to perform dds stuff. Do that here.
		if (TheGlobalData->m_shouldUpdateTGAToDDS) {
			// update any out of date targas here.
			updateTGAtoDDS();
		}

		// read the water settings from INI (must do prior to initing GameClient, apparently)
		ini.loadFileDirectory( "Data\\INI\\Default\\Water", INI_LOAD_OVERWRITE, &xferCRC );
		ini.loadFileDirectory( "Data\\INI\\Water", INI_LOAD_OVERWRITE, &xferCRC );
		ini.loadFileDirectory( "Data\\INI\\Default\\Weather", INI_LOAD_OVERWRITE, &xferCRC );
		ini.loadFileDirectory( "Data\\INI\\Weather", INI_LOAD_OVERWRITE, &xferCRC );



	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After water INI's = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


#ifdef DEBUG_CRC
		initSubsystem(TheDeepCRCSanityCheck, "TheDeepCRCSanityCheck", MSGNEW("GameEngineSubystem") DeepCRCSanityCheck, nullptr);
#endif // DEBUG_CRC
		initSubsystem(TheGameText, "TheGameText", CreateGameTextInterface(), nullptr);
		updateWindowTitle();

	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheGameText = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


#if RETAIL_COMPATIBLE_CRC
		if (xferCRC.getCRC() == 0xA1E7F8E6)
			TheNameKeyGenerator->verifyNameKeyID(1);
#endif

		initSubsystem(TheScienceStore,"TheScienceStore", MSGNEW("GameEngineSubsystem") ScienceStore(), &xferCRC, "Data\\INI\\Default\\Science", "Data\\INI\\Science");
		initSubsystem(TheMultiplayerSettings,"TheMultiplayerSettings", MSGNEW("GameEngineSubsystem") MultiplayerSettings(), &xferCRC, "Data\\INI\\Default\\Multiplayer", "Data\\INI\\Multiplayer");
		initSubsystem(TheTerrainTypes,"TheTerrainTypes", MSGNEW("GameEngineSubsystem") TerrainTypeCollection(), &xferCRC, "Data\\INI\\Default\\Terrain", "Data\\INI\\Terrain");
		initSubsystem(TheTerrainRoads,"TheTerrainRoads", MSGNEW("GameEngineSubsystem") TerrainRoadCollection(), &xferCRC, "Data\\INI\\Default\\Roads", "Data\\INI\\Roads");
		initSubsystem(TheGlobalLanguageData,"TheGlobalLanguageData",MSGNEW("GameEngineSubsystem") GlobalLanguage, nullptr); // must be before the game text
		TheGlobalLanguageData->parseCustomDefinition();
	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheGlobalLanguageData = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////
		initSubsystem(TheAudio,"TheAudio", createAudioManager(TheGlobalData->m_headless), nullptr);

#if RTS_ZEROHOUR && RETAIL_COMPATIBLE_CRC
		TheNameKeyGenerator->syncNameKeyID();
#endif

	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheAudio = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		initSubsystem(TheFunctionLexicon,"TheFunctionLexicon", createFunctionLexicon(), nullptr);
		initSubsystem(TheModuleFactory,"TheModuleFactory", createModuleFactory(), nullptr);
		initSubsystem(TheMessageStream,"TheMessageStream", createMessageStream(), nullptr);
		initSubsystem(TheSidesList,"TheSidesList", MSGNEW("GameEngineSubsystem") SidesList(), nullptr);
		initSubsystem(TheCaveSystem,"TheCaveSystem", MSGNEW("GameEngineSubsystem") CaveSystem(), nullptr);
		initSubsystem(TheRankInfoStore,"TheRankInfoStore", MSGNEW("GameEngineSubsystem") RankInfoStore(), &xferCRC, nullptr, "Data\\INI\\Rank");
		initSubsystem(ThePlayerTemplateStore,"ThePlayerTemplateStore", MSGNEW("GameEngineSubsystem") PlayerTemplateStore(), &xferCRC, "Data\\INI\\Default\\PlayerTemplate", "Data\\INI\\PlayerTemplate");
		initSubsystem(TheParticleSystemManager,"TheParticleSystemManager", createParticleSystemManager(TheGlobalData->m_headless), nullptr);

	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheParticleSystemManager = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		initSubsystem(TheFXListStore,"TheFXListStore", MSGNEW("GameEngineSubsystem") FXListStore(), &xferCRC, "Data\\INI\\Default\\FXList", "Data\\INI\\FXList");
		initSubsystem(TheWeaponStore,"TheWeaponStore", MSGNEW("GameEngineSubsystem") WeaponStore(), &xferCRC, nullptr, "Data\\INI\\Weapon");
		initSubsystem(TheObjectCreationListStore,"TheObjectCreationListStore", MSGNEW("GameEngineSubsystem") ObjectCreationListStore(), &xferCRC, "Data\\INI\\Default\\ObjectCreationList", "Data\\INI\\ObjectCreationList");
		initSubsystem(TheLocomotorStore,"TheLocomotorStore", MSGNEW("GameEngineSubsystem") LocomotorStore(), &xferCRC, nullptr, "Data\\INI\\Locomotor");
		initSubsystem(TheSpecialPowerStore,"TheSpecialPowerStore", MSGNEW("GameEngineSubsystem") SpecialPowerStore(), &xferCRC, "Data\\INI\\Default\\SpecialPower", "Data\\INI\\SpecialPower");
		initSubsystem(TheDamageFXStore,"TheDamageFXStore", MSGNEW("GameEngineSubsystem") DamageFXStore(), &xferCRC, nullptr, "Data\\INI\\DamageFX");
		initSubsystem(TheArmorStore,"TheArmorStore", MSGNEW("GameEngineSubsystem") ArmorStore(), &xferCRC, nullptr, "Data\\INI\\Armor");
		initSubsystem(TheBuildAssistant,"TheBuildAssistant", MSGNEW("GameEngineSubsystem") BuildAssistant, nullptr);


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheBuildAssistant = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////



		initSubsystem(TheThingFactory,"TheThingFactory", createThingFactory(), &xferCRC, "Data\\INI\\Default\\Object", "Data\\INI\\Object");

	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheThingFactory = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


#if RETAIL_COMPATIBLE_CRC
		if (xferCRC.getCRC() == 0x6209AF6E)
			TheNameKeyGenerator->verifyNameKeyID(2265);
#endif

		initSubsystem(TheUpgradeCenter,"TheUpgradeCenter", MSGNEW("GameEngineSubsystem") UpgradeCenter, &xferCRC, "Data\\INI\\Default\\Upgrade", "Data\\INI\\Upgrade");
		initSubsystem(TheGameClient,"TheGameClient", createGameClient(), nullptr);


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheGameClient = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		initSubsystem(TheAI,"TheAI", MSGNEW("GameEngineSubsystem") AI(), &xferCRC,  "Data\\INI\\Default\\AIData", "Data\\INI\\AIData");
		initSubsystem(TheGameLogic,"TheGameLogic", createGameLogic(), nullptr);
		initSubsystem(TheTeamFactory,"TheTeamFactory", MSGNEW("GameEngineSubsystem") TeamFactory(), nullptr);
		initSubsystem(TheCrateSystem,"TheCrateSystem", MSGNEW("GameEngineSubsystem") CrateSystem(), &xferCRC, "Data\\INI\\Default\\Crate", "Data\\INI\\Crate");
		initSubsystem(ThePlayerList,"ThePlayerList", MSGNEW("GameEngineSubsystem") PlayerList(), nullptr);
		initSubsystem(TheRecorder,"TheRecorder", createRecorder(), nullptr);
		initSubsystem(TheRadar,"TheRadar", createRadar(TheGlobalData->m_headless), nullptr);
		initSubsystem(TheVictoryConditions,"TheVictoryConditions", createVictoryConditions(), nullptr);



	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheVictoryConditions = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		AsciiString fname;
		fname.format("Data\\%s\\CommandMap", GetRegistryLanguage().str());
		initSubsystem(TheMetaMap,"TheMetaMap", MSGNEW("GameEngineSubsystem") MetaMap(), nullptr, fname.str(), "Data\\INI\\CommandMap");

#if defined(RTS_DEBUG)
		ini.loadFileDirectory("Data\\INI\\CommandMapDebug", INI_LOAD_MULTIFILE, nullptr);
#endif

#if defined(_ALLOW_DEBUG_CHEATS_IN_RELEASE)
		ini.loadFileDirectory("Data\\INI\\CommandMapDemo", INI_LOAD_MULTIFILE, nullptr, INI::LoadFlags_SearchSubDirs); // Added in Zero Hour
#endif

		TheMetaMap->generateMetaMap();
		TheMetaMap->verifyMetaMap();


		initSubsystem(TheActionManager,"TheActionManager", MSGNEW("GameEngineSubsystem") ActionManager(), nullptr);
		initSubsystem(TheGameStateMap,"TheGameStateMap", MSGNEW("GameEngineSubsystem") GameStateMap, nullptr );
		initSubsystem(TheGameState,"TheGameState", MSGNEW("GameEngineSubsystem") GameState, nullptr );

		// Create the interface for sending game results
		initSubsystem(TheGameResultsQueue,"TheGameResultsQueue", GameResultsInterface::createNewGameResultsInterface(), nullptr);


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheGameResultsQueue = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		xferCRC.close();
		TheWritableGlobalData->m_iniCRC = xferCRC.getCRC();
		DEBUG_LOG(("INI CRC is 0x%8.8X", TheGlobalData->m_iniCRC));

		TheSubsystemList->postProcessLoadAll();

		TheFramePacer->setFramesPerSecondLimit(TheGlobalData->m_framesPerSecondLimit);

		TheAudio->setOn(TheGlobalData->m_audioOn && TheGlobalData->m_musicOn, AudioAffect_Music);
		TheAudio->setOn(TheGlobalData->m_audioOn && TheGlobalData->m_soundsOn, AudioAffect_Sound);
		TheAudio->setOn(TheGlobalData->m_audioOn && TheGlobalData->m_sounds3DOn, AudioAffect_Sound3D);
		TheAudio->setOn(TheGlobalData->m_audioOn && TheGlobalData->m_speechOn, AudioAffect_Speech);

		// We're not in a network game yet, so set the network singleton to nullptr.
		TheNetwork = nullptr;

		//Create a default ini file for options if it doesn't already exist.
		//OptionPreferences prefs( TRUE );

		// If we turn m_quitting to FALSE here, then we throw away any requests to quit that
		// took place during loading. :-\ - jkmcd
		// If this really needs to take place, please make sure that pressing cancel on the audio
		// load music dialog will still cause the game to quit.
		// m_quitting = FALSE;

		// initialize the MapCache
		TheMapCache = MSGNEW("GameEngineSubsystem") MapCache;
		TheMapCache->updateCache();


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheMapCache->updateCache = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		if (TheGlobalData->m_buildMapCache)
		{
			// just quit, since the map cache has already updated
			//populateMapListbox(nullptr, true, true);
			m_quitting = TRUE;
		}

		// load the initial shell screen
		//TheShell->push( "Menus/MainMenu.wnd" );

		// This allows us to run a map from the command line
		if (TheGlobalData->m_initialFile.isEmpty() == FALSE)
		{
			AsciiString fname = TheGlobalData->m_initialFile;
			fname.toLower();

			if (fname.endsWithNoCase(".map"))
			{
				TheWritableGlobalData->m_shellMapOn = FALSE;
				TheWritableGlobalData->m_playIntro = FALSE;
				TheWritableGlobalData->m_pendingFile = TheGlobalData->m_initialFile;

				// shutdown the top, but do not pop it off the stack
	//			TheShell->hideShell();

				// send a message to the logic for a new game
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_NEW_GAME );
				msg->appendIntegerArgument(GAME_SINGLE_PLAYER);
				msg->appendIntegerArgument(DIFFICULTY_NORMAL);
				msg->appendIntegerArgument(0);
				InitRandom(0);
			}
		}

		//
		if (TheMapCache && TheGlobalData->m_shellMapOn)
		{
			if (TheMapCache->findMap(TheGlobalData->m_shellMapName) == nullptr)
			{
				TheWritableGlobalData->m_shellMapOn = FALSE;
			}
		}

	}
	catch (ErrorCode ec)
	{
		if (ec == ERROR_INVALID_D3D)
		{
#ifdef RTS_HAS_NETCODE
			// An unattended render check cannot dismiss a modal D3D failure dialog.
			if (TheGlobalData && TheGlobalData->m_renderDiag && TheGlobalData->m_autoQuitFrames > 0 && TheGlobalData->m_connectAddr.isNotEmpty())
			{
				fprintf(stderr,"[RenderInit] Direct3D unavailable; graphical smoke test cannot run.\n");
				fflush(stderr);
				_exit(2);
			}
#endif
			RELEASE_CRASHLOCALIZED("ERROR:D3DFailurePrompt", "ERROR:D3DFailureMessage");
		}
	}
	catch (INIException e)
	{
		if (e.mFailureMessage)
			RELEASE_CRASH((e.mFailureMessage));
		else
			RELEASE_CRASH(("Uncaught Exception during initialization."));

	}
	catch (...)
	{
		RELEASE_CRASH(("Uncaught Exception during initialization."));
	}

	resetSubsystems();

	HideControlBar();

#ifdef RTS_HAS_NETCODE
	// TheSuperHackers @feature S5-01 Connect to dedicated server when launched with -connect <ip:port>.
	if (!TheGlobalData->m_connectAddr.isEmpty())
	{
		TheNetClient = new Net::NetClient();
		if (!TheNetClient->connect(
			TheGlobalData->m_connectAddr.str(),
			TheGlobalData->m_netClientName.str(),
			TheGlobalData->m_netClientSlot,
			static_cast<float>(TheGlobalData->m_netClientLossPct),
			static_cast<int>(TheGlobalData->m_netClientLagMs),
			static_cast<int>(TheGlobalData->m_netClientDumpTableFrame),
			static_cast<int>(TheGlobalData->m_eventDumpFromFrame),
			static_cast<int>(TheGlobalData->m_eventDumpToFrame),
			false))
		{
			printf("[NetClient] Failed to initiate connection to %s\n", TheGlobalData->m_connectAddr.str());
			fflush(stdout);
			m_quitting = TRUE;
		}
	}
#ifdef RTS_TEST_API
	if (!TheGlobalData->m_dedicated && TheGlobalData->m_testApiPort > 0 && !m_quitting)
	{
		if (!Net::TestApi::instance().start(TheGlobalData->m_testApiPort, TheGlobalData->m_testApiToken.str(), false, nullptr))
		{
			printf("[TestApi] Failed to bind 127.0.0.1:%d\n", TheGlobalData->m_testApiPort);
			fflush(stdout);
			m_quitting = TRUE;
		}
	}
#endif
#endif
}

/** -----------------------------------------------------------------------------------------------
	* Reset all necessary parts of the game engine to be ready to accept new game data
	*/
void GameEngine::reset()
{

	WindowLayout *background = TheWindowManager->winCreateLayout("Menus/BlankWindow.wnd");
	DEBUG_ASSERTCRASH(background,("We Couldn't Load Menus/BlankWindow.wnd"));
	background->hide(FALSE);
	background->bringForward();
	background->getFirstWindow()->winClearStatus(WIN_STATUS_IMAGE);
	Bool deleteNetwork = false;
	if (TheGameLogic->isInMultiplayerGame())
		deleteNetwork = true;

	resetSubsystems();

	if (deleteNetwork)
	{
		DEBUG_ASSERTCRASH(TheNetwork, ("Deleting null TheNetwork!"));
		delete TheNetwork;
		TheNetwork = nullptr;
	}
	if(background)
	{
		background->destroyWindows();
		deleteInstance(background);
		background = nullptr;
	}
}

/// -----------------------------------------------------------------------------------------------
void GameEngine::resetSubsystems()
{
	// TheSuperHackers @fix xezon 09/06/2025 Reset GameLogic first to purge all world objects early.
	// This avoids potentially catastrophic issues when objects and subsystems have cross dependencies.
	TheGameLogic->reset();

	TheSubsystemList->resetAll();
}

/// -----------------------------------------------------------------------------------------------
Bool GameEngine::canUpdateGameLogic(UnsignedInt logicTimeQueryFlags)
{
	// This updates the paused game status of the game logic.
	TheGameLogic->preUpdate();

	TheFramePacer->setTimeFrozen(isTimeFrozen());
	TheFramePacer->setGameHalted(isGameHalted());

	if (TheNetwork != nullptr)
	{
		return canUpdateNetworkGameLogic();
	}
	else
	{
		return canUpdateRegularGameLogic(logicTimeQueryFlags);
	}
}

/// -----------------------------------------------------------------------------------------------
Bool GameEngine::canUpdateNetworkGameLogic()
{
	DEBUG_ASSERTCRASH(TheNetwork != nullptr, ("TheNetwork is null"));

	if (TheNetwork->isFrameDataReady())
	{
		// Important: The Network is definitely no longer stalling.
		TheFramePacer->setGameHalted(false);

		return true;
	}

	return false;
}

/// -----------------------------------------------------------------------------------------------
Bool GameEngine::canUpdateRegularGameLogic(UnsignedInt logicTimeQueryFlags)
{
	const Int logicTimeScaleFps = TheFramePacer->getActualLogicTimeScaleFps(logicTimeQueryFlags);

	if (logicTimeScaleFps <= 0)
	{
		return false;
	}

	const Int maxRenderFps = TheFramePacer->getActualFramesPerSecondLimit();

#if defined(_ALLOW_DEBUG_CHEATS_IN_RELEASE)
	const Bool useFastMode = TheGlobalData->m_TiVOFastMode;
#else	//always allow this cheat key if we're in a replay game.
	const Bool useFastMode = TheGlobalData->m_TiVOFastMode && TheGameLogic->isInReplayGame();
#endif

	if (useFastMode || logicTimeScaleFps >= maxRenderFps)
	{
		// Logic time scale is uncapped or larger equal Render FPS. Update straight away.
		return true;
	}
	else
	{
		// TheSuperHackers @tweak xezon 06/08/2025
		// The logic time step is now decoupled from the render update.
		const Real targetFrameTime = 1.0f / logicTimeScaleFps;
		m_logicTimeAccumulator += min(TheFramePacer->getUpdateTime(), targetFrameTime);

		if (m_logicTimeAccumulator >= targetFrameTime)
		{
			m_logicTimeAccumulator -= targetFrameTime;
			return true;
		}
	}

	return false;
}

/// -----------------------------------------------------------------------------------------------
DECLARE_PERF_TIMER(GameEngine_update)

/** -----------------------------------------------------------------------------------------------
 * Update the game engine by updating the GameClient and GameLogic singletons.
 */
#ifdef RTS_HAS_NETCODE
// TheSuperHackers @bugfix QA 2026-12-20 Particle systems from "PS!" events, per server object, until a "PS-" event.
static std::unordered_map<uint32_t, std::vector<ParticleSystemID>> s_netTrackedParticles;

// TheSuperHackers @bugfix QA 2026-12-28 Laser beams from "LZ!" events (see NetEventBus::captureLaser), by the server's beam key.
struct NetBeam
{
	DrawableID id = INVALID_DRAWABLE_ID;
	double endFrame = 0.0; // 0 = until "LZ-"
};
static std::unordered_map<uint32_t, NetBeam> s_netBeams;
static std::unordered_map<uint32_t, Coord3D> s_netBeamStarts;

static LaserUpdate* findNetBeam(uint32_t key, Drawable** outDraw = nullptr)
{
	auto it = s_netBeams.find(key);
	Drawable* draw = it != s_netBeams.end() ? TheGameClient->findDrawableByID(it->second.id) : nullptr;
	if (outDraw) *outDraw = draw;
	static const NameKeyType key_LaserUpdate = NAMEKEY("LaserUpdate");
	return draw ? (LaserUpdate*)draw->findClientUpdateModule(key_LaserUpdate) : nullptr;
}

static void removeNetBeam(uint32_t key)
{
	Drawable* draw = nullptr;
	findNetBeam(key, &draw);
	if (draw) TheGameClient->destroyDrawable(draw);
	s_netBeams.erase(key);
	s_netBeamStarts.erase(key);
}

static void ageNetBeams(double frame)
{
	static double s_lastFrame = 0.0;
	if (frame + 60.0 < s_lastFrame)
	{
		// A new match: GameClient::reset already destroyed the old drawables and the ids start over.
		s_netBeams.clear();
		s_netBeamStarts.clear();
	}
	s_lastFrame = frame;
	for (auto it = s_netBeams.begin(); it != s_netBeams.end(); )
	{
		const uint32_t key = it->first;
		const bool over = it->second.endFrame > 0.0 && frame >= it->second.endFrame;
		++it;
		if (over) removeNetBeam(key);
	}
}

// TheSuperHackers @bugfix QA 2026-12-28 Ropes of a combat drop ("RP+" / "RP-", see NetEventBus::captureRope), moved like ChinookCombatDropState does.
struct NetRope
{
	DrawableID id = INVALID_DRAWABLE_ID;
	float len = 1.0f, maxLen = 1.0f, speed = 0.0f, maxSpeed = 0.0f;
	double frame = 0.0, startFrame = 0.0;
};
static std::unordered_map<uint32_t, NetRope> s_netRopes;

static RopeDrawInterface* findNetRope(const NetRope& rope, Drawable*& draw)
{
	draw = TheGameClient->findDrawableByID(rope.id);
	if (draw)
		for (DrawModule** dm = draw->getDrawModules(); *dm; ++dm)
			if (RopeDrawInterface* di = (*dm)->getRopeDrawInterface()) return di;
	return nullptr;
}

static void playNetRope(const std::string& name, const Net::NetEvent& ev, const Coord3D& pos)
{
	const uint32_t key = ev.hasSecondaryId ? ev.secondaryId : 0u;
	if (key == 0u || !TheGameClient || !TheThingFactory || !TheGameLogic) return;
	Drawable* draw = nullptr;
	if (name[2] == '-')
	{
		auto it = s_netRopes.find(key);
		if (it == s_netRopes.end()) return;
		if (RopeDrawInterface* di = findNetRope(it->second, draw))
			di->setRopeSpeed(TheGlobalData->m_gravity * 30, it->second.maxSpeed, TheGlobalData->m_gravity);
		if (draw) draw->setExpirationDate(TheGameLogic->getFrame() + LOGICFRAMES_PER_SECOND * 5);
		s_netRopes.erase(it);
		return;
	}
	const size_t bar = name.find('|');
	NetRope rope;
	RGBColor color;
	float width = 0, wobbleLen = 0, wobbleAmp = 0, wobbleRate = 0;
	if (bar == std::string::npos || !ev.hasPosition || std::sscanf(name.c_str() + bar + 1, "%f %f %f %f %f %f %f %f %f", &rope.maxLen, &rope.maxSpeed, &width,
		&color.red, &color.green, &color.blue, &wobbleLen, &wobbleAmp, &wobbleRate) != 9 || !(rope.maxLen >= 1.0f && rope.maxLen < 5000.0f) || !(wobbleLen > 0.1f)) return;
	const ThingTemplate* tmpl = TheThingFactory->findTemplate(AsciiString(name.substr(3, bar - 3).c_str()), FALSE);
	draw = tmpl ? TheThingFactory->newDrawable(tmpl) : nullptr;
	if (!draw) return;
	draw->setPosition(&pos);
	rope.id = draw->getID();
	rope.frame = rope.startFrame = ev.frame;
	if (RopeDrawInterface* di = findNetRope(rope, draw))
		di->initRopeParms(rope.maxLen, width, color, wobbleLen, wobbleAmp, wobbleRate);
	s_netRopes[key] = rope;
}

static void ageNetRopes(double frame)
{
	for (auto it = s_netRopes.begin(); it != s_netRopes.end(); )
	{
		NetRope& rope = it->second;
		Drawable* draw = nullptr;
		RopeDrawInterface* di = frame + 60.0 < rope.startFrame ? nullptr : findNetRope(rope, draw); // else: a new match, the drawable is gone
		if (!di || frame > rope.startFrame + 9000.0)
		{
			if (di) TheGameClient->destroyDrawable(draw);
			it = s_netRopes.erase(it);
			continue;
		}
		for (; rope.frame + 1.0 <= frame && rope.len < rope.maxLen; rope.frame += 1.0)
		{
			rope.speed = std::min(rope.speed + WWMath::Fabs(TheGlobalData->m_gravity), rope.maxSpeed);
			rope.len += rope.speed;
		}
		di->setRopeCurLen(rope.len);
		++it;
	}
}

// Endless sounds by the server's handle: they stop with "AL-" or with their object.
struct NetLoop
{
	AudioHandle handle = AHSV_NoSound;
	ObjectID object = INVALID_ID;
};
static std::unordered_map<uint32_t, NetLoop> s_netLoops;

static void stopNetLoop(uint32_t key)
{
	auto it = s_netLoops.find(key);
	if (it == s_netLoops.end()) return;
	if (TheAudio) TheAudio->removeAudioEvent(it->second.handle);
	s_netLoops.erase(it);
}

static void ageNetLoops(double frame)
{
	static double s_lastFrame = 0.0;
	const bool newMatch = frame + 60.0 < s_lastFrame;
	s_lastFrame = frame;
	for (auto it = s_netLoops.begin(); it != s_netLoops.end(); )
	{
		const uint32_t key = it->first;
		const bool gone = it->second.object != INVALID_ID && TheGameLogic && !TheGameLogic->findObjectByID(it->second.object);
		++it;
		if (newMatch || gone) stopNetLoop(key);
	}
}

// The trail of a thing created this very tick can arrive before the snapshot that brings the thing.
struct NetTrail
{
	const ParticleSystemTemplate* tmpl;
	Coord3D offset;
	uint32_t object;
	uint32_t lifetime;
	bool tracked;
	uint32_t frame;
};
static std::vector<NetTrail> s_netTrails;
static bool playNetTrail(const NetTrail& t);

struct NetDebris
{
	std::string look;
	uint32_t object;
	uint32_t frame;
};
static std::vector<NetDebris> s_netDebris;	// same: the model of a piece of wreckage that is not here yet
static bool dressNetDebris(const NetDebris& d);

extern void Net_NoteLogicModelState(const char* templateName, Int module, const char* state);	// W3DModelDraw.cpp
static void playNetBeam(const std::string& name, const Net::NetEvent& ev, Coord3D pos)
{
	const uint32_t key = ev.hasSecondaryId ? ev.secondaryId : 0u;
	if (key == 0u || !TheGameClient || !TheThingFactory || !TheGameLogic) return;
	if (name[2] == '-') { removeNetBeam(key); return; }
	if (name[1] == 'D')
	{
		if (LaserUpdate* beam = findNetBeam(key)) beam->setDecayFrames(ev.objectId);
		return;
	}
	if (!ev.hasPosition) return;
	if (name[2] == '^') pos.z += Net::NetEventBus::LASER_HIGH_Z;
	if (name[1] == 'S') { s_netBeamStarts[key] = pos; return; }

	const size_t p1 = name.find('|'), p2 = name.find('|', p1 + 1), p3 = name.find('|', p2 + 1);
	if (p1 == std::string::npos || p2 == std::string::npos || p3 == std::string::npos) return;
	const Object* parent = ev.hasObjectId ? TheGameLogic->findObjectByID(static_cast<ObjectID>(ev.objectId)) : nullptr;
	auto start = s_netBeamStarts.find(key);
	if (ev.hasObjectId ? (!parent || !parent->getDrawable()) : start == s_netBeamStarts.end()) return;
	LaserUpdate* beam = findNetBeam(key);
	if (!beam)
	{
		const ThingTemplate* tmpl = TheThingFactory->findTemplate(AsciiString(name.substr(3, p1 - 3).c_str()), FALSE);
		Drawable* draw = tmpl ? TheThingFactory->newDrawable(tmpl) : nullptr;
		if (!draw) return;
		s_netBeams[key].id = draw->getID();
		beam = findNetBeam(key);
		if (!beam) { removeNetBeam(key); return; }
	}
	const int life = std::atoi(name.c_str() + p3 + 1);
	s_netBeams[key].endFrame = life > 0 ? static_cast<double>(ev.frame) + life : 0.0;
	beam->initLaser(parent, nullptr, parent ? parent->getPosition() : &start->second, &pos,
		AsciiString(name.substr(p1 + 1, p2 - p1 - 1).c_str()), std::atoi(name.c_str() + p2 + 1));
}

static bool playNetTrail(const NetTrail& t)
{
	const Object* attach = TheGameLogic ? TheGameLogic->findObjectByID(static_cast<ObjectID>(t.object)) : nullptr;
	if (!attach || !attach->getDrawable()) return false;
	if (ParticleSystem* sys = TheParticleSystemManager->createParticleSystem(t.tmpl))
	{
		sys->attachToObject(attach);
		sys->setPosition(&t.offset);
		if (t.lifetime) sys->setSystemLifetime(t.lifetime);
		if (t.tracked) s_netTrackedParticles[t.object].push_back(sys->getSystemID());
	}
	return true;
}

static bool dressNetDebris(const NetDebris& d)
{
	Object* obj = TheGameLogic ? TheGameLogic->findObjectByID(static_cast<ObjectID>(d.object)) : nullptr;
	if (!obj || !obj->getDrawable()) return false;
	if (d.look.compare(0, 3, "DB:") != 0)
	{
		const UnsignedInt frames = static_cast<UnsignedInt>(std::atoi(d.look.c_str() + 3));
		if (d.look[1] == 'I') obj->getDrawable()->fadeIn(frames); else obj->getDrawable()->fadeOut(frames);
		return true;
	}
	std::vector<std::string> part(1);
	for (char c : d.look.substr(3))
		if (c == '|') part.emplace_back(); else part.back() += c;
	if (part.size() < 7u) return true;
	for (DrawModule** dm = obj->getDrawable()->getDrawModules(); *dm; ++dm)
		if (DebrisDrawInterface* di = (*dm)->getDebrisDrawInterface())
		{
			di->setModelName(AsciiString(part[0].c_str()), part[1] == "1" ? obj->getIndicatorColor() : 0, static_cast<ShadowType>(std::atoi(part[2].c_str())));
			if (!part[3].empty() || !part[4].empty() || !part[5].empty())
				di->setAnimNames(AsciiString(part[3].c_str()), AsciiString(part[4].c_str()), AsciiString(part[5].c_str()),
					part[6].empty() ? nullptr : TheFXListStore->findFXList(part[6].c_str()));
		}
	return true;
}

static void playNetworkEvents(Net::NetClient& client, double frame)
{
	ageNetBeams(frame);
	ageNetLoops(frame);
	ageNetRopes(frame);
	for (size_t i = 0; i < s_netTrails.size(); )
	{
		const NetTrail t = s_netTrails[i];
		if (playNetTrail(t) || frame > t.frame + 15.0 || frame + 60.0 < t.frame)
			s_netTrails.erase(s_netTrails.begin() + i);
		else
			++i;
	}
	for (size_t i = 0; i < s_netDebris.size(); )
	{
		if (dressNetDebris(s_netDebris[i]) || frame > s_netDebris[i].frame + 15.0 || frame + 60.0 < s_netDebris[i].frame)
			s_netDebris.erase(s_netDebris.begin() + i);
		else
			++i;
	}
	Net::NetEvent ev;
	for (int i=0; i<128 && client.popPlayback(frame,ev); ++i)
	{
		const std::string& name = client.eventName(ev.nameId);
		if (name.empty() || name.find('\0') != std::string::npos) continue;
		Coord3D pos;
		if (ev.hasPosition)
		{
			pos.x = Net::dequantizePosXY(ev.posX);
			pos.y = Net::dequantizePosXY(ev.posY);
			pos.z = Net::dequantizePosZ(ev.posZ);
		}
		const Coord3D* origin = ev.hasPosition ? &pos : nullptr;
		if (!origin && ev.hasObjectId)
		{
			Net::RenderPose pose;
			if (Net::ClientSnapshotApplier::instance().eventOrigin(ev.objectId,ev.frame,pose))
			{
				pos.x=pose.x; pos.y=pose.y; pos.z=pose.z;
				origin=&pos;
			}
		}
		// A missing spatial origin must not turn a local sound into global audio.
		if (!origin && ev.kind==Net::NetEventKind::AUDIO &&
			(ev.hasObjectId || ev.audience==Net::NetEventAudience::POSITIONAL)) continue;
		Net::traceStep("event",ev.objectId,ev.nameId);
		switch (ev.kind)
		{
		case Net::NetEventKind::AUDIO:
			if (TheAudio)
			{
				AudioEventRTS audio;
				audio.setEventName(name.c_str());
				if (!TheAudio->isValidAudioEvent(&audio)) break;
				const AudioEventInfo* info = audio.getAudioEventInfo();
				if (!info) break;
				const uint32_t loopKey = info->isPermanentSound() && ev.hasSecondaryId ? ev.secondaryId : 0u;
				if (info->isPermanentSound())
				{
					if (loopKey == 0u || !ev.hasObjectId) break;
					stopNetLoop(loopKey);
				}
				if (origin) audio.setPosition(origin);
				// Server already authorized delivery; set owning player index so ST_PLAYER/ST_ALLIES/ST_ENEMIES
				// sounds pass AudioManager::shouldPlayLocally() instead of dropping or hitting DEBUG_CRASH.
				Int audioPlayerIdx = -1;
				if (ev.audience == Net::NetEventAudience::OWNER || ev.audience == Net::NetEventAudience::ALLIES)
				{
					audioPlayerIdx = static_cast<Int>(ev.player);
				}
				else if (ev.hasObjectId && TheGameLogic)
				{
					if (const Object* obj = TheGameLogic->findObjectByID(static_cast<ObjectID>(ev.objectId)))
						if (const Player* owner = obj->getControllingPlayer())
							audioPlayerIdx = owner->getPlayerIndex();
				}
				if (audioPlayerIdx < 0 && ThePlayerList)
				{
					if (const Player* local = ThePlayerList->getLocalPlayer())
						audioPlayerIdx = local->getPlayerIndex();
				}
				if (audioPlayerIdx >= 0)
					audio.setPlayerIndex(audioPlayerIdx);
				if (loopKey != 0u)
				{
					NetLoop loop;
					if (ev.objectId & 0x80000000u)
					{
						Drawable* beam = nullptr;
						findNetBeam(ev.objectId & 0x7FFFFFFFu, &beam);
						if (!beam) break;
						audio.setDrawableID(beam->getID());
					}
					else
					{
						if (!TheGameLogic || !TheGameLogic->findObjectByID(static_cast<ObjectID>(ev.objectId))) break;
						loop.object = static_cast<ObjectID>(ev.objectId);
						audio.setObjectID(loop.object);
					}
					loop.handle = TheAudio->addAudioEvent(&audio);
					s_netLoops[loopKey] = loop;
					break;
				}
				TheAudio->addAudioEvent(&audio);
			}
			break;
		case Net::NetEventKind::FX:
			// TheSuperHackers @bugfix QA 2026-12-20 Logic-created particle systems (see NetEventBus::captureParticle).
			if (name.compare(0, 3, "PS-") == 0)
			{
				auto tracked = s_netTrackedParticles.find(ev.objectId);
				if (tracked != s_netTrackedParticles.end())
				{
					if (TheParticleSystemManager)
						for (ParticleSystemID id : tracked->second)
							TheParticleSystemManager->destroyParticleSystemByID(id);
					s_netTrackedParticles.erase(tracked);
				}
				break;
			}
			if (name.size() >= 3 && name[0] == 'L' && (name[1] == 'Z' || name[1] == 'S' || name[1] == 'D') &&
				(name[2] == '!' || name[2] == '^' || name[2] == '-'))
			{
				playNetBeam(name, ev, pos);
				break;
			}
			if (name.compare(0, 3, "AL-") == 0)
			{
				if (ev.hasSecondaryId) stopNetLoop(ev.secondaryId);
				break;
			}
			if (name.compare(0, 3, "WA:") == 0)
			{
				const size_t bar = name.find('|');
				unsigned options = 0;
				float seconds = 0, rise = 0;
				if (bar != std::string::npos && TheInGameUI && TheAnim2DCollection &&
					std::sscanf(name.c_str() + bar, "|%u|%f|%f", &options, &seconds, &rise) == 3)
					TheInGameUI->addWorldAnimation(TheAnim2DCollection->findTemplate(name.substr(3, bar - 3).c_str()), &pos,
						static_cast<WorldAnimationOptions>(options), seconds, rise);
				break;
			}
			if (name.compare(0, 3, "CF:") == 0)
			{
				RGBColor color;
				Object* flashed = ev.hasObjectId && TheGameLogic ? TheGameLogic->findObjectByID(static_cast<ObjectID>(ev.objectId)) : nullptr;
				if (flashed && flashed->getDrawable() &&
					std::sscanf(name.c_str(), "CF:%f|%f|%f", &color.red, &color.green, &color.blue) == 3)
					flashed->getDrawable()->flashAsSelected(&color);
				break;
			}
			if (name.compare(0, 3, "RP+") == 0 || name.compare(0, 3, "RP-") == 0)
			{
				playNetRope(name, ev, pos);
				break;
			}
			if (name.compare(0, 3, "DB:") == 0 || name.compare(0, 3, "FI:") == 0 || name.compare(0, 3, "FO:") == 0)
			{
				const NetDebris debris = {name, ev.hasObjectId ? ev.objectId : 0u, ev.frame};
				if (debris.object && !dressNetDebris(debris) && s_netDebris.size() < 512u)
					s_netDebris.push_back(debris);
				break;
			}
			if (name.compare(0, 3, "MS!") == 0)
			{
				const size_t a = name.find('|');
				const size_t b = a == std::string::npos ? a : name.find('|', a + 1);
				if (b != std::string::npos)
					Net_NoteLogicModelState(name.substr(3, a - 3).c_str(), atoi(name.c_str() + a + 1), name.c_str() + b + 1);
				break;
			}
			if (name.compare(0, 3, "AT!") == 0)
			{
				if (ev.hasObjectId && ev.hasSecondaryId)
					Net::ClientSnapshotApplier::instance().setAnimTime(ev.objectId, ev.frame, ev.secondaryId);
				break;
			}
			if (name.compare(0, 3, "PS:") == 0 || name.compare(0, 3, "PS!") == 0)
			{
				const ParticleSystemTemplate* tmpl = TheParticleSystemManager ? TheParticleSystemManager->findTemplate(AsciiString(name.c_str() + 3)) : nullptr;
				const Object* attach = (ev.hasObjectId && TheGameLogic) ? TheGameLogic->findObjectByID(static_cast<ObjectID>(ev.objectId)) : nullptr;
				if (tmpl && ev.hasPosition && ev.hasObjectId && !attach)
				{
					if (s_netTrails.size() < 256u)
						s_netTrails.push_back({tmpl, pos, ev.objectId, ev.hasSecondaryId ? ev.secondaryId : 0u, name[2] == '!', ev.frame});
				}
				else if (tmpl && ev.hasPosition)
				{
					if (ParticleSystem* sys = TheParticleSystemManager->createParticleSystem(tmpl))
					{
						if (attach)
							sys->attachToObject(attach);
						sys->setPosition(&pos);
						if (ev.hasSecondaryId)
							sys->setSystemLifetime(ev.secondaryId);
						if (attach && name[2] == '!')
							s_netTrackedParticles[ev.objectId].push_back(sys->getSystemID());
					}
				}
				break;
			}
			if (TheFXListStore && origin)
				FXList::doFXPos(TheFXListStore->findFXList(name.c_str()),origin);
			break;
		case Net::NetEventKind::WEAPON_FIRE:
			// TheSuperHackers @bugfix Claude 12/17/2026 Replay a server shot like WeaponTemplate::fireWeaponTemplate
			// does, on this client's drawable: barrel FX bones follow the interpolated turret, plus muzzle
			// flash, recoil and tracers (which need the target position).
			if (TheWeaponStore && TheGameLogic && ev.hasPosition && ev.hasObjectId)
			{
				const WeaponTemplate* wt = TheWeaponStore->findWeaponTemplate(name.c_str());
				if (!wt) break;
				const Net::WeaponFireInfo info = Net::unpackWeaponFire(ev.hasSecondaryId ? ev.secondaryId : 0u);
				if (info.slot >= WEAPONSLOT_COUNT) break;
				if (info.active && !info.detonation)
					Net::ClientSnapshotApplier::instance().showShot(ev.objectId, static_cast<int>(info.slot), info.barrel, ev.frame, info.emptiesClip);
				const VeterancyLevel vet = static_cast<VeterancyLevel>(info.veterancy < LEVEL_COUNT ? info.veterancy : 0);
				const FXList* fx = info.fxSuppressed ? nullptr :
					(info.detonation ? wt->getProjectileDetonateFX(vet) : wt->getFireFX(vet));
				const Coord3D targetPos = pos;
				if (!info.detonation)
				{
					Net::ClientSnapshotApplier::instance().showWindowShot(ev.objectId, targetPos, wt->getDamageType() != DAMAGE_POISON);
					Net::ClientSnapshotApplier::instance().showStream(ev.objectId, wt, targetPos, ev.frame);
				}
				const WeaponBonus bonus;
				const Object* shooter = TheGameLogic->findObjectByID(static_cast<ObjectID>(ev.objectId));
				Drawable* draw = shooter ? shooter->getDrawable() : nullptr;
				if (draw)
				{
					if (!shooter->isLogicallyVisible() && !shooter->isKindOf(KINDOF_MINE) && !wt->isPlayFXWhenStealthed())
						break;
					const Real recoil = wt->getWeaponRecoilAmount();
					const Coord3D* from = shooter->getPosition();
					const Real recoilDir = recoil != 0.0f ? WWMath::Atan2(targetPos.y - from->y, targetPos.x - from->x) : 0.0f;
					const Bool handled = draw->handleWeaponFireFX(static_cast<WeaponSlotType>(info.slot),
						static_cast<Int>(info.barrel), fx, wt->getWeaponSpeed(), recoil, recoilDir, &targetPos,
						wt->getPrimaryDamageRadius(bonus));
					{
						// First shot of each weapon/outcome: bone = barrel FX bone used, center = drawable
						// position fallback (the original game does the same for models without fire bones).
						static std::set<std::string> s_fireSeen;
						const std::string key = name + (handled ? "|bone" : "|center") + (fx ? "" : "|nofx");
						if (s_fireSeen.size() < 512 && s_fireSeen.insert(key).second)
							std::printf("[NetFire] weapon=%s shooter=%s slot=%u barrel=%u placed=%s fx=%s\n", name.c_str(),
								shooter->getTemplate()->getName().str(), info.slot, info.barrel,
								handled ? "bone" : "center", fx ? "yes" : "none");
					}
					if (!handled && fx)
					{
						const Coord3D* where = wt->isContactWeapon() ? &targetPos : draw->getPosition();
						FXList::doFXPos(fx, where, draw->getTransformMatrix(), wt->getWeaponSpeed(), &targetPos,
							wt->getPrimaryDamageRadius(bonus));
					}
				}
				else if (fx && (info.detonation || info.atSelf || wt->isContactWeapon()))
				{
					// The projectile (or melee shooter) is already gone here: its detonation happens at the target.
					FXList::doFXPos(fx, &targetPos, nullptr, wt->getWeaponSpeed(), nullptr, wt->getPrimaryDamageRadius(bonus));
				}
			}
			break;
		case Net::NetEventKind::EVA:
			if (TheEva)
				for (int n=EVA_FIRST; n<EVA_COUNT; ++n)
					if (TheEvaMessageNames[n] && name == TheEvaMessageNames[n])
					{ TheEva->setShouldPlay(static_cast<EvaMessage>(n)); break; }
			break;
		case Net::NetEventKind::RADAR:
			if (TheRadar && origin)
			{
				static const char* const labels[] = {"", "RADAR_EVENT_CONSTRUCTION", "RADAR_EVENT_UPGRADE",
					"RADAR_EVENT_UNDER_ATTACK", "RADAR_EVENT_INFORMATION", "RADAR_EVENT_BEACON_PULSE",
					"RADAR_EVENT_INFILTRATION", "RADAR_EVENT_BATTLE_PLAN", "RADAR_EVENT_STEALTH_DISCOVERED",
					"RADAR_EVENT_STEALTH_NEUTRALIZED", "RADAR_EVENT_FAKE"};
				static_assert(sizeof(labels)/sizeof(labels[0]) == RADAR_EVENT_NUM_EVENTS, "Radar names out of date");
				for (int n=1; n<RADAR_EVENT_NUM_EVENTS; ++n)
					if (name == labels[n]) { TheRadar->createEvent(origin,static_cast<RadarEventType>(n)); break; }
			}
			break;
		case Net::NetEventKind::TEXT:
			if (TheInGameUI)
			{
				if (name.compare(0, 3, "MC|") == 0)
				{
					const size_t bar = name.find('|', 3);
					if (bar != std::string::npos)
						TheInGameUI->militarySubtitle(name.c_str() + bar + 1, std::atoi(name.c_str() + 3));
					break;
				}
				UnicodeString text;
				Bool found = FALSE;
				if (TheGameText && name.find(':') != std::string::npos) text = TheGameText->fetch(name.c_str(),&found);
				if (!found) text.translate(name.c_str());
				if (ev.hasPosition)
					TheInGameUI->addFloatingText(text, &pos, static_cast<Color>(ev.hasSecondaryId ? ev.secondaryId : 0xFFFFFFFFu));
				else
					TheInGameUI->messageNoFormat(text);
			}
			break;
		}
	}
}
#endif

#ifdef RTS_HAS_NETCODE
// TheSuperHackers @feature S5-05 CTO 12/13/2026 Net client input routing.
// In -connect mode the client does not simulate, so network GameMessages it produced locally are
// converted to UserCmds and sent to the server on the command lane instead of being executed.
// Purely local/UI messages are left in TheCommandList (harmless, the client logic is frozen).
// TheSuperHackers @feature CTO2 2026-12-13 Exercise real command-list forwarding without a desktop.
static void netTestProductionInput()
{
	static bool injected=false;
	if (injected || !TheGlobalData->m_headless || TheGlobalData->m_autoQuitFrames!=780 ||
		!TheGlobalData->m_renderDiag || TheNetClient->appliedFrame()<60 ||
		strncmp(TheGlobalData->m_connectAddr.str(),"127.0.0.1:",10)!=0) return;
	injected=true;
	char count[2]={};
	if (GetEnvironmentVariableA("ZH_TEST_PRODUCTION_INPUT",count,2)!=1 || (count[0]!='1' && count[0]!='2')) return;
	const auto* unit=TheThingFactory->findTemplate("ChinaVehicleDozer",FALSE);
	for (auto* obj=TheGameLogic->getFirstObject();obj && unit;obj=obj->getNextObject()) {
		if (obj->getControllingPlayer()!=ThePlayerList->getLocalPlayer() ||
			strcmp(obj->getTemplate()->getName().str(),"ChinaCommandCenter")!=0) continue;
		auto* pu=obj->getProductionUpdateInterface();
		if (!pu) return;
		auto* select=TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP);
		select->appendBooleanArgument(TRUE);
		select->appendObjectIDArgument(obj->getID());
		for (int i=0;i<count[0]-'0';++i) {
			const auto id=Net::emitProductionInput(pu,unit);
			printf("[UnitInputTest] producer=%u production=%u\n",unsigned(obj->getID()),unsigned(id));
		}
		return;
	}
}

// ------------------------------------------------------------------------------------------------
// TheSuperHackers @feature QA 2026-12-16 Dota-style match pause, client side. The server owns the rules;
// the client asks (Shift+P / TOGGLE_PAUSE_ALT), mirrors the server's PauseState by freezing local
// presentation, keeps camera/UI input live and holds back orders while paused.
// ------------------------------------------------------------------------------------------------
static_assert(GameMessage::MSG_CREATE_SELECTED_GROUP == Net::NET_MSG_SELECTION_FIRST, "pause selection range out of sync");
static_assert(GameMessage::MSG_ADD_TEAM9 == Net::NET_MSG_SELECTION_LAST, "pause selection range out of sync");

static void netPauseMessage(const UnicodeString& text)
{
	if (TheInGameUI)
		TheInGameUI->messageNoFormat(text);
}

static UnicodeString netPauseByName(const Net::PauseState& ps)
{
	UnicodeString name;
	name.translate(AsciiString(ps.byName.empty() ? "The server" : ps.byName.c_str()));
	return name;
}

// Called from CommandXlat for MSG_META_TOGGLE_PAUSE(_ALT) in -connect mode.
void netClientTogglePause()
{
	if (TheNetClient == nullptr || TheGameLogic == nullptr || !TheGameLogic->isInGame())
		return;
	if (TheNetClient->isSpectator())
	{
		netPauseMessage(UnicodeString(L"Spectators cannot pause the game."));
		return;
	}
	TheNetClient->requestPauseToggle();
}

// True (and tells the player, at most every 2 s) when an order must be held back because of a pause.
static Bool netPauseBlocksOrder(GameMessage::Type type)
{
	if (TheNetClient == nullptr || !TheNetClient->isServerPaused() || Net::isAllowedWhilePaused(static_cast<uint16_t>(type)))
		return FALSE;
	static uint64_t s_lastWarnMs = 0;
	const uint64_t now = Net::NetClient::nowMs();
	if (now - s_lastWarnMs > 2000u)
	{
		s_lastWarnMs = now;
		netPauseMessage(UnicodeString(L"The game is paused - orders are not accepted."));
	}
	printf("[NetPause] order held back while paused: type=%d\n", static_cast<int>(type));
	return TRUE;
}

static void netClientUpdatePause()
{
	static uint32_t s_lastSeq = 0;
	static Net::PausePhase s_lastPhase = Net::PausePhase::Running;
	static uint32_t s_lastLockMs = 0;

	// Freeze local presentation (drawables, particles, sound) together with the server.
	const Bool paused = TheNetClient->isServerPaused() ? TRUE : FALSE;
	if (TheGameLogic->isGamePaused() != paused)
		TheGameLogic->setGamePaused(paused, FALSE, FALSE);

	if (TheNetClient->pauseStateSeq() == s_lastSeq)
		return;
	s_lastSeq = TheNetClient->pauseStateSeq();

	const Net::PauseState& ps = TheNetClient->pauseState();
	const UnicodeString name = netPauseByName(ps);
	const Bool mine = !TheNetClient->isSpectator() && ps.bySlot == TheNetClient->assignedSlot();
	UnicodeString text;
	switch (ps.notice)
	{
		case Net::PauseNotice::NoPausesLeft:
			netPauseMessage(UnicodeString(L"You have no pauses left."));
			break;
		case Net::PauseNotice::UnpauseLocked:
			text.format(L"Only %s can unpause for another %u seconds.", name.str(),
				static_cast<unsigned>((ps.unpauseLockMs + 999u) / 1000u));
			netPauseMessage(text);
			break;
		case Net::PauseNotice::NotAPlayer:
			netPauseMessage(UnicodeString(L"Spectators cannot pause the game."));
			break;
		case Net::PauseNotice::Defeated:
			netPauseMessage(UnicodeString(L"Defeated players cannot pause the game."));
			break;
		default:
			break;
	}

	if (ps.phase != s_lastPhase)
	{
		if (ps.phase == Net::PausePhase::Paused)
		{
			if (mine && ps.pausesLeft != Net::PAUSE_UNLIMITED)
				text.format(L"You paused the game (%u pauses left). Press Shift+P to unpause.", static_cast<unsigned>(ps.pausesLeft));
			else
				text.format(L"%s paused the game.", name.str());
			netPauseMessage(text);
		}
		else if (ps.phase == Net::PausePhase::Resuming)
		{
			if (ps.bySlot == Net::PAUSE_NO_SLOT)
				text.format(L"The server is unpausing the game.");
			else
				text.format(L"%s unpaused the game.", name.str());
			netPauseMessage(text);
		}
		else
		{
			netPauseMessage(UnicodeString(L"Game resumed."));
		}
	}
	else if (ps.phase == Net::PausePhase::Paused && s_lastLockMs > 0 && ps.unpauseLockMs == 0 && !mine)
	{
		netPauseMessage(UnicodeString(L"The player who paused has left - anyone can unpause now (Shift+P)."));
	}
	s_lastPhase = ps.phase;
	s_lastLockMs = ps.unpauseLockMs;
}

// TheSuperHackers @feature QA 2026-12-17 End of match. The server decides (VictoryConditions); here we show the
// original Victorious / Defeat / LocalDefeat windows that the map scripts would have opened, then leave cleanly.
static constexpr uint64_t NET_RESULT_WINDOW_MS = 10000u; // LocalDefeat window stays this long
static constexpr uint64_t NET_RESULT_QUIT_MS   = 12000u; // then the client exits after a finished match

// TheSuperHackers @feature QA 2026-12-20 Original score screen after a net match. The server sends every player's
// ScoreKeeper totals (and human nicknames) before the final result; the client copies them into its players and leaves
// the match the way the original does, through GameLogic::clearGameData(TRUE), which pushes Menus/ScoreScreen.wnd.
// TheSuperHackers @feature QA 2026-12-21 In-game music. SkirmishScripts.scb picks the <Local Player>'s side
// (USA incl. observers / China / GLA by default) and cycles Game_<SIDE>_01.. when a track completes; end-of-match
// scripts play End_<Side> or End_<Side>_Failure. The net client runs no scripts and the server has no local player,
// so the client does the same locally.
static const char* netClientMusicSide(AsciiString& endPrefix)
{
	Player* p = ThePlayerList ? ThePlayerList->getLocalPlayer() : nullptr;
	AsciiString side = (p && p->getPlayerTemplate()) ? p->getPlayerTemplate()->getSide() : AsciiString::TheEmptyString;
	if (p && p->isPlayerObserver()) side = "America";
	if (side.startsWith("America")) { endPrefix = "End_USA"; return "Game_USA_"; }
	if (side.startsWith("China")) { endPrefix = "End_Chi"; return "Game_CHI_"; }
	endPrefix = "End_GLA";
	return "Game_GLA_";
}

static void netClientPlayMusic(const AsciiString& track)
{
	if (!TheAudio || track.isEmpty() || !TheAudio->findAudioEventInfo(track))
		return;
	TheAudio->removeAudioEvent(AHSV_StopTheMusicFade);
	AudioEventRTS event(track);
	event.setShouldFade(TRUE);
	if (Player* p = ThePlayerList ? ThePlayerList->getLocalPlayer() : nullptr)
		event.setPlayerIndex(p->getPlayerIndex());
	TheAudio->addAudioEvent(&event);
	printf("[NetMusic] %s\n", track.str());
	fflush(stdout);
}

static Bool s_netMusicEnded = FALSE;

static void netClientUpdateMusic()
{
	static uint64_t s_nextCheckMs = 0;
	static Int s_track = 0;
	if (s_netMusicEnded || !TheAudio || TheGlobalData->m_headless)
		return;
	const uint64_t now = Net::NetClient::nowMs();
	if (s_nextCheckMs == 0) { s_nextCheckMs = now + 3000; return; } // the script's short start timer
	if (now < s_nextCheckMs)
		return;
	s_nextCheckMs = now + 1000;
	if (TheAudio->isMusicPlaying())
		return;
	AsciiString endPrefix;
	const char* prefix = netClientMusicSide(endPrefix);
	for (Int tries = 0; tries < 2; ++tries)
	{
		AsciiString track;
		track.format("%s%02d", prefix, s_track + 1);
		if (TheAudio->findAudioEventInfo(track)) { ++s_track; netClientPlayMusic(track); return; }
		s_track = 0; // past the last track: restart the cycle
	}
}

static void netClientEndMusic(Bool won)
{
	s_netMusicEnded = TRUE;
	AsciiString endPrefix;
	netClientMusicSide(endPrefix);
	if (!won) endPrefix.concat("_Failure");
	netClientPlayMusic(endPrefix);
}

// TheSuperHackers @feature QA 2026-12-21 UTF-8 nickname from the server -> the player's display name.
static void netClientSetPlayerName(Int playerIndex, const std::string& name)
{
	Player* p = ThePlayerList ? ThePlayerList->getNthPlayer(playerIndex) : nullptr;
	if (!p || name.empty())
		return;
	wchar_t wide[Net::MAX_MATCH_SCORE_NAME_BYTES + 1] = {};
	const int n = MultiByteToWideChar(CP_UTF8, 0, name.c_str(), static_cast<int>(name.size()), wide, Net::MAX_MATCH_SCORE_NAME_BYTES);
	if (n <= 0)
		return;
	wide[n] = 0;
	p->setPlayerDisplayNameFromNet(UnicodeString(wide));
}

// Nicknames arrive with MatchStart; apply them once the players exist (and again if the server resends them).
// TheSuperHackers @feature QA 2026-12-21 Whole-map observer: every player's money, rank, XP and score totals from the
// server, for the observer player list and the player info window.
static void netClientApplyObserverStats()
{
	static uint32_t s_appliedSeq = 0;
	if (!TheNetClient->isObserverAll() || TheNetClient->observerStatsSeq() == s_appliedSeq || !ThePlayerList)
		return;
	s_appliedSeq = TheNetClient->observerStatsSeq();
	for (const Net::MatchScoreEntry& e : TheNetClient->observerEcon().players)
	{
		Player* p = ThePlayerList->getNthPlayer(e.playerIndex);
		if (!p || p->isPlayerObserver())
			continue;
		if (Money* money = p->getMoney())
		{
			const UnsignedInt cur = money->countMoney();
			const UnsignedInt target = static_cast<UnsignedInt>(e.values[0] > 0 ? e.values[0] : 0);
			if (target > cur) money->deposit(target - cur, FALSE);
			else if (cur > target) money->withdraw(cur - target, FALSE);
		}
		p->setNetObserverStats(e.values[1], e.values[2]);
	}
	for (const Net::MatchScoreEntry& e : TheNetClient->observerScores().players)
	{
		Player* p = ThePlayerList->getNthPlayer(e.playerIndex);
		if (!p || p->isPlayerObserver())
			continue;
		ScoreKeeper::NetTotals t;
		Int* v = reinterpret_cast<Int*>(&t);
		for (size_t f = 0; f < Net::MATCH_SCORE_FIELDS; ++f)
			v[f] = static_cast<Int>(e.values[f]);
		p->getScoreKeeper()->setNetTotals(t);
	}
}

static void netClientApplyPlayerNames()
{
	static uint32_t s_appliedSeq = 0;
	if (TheNetClient->playerNamesSeq() == s_appliedSeq)
		return;
	s_appliedSeq = TheNetClient->playerNamesSeq();
	for (const Net::MatchScoreEntry& e : TheNetClient->playerNames().players)
		netClientSetPlayerName(e.playerIndex, e.name);
	// The observer bar lists players when the game starts, before the names arrive: refill it.
	Player* local = ThePlayerList ? ThePlayerList->getLocalPlayer() : nullptr;
	if (TheControlBar && local && local->isPlayerObserver())
		TheControlBar->populateObserverList();
}

// TheSuperHackers @feature QA 2026-12-22 The server records the match in the original replay format and sends it when the
// match ends, or when this player leaves early. Every match gets its own file in the Replays folder.
static void netClientSaveReplay()
{
	static uint32_t s_savedSeq = 0;
	if (TheNetClient->replaySeq() == s_savedSeq)
		return;
	s_savedSeq = TheNetClient->replaySeq();
	std::vector<uint8_t> bytes = TheNetClient->replay();

	// The header has a free text field after its fixed part (see RecorderClass::startRecording). The launcher puts the
	// patch version and the mod there, to know later what to start the replay with.
	static const size_t NAME_OFFSET = 28;
	wchar_t tag[256];
	const DWORD tagLen = GetEnvironmentVariableW(L"ZH_REPLAY_TAG", tag, ARRAY_SIZE(tag));
	if (tagLen > 0 && tagLen < ARRAY_SIZE(tag))
	{
		size_t end = NAME_OFFSET;
		while (end + 1 < bytes.size() && (bytes[end] != 0 || bytes[end + 1] != 0))
			end += 2;
		if (end + 1 < bytes.size())
		{
			const uint8_t* t = reinterpret_cast<const uint8_t*>(tag);
			bytes.erase(bytes.begin() + NAME_OFFSET, bytes.begin() + end);
			bytes.insert(bytes.begin() + NAME_OFFSET, t, t + tagLen * sizeof(wchar_t));
		}
	}

	// "2026-12-22 19-10 Tournament Desert"
	AsciiString map = TheGlobalData->m_mapName;
	const char* slash = max(strrchr(map.str(), '\\'), strrchr(map.str(), '/'));
	if (slash) map = AsciiString(slash + 1);
	if (map.endsWithNoCase(".map")) map.truncateBy(4);
	SYSTEMTIME st;
	GetLocalTime(&st);
	const AsciiString dir = RecorderClass::getReplayDir();
	CreateDirectoryA(dir.str(), nullptr);
	for (Int copy = 1; copy < 100; ++copy)
	{
		AsciiString name, path;
		name.format("%04d-%02d-%02d %02d-%02d %s", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, map.str());
		if (copy > 1)
		{
			AsciiString suffix;
			suffix.format(" (%d)", copy);
			name.concat(suffix);
		}
		path.format("%s%s%s", dir.str(), name.str(), RecorderClass::getReplayExtention().str());
		HANDLE file = CreateFileA(path.str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE)
		{
			if (GetLastError() == ERROR_FILE_EXISTS)
				continue;
			printf("[NetReplay] cannot write %s (error %u)\n", path.str(), static_cast<unsigned>(GetLastError()));
			break;
		}
		DWORD written = 0;
		const BOOL ok = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) && written == bytes.size();
		CloseHandle(file);
		if (!ok)
		{
			DeleteFileA(path.str());
			printf("[NetReplay] writing %s failed\n", path.str());
			break;
		}
		TheRecorder->setNetReplayFileName(name);
		printf("[NetReplay] saved %s (%u bytes)\n", path.str(), static_cast<unsigned>(bytes.size()));
		break;
	}
	fflush(stdout);
}

// Leaving a running match: ask for the replay so far and close as soon as it is here. Never hold the player for long.
static uint64_t s_netLeaveAskedMs = 0;

static void netClientBeginLeave()
{
	if (s_netLeaveAskedMs != 0)
		return;
	s_netLeaveAskedMs = Net::NetClient::nowMs();
	if (TheNetClient->replaySeq() == 0 && !TheNetClient->isReplayArriving())
		TheNetClient->requestReplay();
}

static void netClientUpdateLeave()
{
	if (s_netLeaveAskedMs == 0 || TheGameEngine->getQuitting())
		return;
	const uint64_t waited = Net::NetClient::nowMs() - s_netLeaveAskedMs;
	if (TheNetClient->replaySeq() != 0 || waited >= (TheNetClient->isReplayArriving() ? 10000u : 2000u))
		TheGameEngine->setQuitting(TRUE);
}

static Bool s_netScoreScreenPending = FALSE;
static Bool s_netScoreScreenShown = FALSE;

static void netClientShowScoreScreen()
{
	s_netScoreScreenPending = FALSE;
	s_netScoreScreenShown = TRUE;
	const Net::MatchScores& ms = TheNetClient->matchScores();
	for (const Net::MatchScoreEntry& e : ms.players)
	{
		Player* p = ThePlayerList ? ThePlayerList->getNthPlayer(e.playerIndex) : nullptr;
		if (!p)
			continue;
		ScoreKeeper::NetTotals t;
		static_assert(sizeof(ScoreKeeper::NetTotals) == Net::MATCH_SCORE_FIELDS * sizeof(Int), "NetTotals must be MATCH_SCORE_FIELDS Ints");
		Int* v = reinterpret_cast<Int*>(&t);
		for (size_t f = 0; f < Net::MATCH_SCORE_FIELDS; ++f)
			v[f] = static_cast<Int>(e.values[f]);
		p->getScoreKeeper()->setNetTotals(t);
		netClientSetPlayerName(e.playerIndex, e.name);
	}
	printf("[NetMatch] score screen with %u players\n", static_cast<unsigned>(ms.players.size()));
	fflush(stdout);
	// The match is over: stop the network side, the score screen is a plain shell screen from here on.
	TheNetClient->disconnect();
	TheInGameUI->setInputEnabled(true);
	TheGameLogic->clearGameData(TRUE);
}

static void netClientUpdateMatchResult()
{
	static uint32_t s_lastSeq = 0;
	static GameWindow* s_window = nullptr;
	static uint64_t s_closeAtMs = 0;
	static uint64_t s_quitAtMs = 0;
	const uint64_t now = Net::NetClient::nowMs();

	if (TheNetClient->matchResultSeq() != s_lastSeq)
	{
		s_lastSeq = TheNetClient->matchResultSeq();
		const Net::MatchResult& mr = TheNetClient->matchResult();
		UnicodeString winners;
		winners.translate(AsciiString(mr.winners.c_str()));

		const char* wnd = nullptr;
		UnicodeString text;
		switch (mr.outcome)
		{
			case Net::MatchOutcome::Eliminated:
				wnd = "Menus/LocalDefeat.wnd";
				netClientEndMusic(FALSE);
				text = UnicodeString(L"You have been defeated. You can keep watching the match.");
				s_closeAtMs = now + NET_RESULT_WINDOW_MS;
				break;
			case Net::MatchOutcome::Victory:
				wnd = "Menus/Victorious.wnd";
				if (!s_netMusicEnded) netClientEndMusic(TRUE);
				text.format(L"Victory! Winners: %s", winners.str());
				s_quitAtMs = now + NET_RESULT_QUIT_MS;
				break;
			case Net::MatchOutcome::Defeat:
				wnd = "Menus/Defeat.wnd";
				if (!s_netMusicEnded) netClientEndMusic(FALSE);
				text.format(L"Defeat. Winners: %s", winners.str());
				s_quitAtMs = now + NET_RESULT_QUIT_MS;
				break;
			case Net::MatchOutcome::Ended:
				wnd = "Menus/ObserverQuit.wnd";
				text.format(L"The match is over. Winners: %s", winners.str());
				s_quitAtMs = now + NET_RESULT_QUIT_MS;
				break;
			default:
				break;
		}
		printf("[NetMatch] result outcome=%u frame=%u winners=\"%s\" window=%s\n", static_cast<unsigned>(mr.outcome),
			static_cast<unsigned>(mr.serverFrame), mr.winners.c_str(), wnd ? wnd : "-");
		fflush(stdout);
		if (!text.isEmpty())
			netPauseMessage(text);

		if (wnd)
		{
			if (s_window)
			{
				TheWindowManager->winDestroy(s_window);
				s_window = nullptr;
			}
			if (TheScriptActions)
				TheScriptActions->closeWindows(FALSE); // any script message window
			TheGameLogic->closeWindows();              // menus, diplomacy, quit menu
			if (TheNetClient->isMatchOver())
			{
				// As ScriptActions::doDisableInput: the match is decided, no more orders.
				TheInGameUI->setInputEnabled(false);
				TheInGameUI->deselectAllDrawables();
				TheInGameUI->clearAttackMoveToMode();
				TheInGameUI->setWaypointMode(FALSE);
			}
			s_window = TheWindowManager->winCreateFromScript(AsciiString(wnd));
		}
	}

	if (s_closeAtMs != 0 && now >= s_closeAtMs)
	{
		s_closeAtMs = 0;
		if (s_window && !TheNetClient->isMatchOver())
		{
			TheWindowManager->winDestroy(s_window);
			s_window = nullptr;
		}
	}
	// A long replay may still be on its way: the score screen drops the connection, so give it a few more seconds.
	if (s_quitAtMs != 0 && now >= s_quitAtMs && (!TheNetClient->isReplayArriving() || now >= s_quitAtMs + 7000u))
	{
		s_quitAtMs = 0;
		if (TheNetClient->matchScoresSeq() != 0 && !TheGlobalData->m_headless)
		{
			s_netScoreScreenPending = TRUE;
			return;
		}
		printf("[NetMatch] match over, leaving the game\n");
		fflush(stdout);
		TheGameEngine->setQuitting(TRUE);
	}
}

static void netClientForwardLocalCommands()
{
	if (TheCommandList == nullptr || TheNetClient == nullptr)
		return;

	GameMessage *msg = TheCommandList->getFirstMessage();
	while (msg != nullptr)
	{
		GameMessage *next = msg->next();
		const GameMessage::Type type = msg->getType();

		// TheSuperHackers @bugfix QA 2026-12-17 "Exit Game" ends in MSG_CLEAR_GAME_DATA, which the net client
		// drops below (the server owns the game). Leaving a net match means closing this client: the server
		// pauses for the dropped player and the launcher offers Reconnect.
		if (type == GameMessage::MSG_CLEAR_GAME_DATA && !TheGameEngine->getQuitting() && s_netLeaveAskedMs == 0)
		{
			printf("[NetClient] Exit Game chosen, leaving the match\n");
			fflush(stdout);
			netClientBeginLeave();
		}

		if (type > GameMessage::MSG_BEGIN_NETWORK_MESSAGES && type < GameMessage::MSG_END_NETWORK_MESSAGES)
		{
			// Debug-only message types are never accepted by the server.
			// Client-local bookkeeping messages the server never accepts (lockstep/replay leftovers).
			// Forwarding them would spam the command lane and trip the server rate limit.
			const Bool localOnly =
				(type == GameMessage::MSG_NEW_GAME) ||
				(type == GameMessage::MSG_CLEAR_GAME_DATA) ||
				(type == GameMessage::MSG_LOGIC_CRC) ||
				(type == GameMessage::MSG_SET_REPLAY_CAMERA) ||
				(type == GameMessage::MSG_CLEAR_INGAME_POPUP_MESSAGE);

			if (!localOnly && type < GameMessage::MSG_BEGIN_DEBUG_NETWORK_MESSAGES && !netPauseBlocksOrder(type))
			{
				Net::UserCmd cmd;
				cmd.msgType = static_cast<uint16_t>(type);
				cmd.clientFrameHint = TheNetClient->appliedFrame();
				Bool ok = TRUE;

				const UnsignedByte argCount = msg->getArgumentCount();
				for (Int i = 0; i < (Int)argCount && ok; ++i)
				{
					const GameMessageArgumentType *a = msg->getArgument(i);
					switch (msg->getArgumentDataType(i))
					{
						case ARGUMENTDATATYPE_INTEGER:     cmd.args.push_back(Net::UserCmdArg::makeInt((int32_t)a->integer)); break;
						case ARGUMENTDATATYPE_REAL:        cmd.args.push_back(Net::UserCmdArg::makeReal((float)a->real)); break;
						case ARGUMENTDATATYPE_BOOLEAN:     cmd.args.push_back(Net::UserCmdArg::makeBool(a->boolean != FALSE)); break;
						case ARGUMENTDATATYPE_OBJECTID:    cmd.args.push_back(Net::UserCmdArg::makeObjectID((uint32_t)a->objectID)); break;
						case ARGUMENTDATATYPE_DRAWABLEID:  cmd.args.push_back(Net::UserCmdArg::makeDrawableID((uint32_t)a->drawableID)); break;
						case ARGUMENTDATATYPE_TEAMID:      cmd.args.push_back(Net::UserCmdArg::makeTeamID((uint32_t)a->teamID)); break;
						case ARGUMENTDATATYPE_LOCATION:    cmd.args.push_back(Net::UserCmdArg::makeLocation((float)a->location.x, (float)a->location.y, (float)a->location.z)); break;
						case ARGUMENTDATATYPE_PIXEL:       cmd.args.push_back(Net::UserCmdArg::makePixel((int32_t)a->pixel.x, (int32_t)a->pixel.y)); break;
						case ARGUMENTDATATYPE_PIXELREGION: cmd.args.push_back(Net::UserCmdArg::makePixelRegion((int32_t)a->pixelRegion.lo.x, (int32_t)a->pixelRegion.lo.y, (int32_t)a->pixelRegion.hi.x, (int32_t)a->pixelRegion.hi.y)); break;
						case ARGUMENTDATATYPE_TIMESTAMP:   cmd.args.push_back(Net::UserCmdArg::makeTimestamp((uint32_t)a->timestamp)); break;
						case ARGUMENTDATATYPE_WIDECHAR:    cmd.args.push_back(Net::UserCmdArg::makeWideChar((uint16_t)a->wChar)); break;
						default:                           ok = FALSE; break;
					}
				}

				if (ok)
				{
#ifdef RTS_TEST_API
					std::string argsSummary;
					if (Net::TestApi::instance().isActive())
					{
						char abuf[96];
						for (size_t ai = 0; ai < cmd.args.size(); ++ai)
						{
							if (ai > 0) argsSummary += ',';
							const Net::UserCmdArg& ua = cmd.args[ai];
							switch (ua.type)
							{
								case Net::UserCmdArgType::Integer:   snprintf(abuf, sizeof(abuf), "i:%d", ua.data.integer); break;
								case Net::UserCmdArgType::Real:      snprintf(abuf, sizeof(abuf), "r:%.2f", ua.data.real); break;
								case Net::UserCmdArgType::Boolean:   snprintf(abuf, sizeof(abuf), "b:%d", ua.data.boolean ? 1 : 0); break;
								case Net::UserCmdArgType::ObjectID:  snprintf(abuf, sizeof(abuf), "o:%u", (unsigned)ua.data.objectID); break;
								case Net::UserCmdArgType::Location:  snprintf(abuf, sizeof(abuf), "loc:(%.1f,%.1f,%.1f)", ua.data.location.x, ua.data.location.y, ua.data.location.z); break;
								case Net::UserCmdArgType::Pixel:     snprintf(abuf, sizeof(abuf), "px:(%d,%d)", ua.data.pixel.x, ua.data.pixel.y); break;
								default:                             snprintf(abuf, sizeof(abuf), "t:%d", (int)ua.type); break;
							}
							argsSummary += abuf;
						}
						Net::TestApi::instance().recordLocalMessage(TheGameLogic ? (uint32_t)TheGameLogic->getFrame() : 0u, cmd.msgType, argsSummary);
					}
#endif
					TheNetClient->sendUserCmd(cmd, false);
#ifdef RTS_TEST_API
					if (Net::TestApi::instance().isActive())
					{
						Net::TestApi::instance().recordSentCmd(TheGameLogic ? (uint32_t)TheGameLogic->getFrame() : 0u, cmd.clientSeq, cmd.msgType, argsSummary);
					}
#endif
					if (TheGlobalData->m_renderDiag && type==GameMessage::MSG_QUEUE_UNIT_CREATE && argCount==2)
						printf("[UnitOrder] seq=%u template=%d production=%d\n",unsigned(cmd.clientSeq),cmd.args[0].data.integer,cmd.args[1].data.integer);
					if (TheGlobalData->m_renderDiag)
					{
						printf("[NetClient] fwd seq=%u type=%u args=%u frame=%u\n",
							(unsigned)cmd.clientSeq, (unsigned)cmd.msgType,
							(unsigned)cmd.args.size(), (unsigned)TheGameLogic->getFrame());
						fflush(stdout);
					}
				}
			}

			deleteInstance(msg);
		}

		msg = next;
	}
}
#endif

void GameEngine::update()
{
	USE_PERF_TIMER(GameEngine_update)
	{
		{
			// VERIFY CRC needs to be in this code block.  Please to not pull TheGameLogic->update() inside this block.
			VERIFY_CRC

			TheRadar->UPDATE();

			/// @todo Move audio init, update, etc, into GameClient update

			TheAudio->UPDATE();
			TheGameClient->UPDATE();
			TheMessageStream->propagateMessages();

			if (TheNetwork != nullptr)
			{
				TheNetwork->UPDATE();
			}
#ifdef RTS_HAS_NETCODE
			// TheSuperHackers @feature S5-01 Pump NetClient once per frame in -connect mode & launch match on MatchStart.
			if (TheNetClient != nullptr && s_netScoreScreenPending)
				netClientShowScoreScreen();
			if (TheNetClient != nullptr && !s_netScoreScreenShown)
			{
				static Bool s_netClientMatchLaunched = FALSE;
				TheNetClient->poll();
				if (TheNetClient->isMatchStarted() && !s_netClientMatchLaunched)
				{
					s_netClientMatchLaunched = TRUE;
					const Net::MatchStart& ms = TheNetClient->matchStart();
					AsciiString resolvedMap(ms.mapName.c_str());
					UnsignedInt mapCRC = static_cast<UnsignedInt>(ms.mapCRC);
					UnsignedInt mapSize = static_cast<UnsignedInt>(ms.mapSize);
					if (TheMapCache)
					{
						const MapMetaData* md = TheMapCache->findMap(resolvedMap);
						if (!md)
						{
							// TheSuperHackers @bugfix QA 2026-12-20 User maps (e.g. Contra [RANK] maps in Documents\...\Maps)
							// arrive as the host's absolute path, which does not exist on a friend's PC. Find the same
							// map here by its file name, preferring the one whose CRC matches the host's.
							const char* hostPath = ms.mapName.c_str();
							const char* hostFile = hostPath;
							for (const char* p = hostPath; *p; ++p)
								if (*p == '\\' || *p == '/') hostFile = p + 1;
							const MapMetaData* byName = nullptr;
							for (MapCache::const_iterator it = TheMapCache->begin(); it != TheMapCache->end(); ++it)
							{
								const char* full = it->second.m_fileName.str();
								const char* file = full;
								for (const char* p = full; *p; ++p)
									if (*p == '\\' || *p == '/') file = p + 1;
								if (_stricmp(file, hostFile) != 0)
									continue;
								if (mapCRC != 0u && it->second.m_CRC == mapCRC) { md = &it->second; break; }
								if (!byName) byName = &it->second;
							}
							if (!md) md = byName;
							if (md)
								std::printf("[NetClient] Map \"%s\" found locally as \"%s\"\n", hostPath, md->m_fileName.str());
						}
						if (md)
						{
							resolvedMap = md->m_fileName;
							if (mapCRC == 0u) mapCRC = md->m_CRC;
							if (mapSize == 0u) mapSize = md->m_filesize;
						}
					}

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
						if (i < static_cast<Int>(ms.slots.size()))
						{
							slot.setState(static_cast<SlotState>(ms.slots[i].slotState));
							slot.setPlayerTemplate(static_cast<Int>(ms.slots[i].playerTemplate));
							slot.setColor(-1);
							slot.setStartPos(-1);
							slot.setTeamNumber(static_cast<Int>(ms.slots[i].teamNumber));
						}
						else
						{
							slot.setState(SLOT_CLOSED);
						}
						TheSkirmishGameInfo->setSlot(i, slot);
					}

					TheSkirmishGameInfo->setSeed(static_cast<Int>(ms.seed));
					TheSkirmishGameInfo->setStartingCash(TheMultiplayerSettings->getDefaultStartingMoney());
					TheSkirmishGameInfo->setSuperweaponRestriction(0);
					TheSkirmishGameInfo->setMap(resolvedMap);
					TheSkirmishGameInfo->setMapCRC(mapCRC);
					TheSkirmishGameInfo->setMapSize(mapSize);
					TheSkirmishGameInfo->startGame(0);

					TheWritableGlobalData->m_mapName = resolvedMap;
					TheWritableGlobalData->m_pendingFile = resolvedMap;

					// TheSuperHackers @fix CTO 12/12/2026 Intro.cpp sets m_breakTheMovie when the intro is skipped and only
					// the main menu / load screen clear it. The net client never shows either, so the flag stayed TRUE
					// and W3DDisplay::draw skipped the whole render block (black screen).
					TheWritableGlobalData->m_breakTheMovie = FALSE;

					TheCommandList->reset();
					InitRandom(static_cast<Int>(ms.seed));

					GameMessage* msg = newInstance(GameMessage)(GameMessage::MSG_NEW_GAME);
					msg->appendIntegerArgument(GAME_SKIRMISH);
					msg->appendIntegerArgument(DIFFICULTY_NORMAL);
					msg->appendIntegerArgument(0);
					msg->appendIntegerArgument(LOGICFRAMES_PER_SECOND);
					TheCommandList->appendMessage(msg);

					printf("[NetClient] Launching match on client: map=\"%s\" seed=%u slots=%u assignedSlot=%u\n",
						resolvedMap.str(), static_cast<unsigned>(ms.seed),
						static_cast<unsigned>(ms.slots.size()),
						static_cast<unsigned>(TheNetClient->assignedSlot()));
					fflush(stdout);
				}
				if (TheGameLogic && TheGameLogic->isInGame() && TheNetClient->isMapLoaded())
				{
					Net::traceState().frame=TheNetClient->appliedFrame();
					Net::traceStep("snapshot");
					Net::ClientSnapshotApplier::instance().applyIfNeeded(*TheNetClient);
					netClientApplyPlayerNames();
					netClientApplyObserverStats();
					netClientUpdateMusic();
					Net::traceStep("input");
					netClientUpdatePause();
					netClientSaveReplay();
					netClientUpdateMatchResult();
					netTestProductionInput();
					netClientForwardLocalCommands();
					netClientUpdateLeave();
					if (TheNetClient->hasValidBaseline())
						playNetworkEvents(*TheNetClient, Net::ClientSnapshotApplier::instance().renderFrame());
					Net::traceStep("logic");
				}
				if (TheNetClient->hasDataHashMismatch() || TheNetClient->isDisconnected())
				{
					m_quitting = TRUE;
				}
				else if (TheGlobalData->m_autoQuitFrames > 0 &&
					TheNetClient->appliedFrame() >= static_cast<uint32_t>(TheGlobalData->m_autoQuitFrames))
				{
					printf("[NetClient] Reached -autoQuitFrames %d (serverFrame=%u), quitting\n",
						TheGlobalData->m_autoQuitFrames, static_cast<unsigned>(TheNetClient->appliedFrame()));
					fflush(stdout);
					m_quitting = TRUE;
				}
			}
#endif
		}

		// TheSuperHackers @info Ignores frozen time because the script engine needs updating in the logic update regardless.
		if (canUpdateGameLogic(FramePacer::IgnoreFrozenTime))
		{
			TheGameLogic->UPDATE();

			if (!TheFramePacer->isTimeFrozen())
			{
				TheGameClient->step();
			}
		}
#ifdef RTS_HAS_NETCODE
		// Only bypass the pacing gate during startup. GameClient::update draws every render frame.
		else if (TheNetClient != nullptr && !TheNetClient->isMapLoaded())
		{
			TheGameLogic->UPDATE();
			TheGameClient->step();
		}
#endif
	}
}




// Horrible reference, but we really, really need to know if we are windowed.
extern bool DX8Wrapper_IsWindowed;
extern HWND ApplicationHWnd;

/** -----------------------------------------------------------------------------------------------
 * The "main loop" of the game engine. It will not return until the game exits.
 */
void GameEngine::execute()
{
#if defined(RTS_DEBUG)
	DWORD startTime = timeGetTime() / 1000;
#endif

	// pretty basic for now
	while( !m_quitting )
	{

		//if (TheGlobalData->m_vTune)
		{
#ifdef PERF_TIMERS
			PerfGather::resetAll();
#endif
		}

		{

#if defined(RTS_DEBUG)
			{
				// enter only if in benchmark mode
				if (TheGlobalData->m_benchmarkTimer > 0)
				{
					DWORD currentTime = timeGetTime() / 1000;
					if (TheGlobalData->m_benchmarkTimer < currentTime - startTime)
					{
						if (TheGameLogic->isInGame())
						{
							if (TheRecorder->getMode() == RECORDERMODETYPE_RECORD)
							{
								TheRecorder->stopRecording();
							}
							TheGameLogic->clearGameData();
						}
						TheGameEngine->setQuitting(TRUE);
					}
				}
			}
#endif

			{
				try
				{
					// compute a frame
#ifdef RTS_HAS_NETCODE
					Net::traceStep("client-update");
#endif
					update();
				}
				catch (INIException e)
				{
					// Release CRASH doesn't return, so don't worry about executing additional code.
					if (e.mFailureMessage)
						RELEASE_CRASH((e.mFailureMessage));
					else
						RELEASE_CRASH(("Uncaught Exception in GameEngine::update"));
				}
				catch (...)
				{
					// try to save info off
					try
					{
						if (TheRecorder && TheRecorder->getMode() == RECORDERMODETYPE_RECORD && TheRecorder->isMultiplayer())
							TheRecorder->cleanUpReplayFile();
					}
					catch (...)
					{
					}
					RELEASE_CRASH(("Uncaught Exception in GameEngine::update"));
				}
			}

			TheFramePacer->update();
		}

#ifdef PERF_TIMERS
		if (!m_quitting && TheGameLogic->isInGame() && !TheGameLogic->isInShellGame() && !TheGameLogic->isGamePaused())
		{
			PerfGather::dumpAll(TheGameLogic->getFrame());
			PerfGather::displayGraph(TheGameLogic->getFrame());
			PerfGather::resetAll();
		}
#endif

	}
}

/** -----------------------------------------------------------------------------------------------
	* Factory for the message stream
	*/
MessageStream *GameEngine::createMessageStream()
{
	// if you change this update the tools that use the engine systems
	// like GUIEdit, it creates a message stream to run in "test" mode
	return MSGNEW("GameEngineSubsystem") MessageStream;
}

//-------------------------------------------------------------------------------------------------
FileSystem *GameEngine::createFileSystem()
{
	return MSGNEW("GameEngineSubsystem") FileSystem;
}

//-------------------------------------------------------------------------------------------------
Bool GameEngine::isMultiplayerSession()
{
	return TheRecorder->isMultiplayer();
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
#define CONVERT_EXEC1	"..\\Build\\nvdxt -list buildDDS.txt -dxt5 -full -outdir Art\\Textures > buildDDS.out"

void updateTGAtoDDS()
{
	// Here's the scoop. We're going to traverse through all of the files in the Art\Textures folder
	// and determine if there are any .tga files that are newer than associated .dds files. If there
	// are, then we will re-run the compression tool on them.

	File *fp = TheLocalFileSystem->openFile("buildDDS.txt", File::WRITE | File::CREATE | File::TRUNCATE | File::TEXT);
	if (!fp) {
		return;
	}

	FilenameList files;
	TheLocalFileSystem->getFileListInDirectory("Art\\Textures\\", "", "*.tga", files, TRUE);
	FilenameList::iterator it;
	for (it = files.begin(); it != files.end(); ++it) {
		AsciiString filenameTGA = *it;
		AsciiString filenameDDS = *it;
		FileInfo infoTGA;
		TheLocalFileSystem->getFileInfo(filenameTGA, &infoTGA);

		// skip the water textures, since they need to be NOT compressed
		filenameTGA.toLower();
		if (strstr(filenameTGA.str(), "caust"))
		{
			continue;
		}
		// and the recolored stuff.
		if (strstr(filenameTGA.str(), "zhca"))
		{
			continue;
		}

		// replace tga with dds
		filenameDDS.truncateBy(3); // tga
		filenameDDS.concat("dds");

		Bool needsToBeUpdated = FALSE;
		FileInfo infoDDS;
		if (TheFileSystem->doesFileExist(filenameDDS.str())) {
			TheFileSystem->getFileInfo(filenameDDS, &infoDDS);
			if (infoTGA.timestampHigh > infoDDS.timestampHigh ||
					(infoTGA.timestampHigh == infoDDS.timestampHigh &&
					 infoTGA.timestampLow > infoDDS.timestampLow)) {
				needsToBeUpdated = TRUE;
			}
		} else {
			needsToBeUpdated = TRUE;
		}

		if (!needsToBeUpdated) {
			continue;
		}

		filenameTGA.concat("\n");
		fp->write(filenameTGA.str(), filenameTGA.getLength());
	}

	fp->close();

	system(CONVERT_EXEC1);
}
