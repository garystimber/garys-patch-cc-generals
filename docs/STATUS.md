# STATUS â where the project is right now

> **Rule:** every AI or human working on this repo reads this file first and updates it at the end of every step
> (a step = anything committed). Commit this file together with the code it describes. See `AGENTS.md`.

Last updated: 2027-01-01 by Claude (a player's whole match looked over for bugs: airfield buttons, refusals, placement preview, add-ons on tanks; before that: turrets of China tanks, buttons, reload, passengers and disabled states of every unit on the client as in the original, Protocol v18, unit inventory tool, see "Fourth pass"; whole matches watched and played, see "Fifth pass"; before that: animations, laser beams, sounds and particles compared with the original for every unit and building, then wreckage, parachutes, ropes, tints and model parts, Protocol v17, see "Client against original"; before that: sonic waves hit lower ground, firing animations no longer dropped, audit of all Contra X units, see "Unit audit"; before that: replay saving, see "Replays"; before that: 64-bit server works, CPU work, see "64-bit, portability and CPU work"; before that: personal data removed for public release; weapon fire visuals for all units, Protocol v16; end of match: victory/defeat/elimination, Protocol v15; Contra X desktop QA: PASS + HIGH no end-of-match handling, MEDIUM Contra tick spikes; v14 friend ZIP + Debian bundle at 00e057b, 2-PC RDP pause PASS; pause rejoin fix, auto-resume + C1/anims/promotions verified, v14 friend ZIP; C1 client crash fixed + Dota-style match pause, Protocol v14; see "C1 fix + Dota-style match pause"). Previous: 2026-12-16 by Antigravity (real desktop GPU QA Run 3: **16/16 PASS, 0 SKIP, 0 FAIL** on `a545b94` exe / `39c7339` script; see below). Previous: 2026-12-16 by Claude (QA, `2bb50f0`). Branch: `netcode/main`.

**Roles from 2026-12-14:** CTO (Claude) = specs, review, acceptance. CTO2 (ChatGPT) = completed WO-4 mod hash & tunnel guard (`4d7308f`). Antigravity = takeover for Protocol v13 (Rally Points, all Contra X / Vanilla General's abilities & vision replication, Debian `amd64` Docker Compose headless server + GUI VDS control). Work queue: `docs/CTO2_WORK_ORDERS.md`.

## Goal
The owner + friends (co-op, allied humans) vs Generals skirmish AI on a dedicated, server-authoritative Zero Hour server
(Valve GameNetworkingSockets, Windows PC or always-on Debian `amd64` Docker Compose VDS). Friends-only: fidelity to the original game beats anti-cheat.

## Stage status
| Stage | What | State | Proof |
|---|---|---|---|
| 0 | Build + audit | DONE | `docs/CTO_AUDIT.md`, `build_win32.bat` |
| 1 | Headless dedicated server, 30 Hz | DONE | `scripts/dedicated-soak.ps1` PASS (CRC `0xEC5F888A` match) |
| 2 | GNS transport, handshake, CommandValidator | DONE | `scripts/net-e2e.ps1` PASS |
| 3 | Snapshots + delta + hash resync | DONE | `scripts/snapshot-test.ps1` PASS (0 mismatches, 5% loss) |
| 4 | Server fog of war, team vision, ghosts | DONE | scope/table dump diff, 0 enemy leaks; v13 `GROUP_VISION` fog-safe per viewer |
| 3B | Event stream (FX/audio/EVA/radar/text) | DONE | server_sent == client_recv |
| 5A | Real client shows the world (`-connect`) | DONE | The owner saw map + base (after black-screen fixes) |
| 5B | Interpolation, anim, event playback | DONE in code, **anim unconfirmed in-window** | 30/120 FPS clock, pause/resume and moving-to-idle protocol tests PASS; native animation visuals pending |
| 5C | Input routing client -> server | DONE | headless: 0 rejects idle; the owner moved units; `node scripts/net-production-input.cjs` PASS from control-bar emission through spawn |
| 5D | UI state: queues, power, upgrades, sciences, promotions, timers, rally visuals, dynamic vision/spy powers, supply, transports, control groups | DONE in code (v13), **needs the owner desktop QA** | v13 `net_protocol_tests`, `net-promotions.cjs`, `net-contra-fixes.cjs` (Spy Drone `vision=233`), `net-proxy-lifecycle.cjs` (`ZH_TEST_GRID_FIXTURE=1`, incl. `v13 vision, abilities & rally`), `net-grids.cjs`, `net-basics.cjs`, `net-supply.cjs` PASS |
| AI route QA | Opt-in dedicated tracing; no change to default tactics | `node scripts/net-ai-route.cjs`: 3 seeds PASS, vanilla only. Contra X lobby routing pending. |
| 5E | One-click launcher | WO-1: one clean GUI launch documented, two consecutive confirmations outstanding | 10/10 `local-match.test.cjs` PASS (v13); `ZeroHourCoopLauncher.exe --self-test` PASS |
| 5F | Co-op with friends + Debian `amd64` Docker Compose VDS + Contra X + 1-Page Lobby | Engine v13 + Authoritative Server Lobby (VDS & Local) + 1-Page Local/Online Launcher PASS locally; real 2-PC / VDS deploy pending | Single-page WPF Lobby Launcher (`ZeroHourCoopLauncher.exe`, 215.5 KB, .NET 4.8) with top **`LOCAL` / `ONLINE`** toggle. **Authoritative Server Lobby** (`docker/dedicated-server/manager.js` on Debian VDS + built-in zero-UAC `LocalLobbyServer.cs` + UDP `18089` LAN discovery in Local mode): regular players pick open slots, choose faction/team, ready up, and auto-launch on start (no Admin token needed); Admins control Mod, Map, Seed, Slots, AI, Kick, Start/Stop in Online VDS (via `ADMIN_TOKEN`) and automatically when hosting in Local mode. Verified: `manager.test.cjs` 3/3 PASS, `ZeroHourCoopLauncher.exe --self-test` (`LocalLobby=OK`) PASS, visual PNG previews inspected, minimal 91.5 MB Debian bundle vs Steam client (`dataHash=0x13C378F6`, 0 mismatches). |
| 6-01 | Reconnect into running match | DONE | `scripts/net-reconnect.ps1` PASS (v13, 0 mismatches) |
| 6-02 | Spectators | Read-only fixed player view implemented, desktop QA pending | `node scripts/net-spectate.cjs` PASS (v13) including `-connect -headless`, AI view and reconnect |
| 6-03 | 4v4 stress + combat event-leak test | Eight-client queues and six-minute v10 positional checks PASS; paced comparison: 23.5% less cumulative tick excess, spikes remain (#5) | `node scripts/net-4v4.cjs`: 900 ticks, 120/120 commands, 40 refunds, 3041 snapshots, 200 hash checks, 0 mismatches |

## 1-Page Local/Online Authoritative Lobby Launcher (Antigravity, 2026-12-14)
Redesigned `ZeroHourCoopLauncher.exe` (215.5 KB, 0 compiler warnings) and `docker/dedicated-server/manager.js` so the headless server rules the lobby uniformly across both **Online (Debian VDS white IP)** and **Local (LAN / ZeroTier / Solo)** modes:
- **Authoritative Lobby API (`docker/dedicated-server/manager.js` & `tools/CoopLauncher/LocalLobbyServer.cs`):**
  - Server owns canonical `lobby` state (`revision`, `map`, `mod`, `seed`, `slots[]`, `matchId`, 45s stale-client auto-release while `idle`, preserved across match start/stop).
  - **Public player endpoints (no Admin token):** `GET /status?clientId=...`, `GET /lobby`, `POST /lobby/claim`, `POST /lobby/leave`, `POST /lobby/player` (regular players claim/switch open human slots, pick their own faction/team, and toggle Ready; blocked with `401` on admin endpoints).
  - **Admin endpoints (`X-Admin-Token`):** `POST /lobby/config` (map, mod, seed, slots/roles/AI), `POST /lobby/kick`, `POST /lobby/start` (launches `generalszh.exe -dedicated` directly from lobby state), `POST /match/stop`, `GET /logs`.
  - `GET /` browser status page on the Debian VDS now displays live lobby slots, occupants, and ready status.
- **Built-in Local Lobby Server & LAN Discovery (`LocalLobbyServer.cs`, `LanDiscovery.cs`):**
  - Uses zero-UAC `TcpListener` HTTP/1.1 server (no Administrator prompt or Node.js required for friends) + UDP `18089` LAN discovery broadcast/responder + direct LAN/ZeroTier IP connect.
  - Any player who clicks **`+ Host Local Lobby`** is automatically **Admin** in their own local lobby (and auto-seated in Slot 0), while LAN/ZeroTier peers join as regular players.
- **1-Page WPF UI (`MainWindow.cs`, `Models.cs`, `VdsClient.cs`, `Program.cs`):**
  - Single page (zero tabs): top segmented **`[ LOCAL | ONLINE ]`** toggle, Server Bar, Match Settings bar (Admin edits Mod/Map/Seed/Presets/`+Slot`; players see live read-only + local `â Mod Ready`/`â Mod Missing` check), Lobby Slots table (`Join Slot`, `Ready Up`, `Leave`, Admin `Kick`/`Ã`), Bottom Action Bar (`START MATCH`, `JOIN / LAUNCH GAME` / `REJOIN MATCH`, `Auto-launch`, `Spectate`, `Stop Match`), and pop-out `Logs` window.
  - `scripts/make-friend-package.ps1` pre-seeds `launcher.json` with `"mode": "online"` and optional VDS white IP (`-VdsServer` or read from host's `launcher.json`), never copying `adminToken`.
- **Verification:** `node --test docker/dedicated-server/manager.test.cjs` (3/3 PASS: validation, live match lifecycle, authoritative lobby claim/player/admin/kick/start/stop/stale-reap), `ZeroHourCoopLauncher.exe --self-test` (`LocalLobby=OK`, both Repo and Friend ZIP modes PASS), visual inspection of rendered PNG previews (`local_admin_lobby.png`, `online_player_lobby.png`), and **Contra X 100% end-to-end audit**:
  - Full Contra X INI audit (`404` merged INI files: `4856` objects vs 65535, `275` sciences vs 512, `123` upgrades vs 512, `231` SpecialPowers, max `93` SP modules/object vs 256, max `ShroudClearingRange=1200` vs 8191, ranks `1..5`, all 57 client `appendMessage` sites verified against `CommandValidator.cpp`, all `522` Vanilla + Contra X maps pass `validateMapName`, all 6 server DLLs verified via `dumpbin` for Debian Wine).
  - Live minimal Debian VDS bundle (direct 12 `.gib`, zero Steam install) <-> 2 full Steam Windows clients (`mod-stage.ps1` staged `.big`) on Contra X `ArmoredFury`: exact `ModHash=9DBD6D9A`, `mapCRC=0xCCF925F3`, `dataHash=0x61865353`, AirForce Spy Satellite + Spy Drone (`vision=250`), GLA Demo mid-match reconnect (`91` entities), 0 rejects, 0 hash mismatches.
  - Caught & fixed 3 real deployment edge cases in `manager.js` & `LocalLobbyServer.cs`: symlinked mod folders in `bundle/mods/`, automatic `/tmp/zh-logs` fallback if host `./logs` is root-owned (`EACCES`) on Debian VDS, and automatic map reset to `Twilight Flame` when switching from Contra X back to Vanilla.

## Protocol v13 â Rally Points, All Contra X / Vanilla General's Abilities & Headless Debian VDS (Antigravity, 2026-12-14, commit `f9c3479`)
Detailed technical docs:
- `docs/PROTOCOL_V13_ABILITIES_AND_RALLY.md` â wire format (`GROUP_VISION`), fog-of-war filtering, client proxy mirroring, Contra X `ActionManager` / `CommandValidator` audit, rally visuals, and test matrix.
- `docs/DEBIAN_VDS_SERVER.md` & `docker/dedicated-server/README.md` â Debian `amd64` Docker Compose architecture, minimal logic-only bundle design, HTTP public/admin API, Contra X VDS deployment, and GUI VDS control.
- `docs/FRIEND_INSTALL_README.md` & `docs/RELEASE_NOTES.md` â updated end-user friend install guide and release candidate notes for Protocol v13 + VDS white-IP hosting.

Summary of changes (`f9c3479`, 34 files changed):
1. **Rally Point visuals & server feedback:**
   - `GeneralsMD/Code/GameEngineDevice/Source/W3DDevice/GameClient/W3dWaypointBuffer.cpp`: Switched rally line/puck drawing from `exitInterface->getRallyPoint()` (which always returned `nullptr` on frozen `-connect` clients) to `exitInterface->displayRally()`, restoring the blue line from Barracks/War Factory/Airfield and waypoint pucks alongside the `RallyPointMarker` pole.
   - `Core/GameEngine/Source/GameClient/GUI/ControlBar/ControlBar.cpp`: Hardened `showRallyPoint()` to recreate the `RallyPointMarker` drawable if `m_rallyPointDrawableID` becomes stale/null.
   - `Core/GameEngine/Source/GameLogic/System/GameLogicDispatch.cpp`: Emitted `OWNER`-targeted `RallyPointSet` audio and `UnableToSetRallyPoint` audio + `GUI:RallyPointNoPath` text on dedicated servers (previously gated by `isLocallyControlled()`).
2. **Protocol v13 â Vision, Spy Powers & All Contra X / Vanilla General's Abilities (`NetProtocol.h`, `SnapshotCodec.h/.cpp`, `Object.h`, `SpecialPowerUpdateModule.h`, `ParticleUplinkCannonUpdate.cpp`, `SpectreGunshipUpdate.cpp`, `NetServerManager.cpp`, `ClientSnapshotApplier.h/.cpp`, `ActionManager.cpp`, `CommandValidator.cpp`, `NetClientStub.cpp`):**
   - Bumped `PROTOCOL_VERSION` 12 -> 13 and widened `groupMask` from 15 to 16 bits with `GROUP_VISION = 1u << 15` (`shroudClearingRange` 13-bit uint16, `visionSpied` 1-bit, `overridableActive` 1-bit). Both server and clients must run v13.
   - Fog-safe per-viewer filtering in `NetServerManager::buildClientView()`: own/allied units keep live `shroudClearingRange`, owner-only keeps `overridableActive`, spied enemies (`(obj->getVisionSpiedMask() & viewerMask) != 0`) reveal `shroudClearingRange` + `visionSpied=true`, ordinary enemies & ghosts zero all three.
   - `ClientSnapshotApplier` mirrors `setShroudClearingRange()` (refreshes partition cell maintenance on spawn, move, owner change, construction completion), edge-triggers `setVisionSpied(TRUE/FALSE, playerIdx)` cleanly with leak-free cleanup on ghost/destroy/replace, and mirrors `overridableActive` onto `ParticleUplinkCannonUpdate` & `SpectreGunshipUpdate` so beam/gunship steering works on frozen clients.
   - Fixes USA Spy Drone (`ShroudClearingRange=0` + `DynamicShroudClearingRangeUpdate { FinalVision=250 }`), Spy Satellite, Radar Van Scan, CIA Intelligence, Satellite Hack 1 & 2, USA Search & Destroy sight bonus, ~55 Contra X `ViewObjectRange` powers, and Particle Cannon / Spectre Gunship re-targeting.
   - `ActionManager.cpp`: For `SPECIAL_SNEAK_ATTACK` when `referenceThing == nullptr`, falls back to retail shroud check instead of returning `FALSE` â unblocks all 4 Contra X GLA Generals' Sneak Attack and USA Laser General's Laser Fence Support 1/2/3 without altering vanilla behavior (full audit of all 265 `SpecialPower` + 2,267 `CommandButton` entries across Vanilla + Contra X confirmed zero other `ActionManager` blockers).
   - `CommandValidator.cpp`: `MSG_DO_WEAPON_AT_LOCATION` now accepts **3 OR 4 args** `(Integer, Location, Integer [, ObjectID])` â unblocks all 28 `FIRE_WEAPON + NEED_TARGET_POS` abilities in Contra X & Vanilla.
   - Tests updated: `NetProtocolTests.cpp`, `ProxyLifecycleRegression.inl`, `scripts/net-contra-fixes.cjs`, `scripts/net-grids.cjs`, `scripts/net-promotions.cjs`.
3. **Headless Debian `amd64` Docker Compose Dedicated Server (`docker/dedicated-server/` + `scripts/make-debian-server-bundle.ps1` + `tools/CoopLauncher/`):**
   - `docker/dedicated-server/{Dockerfile,docker-compose.yml,manager.js,manager.test.cjs,.env.example,README.md}`: `debian:bookworm-slim` (`linux/amd64`) + 32-bit Wine + zero-dependency Node.js always-on daemon (`manager.js`) exposing public white-IP status endpoints (`GET /`, `/status`, `/health`, `/mods`, `/maps`) and token-authenticated admin match controls (`POST /match/start`, `POST /match/stop`, `GET /logs`) on TCP `8088` alongside GNS UDP `8088`.
   - `scripts/make-debian-server-bundle.ps1`: Packages Docker files, `generalszh.exe` + GNS & 32-bit VC++ runtime DLLs, minimal logic-only Zero Hour data (skipping >750 MB of textures/audio/speech/music; no original game install needed on the Debian VDS), and optional `-IncludeMod "GLM\Contra\10.0.2 Beta 2 Patch 1"` into a `.tar.gz`.
   - `tools/CoopLauncher/{VdsClient.cs,MainWindow.cs,Models.cs,build-launcher.ps1}` -> `ZeroHourCoopLauncher.exe` (150 KB): Updated to v13; **Join Friend / VDS** tab polls `http://<ip>:<port>/status` every 5s showing online badge, latency, state, map, mod, players, frame, 1-click **Sync Mod**, plus collapsible **Remote Debian VDS Control** (`Start Match on VDS` / `Stop VDS Match`).
   - `scripts/make-friend-package.ps1`: Embedded VDS white-IP & Sync Mod instructions into the friend zip's `README.txt`.
4. **Built shippable artifacts (from `f9c3479`, outside git):**
   - `build/ship/ZeroHour-Coop-Friend-f9c3479.zip` (6.8 MB) â Friend ZIP launcher `--self-test` PASS (`Mode=Friend GameDir=OK Mods=2 Maps=207 ZeroTier=<zerotier-ip> VCx86=True`).
   - `build/ship/ZeroHour-Debian-Server-f9c3479.tar.gz` (113.3 MB compressed / 275 MB staged, logic-only Vanilla; add Contra X via `-IncludeMod` or `scp` of the 12 `.gib` files into `bundle/mods/Contra 10.0.2 Beta 2 Patch 1/`).

## Regression gate (Antigravity, 2026-12-14 15:09, Protocol v13)
Full PowerShell + Node + C++ + Minimal-Bundle gate on current v13 `generalszh.exe` + `ZeroHourCoopLauncher.exe`:
- `net_protocol_tests.exe`: PASS (incl. v13 `GROUP_VISION` round-trip/delta/hash)
- `ZH_TEST_GRID_FIXTURE=1 node scripts/net-proxy-lifecycle.cjs`: PASS (`selection & teams`, `grid recovery`, `general promotions`, `audit fixes`, `v13 vision, abilities & rally`)
- `node scripts/net-contra-fixes.cjs`: PASS â 12/12 Contra X AIs survive & build past frame 900, 36000-frame Demolition vs Stealth tunnel guard soak PASS, AirForce Spy Satellite + Spy Drone (`vision=233`) + >64 timers (`#86`/`#94`) + Cybernetic AI PASS, Flame China Signal Mines + Assault GLA AI PASS, 0 hash mismatches
- `node scripts/net-promotions.cjs`: PASS (Rank 1 Spy Drone unlock+ready+cast+cooldown, USA combat XP `0 -> 12`, 0 hash mismatches)
- `node scripts/net-basics.cjs` PASS (7/7), `node scripts/net-spectate.cjs` PASS (v13), `node scripts/net-grids.cjs` PASS (v13), `node scripts/net-mod-hash.cjs` PASS (6/6), `node scripts/net-production-input.cjs` PASS, `node scripts/net-supply.cjs` PASS (depletion + GLA/China/USA), `node --test scripts/local-match.test.cjs` PASS (10/10, v13)
- `node --test docker/dedicated-server/manager.test.cjs`: PASS (2/2: input validation, public `/status`/`/health`/`/mods`/`/maps`, admin auth gates, live `generalszh.exe` start/waiting/409/logs/stop)
- `scripts/dedicated-soak.ps1` (9000 ticks x2): PASS (CRC `0xEC5F888A` exact match, WS growth +6.03% / +6.08%)
- `scripts/net-e2e.ps1` PASS, `scripts/net-reconnect.ps1` PASS (0 mismatches), `scripts/snapshot-test.ps1 -Ticks 1800` PASS (clean 60/60 + 5% loss/100ms lag 53/53, 0 mismatches)
- Minimal Debian bundle smoke (`make-debian-server-bundle.ps1 -UltraMinimal`, 91.5 MB logic-only, zero Steam install) vs full Steam `-netclient`: PASS (matching `dataHash=0x13C378F6`, `mapCRC=0x15F63DEA`, 300 frames, 150 snaps, 0 mismatches, `peak_ws_kb=119728`)
- `ZeroHourCoopLauncher.exe --self-test`: PASS (`Mode=Repo GameDir=OK Mods=2 Maps=207 ZeroTier=<zerotier-ip> VCx86=True`)

## Desktop QA Fixes (B2âB6), B3 Telemetry & Opt-In QA Test API (Antigravity, 2026-12-16, Protocol v13)
Follow-up to Claude's 2026-12-15 Desktop QA 1v1 report (`2bb50f0`) and `docs/QA_TEST_API_PLAN.md` (no wire protocol change; stays Protocol v13):

1. **Bug-by-bug resolution:**
   - **B1 (command-bar clicks fall through) â NOT REPRODUCED ON REAL DESKTOP (no speculative edit):** Added `ui.hitTest`, `commandBar.get`, `ui.click`, `mouse.click`, `messages.recent`, `server.accepted`, and `QA-B1` / `QA-B1-empty` / `QA-B1-hold` / `QA-B1b` (delays 0/1/2/5/10 frames). Real desktop GPU Runs 2â3 (`a545b94`, 120 FPS) passed `QA-B1`, `QA-B1-empty`, `QA-B1-hold` (`4/4` 120 ms held clicks across snapshot ticks after cancelling `8 -> 4` via `ButtonQueue01`), and `QA-B1b` with zero world fall-through and zero dropped clicks: even switching from empty selection (`CP_COMMAND` hidden), `ControlBar.wnd:CenterBackground` absorbed delay 0 (`target="ui"`), and `ControlBar.wnd:ButtonCommand01` was active by delay 1 (~8 ms) emitting `1001 -> 1047`.
   - **B2 (fast rejoin rejected for ~25 s) â FIXED & VERIFIED:** `GeneralsMD/Code/GameEngine/Source/GameNetwork/Net/NetServerManager.cpp` now permits a case-insensitive **same-name** player on an explicitly requested playable slot to immediately replace a stale/half-open `HSteamNetConnection` (erases old `m_connToSlotIdx` first so late GNS disconnect callbacks cannot clear the new slot, closes the old conn with `"replaced by reconnect"`, resets snapshot state, and falls through to normal reconnect `MatchStart` + string table + FULL snapshot). Different player names on the same slot are still rejected with `"requested slot already taken"`. Verified by `qa-desktop.cjs --headless`: hard-kill + 30 ms relaunch accepted in **1799 ms** (`staleReplaced=true`), `server.dropSlot` rejoin in **1403 ms**, intruder `"Intruder"` rejected (`HandshakeRejected: requested slot already taken`, `exitCode=1`).
   - **B3 (client stopped drawing while logic alive) â INSTRUMENTED; `D3DERR_DEVICELOST` CAUGHT & RECOVERED, LOCKED `M` NOT REPRODUCED:** `W3DDisplay::draw()` previously printed `[RenderDiag]` before `TestCooperativeLevel()` and `WW3D::Begin_Render()`, and logged `Begin_Render()` failures only in Debug (`DEBUG_LOG`). Added `Display::RenderPresentStats` (`Display.h`, `W3DDisplay.h/.cpp`) tracking `presentedFrames` (via `DX8Wrapper::Get_FrameCount()` delta across `End_Render()`), `lastPresentWallMs`, `beginRenderFailures`, `lastCoopLevel`, `devicePresent`, `deviceLost`, `couldRender`, and `minimized`; included `presented`/`beginFail`/`coop`/`lost` on `[RenderDiag]` and logged failure/recovery transitions to stdout when `-renderDiag` is enabled. Exposed via `render.stats` (including `d3d8.dll` module path & `thirdPartyD3d8` detection) and `QA-B3` (20Ã `M` while locked). In Run 2, `QA-B3` passed (`+162` presented frames, `0` failures, system `C:\WINDOWS\SYSTEM32\D3D8.DLL`), and the new probe caught a live `D3DERR_DEVICELOST` (`0x88760868`, `lost=1`) at `logicFrame=2486` that recovered automatically at `logicFrame=2508` (see below).
   - **B4 (ESC menu pauses local `-connect` client) â FIXED & DESKTOP-VERIFIED:** `-connect` launches under `GAME_SKIRMISH`, so `QuitMenu.cpp` opened `QuitMenu.wnd` (with Save/Load + Restart) and called `TheGameLogic->setGamePaused(TRUE)`. Guarded `HideQuitMenu()`, `ToggleQuitMenu()`, and `QuitMenuSystem()` with `isNetClientMenuMode()` (`!TheGlobalData->m_connectAddr.isEmpty()` under `RTS_HAS_NETCODE && RTS_ZEROHOUR`) so `-connect` opens `Menus/QuitNoSave.wnd`, shows `GUI:Surrender`, and never pauses local playback. Also blocked `MSG_META_TOGGLE_PAUSE` / `MSG_META_STEP_FRAME` in `CommandXlat.cpp` for `-connect` clients. Verified by `QA-B4` in Run 2 (`escOpened=true`, `paused=false`, `timeFrozen=false`, `logicHz=30`, `delayTicks=3.999`, `frameDelta=94`, `hasSaveLoad=false`, `escClosed=true`).
   - **B5 (friend package missing VC++ x86 runtime) â FIXED & PACKAGED:** `scripts/make-friend-package.ps1` now bundles the 8 app-local 32-bit VC++ runtime DLLs from `C:\Windows\SysWOW64` (`msvcp140.dll`, `msvcp140_1.dll`, `msvcp140_2.dll`, `msvcp140_atomic_wait.dll`, `msvcp140_codecvt_ids.dll`, `vcruntime140.dll`, `vcruntime140_threads.dll`, `concrt140.dll`) next to `generalszh.exe` and updates `README.txt`. `tools/CoopLauncher/SystemHelper.cs` (`IsVcRedistX86Installed()`) now checks `AppDomain.CurrentDomain.BaseDirectory` first (including `msvcp140_atomic_wait.dll`) before falling back to `SysWOW64`/`System32`.
   - **B6a (finished building shows damage flames at full HP) â FIXED & DESKTOP-VERIFIED:** In `ClientSnapshotApplier::applyObjectState()`, **Group 2: Health** previously ran before **Group 3: Status bits**, so newly spawned 1% HP buildings executed `ActiveBody::internalChangeHealth(-delta)` while `OBJECT_STATUS_UNDER_CONSTRUCTION` was still false, triggering `BODY_REALLYDAMAGED` `evaluateVisualCondition()`. Reordered Group 3 (status bits) above Group 2 (health), and called `body->evaluateVisualCondition()` on `UNDER_CONSTRUCTION` clear transitions. Verified by `QA-B6a` in Run 2 (`AmericaPowerPlant`, `800/800`, `PRISTINE`).
   - **B6b (stale red invalid-footprint decal after failed placement) â FIXED (state/cancel verified; visual decal eyeball pending):** In `-connect` mode, `GameLogic.cpp:3808` mirrors `m_frame = TheNetClient->appliedFrame()`. At the default 15 Hz snapshot cadence (`snapIntervalFrames = 2`), `appliedFrame()` is always even (`2, 4, 6, ...`), so `InGameUI::handleBuildPlacements()`'s `if (TheGameClient->getFrame() & 0x1)` never ran â never calling `TheTerrainVisual->removeAllBibs()` or updating live preview tint after a failed click in `PlaceEventTranslator`. Updated `InGameUI.cpp` in `-connect` mode to re-check once per new client frame (same 15 Hz cadence) or whenever `m_pendingPlaceType` changes, added `removeAllBibs()` guard in `showNetPlacementFeedback()` when not placing, and fixed `W3DBibBuffer::removeHighlighting()` (missing `m_anythingChanged = true`) and `loadBibsInVertexAndIndexBuffers()` (clear `m_anythingChanged` on empty).

2. **Opt-in local-only QA Test API (`docs/QA_TEST_API_PLAN.md`):**
   - Gated behind CMake `RTS_BUILD_OPTION_TEST_API` (default `OFF`; new preset `win32-netcode-qa` in `CMakePresets.json` defines `RTS_TEST_API=1`). Clean `win32-netcode` friend/production builds compile it completely **OUT** and immediately exit `2` with `[TestApi] ERROR: -testApi is not enabled in this build` (asserted in `scripts/make-friend-package.ps1` via both binary marker check `ZH_TEST_API_BUILD_ENABLED` and runtime invocation of `-testApi 1 -headless`).
   - Added `TestApi.h/.cpp` (Winsock NDJSON over TCP strictly bound to `127.0.0.1:<port>`, optional `-testApiToken`, requires `-connect`/`-dedicated`/`-headless` or exits `2`), main-thread pump in `GameClient.cpp` (before `Keyboard`/`Mouse` update) and `DedicatedServer.cpp` (wait + tick loops), `Keyboard::enqueueTestKey`, `testApiInjectWin32MouseEvent` (`Win32Mouse.cpp`), `NetServerManager` bridge + ACCEPT/REJECT/placement ring (`NetServerManager.h/.cpp`), `NetClient` / `ClientSnapshotApplier` read-only stats getters, and `InGameUI` / `Eva` text/EVA ring recorders.
   - Implements full plan surface: `ping`, `quit`, `mouse.move`, `mouse.click`, `mouse.drag`, `key.press`, `ui.click`, `camera.lookAt`, `world.click`, `state.summary`, `selection.get`, `objects.list`, `commandBar.get`, `ui.hitTest`, `ui.windows`, `messages.recent`, `render.stats`, `eva.recent`, `text.recent`, `wait.frames`, `wait.until`, `capture.png`, `server.summary`, `server.accepted`, `server.objects`, `server.dropSlot`. Every reply carries `frame`, `appliedFrame`, `wallMs`.
   - Added zero-dependency `scripts/lib/zh-test-client.cjs` and `scripts/qa-desktop.cjs` (writes `build/qa-<stamp>/report.json` + logs; supports `--headless` for non-D3D environments).

3. **Verification (Antigravity, 2026-12-16):**
   - Clean `win32-netcode` build (`generalszh.exe`): refuses `-testApi 1 -headless` (exit 2, `HAS_MARKER=False`).
   - QA `win32-netcode-qa` build: refuses standalone `-testApi 19999` without `-connect`/`-dedicated`/`-headless` (exit 2).
   - `net_protocol_tests.exe`: PASS.
   - `node scripts/qa-desktop.cjs --headless`: PASS (**5 PASS, 7 SKIP, 0 FAIL** â `QA-TOKEN`, `QA-B2-conflict`, `QA-B2`, `QA-B2-drop`, `QA-6` PASS; `QA-B4`, `QA-3`, `QA-B1`, `QA-B1b`, `QA-8`, `QA-4`, `QA-B3` SKIP due to isolated hidden desktop `exebox-*`).
   - **CRC neutrality & overhead:**
     - `dedicated-soak.ps1 -ExePath ...\win32-netcode\...` (9000 ticks Ã2): PASS, exact `crc=0xEC5F888A` (`1.62s` / `1.56s`, WS growth `+5.92%` / `+5.88%`).
     - QA exe without `-testApi` (9000 ticks): `crc=0xEC5F888A` (`1.56s`).
     - QA exe with `-testApi 19299` idle (9000 ticks): `crc=0xEC5F888A` (`1.69s`).
     - 4v4 `Twilight Flame` seed 42 (3000 ticks, `-fast`): clean `crc=0x8638E3BF` (`1.17s`) vs QA `-testApi 19299` idle `crc=0x8638E3BF` (`1.23s`, ~0.02 ms/tick idle overhead).
   - Full regression gate: `ZH_TEST_GRID_FIXTURE=1 node scripts/net-proxy-lifecycle.cjs` PASS, `scripts/net-e2e.ps1` PASS, `scripts/net-reconnect.ps1` PASS (0 mismatches), `scripts/snapshot-test.ps1 -Ticks 1800` PASS (60/60 clean + 56/56 lossy, 0 mismatches), `net-basics.cjs` PASS, `net-promotions.cjs` PASS, `net-spectate.cjs` PASS, `net-grids.cjs` PASS, `net-production-input.cjs` PASS, `net-contra-fixes.cjs` PASS (12/12 AI, 36000-frame tunnel guard soak, Spy Drone `vision=233`, >64 timers, Signal Mines, 0 mismatches).
   - `ZeroHourCoopLauncher.exe` (216.5 KB): `--self-test` PASS (`Mode=Repo GameDir=OK Mods=2 LocalLobby=OK ZeroTier=<zerotier-ip> VCx86=True`).
   - **Desktop GPU QA Run 1 (`build/qa-2026-12-16_16-58-45/`, 2026-12-16, commit `a545b94` exe):** **9 PASS, 0 SKIP, 2 FAIL** â both script bugs (`QA-8` sent right-click under classic `UseAlternateMouse=no`; `QA-B1b` cancelled over a stale `dozer.pos` projection on the command bar). Fixed in `scripts/qa-desktop.cjs` (reads `Options.ini` `UseAlternateMouse`, cancels at viewport center `(640, 280)`, wraps each scenario in `runScenario`, adds `QA-B1-empty`, `QA-B1-hold`, `QA-B6b`, and Patriot `QA-4`).
   - **Desktop GPU QA Run 2 (`build/qa-2026-12-16_17-07-08/`, 2026-12-16, commit `a545b94` exe, zero engine failures):** **15 PASS, 0 SKIP, 1 FAIL**:
     - **PASS (15):** `QA-TOKEN`, `QA-B2-conflict` (`netExit=1`, `procCode=0`), `QA-B2` (`2845 ms`, `staleReplaced=true`, `snaps=19`), `QA-B2-drop` (`3030 ms`, `dropSlot=true`), `QA-6` (2 owned objects match server, `rank=1`, `xp=0`), `QA-B4` (`escOpened=true`, `paused=false`, `timeFrozen=false`, `logicHz=30`, `delayTicks=3.999`, `frameDelta=94`, `hasSaveLoad=false`, `escClosed=true`), `QA-3` (`moneyDelta=-1000`, `acceptedCount=1`, `queued=1`), `QA-B6a` (`AmericaPowerPlant`, `800/800`, `PRISTINE`), `QA-B1` (CC -> Barracks, delays 0/1/2/5/10, `fellThrough=false`, `1001 -> 1047` on delays 1..10), `QA-B1-empty` (empty `NONE` / `commandParentHidden=true` -> Barracks, `CenterBackground` absorbs delay 0, `ButtonCommand01` active by delay 1 = ~8 ms, `fellThrough=false`), `QA-8` (`orderBtn=left`, `accepted1043=true`, `rallyPoint={1004.875, 864.875, 40}`, `"Barracks rally point set"`), `QA-B6b` (obstacle text + clean cancel; visual red-bib check still worth eyeballing in-game), `QA-B1b` (build button -> cancel -> sell `1052`), `QA-4` (power drop `0/3` verified, but `patriotBuilt=false` because 35 s wait expired vs 25.0 s `BuildTime` + dozer travel; Patriot finished right afterward), `QA-B3` (`Command_ConstructAmericaPatriotBattery` `RESTRICTED`, 20Ã `M`, `presented: 12131 -> 12293` (`+162`), `beginRenderFailuresDelta=0`, `coopLevel=0x00000000`, `deviceLost=false`, `d3d8Module=C:\WINDOWS\SYSTEM32\D3D8.DLL`, `thirdPartyD3d8=false`).
     - **FAIL (1, script bug):** `QA-B1-hold` (`okCount=1/4`) â `server.log:103-136` confirms 8 Rangers were already queued (`production=1..8`), held click `i=0` queued `production=9`, and `i=1..3` were blocked by `MaxQueueEntries = 9` because right-clicking `ButtonCommand01` does not cancel queued units in Zero Hour. Updated `scripts/qa-desktop.cjs` to left-click `ControlBar.wnd:ButtonQueue01` (`MSG_CANCEL_UNIT_CREATE = 1048`) until `queue.length <= 4`, raised Patriot wait from `35000` to `65000` ms (with late-check + `45000` ms `pp2` rebuild wait and `powerProduced === 0` poll before `QA-B3`), and required `patriotBuilt` for `QA-4` to pass. No C++ code changed; existing `a545b94` binaries and `build/ship/` packages remain current.
     - **B3 live telemetry catch (`client0-b2-drop.log:247-250`):** `Begin_Render skipped/failed! coop=0x88760868 lost=1 ... presented=8836 logicFrame=2486` -> `Begin_Render recovered (presented=8836 beginFail=85 logicFrame=2508)` (81 skipped render frames from `beginFail=4 -> 85`, 22 logic frames â 0.73 s at 30 Hz, then `presented` resumed `8836 -> 12293`). Confirms `D3DERR_DEVICELOST` is the exact failure mode previously hidden by old `bbcc8f9` `[RenderDiag]`, and `DX8Wrapper::Reset_Device()` recovered automatically. No speculative `DX8Wrapper` edit needed.
     - **Minor deferred engine note:** `Core/GameEngine/Source/GameLogic/System/GameLogicDispatch.cpp:187-214` routes slot 0 (`isLocalPlayer == TRUE` on dedicated server) rally text through `TheInGameUI->message()` (`NetEventAudience::GLOBAL`, observed as 1 event / 327 B leaking to slot 1 in `server.log:157`), whereas remote slot 1's `else if` emits only `RallyPointSet` audio without `captureText`. Deferred to avoid an unnecessary rebuild/re-gate of `a545b94` unless batched into a later engine commit.
   - **Desktop GPU QA Run 3 (`build/qa-2026-12-16_17-49-31/`, 2026-12-16, commit `a545b94` exe + `39c7339` script):** **16 PASS, 0 SKIP, 0 FAIL** â every automated check green on real GPU (`C:\WINDOWS\SYSTEM32\D3D8.DLL`, `thirdPartyD3d8=false`):
     - `QA-B1-hold` PASS (`4/4`, `queueBefore=8 -> queueAfter=4`, `cancelsEmitted=4`, `cancelErrors=[]`, all four 120 ms held clicks emitted `1047`).
     - `QA-4` PASS (`patriotBuilt=true`, `powerProducedLow=0`, `powerConsumedLow=3`, `clientDisabledLow=["DISABLED_UNDERPOWERED"]`, `serverDisabledLow=["DISABLED_UNDERPOWERED"]`, `outageOk=true`, `recoverOk=true`).
     - `QA-B2` (`1709 ms`, `staleReplaced=true`), `QA-B2-drop` (`2812 ms`), `QA-B2-conflict` (`netExit=1`), `QA-B4` (`logicHz=30`, `delayTicks=3.498`, `frameDelta=94`, `hasSaveLoad=false`), `QA-B6a` (`800/800 PRISTINE`), `QA-B6b`, `QA-B1`, `QA-B1-empty`, `QA-B1b`, `QA-3`, `QA-6`, `QA-8`, `QA-TOKEN`, and `QA-B3` (`patriotBtn=RESTRICTED`, `presented: 17484 -> 17646` `+162`, `beginRenderFailuresDelta=0`, `deviceLost=false`) all PASS.
     - Log check: zero `D3DERR_DEVICELOST` / `lost=1` (only expected `breakMovie=1` startup frames at `logicFrame=0`), zero unexpected `REJECT`s, zero hash mismatches, zero tick overruns (`server.log` frame `4500`, `149.95 s`: `avg=0.116 ms`, `max=0.566 ms`, `peak_ws_kb=149256`, slot 0 `1.43 KB/s`).
   - **Shipped packages (from `a545b94`, outside git, unchanged):** `build/ship/ZeroHour-Coop-Friend-a545b94.zip` (7.4 MB, 13 DLLs incl. 8 VC++ x86, no `RTS_TEST_API`, no `adminToken`, staged `--self-test` PASS), `build/ship/ZeroHour-Debian-Server-a545b94.tar.gz` (113.3 MB compressed / 275 MB staged).
   - **Remaining manual checks:** Clean Windows VM check of B5 friend ZIP, manual eyeball confirmation of B6b red decal clearing, and optional batching of the minor `GameLogicDispatch.cpp:187-214` slot-1 rally-text fix (plus remaining unverified desktop items: combat anims, promotions/XP, spectator window, General's powers, Debian VDS deploy).

## Personal data removed for public release â Claude, 2026-12-17 (uncommitted at time of writing)
- **Code:** launcher defaults no longer point at the owner's ZeroTier IP (`Models.cs`, `MainWindow.cs`, `join.json`, `join-match.ps1` example); default names are `Host` / `Player`. Netcode debug dumps (`-eventDump`, `-scopeDump`, `-dumpTable`) write to `%ZH_NET_DUMP_DIR%` (default `NetDump` in the working dir, new `NetDumpDir.h`) instead of a hardcoded drive path; `net-team-events.cjs` sets it to `build\net-dump`, and `net-e2e.ps1` / `net-reconnect.ps1` / `replay-check.ps1` / `snapshot-test.ps1` default to folders under `build\`. Test fixtures use `Alice` / `Bob` / `PlayerQA`; `.env.example` server name is generic.
- **Packages:** `make-friend-package.ps1 -Public` never copies the server address from this PC's `launcher.json` (without `-Public` it still does, for private friend ZIPs). Public test ZIP `build/ship/ZeroHour-Coop-Public-test.zip`: configs have empty server fields; no owner name, LAN/ZeroTier IP, test token or user path in any file. Remaining: the compiler-embedded source paths of the build folder in the exe/DLLs (no username).
- **Docs:** owner's name -> "the owner" / test client "Host"; home LAN, VM and ZeroTier IPs -> `<host-pc>`, `<test-vm>`, `<clean-vm>`, `<zerotier-ip>`; TestApi token -> `<test-token>`.
- **Still to do before publishing:** the git history still has the old values (publish as a squashed commit on top of upstream); `match.json` (tracked, owner's uncommitted edits) still has the owner's name; add third-party licence notices to the ZIP; never publish the Debian bundle (contains EA `.big` files).
- Verified: ship + QA build EXIT 0, NetProtocolTests ALL PASSED, launcher rebuilt and `--self-test` PASS.

## Weapon fire visuals for every unit (Protocol v16) â Claude, 2026-12-17
The owner: Gattling Tank fire "a bit off of the gun end", then "recheck all the units fire animations".
- **Cause (all units, not just the Gattling):** the dedicated server ran `WeaponTemplate::fireWeaponTemplate` -> `Drawable::handleWeaponFireFX` on its own never-drawn model, so the barrel FX bone stayed in the default turret pose and drawable transform; it sent only `FX name + that point`. Clients played it with `doFXPos(fx, point)`: no orientation matrix, no target (so **tracers never drew**), and no barrel recoil. Example from an old dump: one Gattling's 400+ shots all at the same point while its turret turned.
- **Fix:** new event kind `WEAPON_FIRE` (5) on lane 2: name = weapon template, position = target point, objectId = shooter, secondaryId = slot / barrel / detonation / FX-suppressed / veterancy (`Net::packWeaponFire`). The server (`Weapon.cpp`, dedicated only) sends it instead of running the FX. The client (`GameEngine.cpp` playback, at render time) looks up the weapon template and runs the same code as single player on its own interpolated drawable: `handleWeaponFireFX` (barrel FX bone with the replicated turret yaw/pitch, recoil, tracers toward the target), fallback to the drawable position, the stealth/`PlayFXWhenStealthed` rule, and contact/detonation FX at the target when the shooter is already gone. Muzzle-flash visibility still comes from the snapshot flash state. Server filter: a shot is sent only to viewers that have the shooter in scope (the target point may be visible while the shooter is fogged); projectile detonations keep the old cell test. `NetClient` logs `WEAPON_FIRE=` counts.
- **Verified live** (`build/match-logs/qa-claude-weaponfire-20261217/`, QA exe, Twilight Flame, Host China GUI vs Bob USA GUI; 2 Gattling, Battlemaster, Dragon vs 2 Crusader, Humvee, Avenger): Gattling muzzle fire sits on the barrel tip as the turret tracks; cannon/flame/MG fire and impacts drawn; each client received ~809 WEAPON_FIRE events, 457 hash checks, 0 mismatches/resyncs/decode errors, clean match end exit 0, server 0 overruns. Ship + QA build exit 0, `net_protocol_tests` ALL PASS (new v16 block: pack/unpack, clamp, codec round trip).
- **Wider check (same day, `qa-claude-weaponfire2/3/4-20261217`):** the QA client logs `[NetFire] weapon=... shooter=... placed=bone|center` for the first shot of each weapon/outcome. Infantry-vs-infantry + Comanche + Gattling Cannon match, then a 2v2 and a 3v3 of hard AIs (all three factions) with the owner's client in the fight: 78 weapon/shooter combinations, 16,138 replayed shots in the 3v3, 0 hash mismatches/resyncs/decode errors, clean match end. **Placed on the barrel bone (26 shooters):** Crusader, Paladin, Humvee, Ranger, Missile Defender, Colonel Burton, Comanche, A-10, Sentry Drone, Fire Base, Patriot, Battlemaster, Gattling Tank, Overlord, Nuke Cannon, Red Guard, Tank Hunter, Gattling Cannon, Rebel, Stinger Soldier, Jarmen Kell, Scorpion, Quad Cannon (ground + air), Rocket Buggy, Technical, Tunnel Network. **Placed at the unit centre**, each checked against `INIZH.big` model data to be a slot with no `WeaponFireFXBone` (so the original game does the same): MiG napalm, ECM jammer, Avenger lasers/designator, Microwave tank, Paladin point defence (tertiary), Jarmen Kell's pilot sniper (secondary), Scud and Tomahawk (launch bones only), missiles' own detonations, fire/poison fields, mines. No weapon was ever placed both ways (so no client model state without barrel data).
- **Note for scripted tests:** since v15 a match ends when every human slot is defeated. Scripts with idle human loopback clients beside long AI fights (`net-team-events.cjs`, `net-4v4.cjs`) may now end early if the AI destroys the idle humans' bases; not re-run here (no node on this PC). AI-only runs never start the net server and are unaffected.
- Not checked: Contra X units, a close-up zoom by eye.
- **Packages at `222871d` (Protocol v16):** `build/ship/ZeroHour-Coop-Friend-222871d.zip` (7.4 MB, sha256 D95CC9C20B473011...) and `build/ship/ZeroHour-Debian-Server-222871d.tar.gz` (113.3 MB); both contain the ship exe byte-identical to the build. v15 and older packages cannot connect. **VDS not redeployed.**

## End of match: victory / defeat / elimination (Protocol v15) â Claude, 2026-12-17 01:20-01:50
Fixes the HIGH finding from the Contra QA below (a match never ended). The original game ends a match through map scripts that pop the Victorious/Defeat window for the local player; with a frozen `-connect` client those scripts only run on the server, so nothing reached the players.
- **Server** (`NetServerManager::checkMatchOutcome`, every 15 frames after the logic tick): per slot `TheVictoryConditions->hasSinglePlayerBeenDefeated` (the game's own rule, default "no buildings"). A newly defeated human gets `MatchResult{Eliminated}` at once. The match is over when no human is alive, or all survivors are mutual allies (same test as `VictoryConditions::multipleAlliancesExist`). Then every slot gets its outcome: Victory for the surviving alliance (including allies eliminated earlier), Defeat for the rest, Ended for spectators; logs `[NetServer] MATCH END at frame=N: ...; winners: ...`. The world keeps running for `MATCH_END_LINGER_SEC` (20 s, or 2 s after every client left), then the dedicated loop exits normally (`[Dedicated] Match over ...`, `Completed`). A client that reconnects after elimination/end gets its result again.
- **Wire (v15):** `MatchResult` = type 8, S->C lane 0: u8 outcome (1 Victory, 2 Defeat, 3 Eliminated, 4 Ended), u32 serverFrame, u8-length winners (<=200 bytes). Strict parser (None/out-of-range -> InvalidFieldValue, truncation at every length, trailing bytes). `PauseNotice::Defeated = 5`. v14 clients/servers are rejected by the version check.
- **Client** (`netClientUpdateMatchResult` in `GameEngine.cpp`): shows the original windows - `Menus/Victorious.wnd` ("YOU ARE VICTORIOUS"), `Menus/Defeat.wnd`, `Menus/LocalDefeat.wnd` (eliminated, closes after 10 s, keep watching), `Menus/ObserverQuit.wnd` (spectator) - plus a chat line with the winners; on a finished match disables input like `ScriptActions::doDisableInput` and quits cleanly after 12 s (`exitCode=0`). No score screen (the client has no score data). TestApi `state.summary.netMatchOutcome`.
- **Pause:** defeated players can no longer pause (`PAUSE refused: "X" was defeated`, client "Defeated players cannot pause the game."); unpausing stays allowed. No pause requests after the match end.
- **Verified live** (`build/match-logs/qa-claude-matchend-20261217/`, vanilla Twilight Flame, QA exe, two GUI clients via TestApi; a player is defeated by selling the CC with the real `Command_Sell` button):
  - T1 `human:usa@1,human:china@2`: Host sells CC -> f525 `MATCH END ... winners: Bob`, Host outcome 2 with "YOU ARE DEFEATED" banner, Bob outcome 1 with "YOU ARE VICTORIOUS"; both clients left at +12 s with exitCode=0, server `Completed` at 29.6 s wall.
  - T2 co-op `human:usa@1,human:china@1,ai_hard:gla@2`: Host sells -> Eliminated (LocalDefeat banner, match continues, Bob outcome 0); Host Shift+P refused (notice 5). Bob sells at f1320 -> `all humans defeated; winners: AI (GLA)`, both Defeat; clean shutdown.
  - T3: headless Bob wins (outcome 1), spectator stub `-slot 100` gets Ended (4); clean shutdown.
  - Builds ship + QA exit 0, `net_protocol_tests` ALL PASS (new v15 block). Script asserts bumped to `protocol=v15`.
- Not tested: co-op human **victory** against AI (same code path as T1's victory), reconnect after elimination, Contra.
- **Packages at `2d8984d` (Protocol v15):** `build/ship/ZeroHour-Coop-Friend-2d8984d.zip` (7.4 MB, sha256 80B8D95F6C5EF0EA...) and `build/ship/ZeroHour-Debian-Server-2d8984d.tar.gz` (113.3 MB); both contain the ship exe byte-identical to the build. Older packages (v14 `00e057b` and before) cannot connect to a v15 server. **VDS not redeployed.**
- Low (pre-existing, seen here): the replicated "has been Defeated" chat line has no player name (server-side human players have an empty display name).

## Contra X desktop QA â Claude, 2026-12-17 00:58-01:13, build `00e057b` (QA exe)
Setup: `scripts/mod-stage.ps1 -Mod 'GLM\Contra\10.0.2 Beta 2 Patch 1'` -> `%LOCALAPPDATA%\ZeroHourCoop\ModStage\76ef7a722162` (12 archives). Server `-dedicated -mod <stage> -map "Twilight Flame Small" -players human:usa_airforce@1,ai_hard:gla_toxin@2 -seed 42` (QA exe, TestApi 9100); PC GUI client `-mod <stage> -connect` (TestApi 9101). Logs `build/match-logs/qa-claude-contra-20261217/`.
- **PASS:** `[ModHash] archives=12 fingerprint=9DBD6D9A` (same as v13 runs), mapCRC 0xF8040A94, dataHash 0x756A24C4. Contra UI renders (title "Contra X Beta 2 Patch 1", Contra control bar, Air Force CC/dozer `AirF_*` templates). Dozer command bar lists the 13 `AirF_Command_Construct*` buttons with correct RESTRICTED/AVAILABLE prerequisites. Power plant + barracks placed via real control-bar buttons (`1049` accepted). Hard Toxin rush (f~9000-14700: tunnel defenders, technicals, toxin tractor) destroyed CC/dozer/barracks; client stayed up through the whole fight (C1 fix holds in Contra), **0 hash mismatches, 0 resyncs, 0 decode errors**, 7530 snapshots. Combat FX visible (toxin clouds, muzzle flashes, burning "Building 76%"). Barracks death spawned 6 Rangers (Contra behaviour). Pause in Contra: Shift+P froze at f14707 with banner, unpause countdown, "Game resumed".
- **HIGH â no end-of-match handling (not Contra-specific). â FIXED 2026-12-17 (Protocol v15), see section above.** After the only human was defeated (client chat "has been Defeated", $0, 0 buildings) nothing happened: no defeat/score screen on the client, server kept simulating (would run to `-ticks`), no log line. `DedicatedServer.cpp`/`NetServerManager.cpp`/`NetProtocol.h`/`NetClient.cpp` contain no victory/defeat/game-over logic at all. Needed before release: server detects all-humans-defeated / all-enemies-defeated, broadcasts a match result, clients show the original victory/defeat flow (score screen or "continue observing"), server exits or returns to lobby.
- **MEDIUM â periodic server tick spikes in Contra.** Roughly one ~140 ms tick every 300 frames (10 s) from f~10200 on, peaks 331-389 ms around f8700-9900 during the AI build-up; 32 overruns total, avg tick 1.3-4.7 ms. The vanilla 1v1/2v1 runs today had 0 overruns. Likely the same pathfinding/AI hotspot as open bug #5 but much more frequent with Contra's bigger AI; not profiled yet. Players would feel it as a short hitch every ~10 s.
- **LOW â a defeated player can still pause** (pause accepted at f14707 after defeat). Suggest refusing pauses from defeated players (treat like spectators).
- Note (TestApi only): `objects.list mine=true` returned ~30 `GenericDebris` objects with 0/0 hp after the CC died.
- Not covered: Air Force general powers (lost CC before rank 1 points could be used), 2 humans on Contra, other Contra generals, addons.

## C1 fix + Dota-style match pause (Protocol v14) â Claude, 2026-12-17 00:00-00:16
**C1 fixed.** `PartitionManager::update` no longer queues collision pairs on `-connect` clients (`m_connectAddr` set): the server owns damage, detonation, crushing and crate pickup, so the frozen client must not run `onCollide` on mirrored objects. Cell/shroud maintenance (`friend_updateCellsTouched`, pending undo-reveal queue) is unchanged. Belt-and-braces: `DumbProjectileBehavior::projectileHandleCollision` and `MissileAIUpdate::projectileHandleCollision` now treat a projectile with no detonation weapon as inert instead of dereferencing null. Verified: hard China AI attack on Twilight Flame (`build/match-logs/qa-claude-pause-20261217/`), my base with Patriot + 4 Missile Defenders + 2 Rangers; client watched for 150 s of combat to frame 13,983 (old crash at 11,562; my owned-object count spiked 12 -> 35 at f10,979, most likely Patriot/Missile Defender missiles in flight), no ExitDiag, 0 hash mismatches, server 0 overruns. Not yet re-checked: combat animations (item 2) and promotions/XP (item 5) by eye.

**Match pause (new, Protocol v14).** Rules, all server-owned (`NetServerManager.cpp`, "Dota-style match pause"):
- Any connected player (not a spectator) can pause with **Shift+P** (existing `TOGGLE_PAUSE_ALT`; observer `P` binding also routes to the server). 3 pauses per player per match (`MAX_PAUSES_PER_PLAYER`).
- The pauser can unpause at any time; others after **30 s** (`UNPAUSE_LOCK_SEC`), or at once if the pauser disconnected. Unpausing starts a **3 s** countdown; pausing during the countdown cancels it (costs a pause).
- Safety: auto-resume after **5 min** (`AUTO_RESUME_SEC`) or when no player is connected.
- While paused/resuming the dedicated loop keeps polling at 30 Hz but skips the logic tick and snapshot send, and the pacer target keeps moving, so resume does not "catch up". Gameplay `UserCmd`s get `RejectReason::Paused` (13); selection/hotkey-squad messages 1001-1035 stay allowed and are queued (dropping them would desync the server selection). A client joining a paused match gets the state at once.
- Wire: `PauseRequest` (6, C->S, lane 0, u8 action) and `PauseState` (7, S->C, lane 0: phase, bySlot, serverFrame, pausedMs, unpauseLockMs, resumeInMs, autoResumeMs, pausesLeft for the receiver, notice, byName). Strict parsing; new `net_protocol_tests` block (round trip, truncation at every length, bad enums, trailing bytes, oversize name, allowed-while-paused range).
- Client: mirrors the server state with `GameLogic::setGamePaused(paused, music=FALSE, input=FALSE)` (drawables, particles, sound and proxy playback freeze; camera and UI stay live), holds back orders with "The game is paused - orders are not accepted.", shows a top-centre banner ("GAME PAUSED m:ss", who paused, unpause/lock/auto-resume timers, "RESUMING IN n") and chat-line notices. Headless stub script verbs `pause`/`unpause`. TestApi: `state.summary` adds `netPausePhase/netPauseBy/netPausesLeft/netPauseNotice`; `server.summary` adds `pausePhase/pauseBySlot` and per-slot `pausesUsed`.
- Verified live (2 humans: GUI "Host" via TestApi `key.press SHIFT+P`, headless "Bot" script, + hard AI): pause freezes server frame and client render frame (snapshots stop), banner + message visible; selection accepted / queue-unit held back while paused; Bot unpause during lock refused (notice 2), accepted after lock; pauser unpause immediate; countdown 3 s each time; Bot used 3 pauses; Bot disconnected while holding a pause -> Host unpaused at 29.2 s; the owner's 4th pause refused (notice 1); spectator refused (notice 3); 0 server overruns across 9 pauses. Not tested: 5-minute auto-resume, reconnect during a pause, pause on the VM/RDP, with real lag.
- Builds: ship `build/win32-netcode/.../generalszh.exe` and QA `build/win32-netcode-qa/.../generalszh.exe` rebuilt 2026-12-17 00:03; `net_protocol_tests` ALL PASS. Friend ZIP / Debian tarball NOT rebuilt (still `a545b94`, v13: incompatible with a v14 server). Script asserts bumped to `protocol=v14`.
- **Follow-up 2026-12-17 00:20-00:35 (Claude):** (a) **Bug found+fixed: rejoin during a pause showed an empty world** (client got PauseState but no snapshot until resume, renderFrame=-1). Dedicated loop now sends a full snapshot of the frozen frame every 0.5 s while paused, only to clients with no acked baseline (`sendSnapshots(frame, onlyWithoutBaseline)`, `anyClientWithoutBaseline()`). Retest: rejoined during Bot's pause -> 1 full snapshot, frame 592, own CC+dozer and 8 proxies, banner "GAME PAUSED ... Paused by Bot - you can unpause in 16 s"; resume continued normally. (b) **5-minute auto-resume PASS:** `PAUSE resume countdown 3s ... by=server (pause time limit)`, `PAUSE ended ... after 303.0s`; rejoined client then caught up, 0 hash mismatches. (c) **C1 rechecked on the new build:** hard China attack (Battlemasters, Tank Hunters, Red Guard) at f9,300+ vs Patriot + 4 Missile Defenders + 5 Rangers; client survived. **Item 2 combat anims PASS by eye** (turret aim, muzzle flash, burning/damaged power plant, infantry poses). **Item 5 promotions PASS:** Missile Defender 236 promoted, client vet=1 xp=100 == server vet=1 xp=100. Logs `build/match-logs/qa-claude-pause2-20261217/`, `qa-claude-pause3-20261217/`.
- **Friend ZIP rebuilt for v14:** `build/ship/ZeroHour-Coop-Friend-98482e4.zip` (7.4 MB) â superseded by the repackage after the rejoin-fix commit (see next line). Debian server tarball NOT rebuilt. Still untested: pause on the VM over RDP / with real lag.
- **Packages at `00e057b` (2026-12-17 00:33-00:40):** `build/ship/ZeroHour-Coop-Friend-00e057b.zip` (7.4 MB, sha256 18155F4511DF878C...) and `build/ship/ZeroHour-Debian-Server-00e057b.tar.gz` (113.3 MB; `bundle/bin/generalszh.exe` byte-identical to the ship build). Both Protocol v14; v13 packages (`a545b94` and older) cannot join a v14 server and vice versa. **The VDS itself is NOT redeployed** (no VDS access from this session): copy the tarball to the VDS and redeploy per `docs/DEBIAN_VDS_SERVER.md`.
- **2-PC pause over RDP PASS (00:44-00:47):** server = QA exe on PC <host-pc>:8088, `human:usa@1,human:china@1,ai_hard:china@2`, seed 42. PC = QA client "Host" (TestApi). VM <test-vm> = **fresh `00e057b` friend ZIP** in `C:\QA6\pkg` (copied over RDP clipboard; hash matched), real keyboard/mouse via RDP. VM Shift+P paused at f1000 (banner + "You paused the game (2 pauses left)"); PC frozen at the same frame; PC early unpause refused (notice 2); VM (pauser) unpaused -> "RESUMING IN 2" -> "Game resumed". PC paused at f1222 -> VM sees "Host paused the game", lock countdown "you can unpause in 28 s"; VM early unpause refused ("Only Host can unpause for another 29 seconds"); after the lock VM unpaused ("unpaused after lock"). 0 overruns. Logs `build/match-logs/qa-claude-vmpause-20261217/`.
  - Observation (low): 2 of 5 synthetic Shift+P taps sent through RDP never reached the server (third retry worked; no client-side gating in `netClientTogglePause`). Likely a too-short synthetic key tap over RDP; Host should confirm with a real keyboard that one press is always enough.
  - Limitation (low): selecting units while paused is sent and accepted (1001/1003), but the frozen client shows the selection only after resume, so you cannot see what you selected during a pause.
- Side note (low, unexplained): once, right after load, the client's quit menu (QuitNoSave) was open with nothing pressed but Shift+P; a second Shift+P did not open it. Probably focus/close-event related (see "closing the window opens the quit menu").

## Combat / powers QA vs hard AI â Claude (QA only), 2026-12-16 23:33-23:42, build `a545b94` (QA exe)
Setup: QA server `human:usa@1,ai_hard:china@2`, Tournament Desert seed 42, PC client driven by TestApi (scripts in the QA scratchpad: `zt.ps1` NDJSON client, `bot.ps1` build/train helpers). Logs `build/match-logs/qa-claude-combat-20261216/`.
- **C1 (CRITICAL) Client crash during the AI's first attack. â FIXED 2026-12-17, see section above.** Client `-connect` process died: `[ExitDiag] path=exception code=0xc0000005 address=0083DB1A base=00630000 frame=11562 phase=logic` (`client-pc.err.log`). RVA 0x20DB1A resolved with dbghelp against `build/win32-netcode-qa/GeneralsMD/Release/generalszh.pdb`: `WeaponTemplate::shouldProjectileCollideWith+0x4A`, `Weapon.cpp:699` (`getDamageType()` read through a null/invalid `this`). Only callers: `DumbProjectileBehavior::projectileHandleCollision` (`DumbProjectileBehavior.cpp:474`) and `MissileAIUpdate::projectileHandleCollision` (`MissileAIUpdate.cpp:329`), both dereference `m_detonationWeaponTmpl` unguarded. Most likely: a server-mirrored projectile proxy on the frozen client never went through `projectileFireAtObjectOrPosition`, so `m_detonationWeaponTmpl` is null, but client-side physics still runs collision callbacks. Context: ~16 USA objects (Rangers, Missile Defenders, Patriot, base) vs hard China AI wave (Gattling tanks + others); server frame 12000 logged one 37.6 ms overrun (only one), client was disconnected (`Connection dropped`), server and AI carried on and wiped the USA base. Suggested direction (fixer's call): on `-connect` clients skip projectile collision/detonation (server owns damage) or null-guard `m_detonationWeaponTmpl` in both callers; add a regression that mirrors an in-flight missile/dumb projectile into a client and lets it hit a non-target object. This is the first real combat test on the desktop client; Run 3 had no combat.
- **Item 9 General's powers PASS (partial):** Rank 1 point spent on Spy Drone via `GeneralsExpPoints.wnd:ButtonRank1Number2` -> server `1044` OK, points 1 -> 0; CC button `Command_SpyDrone` appeared; cast -> `1041` OK, drone object 183 at same position on client and server (z 129), shroud cleared around it on screen and minimap. Spy Satellite Scan on China CC -> `1041` OK, client then saw ChinaBunker, GattlingCannon, 2 Gattling tanks it had not seen before.
- Items 2 (combat anims) and 5 (promotions/XP) NOT completed: blocked by C1.
- TestApi note L4: `ui.hitTest`/`commandBar.get` report `hitTarget=world` for RESTRICTED (greyed) buttons, but a real click there sends nothing (verified: no message, dozer stays). The report is misleading, not a fall-through.

## Manual 2-PC QA â Claude (QA only), 2026-12-16 23:15-23:31, build `a545b94`
Setup: dedicated server = QA exe (`build/win32-netcode-qa`, `-testApi 9100`) on PC <host-pc>:8088, Tournament Desert seed 42, `human:usa@1,human:china@2`. PC client = QA exe (`-testApi 9101`), driven by a PowerShell NDJSON client (no Node on this PC). VM client = **shipped friend ZIP** `a545b94` (unpacked fresh to `C:\QA5` on the VM, `mstsc /v:<test-vm>`), real OS mouse via RDP. Logs `build/match-logs/<test-token>/`; VM log `C:\QA5\client-vm.log` on the VM. Server whole run: 18600 frames, overruns=0, avg 0.08 ms, max 0.23 ms.
- **B5 PASS.** VM has no system x86 runtime (`SysWOW64\msvcp140.dll` absent, no `VC\Runtimes\x86` key). ZIP hash matches host (`002D6AE4E0CA1AB5`), 21 files. `ZeroHourCoopLauncher.exe --self-test`: `PASS Mode=Friend GameDir=OK Mods=2 LocalLobby=OK VCx86=True`. Shipped `generalszh.exe` started, handshake accepted, played 10 min, exit 0 with `hashChecks=620 hashMismatches=0 resyncs=0`. Note: self-test pops a Windows Firewall prompt for the launcher (LocalLobby listener); cancelled, joining still worked. Mention in README that the prompt is only needed for hosting.
- **B1 PASS with real OS input (ship exe on VM).** Deselect, select dozer, click Reactor icon with no delay, place: server got 1003, 1001, 1049; no 1068/1043.
- **B6a PASS (China).** Finished China Nuclear Reactor on the VM: full health, only the normal cooling-tower steam, no flames (RDP resolution is low).
- **B6b PASS visually** on the PC client: red footprint shows while placing on the Command Center ("obstacles in the way"), and is gone right after right-click cancel.
- **B2 PASS for real:** killed the PC client and relaunched instantly; server `Replacing stale connection ... on slot=0`, accepted.
- **Item 7 spectator PASS:** `-spectate 1` window shows China's base; client objects = server China objects, no enemy objects, `hashMismatches=0`.
- **Lag (receive-side only, `-netlag 200 -netloss 1` on the PC client for ~3 min):** isolation held â VM slot stayed 15 snaps/s, 0 full snapshots, server overruns 0; lagged client 0 mismatches/resyncs (`hashChecks=164`, exit 0). Dozer order: server ACCEPT after 34 ms, client shows money/queue change after ~230 ms; no local feedback before the server confirms (with 200 ms one-way lag the click feels dead for ~0.2 s). Not tested: send-side lag, jitter, reorder (needs GNS `FakePacketLag_Send`/`FakePacketJitter_*` wiring).
- **B3 likely a QA-tool artifact, recommend downgrade to "not reproduced".** Today the PC client was minimized by the computer-use screenshot tool (it hides windows of non-granted apps); while minimized the whole client loop stops (no logs, no TestApi replies, ~0 CPU), and after restore it caught up with 0 resyncs/mismatches. In background (not minimized) it keeps rendering at 120 fps. The 12-15 "frozen" window was most likely this hiding, not a render bug.
**New findings (low):**
- **L1 Spectator can open Surrender.** ESC menu in a `-spectate` client offers SURRENDER; confirming sends msgType 1093 (`b:1`). Server silently drops it (no ACCEPT, no REJECT log, `rejectedCmds=0`), China unaffected. Hide Surrender for spectators and log/reject spectator commands server-side.
- **L2 Minimized client = full stall.** Native-like, but in net mode the server then sends 2 full snapshots/s to that slot (342 fulls in ~3 min here). Fine for 2 players; consider pausing full fallback for an unacking slot after N seconds.
- **L3 TestApi:** `world.click` with `lookAt=true` computes the screen point before the camera moves (click misses); `capture.png` saved the file but replied "wait timed out" and ignored `path` (file went to the user data folder). Background windowed client edge-scrolls toward the real OS cursor, so automated runs should park the cursor over the window (vanilla windowed behaviour).
- Window close (X / CloseMainWindow) opens the in-game quit menu instead of closing â native behaviour, explains the "ignored close" on 12-15.
Still untested: combat animations (2), promotions/XP (5), General's powers (9), Debian VDS (10), send-side lag/jitter.

## QA review of Run 3 â Claude (QA only), 2026-12-16
Checked `build/qa-2026-12-16_17-49-31/report.json` against the claims: 16/16 PASS confirmed, details match (B1 delays 0/1/2/5/10 all `hitTarget=ui`, `fellThrough=false`; B1-hold 4/4; QA-4 `DISABLED_UNDERPOWERED` on client and server; QA-8 text seen). Ship exe `a545b94` refuses `-testApi` ("compiled without RTS_TEST_API"); friend ZIP has 8 VC++ x86 DLLs. Accepted as automated evidence, with these gaps still open (not FAILs, but not covered by Run 3):
- **Tested exe != shipped exe.** Run 3 used `build/win32-netcode-qa` (RTS_TEST_API, 6917120 B); friends get the 6810112 B non-test build. Need at least one manual desktop smoke on the ship exe.
- **B1 is verified only for engine-injected input** (`Win32Mouse` queue). Original report used OS-level input; confirm once with a physical mouse. QA-B1-empty delay 0 click is absorbed by `CenterBackground` (no fall-through, but the click is lost) â acceptable if vanilla does the same; compare.
- **B3 original freeze (>12 min, never recovered) is NOT reproduced.** Run 2 logged a real `D3DERR_DEVICELOST` that recovered in 0.73 s; QA-B3 (20x `M`) never triggered device loss, so it does not test recovery. Hypothesis: in the 12-15 run the PC had an `mstsc` RDP window to the VM in front of the game, i.e. a device-loss trigger where `Reset_Device` may never succeed. Add a scenario that forces device loss and requires `presented` to resume: minimize/restore, alt-tab from fullscreen, Win+L lock/unlock, open/close an RDP client window in front, display mode change.
- **Third-party `d3d8.dll` (GenTool, 3.8 MB) is in the Steam ZH folder but was not loaded** because the exe runs from outside the game dir (DLL search uses the exe dir, not CWD). If the launcher or a friend puts `generalszh.exe` into the game folder, GenTool will load; test that layout once.
- **B6a checked `AmericaPowerPlant`, but the flames were seen on China Nuclear Reactor**; repeat with the China reactor. B6b decal is state-only, visual check outstanding.
- **QA-6 rejoin covers only 2 owned objects**; repeat mid-game with a base, units in production and XP > 0.
- **No network impairment yet.** All runs at localhost ~0 ms. The design goal is 100-200 ms ping + jitter with a bad connection hurting only that player. Client has only `-netlag`/`-netloss` on receive side, fixed lag. Bundled GNS supports send/recv lag, jitter (`FakePacketJitter_*`), reorder and dup. Needed: per-client profiles (LAN / 100 msÂ±10 / 200 msÂ±40 1% loss / 300 msÂ±100 3% / 1 s spikes) and an isolation test: same seed with 1-3 clients on the bad profile; good players' server overruns, click->ACCEPT latency, snapshot rate, delayTicks and mismatches must equal the all-LAN baseline. Risk points to watch: per-client full-snapshot fallback cost in the shared tick (64-entry ring â 4.3 s at 15 Hz), uncapped `SnapshotAck{0}` resync requests, ignored send failures on a full reliable buffer.
- **B5** clean-VM run still outstanding (VM <clean-vm> was unreachable at the time of this review).

## Desktop QA 1v1 â Claude (QA only), 2026-12-15, Protocol v13 build `bbcc8f9`
QA role only: no code changed (one trial fix in `NetServerManager.cpp` was reverted at the owner's request; fixes are for the fixer agent).
Setup: dedicated server on the host PC (`-dedicated -map "maps\tournament desert\tournament desert.map" -players human:usa@1,human:china@2 -seed 42 -ticks 108000 -port 8088 -startTimeout 1800`), PC client USA slot 0 (engine player 2, 120 FPS / 30 Hz logic, `-renderDiag`), VMware Windows VM client China slot 1 (engine player 3, ~30 FPS, friend package `ZeroHour-Coop-Friend-bbcc8f9.zip`, exe sha256 prefix `a989996c05f43b48` = repo Release exe) over LAN `<host-pc>:8088`. Logs: `build/match-logs/qa-1v1-20261215/` (`server.out.log`, `client-pc.out.log` = frozen client, `client-pc2.out.log` = rejoined client, `client-pc-fast.out.log` = B2). VM client ran without log capture. Match ended ~frame 61138 when the PC rebooted 2026-12-16 17:58 (not a game fault); no client exited gracefully, so no `[NetClient] Summary` hash totals were captured.
Input caveat: driven by synthetic Win32 input (SetCursorPos + mouse_event/keybd_event with scancodes), not a physical mouse. B1 must be re-confirmed with a real mouse before fixing.

**PASS (desktop, both clients):** checklist 1 (map/base/command bar both PCs); 3 (one Dozer click = 1 dozer, $1000, one `[UnitQueue] quantity=1` + one `[UnitSpawn]`; China Red Guard = quantity 2 for $300 = native batch; 4 Rangers queued = 4 spawned, $900); 6 (rejoin into running match twice, frames 4163 and 26013, full snapshot, base intact); 8 visuals (rally line, pole, "Barracks rally point set" immediately on both sides); building placement, hotkeys R/B/G; sell reactor refunds $400 of $800 and prerequisite greying (reactor-dependent buildings greyed) mirrors on client. Server over the whole match: overruns=0, ~0.08-0.1 ms avg tick, snapshot bw 0.5-0.8 KB/s per client, no mismatch/resync/decode errors logged.
**NOT tested:** 2 (combat anims), 4 (powered buildings dark on outage), 5 (promotions/XP), 7 (spectator window), 9 (General's powers), 10 (VDS).

**New bugs (for the fixer; severity = QA estimate):**
- **B1 (high) Command-bar clicks fall through to the world.** Right after selecting a building/dozer, the first click(s) on a command-bar button are treated as world clicks; no tooltip shows for a moment. Evidence: PC, Barracks selected, click on Ranger icon -> server `ACCEPT player=2 msgType=1043` (SET_RALLY_POINT) x2, nothing queued, money unchanged $7600; same icon clicked again later -> 1047 (queue) OK. VM: two clicks on China Reactor build icon -> `MSG_DO_MOVETO` (1068) for the dozer. Sell button on reactor: two clicks produced no message at all. Suspect control-bar rebuild / `markUIDirty()` timing in `ClientSnapshotApplier.cpp` (~559/758/839/843) leaving the window/gadget layer not hit-testable for some frames after selection; compare with vanilla before fixing. Repro: select Barracks, within ~0.5 s click a unit icon; watch server log for 1043 instead of 1047.
- **B2 (medium) Fast rejoin rejected.** Client killed and relaunched 16 ms later: `Handshake rejected: requested slot 0 already taken`, exit 1, no retry, `handshakeAccepted=0` (`client-pc-fast.out.log`). Server only noticed `Connection dropped` ~25 s later. Crash-and-relaunch (or launcher "Rejoin") within the timeout window fails. Options: let a handshake with the same player name/slot take over the stale connection, or client retries with backoff for ~30 s.
- **B3 (high) PC client stopped drawing, logic alive.** At game time 00:16:05, right after pressing `M` (Patriot hotkey) while Patriot was prerequisite-locked (reactor just sold), the window froze for >12 min; after minimize/restore it was black. Meanwhile `logicHz=30`, acks continued, `[RenderDiag]` normal (dev=1, 120 fps, objs=20), server accepted later commands; `CloseMainWindow` ignored for 15 s with Responding=True; killed (pid 19272, `client-pc.out.log`). Repro attempt (sell reactor, press M) interrupted by the reboot â NOT yet reproduced. Note: Steam ZH folder contains a third-party `d3d8.dll` (3.8 MB, likely GenTool) that may be involved; test with and without it.
- **B4 (medium) ESC menu pauses local client.** Opening the in-game ESC menu sets client `logicHz=0`; `delayTicks` grew to 1636 (~55 s behind) while server kept simulating; closing the menu catches up at once. Native MP does not pause the local view. Player returns to a stale view; risky with B3-like presentation issues.
- **B5 (low) Friend package needs VC++ x86 runtime.** Clean Windows VM: `MSVCP140.dll / MSVCP140_ATOMIC_WAIT.dll / VCRUNTIME140.dll not found`. README lists the prerequisite, but bundling app-local x86 DLLs (msvcp140, msvcp140_1/_2, msvcp140_atomic_wait, msvcp140_codecvt_ids, vcruntime140, concrt140) into the friend zip removes the step; copying them next to the exe worked.
- **B6 (low, compare vs vanilla) VM visuals.** After a failed placement ("obstacles in the way") the red invalid-footprint decal stayed on the ground near the Command Center until the next successful placement. Finished China Nuclear Reactor sometimes shows flames at full health. VM minimap area was black (may be VM GPU, unverified).

Testability gap: desktop QA by screen capture was slow and unreliable (cursor clipping, RDP cursor warp, no way to read UI state). Plan for an in-engine test API: `docs/QA_TEST_API_PLAN.md`.

## Open bugs (newest first)

8. **Contra X GLA tunnel guard crash, CTO2 2026-12-14 14:04.** Seed 42, `Twilight Flame Small`, `ai_hard:gla_demo@1,ai_hard:gla_stealth@2`, direct 12-archive Contra 10.0.2 Beta 2 Patch 1. Five other pairings completed 36000 frames (`build/contra-long-aogeBv`); Demolition vs Stealth reached 20700 (CRC 0x80D194F2) then failed before 21000. Reproduced 0xC0000005; matching PDB resolved RVA 0x39753B to AITNGuardOuterState::update+0xB, AITNGuard.cpp:506 accessing m_attackState. Fixed with dedicated-only STATE_SUCCESS when the substate is absent, consistent with ordinary guard. Pre-crash CRC unchanged; 36000 frames twice at 0x52598719 (`build/contra-long-aogeBv` and `build/contra-fixes-k2KNR8`). Extended net-contra-fixes.cjs to exercise the crash window. All 12 startup and power tests plus protocol passed. Post-fix 9000-frame vanilla CRCs match all three controls below.

WO-3/4 test fixture timing (resolved on fresh c566d71 run): script completion can precede f1800 by one 15 Hz snapshot; require the script completion line plus last frame >=1798 and validate rejoin/full-snapshot gap independently. No gameplay timing changed.

7. **WO-4 compatibility gap, 2026-12-14:** template IDs/names and map CRC alone missed changed mod bytes. Fixed: net-mode -mod archives now stream through a length-delimited fingerprint in actual override order during load. Mixed into existing v12 dataHash; no wire layout/ID change, unmodded hash unchanged. Both peers need updated builds for modded matches. Non-cryptographic compatibility check, not anti-cheat. Direct flat .gib folder supported for net-mode single-tier input without staged BIGs. Existing GUI staging remains for addons. `node scripts/net-mod-hash.cjs` passed all six checks (`build/mod-hash-jiVEbU`), including rejecting one-byte and priority differences, matching identical archives in different paths and staged BIG vs direct GIB. `ZH_TEST_DIRECT_GIB=1` with `node scripts/net-contra-fixes.cjs` passed 12/12 AI at frame 900 and Spy Satellite/Drone/Signal Mines, high-index timers, no hash mismatches (`build/contra-fixes-Jc5jrF`). ArmoredFury 900-frame AI-only startup passed. Protocol and vanilla solo smoke passed. Not a full-match or remote test.

6. **Enemy infantry stall (the owner, 2026-12-14 12:55):** âhis marines just got to the corner of the map and tried to climb a mountain, they couldn't they just stood thereâ. `build/match-logs/20261214-125121-gui-host` vanilla Tournament Desert, human:usa@1,ai_hard:usa_laser@2, seed 42. No infantry coordinates or orders recorded. Connected idle-seat control (`build/ai-route-M3KEJm/connected.log`, -fast -scopeDump 6602) had two Laser Rangers and four Missile Defenders in server_all_f6602, none in player 2 scope. Not a replay of the owner's 44 commands; stall NOT reproduced or excluded. The owner confirmed bottom-left at 13:15 and wants vanilla behavior, not revised tactics. Read-only inspection of installed MapsZH.big: Waypoint 17 (128,468) and 6 (133,681) near the southwest ridge; linked route names BackDoor2/BackDoor1 respectively in waypoint metadata. Both sit on level terrain, with a steep rise nearby west and south. No evidence yet that this group targeted either waypoint. Reproduced in idle-human seed 42 control. Temporary diagnostics at f1749 showed doMoveTeamTowardsNearest searching for Tech Buildings in CombatZone (both oil derricks outside), no target, move-to-null, then a near-origin attack-move. Script and state code unchanged from 47efd78. Removed temporary probes. `build/ai-route-kYBRCk`: 9004 ticks x seeds 42/12345/73 with tracing off, on and original occupancy loop: matching final CRCs per seed, 2832 paired once-per-second infantry samples identical, southwest movement flags while stationary for 11/11/15s. Not a retail side-by-side test, not proof of Contra X behavior. No gameplay fix applied. Protocol tests passed. Separate Node smoke failed preflight on GUI-written map path; match.json untouched.
1. **Launcher crash on the host PC, 2026-12-13 18:22.** WO-1 update 2026-12-14: the owner reports âokay launcher is goodâ; 125121-gui-host client0.log confirms 3301 snapshots, 220 checks, zero mismatches/resyncs/decode errors, exit 0. No desktop failure signature in this run. Separate WO-1 Node fallback failure reproduced: `Launcher preflight (settings): Use the map name, not a path.` GUI saves maps/<name>/<name>.map and omits fps. Node now accepts matching map pairs only, defaults missing fps to 120, and directs mod users to the GUI rather than silently loading vanilla. Current GUI-written vanilla match.json passed --check and --smoke without edits. CTO correction 23:30: the 18:25 log with `[RenderInit] usableDevices=0` came from CTO's own launcher test inside the isolated agent session (hidden desktop, no D3D), NOT from the host PC â ignore it as evidence. `Play Zero Hour.cmd` now always writes a readable UTF-8 `build/match-logs/launcher-last.log` (Node or PowerShell path), records the exit code and pauses, so the next desktop failure leaves evidence. Original note: `Play Zero Hour.cmd` failed and left no folder in `build/match-logs/`
   per initial report. Separate 18:25 log (13-25-07-533Z-23108): v9 server ready, client logged `[RenderInit] usableDevices=0` (ERROR_INVALID_D3D path), server exit masked it. Session origin unknown; not proof of the desktop cause. Node now saves per-match failure.txt on supervised match errors after collecting child logs. Concurrent CMD wrapper edits left untouched. No new desktop evidence at 21:28. Fixed a verified diagnostic gap: missing/invalid match.json, invalid settings, missing files and port allocation failures now produce failure.txt before spawning. If log storage is unavailable the console retains both errors. Cannot cover a wrapper that never starts Node.
2. **Animations missing in-window** (the owner, 2026-12-13 00:22). Anim hooks exist (W3DModelDraw speed from snapshot motion,
   turret joints, construction). Native W3D advances on FramePacer logic milliseconds (zero when halted/frozen), whereas proxy playback previously advanced on raw render time even during pauses. Clock and transient timers now hold while paused, retaining displayed samples. NetClient continues receiving; on resume the latest baseline applies and a gap over 10 ticks reanchors playback. Not evidence that unpaused graphical freezes are fixed. Previous binary generalszh_preclock10.exe retained. Protocol, lifecycle, production-input, spectator and reconnect regressions passed.
3. **1 build click -> 2 units** (the owner, 2026-12-13 00:22). Mitigated: server ignores duplicate clientSeq (be2cb20);
   production-ID sync (9ae0db7) in place. Still open at physical input layer. GadgetPushButton dispatches GBM_SELECTED on down OR up according to button flags. ControlBarCallback routes to processCommandUI. One activation emits one production message. Two repeat runs of the real -connect headless client from this shared emission point gave one dozer for one activation ($9000 left), two for two same-frame activations ($8000 left), with unique IDs and no extra commands. Does not test physical clicks, GUI callbacks or affordability gating. No debounce added. Prior exe preserved as generalszh_preinput10.exe.
4. **Enemy power shown wrong** (USA defence fired while shown underpowered). Protocol v10 now sends every player's production, consumption and temporary outage deadline by engine player index. Powered proxies use actual owner, not viewer. Network totals verified. With ZH_TEST_GRID_FIXTURE=1, node scripts/net-proxy-lifecycle.cjs passed independent owner, ally and opponent outages, repeated updates, initial outage, timer reset and recovery via synthetic grid snapshots applied to real proxies. Checks include drawable animation eligibility, not rendering. Default lifecycle and solo smoke passed. Prior executable generalszh_pregridtest10.exe retained.

5. **Observed 2026-12-13 18:42, instrumented 4v4:** v10 without dumps still logged 112 ticks over 33.33 ms in 10800 frames. 111 coincided with the audited run. Peak 282.311 ms at tick 10555. Not explained by dump I/O. Follow-up: 113 of 114 slow ticks spent over half their time in Pathfinder::processPathfindQueue, including 106 with a single request over budget. Cell limit is checked between requests. Do not truncate searches or alter request order: this would change native gameplay. Dedicated empty-ground fast path reduced cumulative above-budget time 24% in fast-mode comparisons, but some seeds had more small overruns. Fast-mode peak 259.466 ms. Paced 4v4 still reached 266.938 ms at frame 10555, down from 296.496 ms.

## CTO2 acceptance handoff â 2026-12-14, tested code c566d71 (not a release)

- WO-1: three consecutive headless launches and 10/10 launcher tests passed on this build. Only one historical desktop GUI run (`20261214-125121-gui-host`); three consecutive desktop launches not verified.
- WO-2: protocol, proxy/grid lifecycle, basics, promotions, grids, supply, production input, spectate and mod-hash checks passed. Visual comparison, physical clicks, sell/repair and remaining in-window checklist not certified. Logs `build/gate-c566d71-mdvOo4`.
- WO-3/4: corrected `net-contra-coop.cjs` exited 0 on a fresh ArmoredFury run, `build/contra-coop-zk0WPx`. 36060 frames in 1201.94 s; local slot 1 rejoined in 3534 ms. Host/friend/return checks 1202/59/1138, no mismatches/resyncs/decode errors. Maximum logged snapshot 31347 B, bandwidth sample 10.70 KB/s. Both clients idle; not a played match, a >64 KB fragmentation test or 2-PC ZeroTier evidence. All six Contra AI pairs completed 36000 frames on this build, five unchanged CRCs plus the fixed tunnel case. Eight-owner match: 200 checks with no mismatches. Team event audit (`build/team-events-a1Zpnd`): zero leaks across 8955/10524 hidden events, 115 instrumented tick overruns.
- WO-5: fresh network checks `build/network-gate-pkiyAw` via equivalent Node-driven engine runs: e2e, reconnect, 1800-frame clean and lossy snapshots (60/52 checks, no mismatches). Two vanilla soaks 0xEC5F888A, WS +5.62/+5.60%. 47efd78 vs c566d71: all ten retail replays fail at identical frames 110/111, no later parity claim. SHA-256 inventory for 11 local inputs in `build/gate-c566d71-mdvOo4/preflight.sha256`; no friend ZIP built or distributed, no tag. Official release-commit gate and CTO rerun outstanding.

## CTO2 automated checks â 2026-12-14, executable built from 4a3e20a source

- WO-3/4: `node scripts/net-contra-coop.cjs` local ArmoredFury two idle clients + Contra X Hard GLA; `build/contra-coop-ojOxZc` completed through tick 36060 on the pre-tunnel-fix build. Friend's final 15 Hz snapshot f1798; server accepted slot 1 at f1906, full baseline f1908. Both idle players lost their buildings by f7200, so elapsed network time is NOT a played 20-minute match. Initial runner expected exactly f1800 or later despite snapshot cadence. Original runner exited 1 on the f1800 assertion. Corrected `verify` passed the archived logs: host/friend/return checks 1202/59/1138, zero mismatches/resyncs/decode errors, host + return at f36060. Not a fresh runner pass.
- WO-5 preflight only; no tag, release ZIP or distribution. `docs/RELEASE_NOTES.md` is a draft. `build/gate-node-PUrh9q`: 10 launcher tests, proxy grid fixture, basics, promotions, spectator + rejoin, grids PASS. `build/network-gate-NANXAU`: native processes driven via Node equivalents (not PS1 execution) for e2e, reconnect, clean and 5% loss / 100 ms lag snapshots, 1800 ticks, 60/58 clean/lossy checks, zero mismatches. PowerShell Restricted unchanged.
- `build/parity-5IdzPy`: `-headless -replay` directly against repository replays with existing 47efd78 worktree build vs current. Same 10 filenames and failure frames (one 111, nine 110); both exit 1, NOT replay passes. Dedicated AI 9000 ticks seed 12345 pre-archive build vs current x2: identical on Tournament Desert 0xEC5F888A (current WS +5.63%, +5.64%), Twilight Flame 0xFCA8D3F8, Fallen Empire 0xDB244A28. ArmoredFury is mod-only, excluded from vanilla control.

## Regression gate (Antigravity, 2026-12-14 02:10, Protocol v12)
PowerShell + Node gate on current v12 `generalszh.exe` + `ZeroHourCoopLauncher.exe`:
- `net_protocol_tests.exe`: PASS (incl. v12 96-timer snapshot round-trip test for Contra X command centers)
- `node scripts/net-contra-fixes.cjs` (`cwd = Steam`, `-mod <staged Contra X>`): PASS â 12/12 Contra X AI generals survive & build past frame 900 (`usa` Cybernetic `bld=3`, `china` Flame `bld=2`, `gla` Assault `bld=2`, plus all 9 sub-generals `bld>=2`); AirForce casts `SpecialPowerSpySatellite` + `SpecialPowerSpyDrone` with 0 server crashes, `SpySatellite:1` + `SpyDroneCreate:1`, live cooldowns, and modules `#86`/`#94` replicating (`progress=255`); Flame China casts `SuperweaponSignalMines` vs Assault GLA AI (`bld>=2`), 0 rejects, 0 hash mismatches
- `node scripts/net-promotions.cjs`: PASS (Vanilla Rank 1 Spy Drone unlock+ready+cast+cooldown, USA combat XP `0 -> 12`, 0 hash mismatches)
- `ZH_TEST_GRID_FIXTURE=1 node scripts/net-proxy-lifecycle.cjs`: PASS (`selection & teams`, `grid recovery`, `general promotions`, `audit fixes`)
- `node scripts/net-basics.cjs` PASS (7/7), `node scripts/net-spectate.cjs` PASS (incl. `-connect -headless`), `node scripts/net-grids.cjs` PASS (v12), `node --test scripts/local-match.test.cjs` PASS (8/8, v12)
- `dedicated-soak.ps1` (9000 ticks x2): PASS (CRC `0xEC5F888A` match, +6.07% WS)
- `net-e2e.ps1` PASS, `net-reconnect.ps1` PASS (0 mismatches), `snapshot-test.ps1 -Ticks 1800` PASS (clean + 5% loss/100ms lag, 0 mismatches)

## Protocol v12 â Desktop Playtest Fixes (Special Powers, Mod AI Scripts & Decal Crash)
Fixes from the owner's real desktop playtests (`build/ship/ZeroHour-Coop-Friend-c98d774/logs/` + crash dumps `011334` / `011407`):
1. **Dedicated server crash on Spy Satellite / Spy Drone / decal special powers (`Core/GameEngine/Source/GameClient/RadiusDecal.cpp`):**
   - `RadiusDecalTemplate::createRadiusDecal()` unconditionally dereferenced `TheProjectedShadowManager->addDecal()` (and `ThePlayerList->getLocalPlayer()->getPlayerIndex()`), causing `0xC0000005` on the headless dedicated server whenever `DynamicShroudClearingRangeUpdate`, `ObjectCreationList` delivery decals, `DeliverPayloadAIUpdate`, `NeutronMissileUpdate`, or `SpectreGunshipUpdate` created a decal. Guarded `TheProjectedShadowManager` and `ThePlayerList->getLocalPlayer()`.
2. **Insane AI self-defeating at ~18â30s in Contra X (`ArchiveFileSystem.h/.cpp`, `BIGFileSystem.h/.cpp`, `FileSystem.h/.cpp`):**
   - Steam Zero Hour ships loose vanilla `Data\Scripts\SkirmishScripts.scb`, `MultiplayerScripts.scb`, and `Scripts.ini`, and `FileSystem::openFile()` previously checked `TheLocalFileSystem` before `TheArchiveFileSystem`, shadowing Contra X's 4.3 MB `SkirmishScripts.scb` inside `-mod`. Running vanilla skirmish scripts caused Cybernetic (`usa`), Flame (`china`), and Assault (`gla`) AIs to build zero structures and trigger defeat at frames ~513â553 (and broke scripts for all 9 other Contra X AIs too).
   - `ArchiveFileSystem` now tracks archives loaded via `BIGFileSystem::loadMods()`, clears `FileSystem`'s existence cache after `loadMods()`, and `FileSystem::openFile()` (read-only) / `getFileInfo()` prefer `-mod` archive entries over loose base-game files without touching Steam's install folder. Zero behavior change when `-mod` is not used.
3. **General's Special Skills fixes (`NetProtocol.h`, `SnapshotCodec.h`, `SpecialPowerModule.h/.cpp`, `NetServerManager.cpp`, `Player.h/.cpp`, `ControlBar*.cpp`, `CommandXlat.cpp`, `InGameUI.cpp`):**
   - Bumped `PROTOCOL_VERSION` 11 -> 12 and raised `MAX_POWER_TIMERS` 64 -> 256 (Contra X Command Centers have 94â97 `SpecialPowerModule`s; the old 64 cap silently truncated modules #65â#97, leaving GLA and late China/Boss powers stuck in local cooldown on clients).
   - Checked `m_mirrorActive` before `canDoSpecialPower()` in `SpecialPowerModule::isReady()` (and checked `sp->canDoSpecialPower()` for shared timers on the server in `NetServerManager.cpp`), so `StartsPaused = Yes` powers unlocked by upgrades on the server are clickable on frozen client proxies.
   - Added `Player::findMostReadyShortcutSpecialPowerForTemplate()` / `countReadyShortcutSpecialPowersForTemplate()` and wired all ControlBar/CommandXlat/InGameUI shortcut power lookups to exact `SpecialPowerTemplate` matching instead of `SpecialPowerType` enum lookup (fixes Contra X's heavy enum reuse across multiple distinct powers on the same CC/units and avoids hiding buttons when `readyFrame == UINT_MAX`).
   - Updated GUI launcher (`tools/CoopLauncher/MainWindow.cs` -> `ZeroHourCoopLauncher.exe`) and protocol assertions to v12.

## Windows GUI Launcher & GenLauncher Mod Support (Contra X)
- **Windows WPF GUI Launcher (`tools/CoopLauncher/` -> `build/launcher/ZeroHourCoopLauncher.exe`, 130 KB):**
  - Launch via `Zero Hour Launcher.cmd` (host/repo) or directly via `ZeroHourCoopLauncher.exe` inside the friend `.zip` (automatically opens on the **Join a Friend** tab when run standalone).
  - Features: dark tactical WPF UI (zero external installs, built-in Windows .NET Framework 4.8), automatic Steam Zero Hour & VC++ x86 detection, GenLauncher `GLM\` mod + addon/patch scanner, `BigMapScanner` reading `MapCache.ini` directly from `MapsZH.big` + mod `.gib` archives + user custom maps (384 multiplayer maps with Contra X active), player slot & team builder with presets and Contra X general names (`Cybernetic`, `Flame`, `Assault`, etc.), ZeroTier IP auto-detect + 1-click **Copy Invite** + **Build Friend .zip**, **Rejoin My Game** (co-op server stays alive if host window closes), **Open Spectator**, and **Live Logs** tab.
- **GenLauncher Mod / Contra X Support (`scripts/mod-stage.ps1` + `SystemHelper.StageMod`):**
  - Contra X `10.0.2 Beta 2 Patch 1` is pure `.gib` (`BIGF`) archives (no custom DLL/EXE hooks) and reuses the 12 standard `PlayerTemplate` names + standard Ranks 1â5 `Rank.ini`.
  - Because `BIGFileSystem::loadMods()` loads `-mod <dir>` with `overwrite=TRUE` in ascending alphabetical order (last file wins), our stager creates zero-copy NTFS hardlinks in reversed alphabetical order (`001_!ContraXBeta2_Window.big` ... `012_!!ContraXBeta2_Patch1.big`, then selected Addons/Patches) inside a manifest-cached folder (`%LOCALAPPDATA%\ZeroHourCoop\ModStage\<hash>`), preserving exact GenLauncher precedence (`!!Patch` > `!Base` > Vanilla) without modifying Steam Zero Hour and allowing concurrent server/client/spectator reads without file locks.
  - Headless verification: 2-human + Hard AI co-op on Contra map `maps\armoredfury\armoredfury.map` (`host-match.ps1` + unpacked friend zip `join-match.ps1` with empty `gameDir`), 600 frames v11, 20 hash checks, 0 mismatches, 0.33 ms/tick server avg. Both host and friends must select the exact same mod version (and same gameplay addons). In-window desktop QA pending.

## Protocol v11 â General Promotions, Headless Audio Fix & Friend Package
- **General Promotions (original Zero Hour parity):**
  - Bumped `PROTOCOL_VERSION` 10 -> 11 (`NetProtocol.h`) and replicated `skillPoints` (General XP) in `NetPlayerState` (`SnapshotCodec.h/.cpp`, `NetServerManager.cpp`, `ProgressionMirror.h`). Host and friends must both run v11.
  - `Player::refreshNetworkProgression()` (`Player.cpp`) now mirrors live `skillPoints` and `m_levelDown`/`m_levelUp` from `TheRankInfoStore` (so bottom HUD XP bar and `GeneralsExpPoints.wnd` fill smoothly on combat), suppresses fake `ControlBarArrow` fanfare on initial snapshot / mid-match reconnect while dirtying the UI once, and fires `onPlayerRankChanged` / `onPlayerSciencePurchasePointsChanged` on real rank-ups and point changes.
  - Fixed `Player::setRankLevel()` on the dedicated server to emit `EVA_GeneralLevelUp` ("You have been promoted") with `NetEventAudience::OWNER` targeting that player's index for **all** players (previously gated by `isLocalPlayer()`, which missed remote co-op friends).
  - Fixed `ControlBar.cpp` `getStarImage()` / `onPlayerRankChanged()` / `onPlayerSciencePurchasePointsChanged()` so spending 2+ saved points resets `m_lastFlashedAtPointValue` and future rank-ups always flash the Generals star and show `ControlBarArrow` cleanly, plus division-by-zero and `[0, 100]` clamps on `ProgressBarExperience`.
  - `ClientSnapshotApplier::applyObjects()` now marks `TheControlBar` dirty whenever an owned building/unit is created, destroyed, changes ownership, or finishes construction, so the right-side Special Power Shortcut Bar and tech-gated buttons update immediately.
- **Headless `-connect` Miles audio crash fix:** `MilesAudioManager::openDevice()` previously skipped `mss32.dll` for `-dedicated` and `-netclient -headless`, but not `-connect -headless`, causing `0xC0000005` in `mss32.dll` in headless/no-audio sessions (such as `net-spectate.cjs` `Engine` and `net-reconnect.ps1`). Guarded `!TheGlobalData->m_connectAddr.isEmpty()` under `m_headless`.
- **Friend install guide & launcher polish:** Added `docs/FRIEND_INSTALL_README.md` (plain-English setup for friends with Steam Zero Hour + ZeroTier and no source/Git/Node), embedded the full guide into `README.txt` inside `scripts/make-friend-package.ps1`, and upgraded `scripts/join-match.ps1` with Steam `libraryfolders.vdf` auto-detection, spaced player-name quoting, `.ExitCode` caching, and explicit missing VC++ x86 runtime hints.

## Desktop QA checklist for the owner (one session, ~15 min)
QA status 2026-12-15 (Claude, 2-PC LAN): 1 PASS, 3 PASS, 6 PASS (but see B2 fast rejoin), 8 visual PASS (audio not verified), 2/4/5/7/9/10 not tested. New bugs B1-B6 in the section above.
Start `Play Zero Hour.cmd` with `-renderDiag` not needed. If anything fails, send `build/match-logs/launcher-last.log` and the newest folder in `build/match-logs/`.
1. Game window opens with map, own base, command bar (bug 1).
2. Infantry walk/idle animations, tank turrets, defence firing animations (bug 2).
3. Train exactly one unit with one click -> exactly one unit and one charge (bug 3).
4. Sell/lose a power plant -> powered buildings go dark, rebuild -> recover; enemy power looks right (bug 4).
5. General Promotions: destroy enemy units/buildings -> XP bar fills on HUD & Generals Powers menu -> rank-up plays "You have been promoted" + flashes Generals star -> buy Rank 1/3/5 powers -> right-side Special Power Shortcut Bar updates immediately and cooldowns tick down.
6. Close the game window mid-match and rejoin with `-connect 127.0.0.1:PORT -name Host -slot 0 -win` (port is in the launcher console) -> rank, XP bar, purchased powers, and shortcut bar stay intact without fake promotion fanfare.
7. Spectator: second window with `-spectate 1` instead of `-slot 0` shows the AI's view.
8. Rally Points: select Barracks / War Factory -> right-click to set rally point -> blue connecting line, waypoint pucks, and rally pole appear immediately and audio confirmation plays.
9. General's Abilities & Contra X powers: cast USA Spy Drone & Spy Satellite (shroud clears around the drone/target), Particle Cannon / Spectre Gunship (beam/gunship can be steered mid-fire), Contra X GLA Sneak Attack & Laser Fence Support, and location-targeted abilities.
10. Debian `amd64` VDS: deploy `ZeroHour-Debian-Server-f9c3479.tar.gz`, open `http://<VDS-IP>:8088`, verify green **ONLINE** badge + latency in `ZeroHourCoopLauncher.exe` (**Join Friend / VDS**), start a match via **Remote Debian VDS Control**, and join with 2 PCs.

## CTO review 2026-12-14 (commits 8c53297, c98d774, 2cc8ec8)
- FileSystem / ArchiveFileSystem / BIGFileSystem mod priority: **approved** â only active when `-mod` archives are loaded; vanilla lookup order unchanged.
- RadiusDecal null guards (headless crash on Spy/General's powers): **approved**.
- Player.cpp special-power source lookup (ungated, both games): **accepted with note**. Evidence: `dedicated-soak` CRC 0xEC5F888A equals the Stage 1 baseline for that seed (AI vs AI 9000 frames incl. AI power use); replay-check base 47efd78 vs HEAD gives identical per-replay results. Caveat: retail 1.04 replays desync at frame ~110 on any VS2022 build (known since S1-05), so replay-check cannot cover later frames. Any further shared-logic change needs a matched AI-vs-AI CRC comparison base vs HEAD on 3 maps.
- tools/CoopLauncher (WPF, ~3.4k lines): not reviewed line-by-line; accepted on the owner's launch test (WO-1).

## Next steps (in order)
See `docs/CTO2_WORK_ORDERS.md` (WO-1 desktop launch, WO-2 in-window parity, WO-3 2-PC co-op, WO-4 Contra X, WO-5 release).
0. When the owner has time: desktop QA checklist above, then host a real co-op over ZeroTier with `Host Co-op.cmd` + the friend zip.
1. Continue autonomous checks without asking the owner between steps. Before archive change: 3/3 headless launches, protocol, 64 lifecycle cycles, gameplay, XP 0->12, grids, supply, local rejoin and 8-owner loopback (200 hash checks, no mismatches) passed; see `build/wo2-aAPmVC`. Corrected transport test and local preflight complete. Next: obtain desktop, visual and played two-PC ZeroTier evidence per CTO2_WORK_ORDERS.md, then CTO acceptance and release-commit gate before packaging/tagging. Need three consecutive verified clean desktop launches for WO-1; on failure correlate failure.txt and client0.log or pre-launch console output with bug 1. Host clarified at 13:27 that actual play is Contra X lobbies on Contra X maps. Do not tune for vanilla Tournament Desert; prioritize mod lobby/map evidence for bug 6. Node preflight fixed; headless passes do not count as GUI launches. Headless tests cannot validate desktop rendering. PowerShell scripts blocked by Restricted policy in agent session; full regression gate pending before merge. Continue independent production input audit meanwhile.
2. In-window QA: bugs 2-3 including unpaused movement and idle cycles, pause/resume at 30 and 120 FPS with -renderDiag, build/train/upgrade/powers. For one dozer click with -renderDiag correlate [UnitInput] -> [UnitOrder] in client log and [UnitQueue] -> [UnitSpawn] by producer/production ID on the server. Distinguish multiple activations from native multi-unit batches.
3. Desktop test requested 21:41; keep executable stable. Check powered objects in-window during plant loss and recovery (bug 4). Check spectator camera and fog in-window.
4. Paced verification complete. Hold further routing changes; desktop launch, animation, single-click production, power recovery and spectator visuals remain unverified. PowerShell regression gate pending. No ALLIES-only events in this fixture; do not infer universal coverage.

## Playtest fixes, Contra parity (2026-12-19, later)

- Mod GameData.ini now applies: it was parsed before the -mod archives were mounted, so Contra's camera
  limits (MaxCameraHeight 403 / Min 70) and GameData gameplay tunings were ignored on server and client.
- Random general: picked on the server with a real RNG from the original lobby list; lobbies send a fresh
  seed per match (was always 42).
- Client presentation: CommandSetUpgrade swaps (Contra Superweapon dozer after the path choice), stealth
  look from mirrored status bits, capture flash on the defector tick and on owner change, Supply Drop Zone
  countdown (OCLUpdate frames sent as two reserved PowerTimer ids), start camera uses default zoom/pitch.
- Air Force airfield no longer shows full on the client (parking is checked on the server).
- Launcher: one lobby answering on several adapters is listed once (instanceId + all local IPs).
- Stress test: Contra, Twilight Flame, 2 net clients + 6 hard AI, 150 ms lag + 2% loss, 9000 frames:
  server 5 ms/frame avg (25 ms max, 0 overruns), 24 KB/s per client at ~1000 entities, 0 hash
  mismatches, 0 resyncs.
- Launcher languages: English, Russian, Ukrainian, Kazakh (Options → Language, switches live, saved in
  launcher.json; first run follows Windows). Strings live in tools/CoopLauncher/Loc.cs.
- GenLauncher integration: any mod GenLauncher installed under GLM\<Mod>\<Version> is listed and playable;
  the addons/patches ticked in GenLauncher (.GenLauncherFolder\GenLauncherCfg.yaml: group IsSelected + version
  IsSelected + Installed, DependenceName = mod) are staged on top of the mod for the CLIENT only
  (SystemHelper.GetGenLauncherSelections / ResolveClientAddons). Checked the installed Contra addons: art/text
  only (Fog, Water incl. Water.ini + 2 map.ini water blocks, Extra Building Props); our netcode compares no INI
  CRC (only the unused GameSpy lobby does), so this cannot desync. Server stages the plain mod.
- Game language (Options → Game language, launcher.json "gameLanguage"): "" = as in GenLauncher (default),
  "english" = drop language patches, "russian" = Contra's "Russian language and Legacy hotkeys" patch.
  StageMod now mirrors GenLauncher: an addon archive with the same file name
  replaces the base one (the patch's empty !..._HotkeysOriginal_English.gib removes Contra's Data\Generals.str,
  which would otherwise override the Russian Data\English\Generals.csf). Vanilla ZH ships English only.
  v0.1.4 BUG: addons were staged INTO the -mod dir, so the mod fingerprint in the data hash differed from the
  server ("FATAL: Data hash mismatch"). Fixed: the mod is staged exactly as on the server and the addons go in a
  separate -clientMod dir, loaded after the fingerprint (BIGFileSystem::loadMods); a same-named client archive
  unloads the mod archive from the directory tree (GenLauncher replacement). Verified locally 2026-12-20: server
  plain Contra + client with Fog/Water/Props/Control Bar Pro/Russian -> dataHash 0x3B3DDBCF on both, match ran,
  Control Bar Pro HUD + full viewport shown, camera 1.5x.
- Contra [RANK] maps (user maps in Documents\...\Maps with map.ini defining objects, e.g. ParticleFXTestObject)
  failed with "Data hash mismatch": the server hashes ThingTemplates after loading the map, the client before.
  computeDataHash now skips map.ini templates (Overridable::isOverride). The client also finds a host's
  absolute user-map path by file name (+CRC) in its own map cache. Verified locally: [RANK] Pagasa Fortress
  ZH v1, Contra + client addons, hash 0xD1CA40EC both sides, match ran. Name fallback not live-tested
  (server also needs the exact cache path).
- Camera zoom-out (Options → Camera zoom-out, launcher.json "cameraScale" 1.0..2.0): launcher passes
  -cameraHeightScale; GameEngine multiplies MaxCameraHeight once, after the final (mod) GameData. Client-only.
  GenTool itself cannot load (it patches the original game.dat 1.04 in memory); most of its features are native here.
- Release pipeline: .github/workflows/coop-release.yml runs on every push to main of the public repo:
  builds win32-netcode (shared reusable-build-toolchain.yml), stamps the launcher as v<VERSION>.<run number>
  (tools/CoopLauncher/VERSION, via LAUNCHER_VERSION), packages the friend ZIP with -Public and publishes it
  as the latest release, which installed launchers pick up. "[skip release]" in the commit message skips it.
  Bump VERSION (e.g. 0.2) for a new series.
- Launcher auto-update from GitHub Releases (garystimber/garys-patch-cc-generals): checks the latest
  release tag on start, offers the update, downloads the .zip asset and replaces files after exit,
  keeping launcher.json and logs. Releases must be tagged vX.Y and carry the friend ZIP; LauncherVersion
  in MainWindow.cs is the installed version.
- Open: Strategy Center reportedly buildable without Rank 3 (Contra requires SCIENCE_Rank3; the server
  checks it in BuildAssistant::isPossibleToMakeUnit) - not reproduced yet.

## Gary's Patch v0.1 launcher + drop pause (2026-12-19)
- Launcher remade in the GenLauncher style ("Gary's Patch v0.1"): own local lobby opens on start (8 slots: Open/Closed/AI
  Easy/Medium/Hard, Random general, No team, Allow spectators, rename), "Find a lobby/server" tab (Online servers /
  Local network, Refresh), Options (nickname with original LAN rules, folder, resolution, VC++ x86, logs), CONNECTION LOST
  page with Reconnect. Self-test and 5 preview renders pass; one real Contra match vs AI played by the owner.
- Server: a player dropping out pauses the match for everyone; nobody may unpause for 120 s unless that player returns
  (then the 3 s resume countdown starts). Costs no pause; spectators/AI/defeated players do not trigger it. Tested
  headless (drop, refused unpause, rejoin resume, second drop, unpause accepted after 140 s).
- Client fixes: Exit Game now closes the net client (was ignored; owner confirmed). Net clients no longer run their own
  VictoryConditions (fog made enemies "defeated" and Diplomacy show Dead); the server owns eliminations.
- Not done: Diplomacy fix not yet seen in-window; enemy defeat status for other players is not sent to clients (shown
  Alive until the match ends); post-game statistics screen; color picker; server-side spectator enforcement; VDS
  manager.js `allowSpectators`/`random` untested (no node here) and not redeployed; auto-update.

## 64-bit, portability and CPU work (Claude, 2026-12-22)
The owner wants one codebase that runs on Windows x64, Linux and ARM Mac. This is the first part.

**CPU (32-bit, measured; Contra X, 448 units per army, one client).** Compare only runs from the same session: the PC itself was slower in the evening.
- Same session, old -> new build: 73.7 -> 88.6 fps with one army, 34.5 -> 44.8 with two. Earlier session: 45.9 -> 64 with two armies, 45 -> 58 with three.
- `WWLib/jobpool.*`: portable worker threads (half of the logical processors, 1 to 8; `ZH_THREADS=1` turns them off).
  Used for skinned meshes on the client and for encoding the snapshots of all clients on the server.
- Removed useless client work (threat/value maps), slow list searches (`processDestroyList`, particle systems), and turned on link-time optimization.
- 32-bit netcode builds can use 4 GB of memory (`/LARGEADDRESSAWARE`), tested with all memory below 2 GB taken.
- Still slow: pathfinding with 1000+ units piled up (server ticks of 50-200 ms). Direct3D submission stays on one thread.

**64-bit Windows build** (preset `win64-netcode`):
- Everything compiles and links. The dedicated server works: Contra X AI match to the end with a clean exit, and a match with two
  32-bit clients, a spectator and a reconnect, 0 hash mismatches. Speed is about the same as 32-bit, memory about 85 MB higher.
- The 64-bit **client does not run yet**: Windows has no 64-bit `d3d8.dll`, and Miles (audio) and Bink (video) are 32-bit DLLs.
- 32-bit and 64-bit servers end with different logic CRCs. This does not matter for server-authoritative play, but do not mix them in the
  original lockstep mode or when comparing replays.
- Fixed on the way: `mempool.h` overwrote its block links (crash at exit), 16-byte alignment in `GameMemory.cpp`, the 32-bit registry view,
  crash handlers without x86 assembly. A 64-bit crash log shows module+offset only; use the minidump.
- `WW3D2/d3dx8compat.cpp` replaces the D3DX8 functions that the game uses with portable code. Compared with the original library:
  math and format conversion equal, mipmaps, scaling and DXT within one step per channel. DXT3/5 blocks with the colors in reverse order
  differ on purpose (the old library decodes them unlike the hardware does).

**Next for Linux / ARM Mac:** compile the server on Linux (`long` is 64-bit there: `bittype.h`, `TARGA.h`; Windows API use in engine files),
then the client: a portable Direct3D 8 layer (candidate: DXVK, not tried), audio instead of Miles, FFmpeg instead of Bink, window and input.

## In-game music and fog of war (2026-12-21)
- **Music:** SkirmishScripts.scb plays `Game_<SIDE>_01..` for the <Local Player>'s side (observers: USA, unknown sides:
  GLA) and multiplayer scripts play `End_<Side>` / `End_<Side>_Failure` at the end. Scripts run only on the server (no local
  player there) and music is not forwarded, so the net client had silence. The client now does the same locally
  (`netClientUpdateMusic`: start after ~3 s, next track when the current one completes, cycle; end track on the result).
  Log `[NetMusic] Game_USA_01` ... `End_USA` verified in workshop; not checked by ear.
- **Fog:** the server ghost rule now follows `PartitionData::getShroudedStatus` like the original: with multiplayer.ini
  `UseShroud = No` the map starts explored and neutral immobile objects (civilian/tech buildings, oil derricks, supply
  docks, trees) show in the fog from the start, frozen as a ghost; enemy buildings only after they were seen clear; units
  never. Workshop (Contra): 745 objects on the client at start incl. SupplyDock x4, TechOilDerrick x2, civilian buildings;
  AI base hidden (0) until scouted (12), 2 building ghosts after the scout died; bandwidth ~0.5 KB/s, hashMismatches=0.

## Observer (original-style, 2026-12-21)
Launcher "Spectate" runs `-spectate all` (handshake request 108). The server sends the whole map (every object in scope)
and, once a second, every player's money/rank/XP (`ObserverEcon`, wire 12) and ScoreKeeper totals (`ObserverScores`, 11).
The client watches as the built-in ReplayObserver player, like an original observer: map revealed, observer control bar
(player list, click a player = info window with general portrait, units, buildings, kills, losses, money), no money/build
buttons, no orders sent. Human nicknames come at match start (`PlayerNames`, wire 10) for every client. The observer gets
the score screen at match end. Verified in workshop: 767/771 server objects visible, live money /, observer bar,
info window, score screen, sentCmds=0, hashMismatches=0. `-spectate N` (one player's view) still works.

## S6-02 player-view spectators
For an already running match on the new build use `-connect 127.0.0.1:PORT -name Viewer -spectate 0` instead of `-slot 0`, substituting the actual port. Choose one zero-based human or AI slot (0..7); no omniscient mode. Up to four independent read-only connections share the chosen player's perspective and economy, not their command identity. Request codes 100..107, no new wire fields. An invalid target was rejected. Three observers overlapped, including the engine client; the owner reconnected while watched. 63 total hash checks, zero mismatches. Protocol tests, 6 launcher tests and 8-owner regression passed. Build prior to spectators saved as generalszh_prespec10.exe. No desktop test yet.

## v10 power evidence
After temporarily unloading Qwen and confirming empty Ollama ps, built Release with 4 workers (prior exe preserved as generalszh_pregrid9.exe). Both ends must use v10. `node scripts/net-grids.cjs` used 17 samples: local GLA 0/0 and $10000, ally China 0/0 -> 10/0 -> 10/1, enemy USA 0/0 -> 5/0. Protocol tests cover outage serialization, full snapshots, delta and hashing. Launcher reports actual protocol; 6/6 tests and solo smoke passed. PowerShell gate still pending. Team event comparison below used the v10 spectator build plus opt-in diagnostics.

## Paced 4v4 verification (c1beee5)
Sequential runs of `node scripts/net-team-events.cjs <exe> --no-dump`, ZH_TICK_PROBE=0, Twilight Flame seed 42, six hard AIs and two idle loopback clients. Distinct executable hashes checked before and after. Baseline generalszh_beforepath10.exe (build/team-events-Q3Dyqx) vs generalszh.exe (build/team-events-yCEBCn): 114 vs 111 ticks above 1000/30 ms, sum of excess 3906.227 vs 2989.296 ms (-23.5%), peak 296.496 vs 266.938 ms (-10.0%), catch-up clamps 6 vs 3. Both servers completed 10800 ticks with CRC 0xC5DE4546. Both clients exited 0 in each run (last frames 10566 and 10572 respectively, before server shutdown); 704 hash checks per run, zero mismatches, resyncs, decode errors or missing baselines. One matched pair, not a desktop FPS or universal performance claim.

## Empty-ground benchmark
Temporary fine-grained probes at frame 10555 showed 139468 retail list insertions (~53 ms of 289 ms path phase). Neighbor expansion dominated; timing each movement check itself inflated run time. Removed those temporary probes from both timed builds. New dedicated-only check returns early for entirely empty ground footprints only, otherwise runs original logic. No caching, queue changes, or modified footprints.

Run `node scripts/net-path-bench.cjs build/win32-netcode/GeneralsMD/Release/generalszh_beforepath10.exe build/win32-netcode/GeneralsMD/Release/generalszh.exe` with ZH_BENCH_SEEDS=42,42,12345,12345,73,73. Two alternating trials per binary per seed, 10800 ticks each. Logs path-test-t0Qx5y and path-test-6xXhdU under build. Matching per-seed CRCs 0xC5DE4546, 0xE798DE86, 0x9B98A280 and identical request counts, allocated cells and zone flags at 59 sampled ticks each. Average fast-run seconds before/after: 19.185/17.940, 15.175/14.630, 13.765/13.410 respectively. Total simulation time beyond 33.33 ms/tick: 13425 -> 10195 ms. Not an FPS claim or proof of parity on every map. Protocol, proxy, solo smoke and eight-owner queue test passed (200 hashes, zero mismatch). Desktop checks and PowerShell gate pending.

## Tick profiling (opt-in, no gameplay change)
Set `ZH_TICK_PROBE=1` only for `node scripts/net-team-events.cjs --no-dump`. Inspect `[TickProbe]` in the printed directory's server.log. Reports slow ticks plus checkpoints, milliseconds; poll and snapshot dispatch are outside the original simulation timer. No profiler file writes inside measured simulation. In `build/team-events-scwYwO`, frames 7953/10534/10535/10555 had path times 116.992/127.102/151.104/282.526 ms, with 36545 allocated cells on the last frame (one request, object 1624). Max poll/snapshot among 114 overruns: 0.009/1.595 ms. 704 hashes, no mismatches. Same seed/teams with `-fast -startTimeout 0` and no connected clients (`build/fastpath.log`) had the same four longest request IDs and a 291.139 ms path phase at 10555. Both matched pre-probe CRC 0xC5DE4546 at 10800. Protocol, proxy and default-launch smoke tests passed. Prior binary: generalszh_preprobe10.exe.

## 4v4 evidence
`node scripts/net-team-events.cjs` (six hard AIs, two opposing idle clients, Twilight Flame). Uses fixed native dump path; archives existing inactive dumps alongside it. Do not run alongside other event dumps. Recheck via `node scripts/net-team-events.cjs --audit build/team-events-ySeCJH/events`. Compare `node scripts/net-team-events.cjs --no-dump` (build/team-events-1tebrZ). Each run: 704 hash checks, zero mismatches or resyncs, CRC 0xC5DE4546. 113 vs 112 overruns. Frames 60-10500: 27815 + 26246 events matched sent-to-received exactly; neither side got any of 1300 AI-private events, both got all 25 global events. Verifier compared captured and delivered positional events in order with separately queried cell masks, fixture team membership and non-ghost scope. 8955 + 10524 hidden decisions (23 + 6 FX) and zero leaks. This checks filtering at delivery, not correctness of the underlying fog simulation or rendering.

## How to build and test (this PC)
- Build netcode exe: `cmd /c build_netcode.bat` -> `build/win32-netcode/GeneralsMD/Release/generalszh.exe`
  (kill running `generalszh*` first, the linker cannot overwrite a running exe).
- Build plain game: `cmd /c build_win32.bat`.
- Never compile while the local Qwen 4 (35B) model is loaded: PC hard-reset under that load.
- Unit tests: `build/win32-netcode/GeneralsMD/Release/net_protocol_tests.exe`.
- Build QA exe (opt-in `RTS_TEST_API`, NEVER ship to friends): configure preset `win32-netcode-qa` -> `build/win32-netcode-qa/GeneralsMD/Release/generalszh.exe` (reuse `-DVCPKG_MANIFEST_INSTALL=OFF -DVCPKG_INSTALLED_DIR=<repo>/build/win32-netcode/vcpkg_installed` if offline).
- Automated QA suite: `node scripts/qa-desktop.cjs` (interactive desktop for full D3D/UI scenarios `QA-B1..B4, QA-3/4/6/8`, or `--headless` for non-D3D server/rejoin/parity scenarios). Output: `build/qa-<stamp>/report.json`.
- Regression set (run all before merging): `dedicated-soak.ps1`, `net-e2e.ps1`, `snapshot-test.ps1`,
  `net-reconnect.ps1`, and with Node: `net-basics.cjs`, `net-proxy-lifecycle.cjs`, `net-supply.cjs`.
- Play: `Play Zero Hour.cmd` (settings in `match.json`). Manual: dedicated server
  `generalszh.exe -dedicated -map "Tournament Desert" -players human:china@1,ai_hard:usa@2 -port 8088`, client
  `generalszh.exe -connect 127.0.0.1:8088 -name Host -slot 0 -win -xres 1280 -yres 720`,
  both with the Zero Hour install folder as working directory. Add `-renderDiag` for render/pacing/command diagnostics.

## Map preview + start positions (launcher, 2026-12-20)
- Lobby shows the map's preview (.tga from the mod archives / MapsZH.big / Documents user maps, own TGA decoder in
  MapPreview.cs) with the start spots from MapCache.ini (extentMin/Max + Player_N_Start, original placement math).
- Click a free spot = your start, click yours again = random. Host, as in the original LAN lobby: left click on a free spot
  places the first unplaced of {host, AI armies} in slot order; left click on the host's/an AI's spot frees it and places the
  next unplaced one; right click frees it. Other humans' spots are theirs (launcher self-test covers it).
- Lobby slot "startPos" (1-based, 0 = random); reset on map change; sent to the server as kind:faction[@team][#pos].
- DedicatedServer parses "#pos" -> GameSlot::setStartPos(pos-1). Verified: Alpine Assault #1 = top, #2 = bottom.
- Maps without a .tga (e.g. Armored Fury) show "?" with the spots. Online VDS (manager.js) does not store startPos yet.

## Unit workshop + Contra X visual fixes (Claude, 2026-12-20)
**Workshop (QA build only, compiled out of shipped exe).** `scripts/workshop.ps1 [-Mod <stage dir>] [-Map ...] [-Players human:usa_superweapon,easy:china]`
starts a QA dedicated server (API 19110) and a windowed client (API 19111). Then `Import-Module scripts/lib/Workshop.psm1` and:
- `Send-Ws players` - player indexes (0 neutral, 1 civilian, 2 first human, 3+ next slots).
- `Send-Ws templates @{side='SupW'; category='vehicle'}` - buildable templates.
- `Send-Ws spawn @{template=...; owner=2; x=; y=; count=; angle=; veterancy=}` -> ids.
- `Send-Ws order @{ids=@(..); action='move|attack|forceattack|attackpos|guard|stop|enter'; target=; x=; y=}`.
- `Send-Ws power`, `owner` (capture/defect), `damage`, `kill`, `money`, `rank`, `science`, `upgrade @{id=; name=}`, `clear`.
- `Show-WsSide <prefix> <x> <y>` spawns every unit of one side in a grid.
- Client `objects.list` now reports `drawHidden`, `drawShrouded`, `selColor`, `tintColor`; `render.stats` reports `timeScale/logicFps/updateFps`.

**Fixed (verified on the client in the workshop):**
- Captured buildings turned black: the capture flash (`TintEnvelope` decay) overshot zero and ran away to a large
  negative tint because the client steps tint at timeScale 0.25 (30 logic fps / 120 render fps). Decay now rests once the
  color crosses zero (`Drawable.cpp`). Captured barracks now show normally.
- Overlord-style riders invisible on the client (USA Superweapon Avenger/"AA humvee" turret, China Overlord Gattling /
  Propaganda / Nuke RL add-ons, Helix add-ons): client proxies have empty contain lists, so riders were hidden as
  "contained" and never woken by the W3DOverlord*Draw modules. `ClientSnapshotApplier` keeps a container->rider map,
  portable structures are never hidden as contained, and the draw modules use `OverlordRider.h`.

**Fixed later the same day (verified in the workshop on the client):**
- Idle-worker button: proxies run no AI, so the list stayed empty. The server sets snapshot status bit 63
  (`NET_STATUS_IDLE_WORKER_BIT`) for idle dozers/workers; the client fills `InGameUI` idle workers from it. Button
  lights up, cycles through idle workers, greys out when they are busy.
- Floating world text ('+$N' / '-$N' from hackers, supply docks, oil, crates, Cash Hack) was never sent: the server now
  sends it as a positional TEXT event with the color; clients call `InGameUI::addFloatingText`.
- Heal icon over healed units: the client marks the body's healing timestamp when health rises (`mirrorHealingFromNet`).
- Logic-created particle systems are sent as FX events named `PS:<template>` (`NetEventBus::captureParticle`):
  AutoHeal pulse particles and the hacker 'disable building' binary-data effect on the target.
- Stealth look: StealthUpdate::update (opacity pulse) never ran on the client, so stealthed units stayed fully opaque
  for their owner. `StealthUpdate::presentationPulse` now runs from `Drawable::updateDrawable` on the client.

**Logic-created particles mirrored to clients (18c667f):** TransitionDamageFX smoke/sparks (damage state from snapshots), EMP sparks,
stealth-detector IR grid/ping/beacon, Chinook rotor wash, repair-drone welding, helicopter death trail, BoneFX building fire
(tracked "PS!" events, stopped with "PS-" on repair), structure topple dust. Verified in workshop: damaged medic smoke, EMP sparks on
Battlemasters, Listening Outpost IR flash, Comanche death trail, speaker-tower topple dust, drone welding. Aura rings: no Contra X object
uses RadiusParticleSystemName, nothing to do. Per-system inventory: `docs/CONTRA_VISUAL_INVENTORY.md`.

**Containers + object upgrades (f07c2a6):** occupancy pips over own bunkers/transports come from mirrored passengers (client proxies hold
none), Overlord-style hosts show their rider's pips. Object-upgrade buttons on clients ignore upgrade modules that already fire on current
masks (m_upgradeExecuted never set on proxies) and the command card refreshes when an object upgrade lands. Verified: bunker 3/6, APC 3/8;
four Centurions buying Battle Mechanic as a group get one drone each, buttons coloured-disabled like the original.

**Super units checked in workshop (2026-12-20), all fire, deal damage and render on the client:** Tank SuperOverlord, Nuke SuperNukeCannon,
Flame TB Mortar, Infantry Battle Fortress (fires only with passengers, like the original; propaganda ring shows), SupW MARP and Saturn,
AirF SuperBomber, Laser Penetrator, Assault Tank Destroyer, Demo Nuke Bomb Truck (nuke FX shows), Stealth Sniper Tank, Toxin Cobra,
Cyborg Seraphim/Widow/Nemesis/Fafnir/Cyborg Commando, Boss Desert Cruiser/Leo Mech. Heroes: Black Lotus capture building, disable vehicle
(binary FX shows), steal cash (-$200/$200 texts, money moves); Burton timed charges destroy a barracks; Jarmen Kell parasite TNT and
navigating parasite missile attach (dome FX). Not tested: Kell Ambush/GPS Scrambler, every superweapon power.

**Post-match score screen (original ScoreScreen.wnd):** at match end the server sends `MatchScores` (wire type 9, lane 0,
before the final MatchResult; older clients ignore it): every non-neutral player's ScoreKeeper totals (`ScoreKeeper::NetTotals`, 12
ints incl. kills of own units kept apart so calculateScore matches) plus human nicknames. When the result window closes the client
copies them into its players, disconnects and leaves through `GameLogic::clearGameData(TRUE)` like the original, which pushes the
skirmish score screen. Exit closes the client; Save Replay copies the replay received from the server (see "Replays"). Verified in workshop:
Easy AI 15 units / 4 lost / 6 buildings / 300 supplies, Workshop 4 destroyed; protocol tests pass (round-trip, truncation, bad count).

**Still open:** rare particle modules (WaveGuide, FlightDeck).

## Client against original: animations, beams, sounds, particles (Claude, 2026-12-28)
Method: the same spawn/attack/damage orders go to our dedicated server + client and to a single-player match in the same test
build; model states, animations and (new test command `fx.sum`) every created laser, sound and particle system are compared.
Test builds only, nothing of it ships.

Found and fixed:
- **No laser beam was ever drawn on a client** (reported for the Saturn, SupW superunit; true for all 170 Contra laser weapons,
  targeting lasers and the particle cannon). Beams now travel as FX events (`LZ!`, `LS!`, `LD!`, `LZ-`, see `NetEventBus.h`).
- **Endless sounds** (turret motors, spraying, jammers, hacking and building loops) were dropped; now started and stopped by the server.
- **Particles made by game logic and never sent:** missile exhaust set by the weapon, neutron missiles, debris smoke trails,
  particle cannon flares, GPS scrambler, firestorm, leaflets, Spectre gunship ground dust. Bomb trucks and death weapons showed no explosion.
- **Reload pose:** the server says whether a shot empties the clip (Demolisher, Attack Dozer animations were cut).
- **Wrong rest pose:** whether a state without animation keeps the last frame depends on what the game logic looked at; the server
  now names those states once (`MS!`, `W3DModelDraw::sendLogicSaw`). An ICBM launcher that had fired stopped with its missile up.
- Joined games use the player's own Options.ini.

Results (same = same model states on client and server; animations compared with the original):
| Set | Result |
|---|---|
| Contra buildings: build, damage, sell | 1217/1217, no animation difference |
| Contra units: move, damage, die | all same, except about 100 units late by a moment in the first run while models loaded; 500/500 twice on repeat |
| Contra attacks | 759-762 of 774; rest are one-tick differences and the Angry Mob |
| Without Contra: units / buildings | 1143/1143 and 626/626 |

Known leftovers: random idle, walk and death variants differ by chance. `AmericaAircraftCarrier` and the `CINE_` infantry (campaign
props) crash when spawned by hand, in the original path too. Ambulances, the 12 special abilities and the firestorm: see the third pass.
Release builds, 4 players on Twilight Flame with Contra, 20000 ticks: 0 hash mismatches on 32 and 64 bit, all events together about
1.7 KB/s per client, server tick 3 ms on average. Replays play back without a CRC mismatch (without the mod they fail, as they must).

### Second pass: wreckage and looks (Protocol v17, needs the same version on server and clients)
Method: test command line variable `ZH_QA_LOOKLOG=<file>` (test builds, with `-testApi`) writes tint, ground decal, scale, lift, tilt,
opacity, hidden state and hidden model parts of every object 5 times a second. Compared in staged scenes, and in a whole 4 player
battle of 6600 ticks: a client watches live, then the original engine plays the server's replay of the same match.

Found and fixed:
- **Wreckage without a model:** girders, wall pieces and tank parts (`GenericDebris`) were tracked but invisible. FX event `DB:`.
- **Parachutes were never visible**, only the soldier under them. The client hid them again on every move (`ParachuteContain`).
- **Looks set by game logic only** (new snapshot group `NetLook`, sent when it changes): dark tint of disabled units and buildings, horde
  circles, fired missiles leaving the launcher, upgrade parts on the model, EMP balls growing, jets lifting on the runway, sinking and tilt.
- **Ambush units fade in**, smoke screens too (FX events `FI:` / `FO:`).
- **Ropes of a helicopter combat drop** (FX events `RP+` / `RP-`), moved on the client as in `ChinookCombatDropState`.

Known differences left: before its first shot the original shows the muzzle flash part of some tanks (Scorpion, MARP, a few Gattlings)
all the time; ours hides it. Tints and collapsing buildings: see the third pass.
Results after it: Contra buildings 1206/1206, units 1537/1537 on repeat, attacks 759 of 774, without Contra 1143/1143 and 626/626; the battle shows
no difference in tint, decal, scale, lift, tilt, opacity or hidden state. Release builds, 32 and 64 bit: 0 hash mismatches with 120 ms lag
and a rejoin, about 3 KB/s per client, server tick 1.3 ms on average, replays clean (without the mod they fail, as they must).

### Third pass: what the second one left open (v0.1.19; protocol stays 17)
Found and fixed:
- **Client crash, present in v0.1.18:** an Overlord type tank or truck whose turret or rider gets a colour (frenzy, EMP) before the
  carrier ever had one crashed the client (null `TintEnvelope` in `W3DOverlordTankDraw` / `W3DOverlordTruckDraw`; the aircraft
  version already checked). A staged scene crashes the old code at that line and runs through with the fix.
- **Ambulance pose** (Boss, SupW Medic): the server draws nothing, so its model transitions never finish and it skipped the "coming
  to a halt" one the original makes. It now names that transition to the clients (`MS!...|FROM>TO`). Same frame by frame as the original.

Checked, no fault found:
- The 12 special abilities (21 unit and power combinations): all fire, same states and animations. The earlier "refusals" were the test's
  weak target dying before the order arrived.
- By picture and by value: firestorm, frenzy, poison (without Contra; no playable Contra unit can be poisoned), subdual and disabled
  tints, four collapsing buildings.
- EMP sparks: fewer on the client only where the victim dies in the same blast, so there is nothing left to attach them to.
- Looping ambient sounds restart all the time only while the window is in the background (muted), as in the original.

Regression: Contra buildings 1206/1206, units 321/321 on repeat of all flagged ones, attacks 761 and 764 of 774, without Contra 1143/1143
and 626/626, protocol tests pass. Release builds, 32 and 64 bit, 11000 ticks with 120 ms lag and a rejoin: 0 hash mismatches, replays clean
(without the mod they fail, as they must).

### Fourth pass: unit logic on the client, turrets of China tanks (Protocol v18, needs the same version on server and clients)
Reported: turrets bought for China tanks (Overlord, Emperor, Shaitan, Nuke Overlord, Helix) do not behave as in the original. The server
always did it right; the client never learned what a purchase had changed. A client runs no game logic, so it kept the first buttons.

Found and fixed (new snapshot group `NetControl`, `ControlState.cpp`; most of it goes to the owner only):
- **After buying a turret** the tank still offered the other turrets, and the bunker's exit and evacuate buttons did not appear (67 of 69
  China tank purchases differed on the client). Same for mines, drones, armor, capture tools: 552 of 745 unit and upgrade pairs.
- **A tank with a bunker** had one place on the client: no exit buttons for the soldiers, wrong "may enter" cursor. A full transport,
  garrison or tunnel still showed the enter cursor.
- **Disabled state** (EMP, hacked, subdued, unmanned) never reached the client: no lightning icon, green health bar, units kept
  animating, buttons on vehicles without a driver.
- **Reload clocks and ammunition pips**, range and reload bonuses, weapon set, current weapon.
- **Busy buttons:** dozer building, battle plan, overcharge, hacking, ability in use, remote charges without a charge.
- **Movement type** of units that climb or change it (Burton, spiders, combat bikes).

**Tool:** `scripts/inventory/unit-inventory.ps1` (QA build). Takes the unit and purchase lists from the game itself, runs the same orders on
our server and client and on the original single-player path (a replay window that takes over player 2, test command `logic.play`), and writes one
line per unit: `docs/CONTRA_LOGIC_INVENTORY.md`. About 6 minutes for everything; works with any mod or none.

**Results** (final build, client window against the original)

| Check | Contra X | Without a mod |
|---|---|---|
| State, buttons, weapons of every unit and building | 1196 of 1199 | 553 of 557 |
| Purchases (every unit with every upgrade button) | 782 of 782 | 289 of 289 |
| Animation states: move, damage, death, build, sell | 3562 of 3562 | 1743 of 1743 |
| Attack states | 764 of 771 | 303 of 308 |

- The three state rows and the attack rows are moments (a gun just firing or switching), different ones in every run.
- Real button clicks in both games, 20 of 20 with the same panel before the click: single and group purchase, second turret refused, cancel with
  refund, loading and evacuating bunkers and a Humvee, one soldier out, battle plan, overcharge. EMP on and off as in the original.
- Protocol tests pass. Release builds, 32 and 64 bit, 11000 ticks with 120 ms lag and a rejoin: 0 hash mismatches, replays clean (without
  the mod they fail, as they must). Traffic of the quiet soak unchanged (0.42 KB/s); in big battles not compared with v0.1.19.
- Not tested: a real match between two PCs on this version.

### Fifth pass: whole matches watched and played (Claude, 2026-12-29, Protocol v18)
Bots against bots with a watching client, and a scripted player pressing real buttons against a hard bot, Contra X. Pictures of the same
spots and frames in our client and in the original (the recorded match played back by the same engine), state of every object compared
every 150 frames (`match.log`).

Found and fixed:
- **Spectators:** the map stayed frozen or empty when no player was connected; no explosions and scorch marks; destroyed buildings stayed
  as ghosts with "Building: 0%".
- **Other players' units:** turrets, flags, riders and parachutists on enemy and allied units were not shown; neither were the toxin, acid
  and radiation fields, mine circles and other ground marks of other players.
- **Soldiers in buildings and bunkers:** no gun and muzzle flash in the windows; shots of enemies from inside were invisible.
- **Small pictures over units:** promotion chevron, picked up crate, healed; the red morale icon on units of other players.
- **Building being captured** flashed in the colour of the viewer; now in the colour of the capturer, as in the original. The flash of a
  picked up crate and of granted stealth is shown too.
- **Wrench or cross of repaired units** disappeared while fire took more health than the repair gave.
- **Defences built without power** turned black when they came into sight. The original darkens only those that lose it.
- **Objects made twice** by the client (ground circle of ECM towers, repair drones of the Sparrowhawk); a loose rank star next to units
  with hidden parts.
- **Intro text of the map** (typed in the lower left corner) was never shown: the script runs in frame 0, before events were recorded.
  Texts are now also kept while the client loads.

Not bugs: cracks around rubble differ (every PC picks one of four ground marks at random, as in the original); the score screen lists
the spectator (so does the original). A replay does not know what test commands did (`ws.money`): it ends with a CRC mismatch. Red squares
around buildings in a replay are marks of refused build orders, which only the placing player clears.

Not covered: countdowns of map scripts (`addNamedTimer`), cinematic text and camera moves of scripts are not sent to the clients.
Skirmish maps do not need them, mission maps would.

**Results:** 16 matches in all, 3 of them on the final build, no crash. Own and visible objects missing on the client: none.
Two scripted player matches of 10000 frames: 385 to 466 orders, 0 rejected, 331 hash checks without a mismatch, replays in sync. Protocol tests
pass. 11000 ticks with 120 ms lag and a rejoin, 32 and 64 bit: 0 mismatches, longest tick 17 ms. Seen in our window only by state, not by
eye: picked up crate, stealth granted. Not tested: a real match between two PCs on this version.

### Launcher: settings survive any kind of update (2026-12-29)
Nickname, game folder, last server, resolution, window mode, languages and zoom are saved in the patch folder and in
`%LOCALAPPDATA%\ZeroHourCoop\launcher.json`; the newest file wins. A new ZIP unpacked anywhere finds them. The first start of this version
also looks into older versions unpacked next to it. Tested: 12 cases (deleted, damaged and read-only files among them) and the real
updater of v0.1.12 updating to the new launcher.

### Hard bot check + leftover Zero Hour bonuses with a mod (2026-12-29, night)
Reported: the hard bot is far too strong.
- **Bug fixed (`GameEngine::init`).** With `-mod`, the `GameData.ini` of Zero Hour was read first and that of the mod on top, so everything
  the mod had removed stayed active. Contra X: propaganda tower +25 % rate of fire, upgraded tower +25 %, laser marked target +50 %, besides
  the damage bonuses of Contra (upgraded tower 2.25x damage per second instead of 1.5x, marked target 2x instead of 1.33x). It helped both
  sides. The mod archives are now mounted before the first INI file. Protocol and data hash stay the same: v0.1.20 clients can join a new
  host, the host decides. Contra replays recorded up to v0.1.20 may leave sync in newer versions.
- **Proof.** Bot matches recorded by our server (`-mod`), replayed headless by the untouched community engine (upstream `47efd78`) in a
  linked copy of the game folder with Contra's archives in it and without the loose `Data\Scripts`: before the fix out of sync at about
  frame 8400, after it 8 of 8 matches (12000-18000 frames, 12 generals, 2 maps, up to 4 bots of all three levels) equal to the end.
  Vanilla was equal before as well.
- **The rest is Contra.** Its AI scripts have a group "AI Cheats": 2500 every 15 s while the bot has less than 5000, plus the price of many
  buildings. Free money measured in 8 minutes: easy 31000-37000, medium 54000-79000, hard 62000-84000. Medium is close to hard by design
  of the mod. We change nothing here.

### Missiles, shells and jets on the players' screens (2026-12-30)
Request: recheck the missile logic. **Logic is original:** `MissileAIUpdate`, `DumbProjectileBehavior` and `Weapon` differ from upstream only by
events for the players and by the aim downhill of 2026-12-28. That one touches the four sonic waves and the piercing shot of the GLA
tank sniper, no other of the 283 Contra missile objects (Helix nuclear bomb tested: falls the same with and without it).
**The picture was wrong**, for every weapon with a visible projectile, in all versions up to v0.1.21:
- Only the heading was sent, so missiles and shells flew level instead of climbing and diving (artillery up to 90 degrees off). The server now
  sends the lean of the object in `NetLook::tilt`, a field v0.1.21 clients already read (not checked by eye there).
- The picture runs four ticks behind the snapshots, but projectiles were made and removed with the snapshot: they hung at the barrel before the
  shot and were gone before the explosion. `ClientSnapshotApplier::updateFlights` shows them from launch to impact.
- Smoke attached to an object followed the newest position, ahead of the missile (`ParticleSystem::followNetPicture`).
- The jets of flame and toxin weapons (`ProjectileStreamUpdate`: vanilla Toxin Tractor, Dragon Tank, a few Contra units) were never drawn
  (`ClientSnapshotApplier::showStream`).

| all 781 armed Contra units, ground target, 6929 shots | before | after |
|---|---|---|
| wrong direction, typical / worst tenth | 7 / 30 degrees | 2.4 / 9 degrees |
| on screen before the shot | 3.2 ticks | 0 (one tick after) |
| gone before the impact, worst tenth | 3.3 ticks | 0.2 ticks |

Aircraft target with 120 ms lag, 28443 shots: 2.6 / 6.8 degrees, same timing. No change of protocol, data hash or match result (same CRC); v0.1.21 and the
new version play together both ways. Tool: `ws.trace {on, path}` writes every projectile on every tick, on the server and in the window.

**Leftovers of v0.1.22 fixed (2026-12-30, after the release):**
- Direction in dives and sharp turns: `tilt` is seven degrees coarse near the vertical and snapshots come every second tick. Projectiles now
  carry their exact roll and pitch, and heading and pitch of the tick between, in the two joint slots of `artPose` that only turrets used
  (`packFlight`, `PresentationTrack::flight`). No new protocol: v0.1.21 and v0.1.22 ignore the slots.
- Shots that never appeared: after a long frame only the newest snapshot counted, so shells that came and went meanwhile were lost
  (`NetClient::takeSkippedWorlds`), or hidden at once when the hit arrived in the same frame.
- Same tests as above, worst moment of each flight against the server direction interpolated between ticks: typical 1.7 degrees (2.0 before),
  worst tenth 2.3 (9.3 before); aircraft and 120 ms lag 1.6 and 1.9 (2.5 and 6.2 before). Not drawn: 13 of 6896 and 45 of 28328, each of
  them flew entirely between two frames of the window (the test makes 50 units at once and the window stutters).

### Income of USA, China and GLA against the original (Claude, 2027-01-01)
**Question:** a hard bot out-earned the player 3x. **Answer: our income equals the original, payment by payment; nothing had to be fixed.**
- **Check:** the server's replay is played by the untouched engine (47efd78) with a log line in `Money::deposit/withdraw`; frame, player, sign and
  amount of every payment are compared with ours. Three real matches of players against a hard bot (Contra X): 9825 payments, 0 different. Five
  12-minute matches of four hard bots (all 12 armies in Contra X, 8 armies in vanilla): 20557 payments, 0 different.
- **The CRC does not cover money** (`Money::crc` is empty in the original), so a clean replay alone proves nothing about income.
- **Sources seen in these matches:** supply trucks, Chinooks, workers, hackers, black market, oil derricks and capture bonus, supply drop zone, cash bounty,
  salvage, script gifts. **Not seen:** cash hack, Black Lotus / hacker stealing, sabotage; their money code has no differences to the original.
- **Player's match of 2026-12-31 (13 min):** player 33400 (supplies 28200, oil 3200, captures 2000; 1 supply centre, 2 Chinooks). Bot 160978: supplies
  75000 (4 centres, 5 trucks), 12 hackers 13178, oil 7800, capture 1000, free money of Contra's "AI Cheats" scripts 64000. Without the gifts still 2.9x.

| Income | Contra X | Vanilla |
|---|---|---|
| Supply box | 75 | 75 |
| USA Chinook, trip | 8 boxes = 600 (Supply Lines 660) | the same |
| China supply truck, trip | 4 boxes = 300 | the same |
| GLA worker, trip | 1 box = 75 (upgrade 83) | the same |
| China hacker | 5 / 2.1 s (centre 1.9 s), veterans 6, 8, 10 | 5 / 2.0 s (centre 1.8 s, Infantry general 1.6 s) |
| Black Lotus (Infantry general), internet | 10 / 2.4 s (centre 2.1 s) | - |
| USA supply drop zone | 1500 / 120 s (Supply Lines 1650) | 6 x 250 / 120 s (6 x 275) |
| GLA black market | 20 / 2.4 s | 20 / 2.0 s |
| Oil derrick | 200 / 10 s + 1000 on capture | 200 / 12 s + 1000 |
| Cash bounty (GLA) | 5, 10, 20 % (Demolition 3, 6, 12, 24 %) | 5, 10, 20 % |
| Cash hack | 1500, 3000, 4500 | 1000, 2000, 4000 |
| Supply dock / small pile | 60000 / 7500 | 30000 / 3750 |

**QA tools** (QA build only): `ZH_MONEY_LOG=file` logs every payment with its caller (`scripts/inventory/money-sum.pl` sums it), `ZH_QA_ORDERS=file` plays the
orders of a recorded match on the live server (`scripts/inventory/replay-orders.pl` makes the file), `ZH_CRC_OBJECTS=from-to/step` and `ZH_WATCH_OBJECT=id` print
objects, `scripts/inventory/income.pl <ini folder>` lists all money modules. Headless replays need `-useCwd`, or the base game's models are missing and they lose sync.

### A player's whole match looked over for bugs (Claude, 2027-01-01)
Match of 2026-12-31, 23:27 min, v0.1.23, Contra X, Air Force + bot against two bots. Its orders were played again on the live server
(identical, down to the frames of the slow ticks), its replay by the untouched engine (17613 payments, no CRC mismatch, 0 different), and two parts
(frames 20000-25700, 36300-42200) were watched by a net client and compared with the native game at 114 + 117 spots: objects, states and pictures.

**Fixed (no protocol change, old clients and servers still fit):**
- **Full airfield still offered jets.** A stub of 2026-12-19 made every client take its airfields for free. The server now marks the jet buttons as blocked
  (`NetControl::blocked`) while no parking place is left, queued jets included; helicopters are not affected. Also for `FlightDeckBehavior`.
- **Refusals of the server never reached the player.** `CommandReject` and `ObserverScores` are both wire type 11 and only differ by lane; the client read
  every refusal as scores. "Can't build there" shows again. **Never give a new S->C message a number that is in use on another lane.**
- **Placement preview was green where the server refused.** Clients did not put buildings into the pathfind map, so narrow gaps between buildings looked
  free. Checked with 4 buildings on 4356 points each around a base: 17399 of 17424 points
  agree on yes or no. On the other 25 the client is the stricter one: one map cell at the edge of a turned supply dock (rounded position).
- **End of match:** an allied bot of the losers was listed as a winner; the player got two results in one frame.
- **Add-ons on tanks had no model state.** Riders that stay in sight (ZTZ armor of Chinese tanks, second turret of the ECM tank, soldiers and crates under
  parachutes) were treated like hidden passengers: no flags, no smooth turret. 891 missing upgrade states in the second part, now 0. Hardly visible: the
  armor plates looked the same before and after (old and new client side by side); firing states of the ECM turret are what changes.

**Not bugs:** 4 rejected selections of units that had just died; "Clamped" debris flying off the map; differences of soldiers inside buildings (not drawn).
**Slow ticks:** 102 of 42586 ticks took over 33 ms, 4 of them long enough to be seen (up to 180 ms). `ZH_TICK_PROBE=1`: always one long path search (up to 32000
cells) or a bot script; our snapshots take under 4 ms. The untouched engine does the same work in the same frame. A faster open list with the same order would help.

**QA tools:** `ZH_QA_FASTTO=frame` runs the server at full speed up to a frame, `ZH_OBJ_LOG=from-to` logs every object and the random seed, API `logic.placeMap`
gives the building sites around a point as the server and as the client see them.

## Unit audit: aiming down, firing animations (Claude, 2026-12-28)
Reported: sound tanks and their base defence never hit lower targets; infantry "stops and lags" in fights.
- **Sonic Centurion / Sonic Turret.** `MissileAIUpdate` only tilted a launch upwards. Straight-flying projectiles (no target
  following, turn rate <= 2 deg/s) are now tilted down as well and level out past the target. This is original-engine behaviour
  changed on purpose (server side). Down a 40-50 unit cliff: 0 -> about 90 % of the flat-ground damage.
- **Lost firing animations.** The FIRING model state lasts one tick, snapshots go out every second tick. The client now shows it
  from the WEAPON_FIRE event (`ClientSnapshotApplier::showShot`). New bit 12 `active` in `packWeaponFire`: only the selected weapon
  poses, not auras or point defence. Protocol stays 16; with an older server the client falls back to the old flags.
- **Animation lengths** set by game logic (pre-attack, hacking, unpacking) reach clients as FX events named `AT!`.
  Covered by code and by the pre-attack units in the audit; hacking/unpacking not looked at by eye.
- **Crash fixed:** `W3DModelDraw::handleWeaponFireFX` wrote past the recoil list (seen three times in a replay window).
- **Audit:** 782 armed of 1219 templates, table in `docs/CONTRA_UNIT_INVENTORY.md`. Units without Contra: see the section above.
- Replays recorded before this version can go out of sync if sonic weapons were used.

## Replays (Claude, 2026-12-22)
**What players get.** Every match is saved automatically to the original folder
(`Documents\Command and Conquer Generals Zero Hour Data\Replays\YYYY-MM-DD HH-MM <map>.rep`); nothing is ever overwritten. Leaving with
Exit Game saves the match so far; spectators get the file too. "Save Replay" on the score screen saves a copy under a chosen name. The
launcher has a "Replays" page: list, Watch (starts the game with the mod of that match), open folder, warning when another version recorded it.

**How it works.** The server simulates the match, so it records the original `.rep` (`...\ServerReplays\Match_<port>.rep`) and sends it at
match end, or on request, in pieces (wire types 13 `ReplayData`, 14 `ReplayRequest`; Protocol stays 16, older peers ignore them).
The unused text field of the header holds `GP|<launcher version>|<mod>` (`ZH_REPLAY_TAG`), which the launcher reads.

**Bugs found while testing.**
- The server's CRCs were recorded for its hidden observer, so playback never compared them and any desync passed as clean. They now belong
  to slot 0 and are held back one frame like in an ordinary game; recorded earlier, windowed playback paused at frame 100.
- The launcher's Watch did not pass `-useCwd`, so the game looked for its data next to its exe.
- Refused building sites: the server marks building orders, so playback repeats the same placement checks.

**Verified (QA build, headless playback, CRC compared every 100 frames, 0 mismatches):** AI matches of 9000 (vanilla) and 6000 frames
(Contra X); human orders with two refused sites and a pause; Contra X human orders; disconnect + reconnect; Contra X with five different
`-clientMod` folders including the real add-on one. Negative controls fail as they must: damaged CRC (frame 8099), Contra X replay without
the mod (frame 0). In a window: a vanilla and a Contra X + add-on replay run to the score screen, OK closes the game. File received and
saved: winner, Exit Game (closes in 0.2 s), spectator; Save Replay copy is identical. Protocol tests and launcher self-test pass. Shipping (LTO) and 64-bit builds: AI matches on both and human orders on shipping, 0 mismatches, damaged controls fail.

**Not verified:** the picture during playback (Direct3D was not drawing in the remote desktop session; state was read through the test
API), the launcher's Watch button by hand, matches longer than 5 minutes.
**Limits:** Alt+F4 or a crash saves nothing. A replay needs the same game version; 32-bit and 64-bit builds cannot play each other's.
`ws.*` workshop commands are not recorded, so such matches desync on playback.
**QA helpers:** `ZH_CRC_PARTS=1` prints the CRC part by part; `-testApi` now also works with `-loadreplay`.
