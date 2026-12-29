# Contra X client visuals: inventory (2026-12-20)

Per-unit audit (all 782 armed units): `docs/CONTRA_UNIT_INVENTORY.md`. Comparison with the original (beams, loops, particles): `docs/STATUS.md`.

Fixes are per engine system, so each fixes every Contra X object that uses that module. The lists below are
object counts from the Contra X Beta 2 Patch 1 INIs (all subfactions, incl. Boss_/Cybr_).

| System | Objects | Fixed | Verified on client in workshop |
|---|---|---|---|
| Overlord/Helix riders (OverlordContain / HelixContain) | 106 / 23 | yes | Avenger turret, Overlord gattling/propaganda/nuke RL |
| Capture flash (all capturable buildings) | all | yes | captured barracks |
| Idle-worker button (DozerAIUpdate / WorkerAIUpdate) | 14 / 24 | yes | SupW dozers |
| Stealth opacity (StealthUpdate) | 364 | yes | Pathfinder pulses |
| Heal icon (any healed unit) / AutoHeal pulse particles | 219 | yes | Rangers next to Medic |
| Hacker disable effect (SpecialAbilityUpdate) | 78 | yes | Infa hacker vs power plant |
| Floating cash text (hackers, supply, oil, crates, Cash Hack) | all | yes | Cash Hack "-$1500" |
| Damage smoke/sparks (TransitionDamageFX) | ~1170 | yes | Medic REALLYDAMAGED smoke |
| EMP sparks (EMPUpdate) | 22 | yes | EMP pulse on Battlemasters |
| Stealth detector IR ping/beacon/grid (StealthDetectorUpdate) | 119 | yes | Listening Outpost IR flash |
| Chinook rotor wash (ChinookAIUpdate) | 89 | yes | not yet |
| Repair drone welding (SlavedUpdate) | 45 | yes | Battle drone on Medic |
| Helicopter death smoke (HelicopterSlowDeathBehavior) | 28 | yes | Comanche death trail |
| Building bone fire/smoke (BoneFXUpdate, stops on repair) | 21 | yes | not yet |
| Building topple dust (StructureToppleUpdate) | 20 | yes | Speaker tower topple |
| Container occupancy pips (Garrison/Transport/Overlord riders) | all | yes | Bunker 3/6, APC 3/8 |
| AutoHeal / GrantStealth radius aura rings | 0 in Contra | n/a | n/a |
| Laser beams (Saturn, 170 laser weapons, particle cannon) | all | yes (v0.1.17) | pictures side by side with the original |
| Wreckage of destroyed buildings and vehicles (GenericDebris) | all | yes | pictures side by side |
| Parachutes of drops and ejected pilots | all | yes | paradrop, pictures side by side |
| Disabled tint, horde circles, launcher missiles, upgrade parts | all | yes | staged scenes, same states as the original |
| EMP balls, jet lift on the runway | all | yes | staged scenes, same values |
| Ambush units fading in, smoke screen | 24 | yes | Rebel ambush |
| Ropes of a helicopter combat drop | all | yes | Chinook drop, pictures side by side |
| Firestorm; frenzy, poison, subdual and disabled tints; collapsing buildings | all | yes | staged scenes, pictures side by side (poison without Contra) |
| Turrets, flags, riders and ground marks of other players; fire from garrison windows; promotion chevrons, morale icons | all | yes | whole bot matches, pictures and object states side by side |

Not covered: WaveGuide / FlightDeck particles (≤5 objects each),
initial-delay randomisation of EMP sparks, topple particles follow the object, not the toppling drawable.
Object names per module: generated list in the QA scratch (`inv_raw.md`), regenerate with bigfind.
