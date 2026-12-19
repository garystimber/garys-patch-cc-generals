# Phase 5D — economy and rally points (protocol 8)

Separate release: `build/win32-netcode/GeneralsMD/Release/generalszh_economy8.exe`. Both ends must use v8. No changes to native refund, sale or unit behavior.

Input audit: CommandXlat and GUICommandTranslator emit the building object ID followed by a location. The validator and dispatcher expect that same order. Construction cancellation and sale are zero-argument actions on the current selection. Both already worked on the server. Missing: the accepted rally position never returned to the control bar.

The owner now receives an optional quantized destination in full and delta snapshots. Nonowners and ghosts do not receive this field. A display override supports explicit clearing without passing null to native exit setters. An updated selected building invalidates its control bar; native non-network display is unchanged.

Verification: protocol tests passed (signed positions, origin versus absence, removal, hashes). `scripts/net-build-smoke.cjs` scenario `economy` with 200 ms receive delay and 15% loss: 10/10 accepted. Started with 10000, paid 500, cancelled at 2% and got 500 back. Rebuilt on the same site under a new object ID. Received both requested XY positions (1220,550 then 1250,600). Selling the completed building returned 250; final funds 9750. 583 snapshots, 36 hash checks, zero mismatches/resyncs/decode errors. `scripts/net-queue-pair.cjs` passed with 112 snapshots and 7 successful hash checks per client.

Not verified by the headless test: visual marker positioning, real mouse clicks, subsequent unit pathing or the earlier helicopter-related client exit. The two-client queue test is not a rally privacy test.
