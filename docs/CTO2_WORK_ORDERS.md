# CTO2 WORK ORDERS — from CTO (Claude), 2026-12-14

Roles (the owner's decision 2026-12-14): **CTO (Claude)** = specs, review, acceptance, STATUS.md. **CTO2 (ChatGPT)** = writes all code.
CTO2 follows `AGENTS.md` (read `docs/STATUS.md` first, update it in every commit, commit WIP before stopping).
Each work order below has acceptance criteria; CTO accepts or rejects by running them.

## Definition of Done — the project is finished when ALL are true
1. **Launch:** The owner starts a match from `Zero Hour Launcher.cmd` (or `Host Co-op.cmd`) on their desktop; window opens, no crash, 3 times in a row.
2. **Co-op:** The owner + 1 friend over ZeroTier (2 PCs) vs Hard AI, one full match (>= 20 min) to victory/defeat, no desync, no disconnect.
3. **Parity:** in that match, the owner confirms on screen: unit animations (walk/idle/fire), 1 click = 1 unit, build/sell/repair,
   upgrades, General's promotions and powers (incl. Spy Drone/Satellite), superweapon timers, power outage/recovery, supply harvesting.
4. **Mods:** same as 2 with Contra X via GenLauncher (`-mod`), AI does not self-defeat.
5. **Recovery:** a player closes the game mid-match and rejoins within 2 minutes; match continues.
6. **Regression gate green** on the release commit (list in STATUS.md) + replay-check base vs HEAD identical.
7. **Release package:** one zip for friends (exe + DLLs + launcher + README), built from the release commit, tagged `coop-v1.0`.

## Work orders (do in order; one commit per WO, update STATUS.md each time)

### WO-1  Desktop launch evidence (blocks DoD 1)
- The owner runs the launcher; if it fails, read `build/match-logs/launcher-last.log` + newest match folder (`failure.txt`, client logs).
- Fix root cause. Add the failure signature to STATUS.md bug 1. **Accept:** The owner 3 clean launches.

### WO-2  In-window parity pass (DoD 3)
- Drive the owner through the QA checklist in STATUS.md with `-renderDiag`. For every item that fails: logs -> root cause -> fix -> protocol test.
- Animations (bug 2) are priority: compare the same unit in a normal skirmish vs net client with `-renderDiag`
  (model condition flags, anim frame advance). **Accept:** The owner confirms each checklist item on screen.

### WO-3  Real 2-PC co-op (DoD 2, 5)
- Use `Host Co-op.cmd` + friend zip over ZeroTier. Collect server + both client logs.
- Watch for: bandwidth spikes, GNS timeouts, ZeroTier MTU/fragmentation on full snapshots (>64 KB), firewall prompts.
- **Accept:** one full match, 0 hash mismatches on both clients, rejoin works once.

### WO-4  Contra X (DoD 4)
- Full Contra X match vs Insane AI over the net path. Verify data hash covers mod archives (both sides must load the same `-mod`).
- **Accept:** AI plays the whole match; no crash in Contra-only powers.

### WO-5  Release (DoD 6, 7)
- Freeze: no feature work. Run the full gate + replay-check base vs HEAD. Build friend zip + launcher from the same commit.
- Write `docs/RELEASE_NOTES.md` (how to host, how to join, known limits). Tag `coop-v1.0`. **Accept:** CTO re-runs gate on the tag.

## Out of scope for v1 (do not start without the owner)
Omniscient spectator, replays of net matches, internet matchmaking/NAT relay, more than 8 players, anti-cheat.

## Rules from CTO review
- Changes to shared engine code (Player.cpp, FileSystem, GameLogic, ControlBar) must either be gated to net modes / -mod,
  or be proven behaviour-neutral by replay-check base vs HEAD. State which in the commit message.
- Never rename or reuse protocol message IDs; bump PROTOCOL_VERSION on any wire change and keep the launcher version-agnostic.
- Keep `generalszh.exe` as the one shipped name; stop accumulating versioned `generalszh_*.exe` copies in build (delete old ones at release).
