# STAGE 3B SPEC — Simulation event stream (FX, audio, EVA, radar, UI text)

Status: v1 (CTO). Builds on Stage 4 visibility.

## 1. Approach: hook entry points, not 800 call sites
On the dedicated server, capture events at these entry points (they already exist; headless uses dummies for several):
1. FXList::doFXPos / doFXObj (all FX lists)
2. TheAudio->addAudioEvent (all sounds incl. unit voices, weapon sounds)
3. TheEva (EVA announcements)
4. TheRadar->createEvent (radar pings)
5. TheInGameUI->message / military subtitle (text)
In dedicated mode each entry point appends a NetEvent to the server event queue instead of (or in addition to) the dummy behaviour. Normal game and replay paths unchanged.

## 2. Local-player gates
docs/audit/local_player_gates.md lists ~51 GameLogic sites using getLocalPlayer / isLocallyControlled / isLocallyViewed. On the server these decide WHO gets an event. Rule: in dedicated mode, such a site emits the event with audience = the owning player (or allies where the original shows it to allies), instead of testing the local player. Pure UI-only sites with no gameplay meaning may be left as no-ops on the server; list them in the reply.

## 3. NetEvent
| Field | Encoding |
|---|---|
| frame | server logic frame, delta vs previous event in the message (varint) |
| kind | 3 bits: FX, AUDIO, EVA, RADAR, TEXT |
| nameId | varint, index into a per-match string table (FXList / AudioEvent / EVA names), table sent once on lane 0 at match start; new names appended with a small "string def" event |
| position | optional, quantized like snapshot group 0 |
| objectId / secondaryId | optional varints |
| audience | 2 bits: POSITIONAL, OWNER(player), ALLIES(of player), GLOBAL |
| player | 4 bits when audience is OWNER/ALLIES |

## 4. Audience filter (same viewers as Stage 4)
- POSITIONAL: send if the position's cell is CLEAR/PARTIAL_CLEAR for any viewer, or objectId is in the client's scope this frame.
- OWNER: only to that player's client. ALLIES: to that player and its allies.
- GLOBAL: everyone (superweapon launch announcements, game-over).
Never send a POSITIONAL event whose position and object are both hidden.

## 5. Transport
Lane 2, reliable ordered, batched per snapshot tick (one message with all events since the last tick for that client). Log events/s and bytes/s per client in the 300-frame stats.

## 6. Client (netclient)
Decode, keep counters by kind and top names; print every 300 frames. (Playback is Stage 5.)

## 7. Leak test (CTO)
Event dump per client (-eventDump <fromFrame>-<toFrame>) vs server full event log + scope dumps: no POSITIONAL event at a position hidden from all viewers.
