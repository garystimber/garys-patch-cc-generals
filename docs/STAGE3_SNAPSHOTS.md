# STAGE 3 SPEC — Entity Replication (Snapshots + Delta)

Status: v1 (CTO). Scope: server -> client state stream. Fog-of-war filtering is Stage 4 (in Stage 3 every client receives every object; debug only, never ship this).

## 1. Timing
- Logic 30 Hz. Snapshot every 2 logic frames = 15 Hz (`-snapRate <hz>`: 10, 15 or 30).
- Snapshot tag = server logic frame number (u32).

## 2. Ack and baselines
- Client sends `SnapshotAck { u32 frame }` on lane 3 (unreliable) for every snapshot it applied successfully.
- Server keeps, per client, a ring of the last 64 snapshots it sent (~4 s at 15 Hz): map ObjectID -> quantized NetObjectState (section 4), plus player state.
- Baseline = newest acked snapshot still in the ring. None (new client, ack too old, or hash mismatch): send a FULL snapshot (baselineFrame = 0).
- Delta is computed on QUANTIZED values only, so server and client agree bit-for-bit.

## 3. Wire format (lane 3, unreliable, one GNS message per snapshot)
Bit-packed with BitWriter/BitReader (LSB-first). The reader is bounds-checked like the S2-02 parser: every read checks remaining bits; any failure drops the whole snapshot (client then stops acking, server falls back to full).

Header
| Field | Bits |
|---|---|
| serverFrame | 32 |
| baselineFrame (0 = full) | 32 |
| hasHash | 1 |
| stateHash (if hasHash) | 32 |
| playerStateChanged | 1 |
| playerState (if changed, section 5) | var |
| recordCount | varint (7-bit groups) |

Records, sorted by ObjectID ascending:
| Field | Bits |
|---|---|
| idDelta (ObjectID minus previous record's ID; first record: absolute) | varint |
| op: 0 update, 1 create, 2 remove | 2 |
| create: templateID | 16 |
| create/update: groupMask | 10 (one bit per group, section 4) |
| groups whose bit is set, in order | var |

Create sends all groups (groupMask = all set).

## 4. NetObjectState v1 (field groups)
| # | Group | Encoding |
|---|---|---|
| 0 | Position | x, y: round(v*8), 18-bit signed each; z: round(v*4), 14-bit signed |
| 1 | Orientation | round(angle/(2pi)*512) mod 512, 9 bits |
| 2 | Health | current: varint(round(health)); bit "maxChanged" then varint(round(maxHealth)) if set (always on create) |
| 3 | Status bits | ObjectStatusMaskType, 64 bits (45 used today; static_assert the count) |
| 4 | Model condition bits | ModelConditionFlags, 128 bits (118 used today; static_assert) |
| 5 | Construction | percent 0..100, 7 bits |
| 6 | Owner | player index, 4 bits (capture, defection) |
| 7 | Veterancy | 2 bits |
| 8 | Container | containedBy ObjectID varint, 0 = none |
| 9 | Reserved | (turret angles, Stage 5) |

Clamp out-of-range values on the server and log once per object (never send undefined bits).

## 5. Player state (own player only)
money varint, powerProduced varint, powerConsumed varint, rankLevel 4 bits, sciencePurchasePoints varint, sciencesChanged 1 bit (+ count varint + science IDs varint each). Only sent when changed vs baseline.

## 6. State hash (desync detector)
Every 15th snapshot (~1 s), `hasHash = 1`: FNV-1a 32 over, for each object the client should have after applying this snapshot, ascending ID: (id, templateID, all quantized group values), then player state. The client computes the same over its table after applying. Mismatch: client logs it, clears its table and sends `SnapshotAck{0}` -> server sends a full snapshot.

## 7. Size and budget
- Log per client every 300 frames: snapshots/s, avg/max snapshot bytes, KB/s.
- v1 sends one message per snapshot regardless of size (GNS fragments). Warn if a snapshot is > 16 KB.
- Targets with ~500 objects (late AI game): avg <= 60 KB/s per client, full snapshot <= 40 KB. Measure first; prioritization comes later only if needed.

## 8. Test client (S2-04 netclient)
Applies full/delta snapshots into a table, acks, verifies the hash, and every 300 frames prints entity count and the positions of its own first 3 units. `-netloss <pct> -netlag <ms>` sets GNS fake loss/lag on the client connection (k_ESteamNetworkingConfig_FakePacketLoss_Recv / FakePacketLag_Recv).

## 9. Out of scope for Stage 3
Fog of war filtering (Stage 4), FX/audio/EVA event stream (Stage 3B, after this works), rendering (Stage 5), projectiles as objects vs events (decide in 3B with traffic numbers).
