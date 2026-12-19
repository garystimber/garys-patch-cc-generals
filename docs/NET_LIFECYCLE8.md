# Aircraft proxy regression — protocol v8

Run `node scripts/net-proxy-lifecycle.cjs` from the checkout. The script runs a separate headless process (30-second bound, AI-only Tournament Desert, one tick, opt-in environment flag). It uses the normal map bootstrap and the same ClientSnapshotApplier::applyObjects path as the interactive client, not just the protocol stub. Synthetic snapshots drive real aircraft objects, drawables, status updates, native deferred destruction, delayed event position queries and positional audio copies.

Before fixes: cycle 2 left 147 objects instead of the initial 146 and a live ID mapping when a snapshot supplied DESTROYED. This flag belongs to the local delete queue. After isolating it, cycle 3 showed a delayed cue at X=1250 (replacement) instead of X=1110 (previous track). The client now preserves the local flag, replaces proxies already pending deletion, remembers prior tracks on template changes and checks historical origins for events older than a replacement.

Final: 64/64 cycles passed, including normal disappearance, zero health, terminal flag, immediate template replacement, same-template pending deletion, reuse before cleanup, lookup after deletion, position copy and expiry. Protocol tests, default launcher smoke and five launcher checks passed. The launcher uses generalszh_lifecycle8.exe. Previous release binaries were not overwritten.

Limits: this test supplies the terminal status deliberately; we do not know whether it occurred in the owner's match. No real GPU, particle rendering, audio output, or exact replay of frame 6666. These fixes are not proof the original exit was fixed. For any recurrence retain client-0.log and server.log from the same build/match-logs directory.
