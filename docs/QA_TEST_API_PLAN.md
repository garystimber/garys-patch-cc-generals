# QA Test API plan — drive and inspect a real client without screen capture

Author: Claude (QA), 2026-12-16. Status: **implemented (2026-12-16, Antigravity)** — gated behind `RTS_BUILD_OPTION_TEST_API` (`win32-netcode-qa` preset), compiled out of `win32-netcode` friend builds (enforced by `scripts/make-friend-package.ps1`). Headless scenarios verified; run `node scripts/qa-desktop.cjs` on an interactive desktop for windowed D3D/UI scenarios.

## Why
Desktop QA on 2026-12-15 (see STATUS.md, bugs B1–B6) was done by screenshots plus synthetic Win32 mouse/keyboard.
Problems with that approach:
- The game clips the cursor, and RDP warps it, so computer-use clicks failed.
- DirectInput needs scancodes.
- There was no way to read UI state: which button was under the cursor, whether the command bar was hit-testable, money, or the selection.
- Every check meant a screenshot plus a guess.

Bugs like B1 (a click falls through the command bar) and B3 (the frozen presentation) need **exact UI-layer facts**, not pixels.

Goal: a local, opt-in control channel inside `generalszh.exe`. The fields that are always present are listed at the end of section 2. It lets a script or agent do three things:
1. **query** client state as JSON;
2. **inject** input through the engine's own input path, as if from a physical mouse or keyboard;
3. **wait/assert** on conditions.

Screenshots stay available as an optional artifact, never as the oracle.

## Design rules
- **Off by default.** It is enabled only by `-testApi <port>`, and that flag is accepted only together with `-connect`, `-dedicated` or `-headless`.
- **Binds 127.0.0.1 only.** Add an optional `-testApiToken <t>`. Never compile it into friend builds: gate it behind `RTS_HAS_NETCODE && RTS_TEST_API`, and make `make-friend-package.ps1` assert that the shipped exe was built without it.
- **No gameplay or logic change.** Handlers run on the main thread at one fixed point per frame, after `Mouse::update()` and before `createStreamMessages()`.
  - Queries are read-only.
  - Input is queued into the same device buffers that real hardware fills.
  - The server-authoritative path stays untouched: injected clicks still become GameMessages and go through `netClientForwardLocalCommands` → `CommandValidator`.
- **Transport:** newline-delimited JSON over TCP. There is no dependency; use winsock, which is already linked for GNS. Each request has the shape `{"id":1,"cmd":"...","args":{...}}`, and each reply has the shape `{"id":1,"ok":true,"result":{...}}`.
  - It can be driven from Node (`scripts/lib/zh-test-client.cjs`) or PowerShell, with no Python required.
- **Replaces the one-off env hooks** (`ZH_TEST_PRODUCTION_INPUT` in `GameEngine.cpp:1026`, etc.) over time.

## 1. Input injection (engine-level, not OS-level)
| cmd | args | implementation |
|---|---|---|
| `mouse.move` | `x,y` (game screen px) | push WM_MOUSEMOVE into `Win32Mouse::addWin32Event` (`Win32Mouse.h:81`) |
| `mouse.click` | `x,y,button=left\|right, holdMs=0` | down + up events through the same buffer, so the window manager, tooltips and the command bar all see them exactly as hardware input |
| `mouse.drag` | `x1,y1,x2,y2` | drag selection |
| `key.press` | `key` (`"M"`, `"ESC"`, `"CTRL+1"`) | inject into the Keyboard buffer before `Keyboard::createStreamMessages()` |
| `ui.click` | `window` name (e.g. `ControlBar.wnd:ButtonCommand01`) or `commandButton` template name (`Command_ConstructAmericaPowerPlant`) | resolve the gadget → screen rect centre → `mouse.click`. This tests the real hit path, unlike a direct callback |
| `camera.lookAt` | `x,y` world or `objectId` | `TheTacticalView->lookAt` |
| `world.click` | `objectId` or world `x,y,z`, `button` | world → screen via `TheTacticalView->worldToScreen`, then `mouse.click` |

Window and cursor focus no longer matter: injection works while the game window is in the background or minimized. The RDP and cursor-clip problems go away.

