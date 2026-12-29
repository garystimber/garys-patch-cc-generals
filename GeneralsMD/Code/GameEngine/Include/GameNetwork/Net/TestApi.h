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

// Opt-in local-only QA Test API (docs/QA_TEST_API_PLAN.md).
// Compiled ONLY when both RTS_HAS_NETCODE and RTS_TEST_API are defined;
// friend/production builds must omit RTS_TEST_API and refuse -testApi.

#if defined(RTS_HAS_NETCODE) && defined(RTS_TEST_API)

#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

class CommandButton;
class Object;

namespace Net
{

class NetServerManager;

struct TestApiSlotInfo
{
	int         slotIndex = 0;
	int         playerIndex = -1;
	bool        isHuman = false;
	bool        spectator = false;
	bool        connected = false;
	std::string playerName;
	uint64_t    snapshotsSent = 0;
	uint64_t    fullSnapshotsSent = 0;
	uint64_t    deltaSnapshotsSent = 0;
	uint32_t    newestAckedFrame = 0;
	uint64_t    totalEventsSent = 0;
	int         pausesUsed = 0;
};

struct TestApiServerSummary
{
	bool                         matchStarted = false;
	int                          pausePhase = 0; // Net::PausePhase
	int                          pauseBySlot = -1;
	int                          humanSlotCount = 0;
	int                          connectedHumanCount = 0;
	uint64_t                     receivedCmds = 0;
	uint64_t                     acceptedCmds = 0;
	uint64_t                     rejectedCmds = 0;
	std::vector<TestApiSlotInfo> slots;
};

// Bridge functions implemented in NetServerManager.cpp so TestApi.cpp never includes steam headers.
bool testApiGetServerSummary(const NetServerManager* mgr, TestApiServerSummary& out);
bool testApiDropServerSlot(NetServerManager* mgr, int slotIndex, const char* reason);

class TestApi
{
public:
	static TestApi& instance();

	bool start(int port, const char* token, bool serverMode, NetServerManager* serverMgr = nullptr);
	void stop();
	bool isActive() const { return m_active; }

	// Called once per frame on the main thread (client: before Keyboard/Mouse update; server: wait loop & tick loop).
	void pump(uint32_t serverOverruns = 0);

	void recordLocalMessage(uint32_t frame, uint16_t msgType, const std::string& argsSummary);
	void recordSentCmd(uint32_t frame, uint32_t seq, uint16_t msgType, const std::string& argsSummary);
	void recordEva(uint32_t frame, const char* name);
	void recordText(uint32_t frame, const char* text);
	void recordServerCmd(uint32_t frame, int player, uint16_t msgType, uint32_t seq, bool accepted, const char* code, const char* reason);
	static int buttonState(const ::CommandButton* b, ::Object* o); // ControlBar lets only this class ask
	static inline bool s_playing = false; // logic.play: the commands of a replay window are not thrown away

private:
	struct Impl;
	TestApi();
	~TestApi();

	TestApi(const TestApi&) = delete;
	TestApi& operator=(const TestApi&) = delete;

	bool                  m_active = false;
	std::unique_ptr<Impl> m_impl;
};

} // namespace Net

#endif // RTS_HAS_NETCODE && RTS_TEST_API
