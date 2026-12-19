# Phase 5D owner progression — 2026-12-13

`generalszh_science7.exe` is a separate protocol v7 build retaining Flight7 diagnostics. ClientSnapshotApplier now routes owner progression through Player::refreshNetworkProgression. It updates rank, unspent points and owned sciences without invoking local rewards, script notifications or power activation. Changes invalidate the control bar, which repopulates shortcuts on its next update. `[Progression]` lines appear under `-renderDiag` on changes.

Final release: protocol tests passed, including rank and science delta decoding. `scripts/net-build-smoke.cjs` scenario `science` on Tournament Desert with 200 ms receive delay and 15% loss: Red Guard Training moved from 1 point / 0 owned to 0 points / 1 owned. A second request left 0 points / 1 owned. 109 snapshots, 6 hash checks, zero mismatches, resyncs and decode errors. The headless client also ran the same mirror helper against synthetic promotion, reset, unchanged data and invalid science IDs, not a live rank promotion.

Remaining: verify rendered control bar, promotion and shortcut behavior in the interactive session. Protocol v7 does not send partial XP; on rank change the displayed skill points start at the new rank threshold. This work does not establish the cause of the helicopter-related exit.
