# Headless Zero Hour Dedicated Server (Debian `amd64` + Docker Compose)

Run an always-on, server-authoritative C&C Generals: Zero Hour (Vanilla or Contra X) dedicated server on a Debian `amd64` VDS — **without installing Steam or the full original game on the server**, and with a **public ("white") IP status endpoint** so you and your friends immediately see when the server is UP.

---

## Architecture

- **Engine (`generalszh.exe -dedicated` under 32-bit Wine inside Debian Bookworm `amd64`):**
  - 100% headless: zero GPU, zero X11, zero audio, zero Direct3D8, zero Steam client.
  - Uses only the minimal logic-only data files (`INIZH.big`, `MapsZH.big`, `TerrainZH.big`, `Patch*.big`, `Data/Scripts/`, etc.) packaged from your Windows PC by `scripts/make-debian-server-bundle.ps1` (skips ~600+ MB of textures, speech, music, and audio).
- **Always-on Manager & Status API (`manager.js` on TCP `8088`, same port number as UDP `8088` game traffic):**
  - **Public (no login needed):**
    - `GET http://<WHITE-IP>:8088/` — live browser status page (auto-refreshes every 5s).
    - `GET http://<WHITE-IP>:8088/status` — JSON status polled by `ZeroHourCoopLauncher.exe` (green/red online badge, ping ms, `idle` / `waiting` / `in_match`, map, mod, connected humans, frame, uptime).
    - `GET http://<WHITE-IP>:8088/mods` and `GET /maps` — lists installed mods & maps.
    - `GET http://<WHITE-IP>:8088/health` — Docker healthcheck.
  - **Admin-only (`X-Admin-Token` or `Authorization: Bearer <ADMIN_TOKEN>`):**
    - `POST /match/start` — start a Vanilla or Contra X match remotely right from `ZeroHourCoopLauncher.exe` (or `curl`).
    - `POST /match/stop` — stop the running match cleanly.
    - `GET /logs?tail=200` — inspect live dedicated server logs.

---

## Step 1 — Package the Minimal Server Bundle on Your Windows PC

Run this once on your Windows PC (does **not** touch your Steam Zero Hour folder):

```powershell
# Vanilla Zero Hour minimal bundle (logic-only, no textures/audio/speech/music):
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\make-debian-server-bundle.ps1

# Include Contra X (10.0.2 Beta 2 Patch 1) so the VDS can host Contra X too:
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\make-debian-server-bundle.ps1 -IncludeMod "GLM\Contra\10.0.2 Beta 2 Patch 1"
```

This creates a ready-to-upload folder (and `.tar.gz` / `.zip`) in `build\ship\ZeroHour-Debian-Server-<sha>\` containing:
- `docker-compose.yml`, `Dockerfile`, `manager.js`, `.env.example`, `README.md`
- `bundle/bin/` (`generalszh.exe`, `GameNetworkingSockets.dll`, crypto/protobuf/abseil/zlib + 32-bit VC++ runtime DLLs)
- `bundle/data/` (minimal logic-only Zero Hour `.big` + scripts)
- `bundle/mods/` (optional mod `.gib`/`.big` folder, e.g. `Contra 10.0.2 Beta 2 Patch 1/`)

---

## Step 2 — Deploy on Your Debian `amd64` VDS

1. **Install Docker & Docker Compose plugin on Debian** (if not already installed):
   ```bash
   sudo apt-get update
   sudo apt-get install -y ca-certificates curl
   curl -fsSL https://get.docker.com | sudo sh
   sudo usermod -aG docker "$USER"
   ```
   *(Log out and back in if you just added yourself to the `docker` group.)*

2. **Upload the bundle to your VDS** (example using `scp` from Windows PowerShell):
   ```powershell
   scp build\ship\ZeroHour-Debian-Server-*.tar.gz root@YOUR_VDS_IP:/opt/
   ```
   Then on the VDS:
   ```bash
   mkdir -p /opt/zh-server && cd /opt/zh-server
   tar -xzf /opt/ZeroHour-Debian-Server-*.tar.gz --strip-components=1
   ```

3. **Configure `.env`**:
   ```bash
   cp .env.example .env
   nano .env
   ```
   Set at minimum:
   - `PUBLIC_HOST=<your-vds-white-ip>`
   - `ADMIN_TOKEN=<long-random-secret>` (generate with `openssl rand -hex 24`)
   - Optional: set `AUTO_START=true` if you want a lobby waiting 24/7 on boot.

4. **Open firewall ports** (UDP `8088` for game packets + TCP `8088` for status/control):
   ```bash
   sudo ufw allow 8088/udp
   sudo ufw allow 8088/tcp
   ```
   *(Also open `8088/udp` and `8088/tcp` in your VDS provider's cloud firewall/security group if applicable.)*

5. **Build & start the always-on service**:
   ```bash
   docker compose up -d --build
   docker compose logs -f
   ```

6. **Verify it is UP via your white IP**:
   - Open `http://<YOUR_VDS_IP>:8088` in any browser — you should see **ONLINE — IDLE** (or **WAITING**).
   - Or run `curl http://<YOUR_VDS_IP>:8088/status`.

---

## Step 3 — Connect & Rule the Lobby from `ZeroHourCoopLauncher.exe`

1. Open `ZeroHourCoopLauncher.exe` and click **`ONLINE`** in the top toggle bar.
2. Enter `<YOUR_VDS_IP>:8088` and click **`Connect`** — the server bar shows green **ONLINE**, ping (`ms`), protocol `v13`, and the live lobby.
3. **Regular Players (Friends):** No token needed! Enter your nickname, click **`Join Slot`** on any open human slot, pick your Faction & Team, and click **`Ready Up`**. Your game launches automatically when the Admin starts!
4. **Admin (You):** Click **`Admin Login`** on the right, enter your `ADMIN_TOKEN` (saved locally — never included in friend zips), configure Mod, Map, Seed, Slots/AI, and click **`START MATCH`** (or **`Stop Match`** to return everyone to the lobby).

---

## CLI Examples (`curl`)

```bash
# Public status check (anyone can run)
curl http://YOUR_VDS_IP:8088/status

# Start a Contra X 2v1 co-op match (admin token required)
curl -X POST http://YOUR_VDS_IP:8088/match/start \
  -H "Content-Type: application/json" \
  -H "X-Admin-Token: YOUR_ADMIN_TOKEN" \
  -d '{
    "map": "ArmoredFury",
    "mod": "Contra 10.0.2 Beta 2 Patch 1",
    "players": ["human:usa_airforce@1", "human:china_nuke@1", "ai_hard:gla_demo@2"],
    "seed": 42
  }'

# Stop match
curl -X POST http://YOUR_VDS_IP:8088/match/stop \
  -H "X-Admin-Token: YOUR_ADMIN_TOKEN"
```
