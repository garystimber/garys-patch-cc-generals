# TASKS

Owner key: CTO = Claude, SENIOR = coder (Gemini 4 Neon), JUNIOR = worker (Qwen 4). Every task lands on its own branch `stage1/<id>` and goes to CTO review as a diff.

## Stage 1 — Headless dedicated server

Status: S1-01..S1-04 DONE on stage1/s1-01-dedicated (927a4ac..7cea3e7), CTO-verified: soak PASS on Alpine Assault seed 777 (CRC match, +5.9% WS). AIs build/fight on 4 maps. S1-05 DONE (12311bd): base 47efd78 and branch give identical replay-check results; dedicated-recorded replay passes on both. Note: retail 1.04 replays mismatch at frame ~110 on ANY local VS2022 build (CI uses vc6 for retail CRC), so our real regression guard is replays recorded by our own builds. **Stage 1 COMPLETE. Mainline branch: netcode/main.**
 (target DoD: AI-vs-AI match, 3000+ ticks, steady 30 Hz, no crash/leak)

### S1-01 Dedicated mode command line (SENIOR)
- Add `-dedicated` (implies `-headless`) plus `-map <name>`, `-players <spec>` (e.g. `ai_hard:china,ai_hard:usa`), `-seed <n>`, `-ticks <n>` (0 = run forever).
- Start a skirmish game directly from these options with no shell/menu. Find how the replay simulation path builds its GameInfo and reuse that route.
- Accept: `generalszh.exe -dedicated -map "Tournament Desert" -players ai_hard:china,ai_hard:usa -seed 1 -ticks 3000` loads the map and exits cleanly with code 0 after 3000 logic frames.

### S1-02 Fixed-rate tick loop (SENIOR)
- In dedicated mode run logic at a fixed 30 Hz wall-clock rate (sleep the remainder; no catch-up beyond 3 frames; log overruns).
- Add `-fast` to run unthrottled (for tests).
- Accept: log line every 300 frames with avg/max tick ms; 3000 frames take 100 s ±2 % without `-fast`.

### S1-03 Soak + determinism harness (SENIOR, JUNIOR writes the script)
- PowerShell script `scripts/dedicated-soak.ps1`: runs S1-01 twice with the same seed and `-fast`, compares end-of-match logic CRC (existing CRC code), and records peak working set.
- Accept: same seed -> same CRC; working set at frame 3000 within 10 % of frame 1000 (no leak trend).

### S1-04 Headless gaps (SENIOR)
- Fix any crash or client-subsystem call that the dedicated run hits and the replay check did not (e.g. skirmish-only UI, EVA, script camera). Prefer the existing dummy classes; new dummies follow the same pattern.
- Accept: S1-03 passes on 3 different maps.

### S1-05 Regression guard (SENIOR)
- CI replay check must still pass (`-headless -replay`). No changes to logic results.

### Order
S1-01 -> S1-02 -> S1-04 (iterative) -> S1-03 -> S1-05. CTO reviews after S1-01 and at the end.

## Stage 0 leftovers (JUNIOR)
- [ ] gamemessage_table.md: rows 1-50 done (CTO spot-check passed: MSG_DO_WEAPON, MSG_QUEUE_UNIT_CREATE args match handlers). Rows 51-92 pending; run when no build is active.
  - Note: every network case delegates to a GameLogic::onXxx(msg, group) handler in GameLogicDispatch.cpp. The Stage 2 validator hooks in front of this switch.
- [ ] headless_summary.md
- [ ] UI-reads-Object field inventory: list every Object/Player getter called from GameClient/ + GameEngineDevice/ (script first, then summarize)

## Stage 2 — Valve GameNetworkingSockets + command authority

Status: S2-01..S2-06 DONE on netcode/main. CTO-run scripts/net-e2e.ps1 PASS (localhost): honest dozer move executed (distance 1111 -> 683), forged enemy selection / NaN / off-map / MSG_LOGIC_CRC / debug type / spam all rejected, forger hard-kill detected, match completed. Two-PC ZeroTier test deferred by the owner's decision: localhost + Generals AI is the test setup for now. The owner's live check 2026-12-12: his -netclient on 127.0.0.1 vs Hard AI, orders accepted, dozer followed both moves. Temporary DebugObjectList + unit-pos log to be removed in Stage 3.

