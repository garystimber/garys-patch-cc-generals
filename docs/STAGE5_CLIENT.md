# STAGE 5 SPEC — Real game client (proxy objects)

Status: v1 (CTO). Goal: the owner plays in the normal game window against AI on the dedicated server.

## 0. Principle
The client runs the normal engine (W3D rendering, UI, audio) but never simulates. Every gameplay Object on the client is a PROXY created/updated/destroyed only by snapshots. UI code keeps reading Object/Player as before (ARCHITECTURE §6).

## 1. Boot (net client mode)
- `generalszh.exe -connect <ip:port> -name <n> [-slot <i>]` (+ normal graphics). Reuse the netclient network core (refactor NetClientStub networking into a NetClient class pumped once per client frame; the stub keeps working for tests).
- After MatchStart: build the same GameInfo as the server (map, seed, every slot with faction/team/AI/human, SAME order => same player indices on both sides). Start the game through the normal start path with a net-client flag that:
  - loads map, terrain, waypoints, player list, sides, teams;
  - does NOT create map objects (GameLogic.cpp ~1738/1844/1867 loops), starting buildings/units (~554/582), and does NOT run the ScriptEngine;
  - freezes simulation: GameLogic::update on the client advances the frame counter from the server clock and processes the pending destroy list, but runs no object update modules, AI, pathfinding, weapons, scripts.
- Handshake adds a data hash: server sends a hash of the ThingTemplate name list (in ID order) + map CRC; client compares and refuses to play on mismatch (template IDs must match because snapshots send templateID).

## 2. ClientSnapshotApplier
- create: TheGameLogic->setObjectIDCounter(serverId) then create the object from templateID for the owner player's default team, so the client ID equals the server ID. Never let a client-only object take an ID the server may use (if something must be created locally, give it IDs from a high reserved range).
- update: position/orientation, health (body), status bits, model condition flags on the Drawable, construction percent, owner (team change), veterancy, container.
- remove: destroy without death logic side effects (no FX/OCL from the local logic; death FX come from the event stream).
- ghost: freeze; keep it rendered as the last seen state (reuse GhostObject handling where possible).
- Shroud: the client's own shroud must reveal from proxy objects owned by its viewers (player + allies). Verify that moving proxies update partition/looker data; if not, call the look/unlook maintenance explicitly for viewer-owned proxies.

## 3. Interpolation (5B)
Render time = newest snapshot frame minus 2 snapshot intervals. Positions/orientation interpolated linearly between the two bracketing snapshots each render frame; other fields switch at the snapshot frame. Adaptive delay later.

## 4. Events playback (5B)
Lane 2 events played at their frame on the render clock: FX via FXList by name, audio via TheAudio, EVA, radar events, UI text.

## 5. Input (5C)
In net client mode, network GameMessages produced by the client (CommandXlat etc., range 1000..1899) are not executed locally; they are converted to UserCmds and sent on lane 1. Purely local UI messages stay local. Server rejections are shown as a UI text line (debug) for now.

## 6. UI state (5D)
Extend own-player/own-object replication for: production queues (template, progress, count), object upgrades + player upgrades, special power ready frames, science purchases, radar/power state needed by the ControlBar. Client-side build placement preview uses local terrain + proxy positions (server re-validates).

## 7. Launcher (5E)
Batch/launcher: start local dedicated server with chosen map/teams/AI, and connect the client; later a minimal lobby screen.

## Milestones
- 5A WATCH: client window shows the map and AI units moving (jumpy, no input). <- first visible result
- 5B SMOOTH: interpolation, animations, FX and sounds.
- 5C CONTROL: select and order own units.
- 5D PLAYABLE: build, produce, upgrade, special powers vs AI.
- 5E LAUNCH: one-click co-op vs AI.
