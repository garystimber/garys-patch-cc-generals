# Phase 5E — local Windows launcher

Double-click `Play Zero Hour.cmd` at the repository root in your normal Windows session. Leave the console open. The default is Host as China vs hard USA on Tournament Desert, windowed 1280×720 at a 120 FPS cap. Exit the game normally to end the local session. Ctrl+C stops this launcher's children. Other matches are not targeted.

Requires Node on PATH (tested on 22.16.0 / 24.22.3), installed game data and `build/win32-netcode/GeneralsMD/Release/generalszh_supply9.exe`. This checkout's current build uses `link_supply9.bat` from `build/win32-netcode`. Both ends use this same binary. The launcher selects a free UDP port and requires the child server to report loopback binding, v9 and the expected human count before starting clients. This is not a LAN or Internet lobby.

Edit `match.json` to change settings. Use map display names and enough starting positions. Each slot is `human`, `ai_easy`, `ai_medium` or `ai_hard`, a colon, faction and `@` team number. First slot must be human. One or two local human slots; each gets a separate process. Factions: china, usa, gla, china_tank, china_infantry, china_nuke, usa_laser, usa_airforce, usa_superweapon, gla_demo, gla_toxin, gla_stealth. Example for Twilight Flame: `["human:china@1", "human:usa@1", "ai_medium:gla@2"]`. For solo play with an AI teammate use `ai_medium:usa@1` instead of the second human.

Each launch saves settings, server.log and client-<slot>.log under `build/match-logs/<timestamp>-<pid>/`. Render diagnostics are enabled. For unexpected exits check the end of the client log for `[ExitDiag]` or `[CrashDiag]`. Logs are local and retained; no automatic upload.

Verified: `node scripts/local-match.cjs --check`, `node scripts/local-match.cjs --smoke`, `node --test scripts/local-match.test.cjs` (5 passed), and the protocol suite. The default and two-human co-op tests ran 210 ticks with client snapshots and successful hash checks. Server team logs confirmed both humans allied against the AI. Missing map exited before any client log was created. Headless tests do not validate Explorer double-click behavior, rendering, mouse input, or the previous helicopter-related exit.