## 2. State queries (read-only JSON)
| cmd | returns |
|---|---|
| `state.summary` | frame (applied/logic), `logicHz`, `delayTicks`, fps, paused flag, ESC-menu open, local player index, money, power prod/cons, connection state, hash checks/mismatches/resyncs so far (the same numbers as `[NetClient] Summary`, which is otherwise printed only on exit) |
| `selection.get` | selected object IDs + template names |
| `objects.list` | filter by owner/template/kind: id, template, pos, health, construction %, status bits (UNDER_CONSTRUCTION, SOLD, DISABLED_UNDERPOWERED…), veterancy, production queue |
| `commandBar.get` | context (which object set), each button: index, command-button name, screen rect, enabled/greyed, hidden, progress, `isHitTestable` |
| `ui.hitTest` | `x,y` → topmost GameWindow under point (name, flags, hidden/disabled, owning layout) and whether the click would go to UI or to world. **The direct oracle for B1.** |
| `ui.windows` | open layouts / popups (ESC menu, message box, generals' powers) |
| `messages.recent` | last N GameMessages emitted locally (type + args) and last N UserCmds sent with seq. Lets a test assert "click on Ranger icon emitted 1047, not 1043" |
| `render.stats` | presented frames since start, last Present() timestamp, D3D device state (lost/ok), window minimized/occluded, current render target size, third-party d3d8 wrapper detected (module path). **Oracle for B3**: logic advances but presented frame count stalls |
| `eva.recent` / `text.recent` | recent on-screen messages ("Barracks rally point set", "cannot build there") |

Fields always present on every reply: `frame`, `appliedFrame`, `wallMs`.

## 3. Synchronisation
- `wait.frames {n}`: reply after n client frames.
- `wait.until {expr, timeoutMs}`: a small set of predicates, not a scripting language:
  - `money<=X`
  - `objectCount{template,owner}>=N`
  - `selectionContains id`
  - `commandBarContext==id`
  - `uiHitTestable x,y`
  - `appliedFrame>=F`
  - `windowOpen name`
- `capture.png {path}`: optional artifact. Post `MSG_META_TAKE_SCREENSHOT_PNG` (it already exists) and reply with the file path once it is written.

## 4. Server side (dedicated)
Add the same transport to `-dedicated -testApi <port>`. It is read-only, apart from the match controls the lobby already has.
- `server.summary`: frame, overruns, per-slot connection state, snapshot/event stats.
- `server.accepted {since}`: ring buffer of `ACCEPT` / `REJECT` (player, msgType, seq). This replaces grepping `server.out.log`.
- `server.objects`: the authoritative object list with the same schema as the client's `objects.list`, so tests can diff client vs server directly.
- `server.dropSlot {slot}`: force-drop a connection, to exercise B2 without killing processes.

## 5. Test runner and first scenarios
- `scripts/lib/zh-test-client.cjs`: about 150 lines; connect, send, await reply by id, timeout.
- `scripts/qa-desktop.cjs`: launches the server and 1–2 windowed clients with `-testApi` (real D3D, real window) and runs the scenarios below. Output goes to `build/qa-<stamp>/report.json` and the logs.

| id | scenario | pass condition |
|---|---|---|
| QA-B1 | select Barracks via `world.click`, then **immediately** (0, 1, 2, 5, 10 frames later) `ui.click` the first unit button | `ui.hitTest` says UI on every delay; `messages.recent` shows 1047, never 1043/1068; server `accepted` 1047 |
| QA-B1b | same for dozer → build button, building → Sell | the expected msg type each time (1049, 1052) |
| QA-B2 | `server.dropSlot 0` or kill the client, relaunch within 50 ms | the client is accepted (or retries and is accepted) within the 30 s budget |
| QA-B3 | sell the reactor, select the dozer, `key.press M` (locked Patriot); repeat 20× with and without `d3d8.dll` in the game dir | `render.stats.presented` keeps increasing; device ok |
| QA-B4 | `key.press ESC`, wait 5 s, read `state.summary` | `logicHz>0`, `delayTicks` stays near 4 (or documented as intended) |
| QA-3 | one `ui.click` on Dozer | exactly +1 dozer in `objects.list`, money −1000, one server ACCEPT |
| QA-4 | sell the power plant | powered buildings get DISABLED_UNDERPOWERED in `objects.list` on both client and server; they recover after a rebuild |
| QA-6 | rejoin | `objects.list` client == server after the full snapshot; rank/XP equal |
| QA-8 | rally right-click | `eva.recent` has "rally point set"; the rally point is in `objects.list` for the producer |

Each scenario is then a deterministic and fast regression. The VM is only needed for the real-LAN and clean-machine checks: the friend package and the VC runtime (B5).

## 6. Order of work (suggested)
1. Transport + `state.summary` + `messages.recent` + `render.stats`. This is small, and it immediately makes B3 and B4 measurable.
2. `ui.hitTest`, `commandBar.get`, mouse/key injection, `ui.click`. This is enough for B1.
3. `objects.list` on the client and server, plus `server.accepted`, then the `qa-desktop.cjs` scenarios.
4. Wire `qa-desktop.cjs` into the regression gate in STATUS.md ("How to build and test"); retire the `ZH_TEST_*` env hooks one by one.

## Acceptance for the API itself
- Without `-testApi`, the binary behaviour and CRCs are unchanged:
  - `dedicated-soak` CRC `0xEC5F888A`;
  - `net-proxy-lifecycle` PASS.
- With `-testApi` but no commands, the same CRCs hold and a 4v4 shows no measurable tick cost.
- The friend-package build refuses `-testApi` with a clear error.

## Added later: comparing whole matches and unit logic (2026-12-29)
These work in the server, in a client and in a replay window, which stands in for the original game (same commands, same object ids).
- `match.log {path, every:150}`: one line per object every N frames (state, buttons, weapons, passengers, position). Compare the files of
  two games to find objects that are missing or stay different.
- `match.hot`: where units fight, die or use abilities right now: `[[id,template,owner,x,y,score],...]`. Tells a camera script where to look.
- `match.fast {on}`: play a replay as fast as the PC can.
- `logic.get {ids|owner}`, `logic.enter {pairs}`, `logic.click {clicks}`: the state line, the "may enter" cursor, a press of a command button.
- `logic.play {player}`: a replay window becomes that player, whose clicks then count.
- `ws.purchases`, `ws.buy {pairs}`: every upgrade button of a unit; buy one with all checks of the original.
- `ZH_CRC_PARTS=1` (environment): prints the checksum of a frame part by part, with the pathfinder and the unit groups, to find why a replay
  leaves the recorded match. Workshop commands (`ws.money`, `ws.spawn`) are not in the replay and always lead to a mismatch.
