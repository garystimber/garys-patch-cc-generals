# Headless Debian `amd64` Docker Compose Dedicated Server

Run a 24/7, server-authoritative C&C Generals: Zero Hour (Vanilla and/or Contra X) dedicated server on a Debian `amd64` VDS with a **public ("white") IP**, **without installing Steam or the full original game on the VDS**.

Source directory: `docker/dedicated-server/`  
Windows packager: `scripts/make-debian-server-bundle.ps1`  
Windows GUI client/control integration: `tools/CoopLauncher/VdsClient.cs`, `tools/CoopLauncher/MainWindow.cs`

---

## 1. Architecture Overview

| Component | Port / Path | Role |
|---|---|---|
| **Docker container** (`debian:bookworm-slim`, `linux/amd64`) | `docker/dedicated-server/Dockerfile` | Installs 32-bit `wine`/`wine32:i386`, `nodejs`, `curl`; runs as non-root `zh` user with pre-initialized 32-bit Wine prefix and native VC++ 2022 x86 DLL overrides (`WINEDLLOVERRIDES`). |
| **Always-on Manager (`manager.js`)** | `TCP 8088` | Zero-dependency Node.js HTTP daemon serving public white-IP status/web UI and token-authenticated admin match controls; supervises `generalszh.exe -dedicated` under Wine. |
| **Dedicated Engine (`generalszh.exe -dedicated`)** | `UDP 8088` | Protocol v13 Valve GameNetworkingSockets server. 100% headless: zero GPU/X11/D3D8/Miles audio/Bink/Steam dependencies (`dumpbin /dependents` confirmed only GNS, protobuf, OpenSSL, abseil, zlib, and VS2022 x86 runtime DLLs). |

### Minimal Logic-Only Data Footprint (No Original Game Install on VDS)
`scripts/make-debian-server-bundle.ps1` copies only the files required by the headless simulation from your local Windows PC (without modifying your Steam folder):
- **Binaries (`bundle/bin/`):** `generalszh.exe`, `GameNetworkingSockets.dll`, `libcrypto-3.dll`, `libprotobuf.dll`, `abseil_dll.dll`, `z.dll`, plus 8 32-bit VC++ 2022 runtime DLLs from `C:\Windows\SysWOW64` (`msvcp140.dll`, `msvcp140_1.dll`, `msvcp140_2.dll`, `msvcp140_atomic_wait.dll`, `msvcp140_codecvt_ids.dll`, `vcruntime140.dll`, `vcruntime140_threads.dll`, `concrt140.dll`) — eliminates `winetricks`.
- **Logic data (`bundle/data/`):**
  - `INIZH.big`, `MapsZH.big`, `TerrainZH.big`, `Patch*.big`
  - `Data/Scripts/*`
  - Only the `.csf`, `.ini`, and `.str` text files (~950 KB) extracted from `EnglishZH.big`
  - `W3DZH.big` + `W3DEnglishZH.big` (default ~275 MB staged / **113.3 MB `.tar.gz`**, preserving exact 3D weapon muzzle bone positions; pass `-UltraMinimal` to omit them for a **91.5 MB** bundle).
  - Skips >750 MB of textures, speech, music, audio, movies, and Steam files.
- **Verified parity:** An ultra-minimal 91.5 MB bundle booted `-dedicated` cleanly (`peak_ws_kb=119728` / ~117 MB RAM) and matched a full Steam `-netclient` with identical `dataHash=0x13C378F6`, `mapCRC=0x15F63DEA`, 300 frames, 150 snapshots, and 0 hash mismatches.

### Contra X on the Debian VDS (WO-4 Mod Fingerprint Parity)
Because `BIGFileSystem::loadMods()` natively reads direct `.gib` folders in descending order and streams every mod archive into `[ModHash]` (`dataHash`), Contra X on the Debian VDS requires the **exact same 12 `.gib` files** as Windows clients (`GLM\Contra\10.0.2 Beta 2 Patch 1`):
- Mount/copy them into `/opt/zh-server/bundle/mods/Contra 10.0.2 Beta 2 Patch 1/` (live-detected by `manager.js` — no container rebuild required), **or** pass `-IncludeMod "GLM\Contra\10.0.2 Beta 2 Patch 1"` to `scripts/make-debian-server-bundle.ps1`.
- Under Wine on Linux, `manager.js` automatically maps `/srv/zh/mods/<mod>` to `Z:\srv\zh\mods\<mod>` so Win32 `FindFirstFile` resolves the archives cleanly.

---

## 2. HTTP Status & Remote Control API (`manager.js`)

Listens on `TCP 8088` (configurable via `STATUS_PORT`).

### Public Endpoints (No Auth Required — White-IP Discovery & Regular Player Lobby)
- **`GET /`** — Auto-refreshing (5s) dark HTML status dashboard showing server name, online badge, state (`idle` / `starting` / `waiting` / `in_match`), protocol (`v13`), uptime, live lobby slots/ready state, and active match details.
- **`GET /status?clientId=<id>`** — JSON status + authoritative `lobby` object polled by `ZeroHourCoopLauncher.exe` (also refreshes `<id>` heartbeat and reports `"isAdmin": true|false` when `X-Admin-Token` is sent).
- **`GET /lobby`** — Returns `{ isAdmin, state, matchId, lobby }`.
- **`POST /lobby/claim`** — `{ clientId, playerName, slotIndex }`: regular player claims/switches to an open human slot.
- **`POST /lobby/leave`** — `{ clientId }`: releases the player's claimed slot.
- **`POST /lobby/player`** — `{ clientId, faction?, team?, ready?, playerName? }`: updates only the player's own claimed slot.
- **`GET /health`** — Lightweight Docker `HEALTHCHECK`.
- **`GET /mods`** — Lists valid mod folders inside `bundle/mods/`.
- **`GET /maps?mod=<name>`** — Scans `MapCache.ini` directly out of `MapsZH.big` (plus mod `.gib`/`.big` archives if `mod` is provided).