DoD: 2 clients connect to the dedicated server (LAN/ZeroTier), send orders that are executed by the server simulation; a forged command (other player's unit, wrong player id, debug message, malformed args) is rejected and logged.

Branch per task from netcode/main: stage2/<id>. Each SENIOR run <= 15 min, commit often.

### S2-01 Dependency (SENIOR)
- Add GameNetworkingSockets as a vcpkg manifest feature "netcode" (x86-windows). Use the existing win32-vcpkg preset (or a new win32-netcode preset inheriting it). Link only into the Zero Hour game target.
- Accept: build passes; `-dedicated` calls GameNetworkingSockets_Init / Kill successfully and logs the library version. Normal game unaffected when not in net mode.

### S2-02 Wire protocol v1 (CTO spec, SENIOR implements)
- Lanes as ARCHITECTURE §4. Every message: u8 type, u16 length, payload. Protocol version in handshake; mismatch = reject.
- UserCmd = { u32 clientSeq, u32 clientFrameHint, u16 msgType, u8 argCount, args[] } with GameMessage argument types (int, real, bool, objectID, drawableID, teamID, location, pixel, pixelRegion, timestamp, wideChar). Hard limits: argCount <= 64, payload <= 4 KB, msgType in [MSG_BEGIN_NETWORK_MESSAGES+1, MSG_BEGIN_DEBUG_NETWORK_MESSAGES) — debug range always rejected.
- Parser must be bounds-checked and never trust lengths; add a unit test with truncated/oversized/garbage input.

### S2-03 Server connection manager (SENIOR)
- `-dedicated -port <n>` (default 8088). Listen socket; slots from `-players` where a slot spec `human:<faction>` waits for a client. Handshake: protocol version, player name, requested slot. Match starts when all human slots are filled (or `-startTimeout`). Heartbeat/timeouts via GNS connection status; disconnect = slot keeps playing as idle (no AI takeover yet).
- Identity rule: the server maps connection -> player index. Player index is NEVER read from a client packet.

### S2-04 Test client (SENIOR)
- Mode `-netclient <ip:port> -name <n>`: headless, no logic tick; connects, gets slot, then sends scripted UserCmds from a small text script (e.g. "select <objId>; move x y"). Object IDs come from a reliable debug "object list" reply the server sends to that player only for its own objects (temporary; replaced by snapshots in Stage 3).
- Also a `-forge` script mode that sends invalid commands for S2-05 tests.

### S2-05 CommandValidator v1 (CTO spec, SENIOR implements)
Runs on the server before `GameLogicDispatch`:
1. Type whitelist: only the 92 network messages that have a dispatch case (docs/audit/gamemessage_list.md); the 8 undispatched and all debug types rejected.
2. Arg schema: count and types must match the handler (table: docs/audit/gamemessage_table.md).
3. Ownership: every objectID that is commanded (selection/group members, producers, dozers) must be owned by the sending player; target objectIDs must exist.
4. Rate limit: max 60 UserCmds/s per client (token bucket); excess dropped and logged.
Money, prerequisites and cooldowns stay enforced by the existing logic handlers in v1 (they already check); v2 adds explicit checks only where the audit shows a gap.
Rejections: log (player, msgType, reason) and send a reject message on the Commands lane.

### S2-06 End-to-end test (SENIOR + JUNIOR script)
- scripts/net-e2e.ps1: start server (`-players human:china,human:usa`), two `-netclient` instances, run scripts, assert: units moved (server log of positions), forged commands rejected (server log), match keeps running when one client is killed.

### JUNIOR (Qwen) in parallel
- [ ] gamemessage_table.md rows 51–92 (needed by S2-05 arg schema).

## Stage 3 — Entity replication (spec: docs/STAGE3_SNAPSHOTS.md)

Status: S3-01..S3-04 DONE. CTO scripts/snapshot-test.ps1 PASS (clean + 5% loss/100 ms lag, parallel): 0 hash mismatches, 0 resyncs, ~0.65 KB/s avg, max ~190 objects. Note: idle human + Hard AI on Tournament Desert never fought within 9000 frames, so large-battle traffic is still unmeasured (Stage 6 stress). Headless server has Drawables (model conditions replicate). Client safety timeout raised to 1 h (was 180 s).

DoD: AI-vs-AI (+ one netclient) on Tournament Desert for 9000 frames: client hash never mismatches without loss; with 5% loss + 100 ms lag it recovers within 1 s after every mismatch/drop; bandwidth logged and avg <= 60 KB/s per client.

### S3-01 BitWriter/BitReader + quantizers (SENIOR)
Bounds-checked bit reader, varint, signed fields; quantize/dequantize helpers for section 4; unit tests (roundtrip, truncation, overflow) in net_protocol_tests.

### S3-02 Server snapshots (SENIOR)
NetObjectState extraction from Object, per-client 64-entry ring, delta vs acked baseline, full fallback, 15 Hz send on lane 3, SnapshotAck handling, stateHash, size/KB/s logging. Remove the temporary per-30-frame unit-pos log; keep DebugObjectList until S3-03 lands.

### S3-03 Client apply (SENIOR)
Netclient applies snapshots, acks, hash check + full-resync request, prints entity count and own units every 300 frames, -netloss/-netlag.

### S3-04 Measurement script (CTO/JUNIOR)
scripts/snapshot-test.ps1: server with human:china vs ai_hard:usa + 1 netclient, 9000 frames, runs: clean and 5% loss + 100 ms lag. Asserts DoD from logs.

### S3-05 (later, 3B) Event stream + ISimulationEventSink — spec after S3-04 numbers.

## Stage 4 — Server-side fog of war (spec: docs/STAGE4_FOG.md). Done before 3B events.

Status: S4-01/02 DONE (merged 8186ac9). CTO checks: test A (Gemini + CTO dumps) no enemy objects; test B on Twilight Flame (human:china@1, human:usa@1, ai_hard:gla@2): both clients hold exactly their server scope (5 objects: own + ally + 1 civilian), zero GLA. Stealth rule reviewed in code (STEALTHED && !DETECTED hidden from non-allies; DETECTED is global like the original game). Live stealth test (C) pending a scenario with GLA stealth units.

DoD: tests A, B, C of spec §6 pass on CTO verification; hash still 0 mismatches; no AI regression.
### S4-01 Teams in -players (SENIOR) — kind:faction@team, allies via skirmish team setup; log teams/relationships at start.
### S4-02 Interest filter + ghosts (SENIOR) — spec §1–§3, record op 3 ghost, per-client ghost set, -scopeDump / -dumpTable.
### S4-03 Leak test script (CTO) — scripts/fog-test.ps1 for tests A–C.

## Stage 3B — Event stream (spec: docs/STAGE3B_EVENTS.md)
### S3B-01 Entry-point hooks + local-player gates + NetEvent lane 2 + audience filter + -eventDump (SENIOR)
### S3B-02 Event leak test (CTO) — basic check done: server_sent == client_recv, idle-human run only own events. Combat/ally event leak test moves to Stage 6 stress (needs a fight).
Status: S3B-01 merged (d0b6b9a).

## Stage 5 — Real game client (spec: docs/STAGE5_CLIENT.md)
### S5-01 Net client boot (-connect, GameInfo mirror, no map objects/starting units/scripts, frozen sim, data hash) (SENIOR)
### S5-02 ClientSnapshotApplier (forced IDs, create/update/remove/ghost, shroud from viewer proxies) (SENIOR) => milestone 5A WATCH
### S5-03 Interpolation + model conditions (SENIOR)
### S5-04 Event playback (SENIOR)
### S5-05 Input routing DONE (a6377e5): network GameMessages from the client are converted to UserCmds and sent on lane 1; MSG_LOGIC_CRC / MSG_SET_REPLAY_CAMERA / MSG_CLEAR_INGAME_POPUP_MESSAGE stay local. Headless: idle client sends 0 cmds, 0 rejects. Needs the owner's in-window check (select + move).
### S5-06 UI state replication => 5D. Implemented; in-window QA pending. Done: production queues, energy/power, money, rank, radar, sciences (cto2); completed player upgrades (be2cb20). Added: per-object upgrades, owner cooldowns and server placement feedback. See NET_5D_VALIDATION.md for protocol v7 tests and open checks.
### Known bugs from the owner's 2026-12-12 test: (a) one build click produced two units -> server now ignores duplicate clientSeq (be2cb20) + client logs each forwarded cmd under -renderDiag, needs retest; (b) units show no animation despite cto2's motion/anim hooks -> needs in-window check with -renderDiag; (c) USA base defence fired while shown as underpowered -> power/energy display vs server state, recheck after upgrades/power work.
### S5-07 Launcher DONE => 5E. 'Play Zero Hour.cmd' + match.json (Gemini, local-match.cjs). CTO 12/13: launcher now runs the current build generalszh.exe (was pinned to stale generalszh_supply9.exe), readiness check is protocol-version agnostic, and a PowerShell fallback (scripts/local-match.ps1) runs when Node.js is not installed. Sets the game folder as working dir, so the 'Technical Difficulties' crash from running the exe from the wrong folder is gone.

## Stage 6
### S6-01 Reconnect DONE: a client can take an idle human slot in a running match; server sends cached MatchStart + string table + FULL snapshot, resets that player's command seq guard. scripts/net-reconnect.ps1 PASS (rejoin at frame ~451, 0 hash mismatches to 1500).
### S6-02 Spectators (next)
### S6-03 4v4 stress + combat event-leak test
