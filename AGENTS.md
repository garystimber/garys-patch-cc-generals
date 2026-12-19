# AGENTS.md — rules for any AI (Claude, Gemini, Qwen, Codex, ...) working on this repo

This is a fork of TheSuperHackers/GeneralsGameCode that adds a server-authoritative netcode for C&C Zero Hour
(dedicated server + thin clients over Valve GameNetworkingSockets). Mainline branch: `netcode/main`.

## Rule 1 — Status record (mandatory)
1. **Before starting:** read `docs/STATUS.md`. It is the single source of truth for where the project is.
2. **After every step** (anything you commit): update `docs/STATUS.md` in the same commit:
   stage table, open bugs, next steps, and the "Last updated" line (date, time, who).
3. If you stop early (quota, crash, timeout), first commit your work-in-progress and a STATUS.md note
   saying exactly what is half-done and what you were about to do. Never leave uncommitted work.
4. New bugs reported by the owner go into "Open bugs" immediately, with date and their exact symptom.

## Rule 2 — Don't break what works
- Run the regression set listed in `docs/STATUS.md` before merging into `netcode/main`.
- Normal single-player / skirmish must stay unchanged: gate new behaviour behind `RTS_HAS_NETCODE` and the
  net modes (`TheGlobalData->m_dedicated`, `m_connectAddr`), and keep `scripts/dedicated-soak.ps1` CRC-stable.
- Mark changes with `// TheSuperHackers @feature|@fix <who> <date> <why>`.
- One commit per working step, with a clear message. Don't push unless the owner asks.

## Rule 3 — Environment
- Build: `cmd /c build_netcode.bat` (Ninja, x86, -j 8). Kill running `generalszh*` first.
- Never run the local Qwen 4 35B model during a C++ build (the PC hard-reset under that load).
- Game data: `C:\Program Files (x86)\Steam\steamapps\common\Command & Conquer Generals - Zero Hour` — read only,
  never write there. Use it as the working directory when running the exe.
- Tests run on this PC only (localhost server + Generals AI + the owner's client). No second PC unless the owner asks.

## Rule 4 — Product decisions already made (don't re-litigate)
- Goal: the owner + friends (allied) vs Generals AI. AI runs only on the server. Allies share vision.
- Friends-only: fidelity to the original game beats anti-cheat (replicate info like enemy power if the UI needs it).
- Thin client = real engine with proxy Objects filled from snapshots; client never simulates (docs/ARCHITECTURE.md §6).

## Where things are
- `docs/STATUS.md` — live status (read first). `docs/TASKS.md` — task history.
- Design: `docs/ARCHITECTURE.md`, `docs/STAGE3_SNAPSHOTS.md`, `docs/STAGE3B_EVENTS.md`, `docs/STAGE4_FOG.md`,
  `docs/STAGE5_CLIENT.md`. Validation notes: `docs/NET_*.md`.
- Netcode source: `GeneralsMD/Code/GameEngine/{Include,Source}/GameNetwork/Net/`
  (NetProtocol, SnapshotCodec, EventCodec, NetServerManager, CommandValidator, NetClient, ClientSnapshotApplier).
- Server entry: `GeneralsMD/Code/GameEngine/Source/Common/DedicatedServer.cpp`; client loop: `GameEngine.cpp`.
