# S5-06 / Phase 5D — 2026-12-13

Base: netcode/main 271fe2f. Matched server and client: `build/win32-netcode/GeneralsMD/Release/generalszh_place7.exe` (protocol 7). Do not mix with CTO’s original v5 or the intermediate v6. The local alternate link script is `build/win32-netcode/link_place7.bat`. The previous executable was not replaced.

- 3510613: owner-only sparse completed object upgrades, full and delta snapshots including reset, and early `[CrashDiag]` stderr reporting under `-renderDiag` in ReleaseCrash. The generic dialog alone does not identify a cause.
- a5dbaab, 20b123b: per-object owner cooldowns and progress; shared timers read without starting them. Deadlines use the server frame adopted by GameLogic. Not an enemy cooldown feed.
- Placement: tagged network orders are checked at execution after selection resolves. The server uses the engine's placement rules. A failed order returns CommandReject to the sender with its sequence; the client maps the reason to the engine's localized UI. An entirely failed line reports failure; partial line placement keeps native behavior. The console ACCEPT log is admission, not execution; the final summary accounts for placement failures.
- Forwarding: removed the older, narrower GameLogic forwarding loop. GameEngine remains the only interactive sender. The previous path could overlap in responsibility, but the first sender also removed messages, so this does not establish the cause of a double click. Repeated legitimate commands with distinct sequences are not coalesced.

## Final build checks

- net_protocol_tests.exe: all passed, including upgrade and timer delta/reset cases.
- scripts/net-build-smoke.cjs with 200 ms receive delay and 15% loss: placement returned exactly one code 3 for sequence 2 at HQ, retained 10000, then completed a legal retry with 9000. 457 snapshots, 30 hash checks. Initial test sampled at 75% construction; extended its wait, preserving the 100% assertion.
- Production: 6 accepted, one new dozer after cancellation/requeue, power 0 to 10, 464 snapshots / 27 hash checks. Upgrade: 4 accepted, 500 refunded, radar enabled on completion, 400 snapshots / 25 hash checks. All three: zero hash mismatches, resyncs or decode errors.
- scripts/net-queue-pair.cjs: two independent queues, second-item cancellation and refunds passed. Headless scripts bypass the interactive input path.

## Open in-window checks

Run both ends on v7, from the installed game directory. Use `-renderDiag` with stderr captured. The isolated agent previously had no usable graphics adapter. Confirm startup and capture `[CrashDiag]` plus preceding output if it fails. Check `[AnimDiag]` and `[Presentation]` alongside actual movement. Compare a single click with `[NetClient] fwd` lines and unit count. Confirm localized placement text, line placement, object upgrade buttons and timer display. Owner power totals were verified, not enemy power or the reported enemy behavior. This is not visual sign-off.
