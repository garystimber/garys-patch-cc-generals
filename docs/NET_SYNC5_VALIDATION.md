# Sync5 playback check — 2026-12-12

Binary: `build/win32-netcode/GeneralsMD/Release/generalszh_sync5.exe` (protocol v5). Separate from stride5. No wire or game asset changes in this step.

The snapshot applier used to consume only the latest model flags on each render, missing short flash transitions. It now visits intermediate received samples for visual pulses across gaps of up to six ticks. It cannot recover a state never received. Continuous poses still use the normal track.

Previously object-only cues looked up live objects after despawn. Explicit event coordinates still take precedence. Otherwise FX and audio use event-tick coordinates, including a bounded history for recently removed visible proxies (512 tracks, 30 ticks). No additional events are synthesized on disappearance. Ghost/contained proxies are excluded. Unresolved spatial sounds are skipped rather than played globally.

## Automated results

- `net_protocol_tests.exe`: passed. Covers skipped transitions, interpolation across a missing snapshot, independent cue delays of 0–31 ticks, stale event rejection, capacity and expiry. Jitter was simulated in tests, not imposed on the transport.
- `scripts/net-build-smoke.cjs` production, 200 ms receive lag / 15% loss: 6/6 commands accepted, 472 snapshots, 32 hash checks, no mismatch, resync or decode error. Eight audio events received, no FX events in this scenario.
- `scripts/net-queue-pair.cjs`: independent queues, progress, cancellation and refunds passed. Both clients had 112 snapshots and seven successful hash checks each.
- `git diff --check`: clean.

## Remaining in-game checks

Watch infantry transitioning from moving to idle and back; confirm brief flashes clear. Follow a moving unit until removal and check that a destruction cue stays at the scene, with no duplicate or map-wide sound. Compare normal and delayed play. Headless tests do not confirm rendering or audible output. No live matches stopped or replaced.
