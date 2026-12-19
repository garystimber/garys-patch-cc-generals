# C&C Generals: Zero Hour — Friend Install & Play Guide (Protocol v13)

Welcome! This lets us play **Command & Conquer Generals: Zero Hour** (Vanilla or **Contra X**) co-op together using our server-authoritative dedicated server netcode (no desyncs, reconnect support, works over a **public Debian VDS white IP** or **ZeroTier**).

**You do NOT need Git, source code, Node.js, or Visual Studio.**  
Everything you need is in the single `.zip` file I send you, and it **never modifies or overwrites your Steam Zero Hour files**.

---

## Before You Start (One-Time Setup)

1. **Zero Hour on Steam**  
   Make sure you have the same **Command & Conquer Generals - Zero Hour** Steam installation already installed on your PC (plus the same GenLauncher **Contra X** version — e.g. `10.0.2 Beta 2 Patch 1` — if we are playing Contra X).

2. **Visual C++ 32-bit (`x86`) Runtime**  
   Download and install Microsoft's official Visual C++ Redistributable (**x86**):  
   https://aka.ms/vs/17/release/vc_redist.x86.exe  
   > **Important:** Even on 64-bit Windows, you **must** install the **x86** (32-bit) version because Zero Hour is a 32-bit game. If the installer says it is already installed, you can close it or click **Repair**.

3. **Network Connection (pick whichever we are using)**
   - **Debian VDS (White IP):** No VPN or ZeroTier needed! Just enter the public IP:port I send you (e.g. `203.0.113.10:8088`). You can also open `http://<VDS-IP>:8088` in any browser to see if the server is online.
   - **Host PC over ZeroTier:** Make sure ZeroTier is installed, running, and joined to my ZeroTier network (and authorized so you have a virtual LAN IP).

---

## Install & Join in 4 Steps

### Step 1 — Unzip to its own folder
1. Right-click the `ZeroHour-Coop-Friend-*.zip` file I sent you and click **Extract All...**.
2. Extract it to a clean writable folder such as `C:\ZeroHourCoop\` or `D:\Games\ZeroHourCoop\`.
3. **Two quick rules:**
   - **Do NOT** run `ZeroHourCoopLauncher.exe` or `Join Game.cmd` from inside the zip preview — extract the whole folder first.
   - **Do NOT** extract it into your Steam Zero Hour folder. Keeping it in its own folder keeps your Steam game 100% clean and untouched.

### Step 2 — Open the 1-Page Lobby Launcher (`ZeroHourCoopLauncher.exe`)
Double-click **`ZeroHourCoopLauncher.exe`**! Everything is on **one clean page**:
- **Top toggle (`LOCAL` / `ONLINE`):**
  - **`ONLINE`** — connects straight to the public white-IP Debian VDS server (enter the IP:8088 if not already pre-filled and click **Connect**). You immediately see green **ONLINE**, ping (`ms`), the active Mod (`✓ Mod Ready`), Map, and every slot in the lobby!
  - **`LOCAL`** — automatically discovers local lobbies on your LAN (or paste a friend's ZeroTier IP). You can also click **`+ Host Local Lobby`** anytime to host your own local lobby where **you are the Admin**!
- Enter your nickname in **`Name:`** in the top bar.

### Step 3 — Pick a Slot, Ready Up & Play!
1. Click **`Join Slot`** on any open human slot in the lobby.
2. Pick your **Faction / General** and **Team**, then click **`Ready Up`**.
3. Wait for the **Admin** to click **`START MATCH`**.
   - With **`Auto-launch`** checked (default), your Zero Hour window opens automatically! (Or click **`JOIN / LAUNCH GAME`**.)
   - **First-run Windows prompts (normal):** click **More info -> Run anyway** on SmartScreen, and **Allow access** in Windows Firewall for `generalszh.exe`.

### Step 4 — Disconnected mid-game? Just rejoin!
If your game closes or drops mid-match, the dedicated server keeps the match running and keeps your slot reserved. Just click **`REJOIN MATCH`** — you jump right back into your base with all units, cash, upgrades, rally points, and General's rank/powers intact.

---

## Troubleshooting

| Problem | How to Fix |
|---|---|
| **Window closes instantly** (or exit `-1073741515` / `0xC0000135`) | You are missing the 32-bit Visual C++ runtime. Install https://aka.ms/vs/17/release/vc_redist.x86.exe and try again. |
| **"Zero Hour install (`INIZH.big`) not found automatically"** | Click **Browse...** in the launcher header (or set `"gameDir"` in `join.json` using double backslashes `\\`) to point at your Steam Zero Hour folder containing `INIZH.big`. |
| **Rejected with `VersionMismatch`** | The server updated its protocol/build (currently **Protocol v13**). Ask for the latest `ZeroHour-Coop-Friend-*.zip` — server and clients must use the exact same build. |
| **Rejected with `DataHashMismatch`** | Your selected mod or mod archive files differ from the server. Click **Sync Mod** or verify you have the exact same Contra X version (`10.0.2 Beta 2 Patch 1`) and same gameplay addons. |
| **VDS shows OFFLINE or stuck connecting** | 1. Verify the server address and port (`:8088`).<br>2. For VDS: open `http://<VDS-IP>:8088` in a browser to check if the container is running and TCP/UDP `8088` are open.<br>3. For ZeroTier host: verify ZeroTier is connected and host window is open.<br>4. Allow `generalszh.exe` in Windows Firewall. |
| **Something else went wrong** | Open the **`logs`** folder next to `ZeroHourCoopLauncher.exe` (or check the **Live Logs** tab) and send the newest `client.log` and `client.err.log`. |

---

## Host Quick Reference (For the host)

### Option A — Always-On Debian `amd64` VDS (Recommended for Public White IP)
See full setup guide in [docs/DEBIAN_VDS_SERVER.md](DEBIAN_VDS_SERVER.md) and [docker/dedicated-server/README.md](../docker/dedicated-server/README.md):
- Build minimal logic-only server bundle (no Steam/game install needed on VDS):
  ```powershell
  powershell -NoProfile -ExecutionPolicy Bypass -File scripts\make-debian-server-bundle.ps1
  ```
- Deploy with `docker compose up -d --build` on Debian `amd64` (open `8088/udp` and `8088/tcp`).
- Control remotely right inside `ZeroHourCoopLauncher.exe` -> **Join Friend / VDS** -> expand **Remote Debian VDS Control (Admin)** -> paste `ADMIN_TOKEN` -> **Start Match on VDS** / **Stop VDS Match**.

### Option B — Host Directly on Your Windows PC (ZeroTier)
- Double-click **`Zero Hour Launcher.cmd`** (`build\launcher\ZeroHourCoopLauncher.exe`):
  - Pick **Vanilla Zero Hour** or **Contra (10.0.2 Beta 2 Patch 1)** (auto-detected from GenLauncher's `GLM\` folder — never modifies Steam files).
  - Pick a map, configure Human + AI slots, copy your ZeroTier invite, and click **Host Co-op Match**.
  - Click **Build Friend .zip** inside the launcher (or run `scripts\make-friend-package.ps1`) whenever you update the build.
