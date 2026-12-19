# Native-engine multiplayer compatibility checks: basic8

Baseline 7089ec3, v8 unchanged. Reference: this checkout's native GameLogicDispatch and client message emitters, not an independent retail replay comparison. No percentage of game functionality is implied.

## Source audit

100 unique `case GameMessage::MSG_*` names in GameLogicDispatch.cpp across conditional branches. 86 also referenced in CommandValidator.cpp. The other 14: new game/clear game data, two CRC messages, replay camera/popup, three debug commands, three ALLOW_SURRENDER actions and two path-build meta events outside the forwarded range. Do not blindly whitelist these. Verify actual waypoint behavior separately. Enum labels without an active handler are not evidence of missing mechanics.

Compared fixed argument layouts to dispatch reads (including shared line construction and conditional retaliation branches). Found MSG_INTERNET_HACK: ControlBarCommandProcessing emits no target and onInternetHack uses selection. Old validator expected one target. Reproduced action 1076 rejected for argument count before correction. Engine regression now accepts 14 zero-argument actions and rejects an extra integer on each. This tests admission only, not actual income accrual.

## Repeatable checks

Build with link_basic8.bat in build/win32-netcode. From repo root run `node scripts/net-basics.cjs` (seven ports from 8180; optional exe, game directory, base port). First six use 200 ms simulated receive lag and 15% loss. The independent two-owner test uses normal loopback. 7/7 passed, 206 total client hash checks across eight client summaries, no mismatch, resync or decode error.

- Production: queue progress, cancellation, refund, requeue, one additional dozer, power increase and completed structure.
- Economy: cancel construction, rebuild, set and change rally, sell for half.
- Placement: occupied site rejected once without charge, valid retry completed.
- Upgrade: radar charge, cancel, refund, completion and ownership.
- Science: one point spent once, repeat purchase.
- Quantity: one queue entry each; two Red Guards and one Tank Hunter respectively.
- Two owners: independent ordered queues, second-slot cancellation, refunds.

Also passed net_protocol_tests.exe, `node scripts/net-proxy-lifecycle.cjs` (selection actions, 64 aircraft cycles and passenger checks), `node scripts/local-match.cjs --smoke` and `node --test scripts/local-match.test.cjs` (5/5).

## USA and GLA collection (basic8, ee72ba5)

Run `node scripts/net-supply.cjs` from the repository root (optional exe, game directory, first of two ports; default 8190). Two independent server/client pairs on Tournament Desert, seed 42, normal loopback. No game code changes. Earlier test sampled the stash at 99% and attempted the USA supply order with power plant at 61%; increased waits, retaining completion checks.

- GLA: 10000 → 8500 for stash. Original worker 144 plus new worker 150. Client observed 8575 then 8650; server logged those balances on frames 1800 and 2400. 2/2 orders accepted, 1147 snapshots, 76 hash checks.
- USA: 10000 → 9200 for power → 7200 for supply center. Power 5/0 → 5/1, one Chinook. Client observed 7800 then 8400; server logged those balances on frames 2700 and 3300. 4/4 orders accepted, 1845 snapshots, 123 hash checks.
- No hash mismatches, resyncs or decode errors. Post-build client balances were checked against surrounding 300-frame server samples, not an exact-frame replay. The test observes automatic income without manual collection orders. It does not isolate which GLA worker delivered, exhaust a supply source or verify rendered UI.

## Open acceptance checks

Prioritize China supply collection, depletion and retargeting, idle worker/hero selection inside transports (native getContainedBy vs mirror), waypoints, hotkeys, grouping and formations, repair/heal, garrison and tunnel orders, veteran progression, fog and stealth, power loss and recovery, faction abilities and cooldowns, defeat/victory and disconnects. Check live UI clicks, animations, audio, placement feedback and aircraft crash separately. Headless commands bypass mouse input. Snapshot hash agreement is not a retail gameplay comparison.
