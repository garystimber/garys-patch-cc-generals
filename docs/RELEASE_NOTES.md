# Zero Hour Co-op — Release Candidate Notes (Protocol v13, Not Tagged)

Commit: `f9c3479` (branch `netcode/main`, 2026-12-14).

This is a separate Windows launcher and server-authoritative game executable (**Protocol v13**), plus an optional headless Debian `amd64` Docker Compose dedicated server bundle. Do not overwrite your installed Steam game. Both server and clients must run the exact same Protocol v13 build.

## What's New in Protocol v13
- **Rally Point visuals & feedback:** Restored the blue rally line and waypoint pucks from selected production buildings on `-connect` clients (`displayRally()`), hardened `RallyPointMarker` pole recreation, and added server-emitted `RallyPointSet` / `UnableToSetRallyPoint` feedback.
- **All General's abilities & Contra X super skills:** Added fog-safe `GROUP_VISION` snapshot replication (`shroudClearingRange`, `visionSpied`, `overridableActive`) fixing USA Spy Drone (`vision=233`), Spy Satellite, CIA Intelligence, Satellite Hack, ~55 Contra X `ViewObjectRange` powers, Search & Destroy vision bonus, and Particle Cannon / Spectre Gunship steering; unblocked Contra X GLA Sneak Attack (all 4 GLA Generals), USA Laser Fence Support 1/2/3, and all 28 location-targeted `MSG_DO_WEAPON_AT_LOCATION` powers. See `docs/PROTOCOL_V13_ABILITIES_AND_RALLY.md`.
- **Headless Debian `amd64` Docker Compose dedicated server:** Always-on service requiring **no Steam or full Zero Hour install on the VDS** (logic-only minimal bundle packaged via `scripts/make-debian-server-bundle.ps1`, 113.3 MB `.tar.gz`), with public white-IP status endpoints (`GET /`, `/status`, `/health`, `/mods`, `/maps`) and token-protected remote match control (`POST /match/start`, `/match/stop`, `GET /logs`). See `docs/DEBIAN_VDS_SERVER.md`.
- **1-Page Local/Online Authoritative Lobby Launcher (`ZeroHourCoopLauncher.exe`, 215.5 KB):** Single-page UI with a top **`[ LOCAL | ONLINE ]`** toggle. The headless server (`manager.js` on Debian VDS, or built-in zero-UAC `LocalLobbyServer.cs` + UDP `18089` LAN discovery in Local mode) owns the canonical lobby. Regular players simply click **`Join Slot`**, pick faction/team, and **`Ready Up`** (auto-launching when the Admin starts); Admins edit Mod, Map, Seed, Slots/AI, Kick, and Start/Stop in Online VDS (via **`Admin Login`**) and automatically when hosting a Local Lobby.
- **Includes CTO2's `4d7308f` fixes:** WO-4 mod archive byte fingerprinting (`[ModHash]`), direct single-tier `.gib` folder loading, and Contra X GLA tunnel guard crash fix (`AITNGuard.cpp:506`).

## Before Joining
- Each Windows player needs their own Zero Hour installation, the Microsoft Visual C++ **x86** runtime (`vc_redist.x86.exe`), and .NET Framework 4.8 (built into Windows 10/11).
- For **Contra X**, install the exact same GenLauncher version (`10.0.2 Beta 2 Patch 1`) and same gameplay addons in the same order on server and all clients. The repo/packages never distribute copyrighted game or mod assets.
- **Networking:**
  - **Debian VDS (White IP):** Open `8088/udp` (game) and `8088/tcp` (public status + admin API) on the VDS; no ZeroTier required.
  - **Windows Host PC:** Connect both PCs to the same authorized ZeroTier network and use the host's ZeroTier IP (do not expose a Windows desktop host directly without firewall controls).

## Hosting
- **Option 1 — Debian `amd64` VDS (24/7 White IP):** Package via `scripts\make-debian-server-bundle.ps1`, unpack on Debian, set `PUBLIC_HOST` and `ADMIN_TOKEN` in `.env`, run `docker compose up -d --build`. Optional Contra X: upload the 12 `.gib` files into `bundle/mods/Contra 10.0.2 Beta 2 Patch 1/`. Control matches remotely via `ZeroHourCoopLauncher.exe` (**Join Friend / VDS** -> **Remote Debian VDS Control**).
- **Option 2 — Windows PC (ZeroTier):** Start `Zero Hour Launcher.cmd` -> **Host / Solo Match** -> pick Mod (before Map), Map, and slots -> click **HOST CO-OP MATCH** -> **Copy Invite for Friend**.

## Join and Recover
1. Extract `ZeroHour-Coop-Friend-f9c3479.zip` into its own writable folder and run `ZeroHourCoopLauncher.exe`.
2. On **Join Friend / VDS**, enter the VDS white IP:port or host's ZeroTier IP:port, confirm Game/Mod (or click **Sync Mod** on a VDS), pick your assigned Slot, and click **JOIN / RECONNECT MATCH**.
3. If the game window closes mid-match, click **JOIN / RECONNECT MATCH** again (or **Rejoin My Game** on a Windows host) to re-enter the running match with your base, units, cash, and General's rank/powers intact.

## Compatibility and Limitations
- A `DataHashMismatch` prevents mismatched modded clients from joining. Ensure identical builds (Protocol v13), identical mod `.gib`/`.big` files, and identical addon order.
- Headless automated gates (18/18 suites including Contra X 12/12 AIs, 36000-frame tunnel guard, Spy Drone `vision=233`, 9000-tick vanilla parity CRC `0xEC5F888A`, minimal Debian bundle vs Steam client, and `manager.test.cjs`) all PASS, but cannot replace desktop in-window visual QA, live 2-PC ZeroTier / Debian VDS playtests, or a played match to victory/defeat.
- The retail 1.04 replay set fails at frames 110–111 on both baseline and candidate VS2022 builds (known since Stage 1); matching those failures is not proof of later replay compatibility.
