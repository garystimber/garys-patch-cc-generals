# v7 follow-up — 2026-12-13

`generalszh_flight7.exe` built separately from place7. No protocol change. The owner's console stopped near frame 6666 at 120 FPS. No crash code was present. No proof yet that removal caused the exit. Client ID reservation now applies to only one proxy; nested creations and effects keep a monotonic local counter instead of resetting it to 0x40000000 on every creation. Delayed deletion cannot erase a replacement mapping. `-renderDiag` adds `[ExitDiag]` at the OS exception handler, outer catch and GameMain return with frame and phase. Abrupt termination can still bypass these. Verify in the rendered client; the headless stub does not execute proxy rendering or deletion.

## Production

Installed INIZH.big sets ChinaInfantryRedguard quantity to two. `scripts/net-build-smoke.cjs` quantity scenario with 200 ms receive lag / 15% loss: one Red Guard entry 501 spawned IDs 154,155; one Tank Hunter entry 502 spawned ID 158. Each order cost 300 once. 998 snapshots, 70 hash checks. Production scenario: cancelled 101, requeued 102, one dozer ID 153, 468 snapshots, 29 hash checks. Zero mismatches, resyncs or decoder errors. Protocol tests passed. The scripts bypass mouse input. For UI reports match `[UnitOrder]` with `[UnitQueue]` and `[UnitSpawn]` by production ID and producer. Do not debounce legitimate rapid purchases.

## Before 5E

STAGE5_CLIENT.md defines 5E as a launcher, not a parity certification. First verify the client exit in a real match. Audit found that S5-06 sends rank, science points and sciences but ClientSnapshotApplier did not apply them and Player getters read local fields. Prioritize this gap. Selection, movement, rally points, construction, sale, repairs, transports, garrison, production and special powers have command schemas, which is not proof that their buttons, cursor feedback and resulting state all work. Add focused end-to-end checks before treating those mechanics as verified. Keep visual checks separate from headless results.