### Admin Endpoints (`X-Admin-Token: <token>` or `Authorization: Bearer <token>`)
Verified via constant-time `crypto.timingSafeEqual`. Returns `503` if `ADMIN_TOKEN` is unset in `.env`, `401` on invalid token. All inputs are strictly validated against path traversal, shell metacharacters, invalid factions/roles, and bad slot counts.
- **`POST /lobby/config`** — `{ map?, mod?, seed?, slots? }`: Admin edits lobby map, mod, seed, and slot roles/factions/teams (2–8 slots, >=1 human; preserves seated players unless cleared/converted to AI).
- **`POST /lobby/kick`** — `{ slotIndex }`: clears a seated player from a slot.
- **`POST /lobby/start`** — Starts `generalszh.exe -dedicated` directly from the authoritative lobby state (increments `matchId`, triggering client auto-launch).
- **`POST /match/start`** — Direct match start override (`{ map, players, mod, seed, startTimeout, force }`).
- **`POST /match/stop`** — Gracefully stops `generalszh.exe` and returns everyone cleanly to the `idle` lobby with players kept in their slots (`ready = false`).
- **`GET /logs?tail=200`** — Returns up to the last 500 buffered lines from the active/latest match log.

---

## 3. 1-Page Windows GUI Launcher (`ZeroHourCoopLauncher.exe`)

- **Top `[ LOCAL | ONLINE ]` Toggle (single page, zero tabs):**
  - **`LOCAL`:** Auto-discovers local lobbies via UDP `18089` LAN broadcast + localhost probe (plus direct LAN/ZeroTier IP input). Click **`+ Host Local Lobby`** to spin up the built-in zero-UAC `LocalLobbyServer.cs` (identical Lobby API, no Node.js required) where you are automatically **Admin**.
  - **`ONLINE`:** Connects to your Debian VDS white IP (`<VDS-IP>:8088`), displaying live green/red online badge, ping (`ms`), protocol `v13`, and lobby state.
- **Player vs Admin roles in the Lobby:**
  - **Regular Players** (no Admin Token): see live Mod (`✓ Mod Ready` / `✗ Mod Missing`), Map, and all slots; click **`Join Slot`** on an open human slot, pick their Faction/Team, click **`Ready Up`**, and automatically launch (or click **`JOIN / LAUNCH GAME`** / **`REJOIN MATCH`**) when the Admin starts.
  - **Admin** (automatic in your own Local Lobby; unlocked via **`Admin Login`** in Online VDS): edits Mod, Map, Seed, Presets (`1v1`, `2v1 Co-op`, `2v2 Co-op`), `+ Slot`, slot roles (`Human`/`AI`), `Kick`, **`START MATCH`**, and **`Stop Match`**.

---

## 4. Packaging & Deployment Procedure

### Step 1 — Build the bundle on Windows
```powershell
# Logic-only Vanilla bundle (~113 MB .tar.gz):
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\make-debian-server-bundle.ps1

# Optional: include Contra X directly in the tarball (~2.1 GB mod archives):
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\make-debian-server-bundle.ps1 -IncludeMod "GLM\Contra\10.0.2 Beta 2 Patch 1"
```

### Step 2 — Deploy on Debian `amd64` VDS
```bash
# On Windows: upload tarball
scp build\ship\ZeroHour-Debian-Server-*.tar.gz root@YOUR_VDS_IP:/opt/

# On Debian VDS: unpack & configure
mkdir -p /opt/zh-server && cd /opt/zh-server
tar -xzf /opt/ZeroHour-Debian-Server-*.tar.gz --strip-components=1
cp .env.example .env
# Edit .env: set PUBLIC_HOST=<YOUR_VDS_IP> and ADMIN_TOKEN=$(openssl rand -hex 24)

# Open firewall (UDP 8088 = GNS game traffic, TCP 8088 = white-IP status & admin API)
sudo ufw allow 8088/udp && sudo ufw allow 8088/tcp

# Start always-on Docker Compose service
docker compose up -d --build
```

### Step 3 — Optional: Add Contra X without rebuilding the container
```powershell
# From Windows PowerShell, copy the exact 12 .gib files into bundle/mods:
scp -r "C:\Program Files (x86)\Steam\steamapps\common\Command & Conquer Generals - Zero Hour\GLM\Contra\10.0.2 Beta 2 Patch 1" root@YOUR_VDS_IP:"/opt/zh-server/bundle/mods/Contra 10.0.2 Beta 2 Patch 1"
```

---

## 5. Automated Verification
- `node --test docker/dedicated-server/manager.test.cjs`: **3/3 PASS** (input validation, public status/maps/mods, `401`/`503` admin gates, authoritative lobby claim/player/admin/kick/start/stop/stale-reap, live `generalszh.exe` start -> `waiting` -> `409` -> `/logs` -> `/match/stop`).
- Minimal bundle vs full Steam client (`make-debian-server-bundle.ps1 -UltraMinimal`): **PASS** (`dataHash=0x13C378F6`, `mapCRC=0x15F63DEA`, 0 mismatches).
- `ZeroHourCoopLauncher.exe --self-test` (Repo & Friend ZIP modes, incl. embedded `LocalLobbyServer` loopback check `LocalLobby=OK`): **PASS**.
