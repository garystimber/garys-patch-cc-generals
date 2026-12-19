# ARCHITECTURE — Server-Authoritative Netcode for Zero Hour

Status: DRAFT v0.1 (CTO). Applies to GeneralsMD + Core only. Changes to this file need CTO review.

## 1. Invariants (non-negotiable)

1. **Server is the only simulator.** Only the server runs `GameLogic::update()` in network play. Clients never decide outcomes.
2. **Clients send intent, not state.** Client -> server traffic is only UserCmds (network GameMessages) plus acks. Every UserCmd is validated on the server before dispatch.
3. **Clients only receive what their player may know.** Snapshot and event streams are filtered per player by shroud/stealth on the server. Data that never leaves the server cannot be maphacked.
4. **Server is never blocked by a client.** No lockstep waits. A slow or disconnected client falls behind or is dropped; the match continues.
5. **Logic stays deterministic** even though we no longer need it for sync: replays and the CI replay check must keep passing on every merge.
6. **Retail compatibility is not a goal** for the new network mode. Original LAN/lockstep mode stays working until we decide to remove it.

## 1b. Product goal

Co-op: a few human friends (allied) against Generals skirmish AI, all on one dedicated server. Consequences:
- AI players live only on the server and play through normal GameLogic; every stage must keep AI matches working.
- Slots carry team + faction + difficulty: e.g. `-players human:china@1,human:usa@1,ai_brutal:gla@2,ai_hard:china@2`.
- Interest management (Stage 4) is per TEAM vision: allies share vision; enemies (incl. AI) never leak.
- A small lobby (map, teams, AI slots, start when humans ready) comes with the real client (Stage 5/6).

## 2. Process model

| Process | Runs | Notes |
|---|---|---|
| Dedicated server | `generalszh.exe -headless -dedicated ...` (later: separate `GeneralsServer` target) | Builds on the existing `-headless` mode and dummy subsystems. No window, no D3D, no audio. |
| Client | `generalszh.exe` in "net client" mode | Full GameClient + W3D rendering; GameLogic ticking disabled; world populated from snapshots. |

Start as a mode inside the existing executable (smallest diff, reuses all init code). Split into its own CMake target only when the server needs to drop client libraries.

## 3. Rates and budgets

| Item | Value | Why |
|---|---|---|
| Simulation | 30 Hz (engine LOGICFRAMES_PER_SECOND) | Unchanged logic timing |
| Snapshot send rate | 15 Hz default, configurable 10–30 | Bandwidth; interpolation covers the gap |
| Client interpolation delay | 2 snapshots (~133 ms at 15 Hz), adaptive | Survives 1 lost packet |
| Server tick budget | < 15 ms avg, < 25 ms p99 (of 33.3 ms) | Room for snapshot building |
| Target bandwidth per client | 30–60 KB/s typical, 120 KB/s ceiling at 1000+ visible objects | 8 players from a home uplink |

## 4. Transport

Valve GameNetworkingSockets via vcpkg (x86). Lanes:

| Lane | Reliability | Content |
|---|---|---|
| 0 Control | reliable, ordered | handshake, slot assignment, match start/end, chat, full-snapshot chunks |
| 1 Commands | reliable, ordered | UserCmd (client->server), command rejections (server->client) |
| 2 Events | reliable, ordered | one-shot effect events (FX, audio, EVA, UI text), EnterScope/LeaveScope |
| 3 Snapshots | unreliable | delta snapshots vs client's last acked snapshot |

The existing GameNetwork/ (Transport, ConnectionManager, FrameData) stays untouched for legacy lockstep play.

## 5. Server pipeline per tick

1. Drain UserCmds -> **CommandValidator** (ownership, cost, prereqs, cooldowns, visibility of target, legal position). Rejected -> log + reject message. Accepted -> existing `GameLogicDispatch` path.
2. `GameLogic::update()` (unchanged).
3. **SimulationEventSink** collects effect events raised by logic this tick (see §7).
4. On snapshot ticks, per client: **InterestFilter** (player's shroud + stealth/detection) -> **SnapshotBuilder** (NetObjectState for in-scope objects + player state) -> **DeltaEncoder** vs that client's last acked snapshot -> send. Server keeps a ring buffer of the last 64 snapshots per client; if the ack is older than the ring, send a full snapshot.
5. Filter and flush events per client.

## 6. Client model: Proxy Objects (key decision)

Audit (CTO_AUDIT §3): the client reads logic state through ~1400 call sites (Object, Player, ThePlayerList, TheGameLogic, getObject). Rewriting those against a new ClientViewState is too expensive.

**Decision:** the client keeps real `Object` and `Player` instances, created/updated/destroyed by a **ClientSnapshotApplier** from server snapshots, with logic update modules not ticking. UI, selection, ControlBar and Drawables keep reading the same API.

Consequences / rules:
- Object IDs are assigned by the server and used unchanged on the client.
- Fields the UI reads must be in NetObjectState (inventory comes from the Stage 0 audit: "Object/Player fields read by GameClient").
- Client-side code that *mutates* logic state (outside the applier) is a bug in net mode; find and gate it.
- Instant feedback (click marker, unit voice, selection, build ghost) stays local and never changes logic state.

## 7. Logic -> presentation boundary: SimulationEventSink

Audit (CTO_AUDIT §2): ~800 direct calls from GameLogic into TheAudio, TheInGameUI, TheParticleSystemManager, TheEva, TheRadar, TheTacticalView, etc.

Interface `ISimulationEventSink` with typed events (PlayFX, PlayAudio, EvaMessage, RadarEvent, UIMessage, CameraEvent, ...), each carrying a position and/or object ID and a visibility class (owner-only / visible-to-observers-at-position / global).
- Single-player / legacy: sink forwards directly to the current subsystems (behavior unchanged, replay check proves it).
- Server: sink queues events; the event filter sends each to clients allowed to see it.

This is Stage 3 prep, not Stage 1: headless dummies already absorb these calls, so Stage 1 does not need the sink.

## 8. Fog of war (Stage 4) leak checklist

Positions or existence of hidden enemies must not reach a client via: snapshots, projectile/FX events at hidden positions, audio events, EVA ("unit under attack" is owner-only), radar events, radar scan/spy satellite results (only to caster), GPS scrambler/stealth (no snapshot without detection), scripted/team messages, death and construction events. Ghost structures use the existing GhostObject system on the client from last-seen state.

## 9. Open questions (to decide with data)

- Exact NetObjectState field list (needs the UI-reads-Object audit).
- Whether to send weapon/projectile objects as objects or as spawn events (start: straight-line projectiles as events, homing missiles as objects).
- Client-side pathfinding/terrain queries for build-placement preview: likely fine to run locally (static map), confirm.
