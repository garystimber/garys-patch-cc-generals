# STAGE 4 SPEC — Server-side Fog of War / Interest Management

Status: v1 (CTO). Done before the event stream (3B) because events must use the same visibility rules.

## 1. Visibility set (per client, per snapshot)
A client's "viewers" = its player + all players whose relationship to it is ALLIES (co-op teams). Observers (later) = all players.
An object O is IN SCOPE for the client if any of:
1. O is owned by a viewer.
2. For some viewer v: O->getShroudedStatus(v) is CLEAR or PARTIAL_CLEAR, AND NOT (O is STEALTHED and not DETECTED, and O is not owned by a viewer or an ally).
3. O is a garrison/container member whose container is in scope only if the original game shows it (default: contained enemy units are NOT in scope; the container is).
Everything else is OUT OF SCOPE and must not appear in any snapshot bytes for that client.

Static map objects (trees, rocks, neutral civilian buildings) follow the same rule; neutral structures use ghost rules (section 2).

## 2. Ghosts (last-seen structures)
- When an enemy/neutral STRUCTURE (KINDOF_STRUCTURE) goes from in scope to fogged (getShroudedStatus = FOGGED for all viewers), the client keeps a ghost: server sends op "ghost" (new record op 3) instead of remove; the client freezes its last state.
- Ghost updates only when re-seen. If the structure dies while fogged, the ghost stays until the area is seen again; then the server sends remove.
- Units never become ghosts: they are removed when they leave scope.
- Server tracks per client which ObjectIDs are ghosts (needed for baselines and for remove-on-reveal).

## 3. Delta/baseline interaction
- Scope is evaluated each snapshot; the per-client ring stores what that client was sent (so a unit leaving scope is a "remove" vs baseline, entering is a "create").
- stateHash covers in-scope + ghost records exactly as the client should hold them.

## 4. Player state
Own player block unchanged. Allied players: money/power NOT sent in Stage 4 (UI later decides).

## 5. Cost
getShroudedStatus per object per viewer at 15 Hz: measure. If > 2 ms per client per snapshot at 1000 objects, cache per player per logic frame.

## 6. Leak checks (CTO verification)
- Test A (enemy hidden): human:china vs ai_hard:usa on Tournament Desert; at frame 300 the USA base is shrouded: client table must contain ZERO America-owned objects. After an AI attack reaches the human base, only the attacking units appear.
- Test B (allies share): -players human:china@1,human:usa@1,ai_hard:gla@2 (2 netclients): each client sees its ally's units and buildings, never GLA units outside allied vision.
- Test C (stealth): GLA stealthed units (e.g. Rebel with camo / Jarmen Kell) not detected: absent from snapshots.
- Debug: server option -scopeDump <frame> writes, per client, the list of in-scope IDs; client option -dumpTable <frame> writes its table. CTO diffs them and checks against the server's full object list.

## 7. Prerequisite: teams in -players
Slot spec becomes kind:faction[@team]. Same team => allies (set via the existing skirmish team setup so AI and logic treat them as allies). Default: every slot its own team.
