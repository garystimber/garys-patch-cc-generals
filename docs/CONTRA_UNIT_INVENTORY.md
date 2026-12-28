# Contra X: every unit, firing and animation audit (2026-12-28)

All 1219 buildable templates of Contra X Beta 2 Patch 1 (cutscene `CINE_*` props excluded) were spawned on our dedicated
server by script; 782 of them have a weapon. All other animations, beams, sounds and
particles, buildings, and the game without Contra: see "Client against original" in `docs/STATUS.md`.

**Results**

| Check | Result |
|---|---|
| Firing pose shown on the client | 14077 shots on the server, 14080 shown on the client (before: shots on odd ticks were lost, e.g. Missile Defender 0 of 8) |
| Units whose client firing differs from the server | 3 of 774 traced: Inferno Cannon (Infa_), Demo Radar Van, Stryker Engineer. The Inferno Cannon's burst fires every second tick, so pulses merge; the other two differ by 2 shots |
| Hits on flat ground and on a gentle slope (21 units drop) | 463 even everywhere, 26 uneven (mostly slow artillery with 1-3 shots in the test, moving bombers) |
| Fires but no direct damage counted | 93 (area effects, summoned drones/planes, decoys): **not verified by hand** |
| Does not fire on a plain attack order | 200 (buildings, traps, engineers, saboteurs, superweapons, jets without an airfield): **not verified by hand** |
| Sonic Centurion / Sonic Turret down a cliff (40-50 units drop) | original aiming: 0 damage; now 3978-4680 of 4884, and 5638-6487 of 6912 on flat ground |

**Columns.** *Hits*: ok = damage down and up the slope is at least half of flat, best of 3 runs (target type in brackets).
*Down a cliff*: ok; weaker = shots miss; holds fire = no shot. Holding fire is the original rule, our code does not change it:
most tank guns have `MinTargetPitch = -15`, and terrain blocks the line of sight over a cliff edge. "-" = not measurable there.
*Shots*: firing poses on the server / shown on the client in the same 9 seconds.

**Difference from the original engine, on purpose:** projectiles that fly straight on (no target following, turn rate of at
most 2 deg/s: the sonic waves) are tilted down to a lower target. The original only ever tilts them up, so they passed over it.
Units with other projectiles showed the same results with the old and the new aiming.

How to repeat: QA build, `ws.auditSpawn` / `ws.auditGet` / `ws.auditClear` (server) and `anim.trace {sum:true}` / `anim.sum`
(both sides); `ZH_QA_ORIGINAL_AIM=1` switches the aiming fix off for A/B runs.


### America (19 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| AmericaBuildingCCDefenseGun | aircraft | ok (vehicle) | ok | ok 45/45 |
| AmericaBuildingCCDefenseLaserGun | aircraft | ok (vehicle) | ok | ok 15/15 |
| AmericaBuildingDefenseGun | aircraft | ok (vehicle) | ok | ok 45/45 |
| AmericaBuildingDefenseLaserGun | aircraft | ok (vehicle) | ok | ok 15/15 |
| AmericaInfantryCIAOfficer | infantry | ok (vehicle) | ok | ok 35/34 |
| AmericaInfantryMissileDefender | infantry | ok (vehicle) | ok | ok 5/5 |
| AmericaInfantryRanger | infantry | ok (vehicle) | ok | ok 35/34 |
| AmericaTankCrusader | vehicle | ok (vehicle) | holds fire | ok 3/3 |
| AmericaVehicleBuildingHellfireDrone | vehicle | ok (vehicle) | ok | ok 2/2 |
| AmericaVehicleBuildingMinigunDrone | vehicle | ok (infantry) | - | no shots |
| AmericaVehicleBuildingStingerDrone | vehicle | ok (air) | - | no shots |
| AmericaVehicleBuildingStingerDroneExpensive | vehicle | ok (air) | - | no shots |
| AmericaVehicleHellfireDrone | vehicle | ok (vehicle) | ok | ok 2/2 |
| AmericaVehicleHumveeVar1 | vehicle | ok (vehicle) | ok | ok 45/46 |
| AmericaVehicleHumveeVar2 | vehicle | ok (vehicle) | ok | ok 68/68 |
| AmericaVehicleMinigunDrone | vehicle | ok (infantry) | - | no shots |
| AmericaVehicleSquidDrone | vehicle | ok (vehicle) | ok | ok 4/4 |
| Cybr_AmericaVehicleHellfireDrone | vehicle | ok (vehicle) | ok | ok 2/2 |
| Cybr_AmericaVehicleMinigunDrone | vehicle | few/uneven hits: infantry flat/down/up 500/150/450 DOWN | - | no shots |

### AmericaAirForceGeneral (45 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| AirF_AmericaAIDE | structure | ok (vehicle) | ok | ok 68/68 |
| AirF_AmericaBomberB52 | aircraft | ok (vehicle) | ok | ok 6/6 |
| AirF_AmericaCommandCenter | structure | does not fire on order | - | no shots |
| AirF_AmericaFireBase | structure | ok (vehicle) | ok | ok 17/17 |
| AirF_AmericaInfantryColonelBurton | infantry | ok (vehicle) | ok | ok 35/34 |
| AirF_AmericaInfantryMissileDefender | infantry | ok (vehicle) | ok | ok 5/5 |
| AirF_AmericaInfantryPathfinder | infantry | ok (infantry) | - | no shots |
| AirF_AmericaInfantryRanger | infantry | ok (vehicle) | ok | ok 35/34 |
| AirF_AmericaInfantrySeal | infantry | ok (vehicle) | ok | ok 6/6 |
| AirF_AmericaJetAurora | aircraft | ok (vehicle) | ok | no shots |
| AirF_AmericaJetDarkStar | aircraft | does not fire on order | - | no shots |
| AirF_AmericaJetF16XL | aircraft | ok (vehicle) | ok | no shots |
| AirF_AmericaJetF18 | aircraft | ok (vehicle) | ok | no shots |
| AirF_AmericaJetF18AC | aircraft | ok (vehicle) | ok | no shots |
| AirF_AmericaJetF18AW | aircraft | ok (vehicle) | ok | no shots |
| AirF_AmericaJetF18EA | aircraft | ok (vehicle) | ok | no shots |
| AirF_AmericaJetF18N | aircraft | ok (vehicle) | ok | no shots |
| AirF_AmericaJetF18PG | aircraft | ok (vehicle) | ok | no shots |
| AirF_AmericaJetF35 | aircraft | ok (vehicle) | ok | no shots |
| AirF_AmericaJetRaptor | aircraft | does not fire on order | - | no shots |
| AirF_AmericaJetSparrowhawk | aircraft | ok (vehicle) | ok | ok 2/2 |
| AirF_AmericaJetSuperBomber | aircraft | few/uneven hits: vehicle flat/down/up 1166/1125/281 UP | ok | no shots |
| AirF_AmericaJetSuperBomber_GC_Limit_Hard | aircraft | ok (vehicle) | ok | no shots |
| AirF_AmericaJetSuperBomber_GC_Limit_Normal | aircraft | ok (vehicle) | ok | no shots |
| AirF_AmericaPatriotBattery | structure | ok (vehicle) | ok | ok 5/5 |
| AirF_AmericaPowerPlant | structure | does not fire on order | - | no shots |
| AirF_AmericaStrategyCenter | structure | does not fire on order | - | no shots |
| AirF_AmericaSupplyCenter | structure | does not fire on order | - | no shots |
| AirF_AmericaTankAvenger | vehicle | ok (vehicle) | weaker | ok 68/68 |
| AirF_AmericaTankMCV | vehicle | ok (vehicle) | holds fire | ok 3/3 |
| AirF_AmericaVehicleAPC | vehicle | ok (vehicle) | ok | ok 116/115 |
| AirF_AmericaVehicleBlackhawk | aircraft | fires, no direct damage | - | no shots |
| AirF_AmericaVehicleComanche | aircraft | ok (vehicle) | ok | ok 53/53 |
| AirF_AmericaVehicleCombatPuma | aircraft | ok (infantry) | - | no shots |
| AirF_AmericaVehicleEyeDesignator | vehicle | ok (vehicle) | ok | ok 67/67 |
| AirF_AmericaVehicleHumvee | vehicle | ok (vehicle) | ok | ok 45/46 |
| AirF_AmericaVehicleHumveeVar1 | vehicle | ok (vehicle) | ok | ok 45/46 |
| AirF_AmericaVehicleHumveeVar2 | vehicle | ok (vehicle) | ok | ok 45/46 |
| AirF_AmericaVehiclePaveLow | aircraft | fires, no direct damage | - | no shots |
| AirF_AmericaVehiclePuma | aircraft | ok (infantry) | - | no shots |
| AirF_AmericaVehicleSLID | vehicle | ok (vehicle) | ok | ok 68/68 |
| AirF_AmericaVehicleStrykerEng | vehicle | fires, no direct damage | - | no shots |
| AirF_AmericaVehicleStrykerEng_AI_MineHunter | vehicle | fires, no direct damage | - | no shots |
| AirF_BurtonFighter | aircraft | ok (vehicle) | ok | ok 2/2 |
| Airf_AmericaJetDropPlane | aircraft | ok (vehicle) | ok | no shots |

### AmericaBoss (44 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| Boss_AmericaAtlas | structure | fires, no direct damage | - | ok 3/3 |
| Boss_AmericaFireBase | structure | fires, no direct damage | - | ok 1/1 |
| Boss_AmericaGrendelATCannon | structure | ok (vehicle) | - | ok 8/8 |
| Boss_AmericaInfantryColonelBurton | infantry | ok (vehicle) | ok | ok 36/35 |
| Boss_AmericaInfantryMissileDefender | infantry | ok (vehicle) | ok | ok 5/5 |
| Boss_AmericaInfantryPathfinder | infantry | ok (infantry) | - | no shots |
| Boss_AmericaInfantryRanger | infantry | ok (vehicle) | ok | ok 35/34 |
| Boss_AmericaInfantrySeal | infantry | ok (vehicle) | ok | ok 6/6 |
| Boss_AmericaJetAurora | aircraft | ok (vehicle) | ok | no shots |
| Boss_AmericaJetF35 | aircraft | ok (vehicle) | ok | no shots |
| Boss_AmericaJetLaserPlane | aircraft | fires, no direct damage | - | no shots |
| Boss_AmericaJetRaptor | aircraft | does not fire on order | - | no shots |
| Boss_AmericaJetStealthFighter | aircraft | ok (air) | - | no shots |
| Boss_AmericaJetSuicideDrone | aircraft | ok (air) | - | no shots |
| Boss_AmericaLeoMech | other | few/uneven hits: vehicle flat/down/up 1656/480/741 DOWN UP | ok | ok 53/51 |
| Boss_AmericaPowerPlant | structure | does not fire on order | - | no shots |
| Boss_AmericaSpiderWeb | structure | ok (vehicle) | ok | ok 5/5 |
| Boss_AmericaStixAACannon | structure | ok (vehicle) | ok | ok 45/45 |
| Boss_AmericaStixAACannon_AAONLY | structure | ok (air) | - | no shots |
| Boss_AmericaStrategyCenter | structure | does not fire on order | - | no shots |
| Boss_AmericaStrategyCenterRevealToAll | structure | does not fire on order | - | no shots |
| Boss_AmericaSupplyCenter | structure | does not fire on order | - | no shots |
| Boss_AmericaTankAvenger | vehicle | ok (vehicle) | ok | ok 62/62 |
| Boss_AmericaTankChallenger | vehicle | ok (vehicle) | ok | ok 3/3 |
| Boss_AmericaTankMammoth | vehicle | ok (vehicle) | holds fire | ok 4/4 |
| Boss_AmericaTankMicrowave | vehicle | few/uneven hits: infantry flat/down/up 3598/868/3598 DOWN | - | no shots |
| Boss_AmericaTankPaladin | vehicle | ok (vehicle) | ok | ok 3/3 |
| Boss_AmericaTomahawkStorm | structure | does not fire on order | - | no shots |
| Boss_AmericaTomahawkStorm_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| Boss_AmericaTomahawkStorm_GC_Limit_Normal | structure | does not fire on order | - | no shots |
| Boss_AmericaVehicleAMOS | vehicle | ok (vehicle) | ok | ok 91/89 |
| Boss_AmericaVehicleAmbulance | vehicle | does not fire on order | - | no shots |
| Boss_AmericaVehicleBREM | vehicle | ok (vehicle) | ok | ok 45/46 |
| Boss_AmericaVehicleBlackhawk | aircraft | fires, no direct damage | - | no shots |
| Boss_AmericaVehicleComanche | aircraft | ok (vehicle) | ok | ok 53/53 |
| Boss_AmericaVehicleHumvee | vehicle | ok (vehicle) | ok | ok 45/46 |
| Boss_AmericaVehicleHumveeVar1 | vehicle | ok (vehicle) | ok | ok 45/45 |
| Boss_AmericaVehicleHumveeVar2 | vehicle | ok (vehicle) | ok | ok 45/45 |
| Boss_AmericaVehicleMLRS | vehicle | ok (vehicle) | ok | no shots |
| Boss_AmericaVehicleMTHEL | vehicle | ok (air) | - | no shots |
| Boss_AmericaVehicleSLID | vehicle | ok (vehicle) | ok | ok 67/68 |
| Boss_AmericaVehicleShield | vehicle | fires, no direct damage | - | no shots |
| Boss_AmericaVehicleStrykerEMP | vehicle | ok (vehicle) | ok | ok 90/89 |
| Boss_AmericaVehicleTomahawk | vehicle | ok (vehicle) | ok | ok 1/1 |

### AmericaCyberneticGeneral (51 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| AmericaVehicleCarrierBattleDroneGuardian | aircraft | ok (vehicle) | ok | ok 3/3 |
| Cybr_AmericaAssaultDog | vehicle | fires, no direct damage | - | no shots |
| Cybr_AmericaCerberusTurret | structure | ok (vehicle) | holds fire | ok 8/8 |
| Cybr_AmericaCommandCenter | structure | does not fire on order | - | no shots |
| Cybr_AmericaFireBase | structure | fires, no direct damage | - | ok 1/1 |
| Cybr_AmericaGatlingDefenseSystem | structure | ok (vehicle) | - | ok 136/136 |
| Cybr_AmericaInfantryAndroid | vehicle | ok (vehicle) | ok | ok 15/15 |
| Cybr_AmericaInfantryColonelBurton | infantry | ok (vehicle) | ok | no shots |
| Cybr_AmericaInfantryCyborgComando | vehicle | ok (vehicle) | ok | ok 48/48 |
| Cybr_AmericaInfantryCylon | vehicle | ok (vehicle) | ok | ok 10/10 |
| Cybr_AmericaInfantryMissileDefender | infantry | ok (vehicle) | ok | ok 5/5 |
| Cybr_AmericaInfantryRanger | infantry | ok (vehicle) | ok | ok 10/10 |
| Cybr_AmericaJetRoboRaptor | aircraft | ok (vehicle) | ok | no shots |
| Cybr_AmericaJetStealthFighter | aircraft | few/uneven hits: air flat/down/up 50/50/0 UP | - | no shots |
| Cybr_AmericaMechFafnir | vehicle | ok (infantry) | - | ok 31/30 |
| Cybr_AmericaMechHadriel | vehicle | ok (vehicle) | ok | no shots |
| Cybr_AmericaMechRemiel | vehicle | ok (vehicle) | ok | ok 133/133 |
| Cybr_AmericaMechSeraphim | vehicle | ok (air) | - | ok 18/18 |
| Cybr_AmericaMechSeraphim_GC_Limit_Hard | vehicle | ok (air) | - | ok 19/19 |
| Cybr_AmericaMechSeraphim_GC_Limit_Normal | vehicle | ok (air) | - | ok 18/18 |
| Cybr_AmericaMechUriel | vehicle | ok (vehicle) | ok | ok 21/22 |
| Cybr_AmericaMissileDefenseSystem | structure | ok (vehicle) | ok | ok 1/2 |
| Cybr_AmericaPatriotBattery | structure | ok (vehicle) | - | no shots |
| Cybr_AmericaPowerPlant | structure | does not fire on order | - | no shots |
| Cybr_AmericaSpiderNest | structure | does not fire on order | - | no shots |
| Cybr_AmericaStrategyCenter | structure | does not fire on order | - | no shots |
| Cybr_AmericaSupplyCenter | structure | does not fire on order | - | no shots |
| Cybr_AmericaTalonTurret | structure | ok (vehicle) | ok | ok 68/68 |
| Cybr_AmericaTankAvenger | vehicle | fires, no direct damage | - | ok 135/136 |
| Cybr_AmericaTankMicrowave | vehicle | ok (infantry) | - | no shots |
| Cybr_AmericaVehicleAMOS | vehicle | ok (vehicle) | ok | ok 90/90 |
| Cybr_AmericaVehicleAMOS2 | vehicle | ok (vehicle) | ok | ok 90/90 |
| Cybr_AmericaVehicleComanche | aircraft | few/uneven hits: vehicle flat/down/up 212/81/81 DOWN UP | ok | ok 45/46 |
| Cybr_AmericaVehicleDroneCarrier | vehicle | fires, no direct damage | - | ok 3/3 |
| Cybr_AmericaVehicleGuardianDrone | vehicle | ok (vehicle) | ok | ok 6/6 |
| Cybr_AmericaVehicleLancerWalker | vehicle | ok (air) | - | no shots |
| Cybr_AmericaVehicleLeech | vehicle | fires, no direct damage | - | ok 135/136 |
| Cybr_AmericaVehicleMedic | vehicle | ok (vehicle) | ok | ok 67/68 |
| Cybr_AmericaVehicleNemN2 | aircraft | ok (vehicle) | ok | ok 30/30 |
| Cybr_AmericaVehicleNemesis | aircraft | ok (vehicle) | ok | ok 2/2 |
| Cybr_AmericaVehicleRepairDrone | vehicle | ok (vehicle) | ok | ok 34/33 |
| Cybr_AmericaVehicleRepairDrone_AI_MineHunter | vehicle | ok (vehicle) | ok | ok 34/33 |
| Cybr_AmericaVehicleSentryDrone | vehicle | ok (vehicle) | ok | ok 44/45 |
| Cybr_AmericaVehicleSkybreaker | vehicle | ok (air) | - | no shots |
| Cybr_AmericaVehicleSpider | vehicle | ok (vehicle) | holds fire | ok 2/2 |
| Cybr_AmericaVehicleSpiderMine | other | ok (vehicle) | ok | no shots |
| Cybr_AmericaVehicleStingerDroneGuardian | aircraft | few/uneven hits: air flat/down/up 210/0/0 DOWN UP | - | no shots |
| Cybr_AmericaVehicleTomahawk | vehicle | ok (vehicle) | ok | ok 2/2 |
| Cybr_AmericaVehicleWidow | vehicle | ok (air) | - | ok 2/2 |
| Cybr_AmericaVehicleWidow_GC_Limit_Hard | vehicle | ok (air) | - | ok 4/4 |
| Cybr_AmericaVehicleWidow_GC_Limit_Normal | vehicle | ok (air) | - | ok 2/2 |

### AmericaLaserGeneral (50 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| Lazr_AmericaAIDE | structure | ok (vehicle) | ok | ok 23/23 |
| Lazr_AmericaCommandCenter | structure | does not fire on order | - | no shots |
| Lazr_AmericaFireBase | structure | ok (air) | - | ok 1/1 |
| Lazr_AmericaInfantryColonelBurton | infantry | ok (vehicle) | ok | ok 41/41 |
| Lazr_AmericaInfantryMissileDefender | infantry | ok (vehicle) | ok | ok 9/9 |
| Lazr_AmericaInfantryPathfinder | infantry | fires, no direct damage | - | no shots |
| Lazr_AmericaInfantryRanger | infantry | ok (vehicle) | ok | ok 9/9 |
| Lazr_AmericaJetAurora | aircraft | ok (air) | - | no shots |
| Lazr_AmericaJetF6 | aircraft | does not fire on order | - | no shots |
| Lazr_AmericaPatriotBattery | structure | ok (vehicle) | ok | no shots |
| Lazr_AmericaPowerPlant | structure | does not fire on order | - | no shots |
| Lazr_AmericaStrategyCenter | structure | does not fire on order | - | no shots |
| Lazr_AmericaSuperPowerPlant | structure | does not fire on order | - | no shots |
| Lazr_AmericaSupplyCenter | structure | does not fire on order | - | no shots |
| Lazr_AmericaTankAvenger | vehicle | ok (air) | - | no shots |
| Lazr_AmericaTankCrusader | vehicle | ok (vehicle) | holds fire | ok 3/4 |
| Lazr_AmericaTankLibra | vehicle | ok (vehicle) | ok | ok 89/89 |
| Lazr_AmericaTankMicrowave | vehicle | ok (infantry) | - | no shots |
| Lazr_AmericaTankPaladin | vehicle | ok (vehicle) | holds fire | ok 3/4 |
| Lazr_AmericaVehicleBREM | vehicle | fires, no direct damage | - | no shots |
| Lazr_AmericaVehicleBREM_AI_MineHunter | vehicle | fires, no direct damage | - | no shots |
| Lazr_AmericaVehicleComanche | aircraft | ok (vehicle) | ok | ok 4/4 |
| Lazr_AmericaVehicleHumvee | vehicle | ok (vehicle) | ok | ok 15/14 |
| Lazr_AmericaVehicleHumveeVar1 | vehicle | ok (vehicle) | ok | ok 15/15 |
| Lazr_AmericaVehicleHumveeVar2 | vehicle | ok (vehicle) | ok | ok 10/10 |
| Lazr_AmericaVehicleMTHEL | vehicle | ok (air) | - | no shots |
| Lazr_AmericaVehiclePenetrator | vehicle | ok (infantry) | - | ok 1/1 |
| Lazr_AmericaVehiclePenetrator_GC_Limit_Hard | vehicle | ok (infantry) | - | ok 1/1 |
| Lazr_AmericaVehiclePenetrator_GC_Limit_Normal | vehicle | ok (infantry) | - | ok 1/1 |
| Lazr_AmericaVehicleSirius | vehicle | ok (vehicle) | ok | ok 96/94 |
| Lazr_Orbital0 | aircraft | ok (air) | - | ok 4/3 |
| Lazr_Orbital1 | aircraft | ok (air) | - | no shots |
| Lazr_Orbital2 | aircraft | ok (air) | - | no shots |
| Lazr_Orbital3 | aircraft | ok (air) | - | ok 4/3 |
| Lazr_Orbital4 | aircraft | ok (air) | - | ok 3/3 |
| Lazr_Orbital5 | aircraft | ok (air) | - | no shots |
| Lazr_Orbital6 | aircraft | ok (air) | - | no shots |
| Lazr_Orbital7 | aircraft | ok (air) | - | ok 4/4 |
| Lazr_Orbital8 | aircraft | ok (air) | - | ok 3/3 |
| Lazr_Orbital9 | aircraft | ok (air) | - | no shots |
| Lazr_OrbitalUnits0 | aircraft | ok (air) | - | no shots |
| Lazr_OrbitalUnits1 | aircraft | ok (air) | - | ok 4/3 |
| Lazr_OrbitalUnits2 | aircraft | ok (air) | - | ok 4/3 |
| Lazr_OrbitalUnits3 | aircraft | ok (air) | - | ok 3/3 |
| Lazr_OrbitalUnits4 | aircraft | ok (air) | - | ok 4/3 |
| Lazr_OrbitalUnits5 | aircraft | ok (air) | - | ok 4/3 |
| Lazr_OrbitalUnits6 | aircraft | ok (air) | - | ok 4/3 |
| Lazr_OrbitalUnits7 | aircraft | ok (air) | - | ok 4/3 |
| Lazr_OrbitalUnits8 | aircraft | ok (air) | - | ok 4/3 |
| Lazr_OrbitalUnits9 | aircraft | ok (air) | - | ok 4/3 |

### AmericaSuperWeaponGeneral (74 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| SupW_AmericaAIDE | structure | ok (vehicle) | ok | ok 68/68 |
| SupW_AmericaAtlas | structure | fires, no direct damage | - | ok 2/2 |
| SupW_AmericaBlackoutMissileLauncher | structure | does not fire on order | - | no shots |
| SupW_AmericaCommandCenter | structure | does not fire on order | - | no shots |
| SupW_AmericaCryoTurret | structure | ok (air) | - | no shots |
| SupW_AmericaCycloneBattery | structure | ok (air) | - | ok 3/3 |
| SupW_AmericaFireBase | structure | fires, no direct damage | - | ok 1/1 |
| SupW_AmericaInfantryColonelBurton | infantry | ok (infantry) | - | no shots |
| SupW_AmericaInfantryColonelBurtonFuturistic | infantry | ok (vehicle) | ok | ok 28/29 |
| SupW_AmericaInfantryMissileDefender | infantry | ok (vehicle) | ok | ok 5/5 |
| SupW_AmericaInfantryMissileDefenderFuturistic | infantry | ok (vehicle) | ok | ok 5/5 |
| SupW_AmericaInfantryPathfinder | infantry | ok (infantry) | - | no shots |
| SupW_AmericaInfantryRanger | infantry | ok (vehicle) | ok | ok 34/33 |
| SupW_AmericaInfantryRangerFuturistic | infantry | ok (vehicle) | ok | ok 9/9 |
| SupW_AmericaIonTower | structure | fires, no direct damage | - | no shots |
| SupW_AmericaJetAurora | aircraft | few/uneven hits: air flat/down/up 200/600/200 FLAT | - | no shots |
| SupW_AmericaJetAuroraCryo | aircraft | ok (air) | - | no shots |
| SupW_AmericaJetRaptor | aircraft | ok (vehicle) | ok | ok 4/4 |
| SupW_AmericaJetStealthFighter | aircraft | fires, no direct damage | - | no shots |
| SupW_AmericaLightningAIDE | structure | ok (vehicle) | ok | ok 23/23 |
| SupW_AmericaMissileBase | structure | fires, no direct damage | - | ok 2/2 |
| SupW_AmericaPatriotBattery | structure | ok (vehicle) | - | ok 5/5 |
| SupW_AmericaPowerGenerator | structure | does not fire on order | - | no shots |
| SupW_AmericaPowerPlant | structure | does not fire on order | - | no shots |
| SupW_AmericaSDI | structure | does not fire on order | - | no shots |
| SupW_AmericaSonicTurret | structure | ok (vehicle) | ok | ok 3/3 |
| SupW_AmericaStrategyCenter | structure | does not fire on order | - | no shots |
| SupW_AmericaSuperPowerPlant | structure | does not fire on order | - | no shots |
| SupW_AmericaSupplyCenter | structure | does not fire on order | - | no shots |
| SupW_AmericaTankAvenger | vehicle | ok (vehicle) | ok | ok 61/61 |
| SupW_AmericaTankCenturion | vehicle | ok (vehicle) | ok | ok 2/2 |
| SupW_AmericaTankCrusader | vehicle | ok (vehicle) | holds fire | ok 3/3 |
| SupW_AmericaTomahawkStorm | structure | does not fire on order | - | no shots |
| SupW_AmericaTomahawkStorm_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| SupW_AmericaTomahawkStorm_GC_Limit_Normal | structure | does not fire on order | - | no shots |
| SupW_AmericaVehicleAIDECore | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleAIDECore_AI | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleAMOS | vehicle | ok (vehicle) | ok | ok 90/90 |
| SupW_AmericaVehicleBoltAIDECore | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleBoltAIDECore_AI | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleCOLD | vehicle | fires, no direct damage | - | ok 1/1 |
| SupW_AmericaVehicleComanche | aircraft | ok (vehicle) | ok | ok 8/8 |
| SupW_AmericaVehicleCryoCore | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleCryoCore_AI | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleFireBaseCore | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleFireBaseCore_AI | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleHumvee | vehicle | ok (vehicle) | ok | ok 45/45 |
| SupW_AmericaVehicleHumveeVar1 | vehicle | ok (vehicle) | ok | ok 45/45 |
| SupW_AmericaVehicleHumveeVar2 | vehicle | ok (vehicle) | ok | ok 45/45 |
| SupW_AmericaVehicleIonCore | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleIonCore_AI | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleLightningThor | aircraft | ok (vehicle) | ok | ok 4/4 |
| SupW_AmericaVehicleMARP | vehicle | few/uneven hits: vehicle flat/down/up 960/3072/3072 FLAT | holds fire | ok 6/5 |
| SupW_AmericaVehicleMARP_GC_Limit_Hard | vehicle | few/uneven hits: vehicle flat/down/up 960/3840/3648 FLAT | holds fire | ok 5/5 |
| SupW_AmericaVehicleMARP_GC_Limit_Normal | vehicle | few/uneven hits: vehicle flat/down/up 960/2688/2880 FLAT | holds fire | ok 6/5 |
| SupW_AmericaVehicleMedic | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehiclePatriotCore | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehiclePatriotCore_AI | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleSaturn | vehicle | ok (vehicle) | ok | ok 66/66 |
| SupW_AmericaVehicleSaturn_GC_Limit_Hard | vehicle | ok (vehicle) | ok | ok 66/66 |
| SupW_AmericaVehicleSaturn_GC_Limit_Normal | vehicle | ok (vehicle) | ok | ok 67/68 |
| SupW_AmericaVehicleSonicCore | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleSonicCore_AI | vehicle | does not fire on order | - | no shots |
| SupW_AmericaVehicleStrykerEMP | vehicle | ok (vehicle) | ok | ok 86/86 |
| SupW_AmericaVehicleStrykerEng | vehicle | fires, no direct damage | - | no shots |
| SupW_AmericaVehicleStrykerEng_AI_MineHunter | vehicle | fires, no direct damage | - | 5/7 |
| SupW_AmericaVehicleTomahawk | vehicle | ok (vehicle) | weaker | ok 72/71 |
| SupW_AmericaVehicleValanx | vehicle | ok (vehicle) | ok | ok 3/3 |
| SupW_AmericaVehicleValanxVar1 | vehicle | ok (vehicle) | ok | ok 19/19 |
| SupW_AmericaVehicleValanxVar2 | vehicle | ok (vehicle) | ok | ok 10/10 |
| SupW_AmericaVehicleWuldor | vehicle | fires, no direct damage | - | ok 120/122 |
| SupW_AmericaWeatherStormDevice | structure | does not fire on order | - | no shots |
| SupW_AmericaWeatherStormDevice_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| SupW_AmericaWeatherStormDevice_GC_Limit_Normal | structure | does not fire on order | - | no shots |

### China (15 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| ChinaInfantryAGL2 | infantry | ok (vehicle) | ok | ok 12/12 |
| ChinaInfantryAgent | infantry | ok (vehicle) | ok | ok 45/45 |
| ChinaInfantryDesignatorTrooper2 | infantry | ok (vehicle) | ok | ok 68/68 |
| ChinaInfantryFN62 | infantry | ok (air) | - | no shots |
| ChinaInfantryMiniGunner2 | infantry | ok (vehicle) | ok | ok 43/42 |
| ChinaInfantryPTRK2 | infantry | ok (vehicle) | ok | ok 2/2 |
| ChinaInfantryRedguard2 | infantry | ok (vehicle) | ok | ok 26/27 |
| ChinaInfantrySniper2 | infantry | ok (vehicle) | ok | ok 2/2 |
| ChinaInfantryTankHunter2 | infantry | ok (vehicle) | ok | ok 5/5 |
| ChinaInfantryTankHunterNuke2 | infantry | ok (vehicle) | ok | ok 3/3 |
| ChinaSatHack3Launcher | other | does not fire on order | - | no shots |
| ChinaVehicleTrainWagonAntiAir | vehicle | ok (vehicle) | - | ok 90/91 |
| ChinaVehicleTrainWagonAntiTank | vehicle | ok (vehicle) | ok | ok 12/12 |
| ChinaVehicleTrainWagonNuke | vehicle | few/uneven hits: vehicle flat/down/up 200/400/0 UP | - | ok 2/2 |
| ChinaVehicleTroopCrawlerGattling | vehicle | ok (vehicle) | ok | ok 136/136 |

### ChinaBoss (50 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| Boss_ChinaBattery | structure | few/uneven hits: vehicle flat/down/up 60/0/120 DOWN | - | ok 2/2 |
| Boss_ChinaGattlingCannon | structure | ok (vehicle) | ok | ok 135/136 |
| Boss_ChinaInfantryBiohazardTech | infantry | does not fire on order | - | no shots |
| Boss_ChinaInfantryDesignatorTrooper | infantry | ok (vehicle) | ok | ok 67/68 |
| Boss_ChinaInfantryFN6 | infantry | ok (air) | - | no shots |
| Boss_ChinaInfantryFlameThrower | infantry | ok (vehicle) | ok | ok 78/78 |
| Boss_ChinaInfantryHacker | infantry | ok (vehicle) | ok | ok 45/46 |
| Boss_ChinaInfantryMiniGunner | infantry | ok (vehicle) | ok | ok 45/46 |
| Boss_ChinaInfantryNukeHunter | infantry | ok (vehicle) | ok | ok 3/3 |
| Boss_ChinaInfantryPTRK | infantry | ok (vehicle) | ok | ok 2/2 |
| Boss_ChinaInfantryPathfinder | infantry | ok (infantry) | - | no shots |
| Boss_ChinaInfantryTankHunter | infantry | ok (vehicle) | ok | ok 5/4 |
| Boss_ChinaJetJ10 | aircraft | ok (vehicle) | ok | no shots |
| Boss_ChinaJetMIG | aircraft | ok (vehicle) | ok | no shots |
| Boss_ChinaJetMiG31 | aircraft | does not fire on order | - | no shots |
| Boss_ChinaNuclearMissileLauncher | structure | does not fire on order | - | no shots |
| Boss_ChinaNuclearMissileLauncher_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| Boss_ChinaNuclearMissileLauncher_GC_Limit_Normal | structure | does not fire on order | - | no shots |
| Boss_ChinaNuclearStormLauncher | structure | does not fire on order | - | no shots |
| Boss_ChinaPatriotBattery | structure | ok (vehicle) | ok | no shots |
| Boss_ChinaPowerPlant | structure | does not fire on order | - | no shots |
| Boss_ChinaSupplyCenter | structure | does not fire on order | - | no shots |
| Boss_ChinaTankDragon | vehicle | ok (vehicle) | ok | no shots |
| Boss_ChinaTankDualBattleMaster | vehicle | ok (vehicle) | holds fire | ok 4/4 |
| Boss_ChinaTankECM | vehicle | ok (vehicle) | ok | ok 74/74 |
| Boss_ChinaTankEmperor | vehicle | ok (vehicle) | holds fire | ok 6/6 |
| Boss_ChinaTankGattling | vehicle | ok (vehicle) | ok | ok 68/68 |
| Boss_ChinaTankImmolator | vehicle | ok (vehicle) | ok | ok 131/132 |
| Boss_ChinaTankManticore | vehicle | ok (vehicle) | ok | ok 50/50 |
| Boss_ChinaTankOverlord | vehicle | ok (vehicle) | holds fire | ok 6/6 |
| Boss_ChinaTankRetaliator | vehicle | ok (vehicle) | ok | ok 1/1 |
| Boss_ChinaTankSuperOverlord | vehicle | ok (vehicle) | ok | ok 41/40 |
| Boss_ChinaTankSuperOverlord_GC_Limit_Hard | vehicle | ok (vehicle) | ok | ok 24/24 |
| Boss_ChinaTankSuperOverlord_GC_Limit_Normal | vehicle | ok (vehicle) | ok | no shots |
| Boss_ChinaTankTBMortar | vehicle | ok (infantry) | - | no shots |
| Boss_ChinaTankTBMortar_GC_Limit_Hard | vehicle | ok (infantry) | - | ok 1/1 |
| Boss_ChinaTankTBMortar_GC_Limit_Normal | vehicle | ok (infantry) | - | no shots |
| Boss_ChinaTomahawkStorm | structure | does not fire on order | - | no shots |
| Boss_ChinaVehicleHelix | aircraft | ok (vehicle) | ok | ok 4/4 |
| Boss_ChinaVehicleListeningOutpost | vehicle | fires, no direct damage | - | no shots |
| Boss_ChinaVehicleNukeLauncher | vehicle | fires, no direct damage | - | no shots |
| Boss_ChinaVehicleSentryDrone | vehicle | ok (vehicle) | ok | ok 37/37 |
| Boss_ChinaVehicleSmerch | vehicle | ok (vehicle) | ok | no shots |
| Boss_ChinaVehicleSuperNukeCannon | vehicle | ok (vehicle) | - | ok 2/2 |
| Boss_ChinaVehicleSuperNukeCannon_GC_Limit_Hard | vehicle | fires, no direct damage | - | ok 2/2 |
| Boss_ChinaVehicleSuperNukeCannon_GC_Limit_Normal | vehicle | few/uneven hits: vehicle flat/down/up 200/0/0 DOWN UP | - | ok 2/2 |
| Boss_ChinaVehicleTripleInferno | vehicle | ok (vehicle) | ok | ok 3/3 |
| Boss_ChinaVehicleWangHou | vehicle | does not fire on order | - | no shots |
| Boss_ChinaVehicleWangHou_GC_Limit_Hard | vehicle | does not fire on order | - | no shots |
| Boss_ChinaVehicleWangHou_GC_Limit_Normal | vehicle | does not fire on order | - | no shots |

### ChinaFlameGeneral (31 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| Flam_ChinaDragonsLair | structure | does not fire on order | - | no shots |
| Flam_ChinaFlameTower | structure | ok (vehicle) | - | ok 59/61 |
| Flam_ChinaFuelTube | structure | does not fire on order | - | no shots |
| Flam_ChinaGattlingCannon | structure | ok (vehicle) | - | ok 3/3 |
| Flam_ChinaInfantryDesignatorTrooper | infantry | ok (vehicle) | ok | no shots |
| Flam_ChinaInfantryFlamethrower | infantry | ok (vehicle) | ok | ok 14/16 |
| Flam_ChinaInfantryFlamethrowerRocket | infantry | ok (vehicle) | ok | ok 4/4 |
| Flam_ChinaInfantryTankHunter | infantry | ok (vehicle) | ok | no shots |
| Flam_ChinaJetJ10 | aircraft | ok (vehicle) | ok | no shots |
| Flam_ChinaJetMIG | aircraft | ok (vehicle) | ok | no shots |
| Flam_ChinaJetMiG31 | aircraft | does not fire on order | - | no shots |
| Flam_ChinaPowerPlant | structure | does not fire on order | - | no shots |
| Flam_ChinaSupplyCenter | structure | does not fire on order | - | no shots |
| Flam_ChinaTankBattleMaster | vehicle | ok (vehicle) | ok | ok 2/2 |
| Flam_ChinaTankDragon | vehicle | ok (vehicle) | ok | ok 80/82 |
| Flam_ChinaTankECM | vehicle | ok (vehicle) | ok | ok 64/64 |
| Flam_ChinaTankGattling | vehicle | ok (vehicle) | ok | ok 0/1 |
| Flam_ChinaTankOverlord | vehicle | ok (vehicle) | ok | ok 135/136 |
| Flam_ChinaTankTBMortar | vehicle | ok (infantry) | - | ok 1/1 |
| Flam_ChinaTankTBMortar_GC_Limit_Hard | vehicle | ok (infantry) | - | ok 1/1 |
| Flam_ChinaTankTBMortar_GC_Limit_Normal | vehicle | ok (infantry) | - | ok 1/1 |
| Flam_ChinaVehicleHelix | aircraft | ok (vehicle) | ok | ok 68/68 |
| Flam_ChinaVehicleInfernoCannon | vehicle | ok (vehicle) | weaker | ok 20/19 |
| Flam_ChinaVehicleListeningOutpost | vehicle | fires, no direct damage | - | no shots |
| Flam_ChinaVehicleSmerch | vehicle | ok (vehicle) | ok | no shots |
| Flam_ChinaVehicleTroopCrawlerEnginering | vehicle | fires, no direct damage | - | no shots |
| Flam_ChinaVehicleTroopCrawlerEnginering_AI_MineHunter | vehicle | does not fire on order | - | no shots |
| Flam_ChinaVehicleTroopCrawlerPropaganda | vehicle | fires, no direct damage | - | ok 135/136 |
| Flam_ChinaVehicleWangHou | vehicle | does not fire on order | - | no shots |
| Flam_ChinaVehicleWangHou_GC_Limit_Hard | vehicle | does not fire on order | - | no shots |
| Flam_ChinaVehicleWangHou_GC_Limit_Normal | vehicle | does not fire on order | - | no shots |

### ChinaInfantryGeneral (35 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| Infa_ChinaBattery | structure | few/uneven hits: vehicle flat/down/up 60/0/0 DOWN UP | - | ok 2/2 |
| Infa_ChinaGattlingCannon | structure | few/uneven hits: vehicle flat/down/up 920/445/920 DOWN | ok | ok 136/136 |
| Infa_ChinaInfantryAGL | infantry | ok (vehicle) | ok | ok 12/12 |
| Infa_ChinaInfantryBiohazardTech | infantry | does not fire on order | - | no shots |
| Infa_ChinaInfantryBiohazardTech_AI_MineHunter | infantry | fires, no direct damage | - | no shots |
| Infa_ChinaInfantryBlackLotus | infantry | does not fire on order | - | no shots |
| Infa_ChinaInfantryDesignatorTrooper | infantry | ok (vehicle) | ok | ok 68/68 |
| Infa_ChinaInfantryFN6 | infantry | ok (air) | - | no shots |
| Infa_ChinaInfantryHacker | infantry | ok (vehicle) | ok | ok 68/68 |
| Infa_ChinaInfantryMiniGunner | infantry | ok (vehicle) | ok | ok 135/136 |
| Infa_ChinaInfantryMortar | infantry | ok (vehicle) | ok | ok 2/2 |
| Infa_ChinaInfantryPTRK | infantry | ok (vehicle) | ok | ok 2/2 |
| Infa_ChinaInfantryPropagandaOfficer | infantry | fires, no direct damage | - | ok 135/136 |
| Infa_ChinaInfantrySniper | infantry | ok (infantry) | - | no shots |
| Infa_ChinaInfantryTankHunter | infantry | ok (vehicle) | ok | ok 5/5 |
| Infa_ChinaJetMIG | aircraft | ok (vehicle) | ok | no shots |
| Infa_ChinaPowerPlant | structure | does not fire on order | - | no shots |
| Infa_ChinaSupplyCenter | structure | does not fire on order | - | no shots |
| Infa_ChinaTankDragon | vehicle | ok (vehicle) | ok | ok 11/12 |
| Infa_ChinaTankECM | vehicle | ok (vehicle) | ok | ok 68/68 |
| Infa_ChinaTankMangusta | vehicle | ok (vehicle) | ok | ok 5/5 |
| Infa_ChinaVehicleAPC | vehicle | does not fire on order | - | no shots |
| Infa_ChinaVehicleArtilleryCaller | vehicle | ok (vehicle) | ok | ok 1/1 |
| Infa_ChinaVehicleHarbin | aircraft | ok (vehicle) | ok | ok 68/68 |
| Infa_ChinaVehicleHelix | aircraft | ok (vehicle) | ok | ok 131/131 |
| Infa_ChinaVehicleInfernoCannon | vehicle | ok (vehicle) | weaker | 89/46 |
| Infa_ChinaVehicleInfernoCannon2 | vehicle | ok (vehicle) | weaker | ok 135/134 |
| Infa_ChinaVehicleListeningOutpost | vehicle | fires, no direct damage | - | ok 136/136 |
| Infa_ChinaVehicleTroopCrawlerAT | vehicle | ok (vehicle) | holds fire | ok 3/3 |
| Infa_ChinaVehicleTroopCrawlerArty | vehicle | ok (vehicle) | ok | ok 90/89 |
| Infa_ChinaVehicleTroopCrawlerECM | vehicle | ok (vehicle) | ok | ok 68/68 |
| Infa_ChinaVehicleTroopCrawlerFL | vehicle | ok (vehicle) | ok | ok 67/69 |
| Infa_ChinaVehicleTroopCrawlerGrenade | vehicle | ok (vehicle) | ok | ok 5/5 |
| Infa_ChinaVehicleTroopCrawlerMG | vehicle | ok (vehicle) | ok | ok 45/45 |
| Infa_ChinaVehicleTroopCrawlerPropaganda | vehicle | fires, no direct damage | - | ok 136/136 |

### ChinaNukeGeneral (31 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| Nuke_ChinaCommandCenter | structure | does not fire on order | - | no shots |
| Nuke_ChinaInfantryDesignatorTrooper | infantry | ok (vehicle) | ok | ok 68/68 |
| Nuke_ChinaInfantryFN6 | infantry | ok (air) | - | no shots |
| Nuke_ChinaInfantryRedguard | infantry | ok (vehicle) | ok | ok 27/28 |
| Nuke_ChinaInfantryTankHunter | infantry | ok (vehicle) | ok | ok 3/3 |
| Nuke_ChinaInfantryTankHunterUpgraded | infantry | ok (vehicle) | ok | ok 3/3 |
| Nuke_ChinaJetIronDragon | aircraft | ok (vehicle) | ok | ok 10/9 |
| Nuke_ChinaJetMIG | aircraft | ok (vehicle) | ok | no shots |
| Nuke_ChinaJetMiG31 | aircraft | does not fire on order | - | no shots |
| Nuke_ChinaNuclearMissileLauncher | structure | does not fire on order | - | no shots |
| Nuke_ChinaNuclearMissileLauncher_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| Nuke_ChinaNuclearMissileLauncher_GC_Limit_Normal | structure | does not fire on order | - | no shots |
| Nuke_ChinaNuclearStormLauncher | structure | does not fire on order | - | no shots |
| Nuke_ChinaPowerPlant | structure | does not fire on order | - | no shots |
| Nuke_ChinaSupplyCenter | structure | does not fire on order | - | no shots |
| Nuke_ChinaTankBattleMaster | vehicle | ok (vehicle) | holds fire | ok 3/3 |
| Nuke_ChinaTankDragon | vehicle | ok (vehicle) | ok | ok 29/28 |
| Nuke_ChinaTankGattling | vehicle | ok (vehicle) | ok | ok 67/67 |
| Nuke_ChinaTankOverlord | vehicle | ok (vehicle) | holds fire | ok 6/6 |
| Nuke_ChinaVehicleHelix | aircraft | ok (vehicle) | ok | ok 68/68 |
| Nuke_ChinaVehicleInfernoCannon | vehicle | ok (vehicle) | weaker | ok 63/62 |
| Nuke_ChinaVehicleInterContinentalNukeLauncher | vehicle | fires, no direct damage | weaker | no shots |
| Nuke_ChinaVehicleInterContinentalNukeLauncher_GC_Limit_Hard | vehicle | few/uneven hits: vehicle flat/down/up 150/0/0 DOWN UP | - | ok 1/1 |
| Nuke_ChinaVehicleInterContinentalNukeLauncher_GC_Limit_Normal | vehicle | few/uneven hits: vehicle flat/down/up 0/0/150 FLAT | ok | no shots |
| Nuke_ChinaVehicleListeningOutpost | vehicle | fires, no direct damage | - | ok 53/55 |
| Nuke_ChinaVehicleNukeLauncher | vehicle | ok (infantry) | - | no shots |
| Nuke_ChinaVehicleSuperNukeCannon | vehicle | few/uneven hits: vehicle flat/down/up 400/0/600 DOWN | ok | ok 2/2 |
| Nuke_ChinaVehicleSuperNukeCannon_GC_Limit_Hard | vehicle | few/uneven hits: vehicle flat/down/up 200/200/0 UP | weaker | ok 2/2 |
| Nuke_ChinaVehicleSuperNukeCannon_GC_Limit_Normal | vehicle | fires, no direct damage | - | ok 2/2 |
| Nuke_ChinaVehicleTroopCrawlerEnginering | vehicle | fires, no direct damage | - | ok 24/26 |
| Nuke_ChinaVehicleTroopCrawlerEnginering_AI_MineHunter | vehicle | fires, no direct damage | - | ok 33/35 |

### ChinaTankGeneral (25 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| Tank_ChinaBattery | structure | fires, no direct damage | - | ok 2/2 |
| Tank_ChinaGattlingCannon | structure | ok (vehicle) | - | no shots |
| Tank_ChinaInfantryRedguard | infantry | ok (vehicle) | ok | ok 19/19 |
| Tank_ChinaInfantryTankHunter | infantry | ok (vehicle) | ok | no shots |
| Tank_ChinaJetMIG | aircraft | ok (vehicle) | ok | no shots |
| Tank_ChinaPowerPlant | structure | does not fire on order | - | no shots |
| Tank_ChinaSupplyCenter | structure | does not fire on order | - | no shots |
| Tank_ChinaTankBattleMaster | vehicle | ok (vehicle) | holds fire | ok 3/3 |
| Tank_ChinaTankDragon | vehicle | ok (vehicle) | ok | ok 51/53 |
| Tank_ChinaTankECM | vehicle | ok (vehicle) | ok | ok 47/49 |
| Tank_ChinaTankEarthShaker | vehicle | ok (vehicle) | - | ok 48/48 |
| Tank_ChinaTankEmperor | vehicle | ok (vehicle) | holds fire | ok 6/6 |
| Tank_ChinaTankGattling | vehicle | ok (vehicle) | ok | ok 14/15 |
| Tank_ChinaTankManticore | vehicle | ok (vehicle) | ok | ok 18/19 |
| Tank_ChinaTankSuperOverlord | vehicle | ok (vehicle) | ok | ok 33/33 |
| Tank_ChinaTankSuperOverlord_GC_Limit_Hard | vehicle | ok (vehicle) | ok | ok 38/37 |
| Tank_ChinaTankSuperOverlord_GC_Limit_Normal | vehicle | ok (vehicle) | ok | ok 19/19 |
| Tank_ChinaVehicleHelix | aircraft | ok (vehicle) | ok | ok 15/15 |
| Tank_ChinaVehicleListeningOutpost | vehicle | fires, no direct damage | - | ok 89/91 |
| Tank_ChinaVehicleTroopCrawlerECM | vehicle | ok (vehicle) | ok | ok 56/56 |
| Tank_ChinaVehicleTroopCrawlerECM2 | vehicle | ok (vehicle) | ok | ok 18/19 |
| Tank_ChinaVehicleTroopCrawlerEnginering | vehicle | fires, no direct damage | - | no shots |
| Tank_ChinaVehicleTroopCrawlerEnginering_AI_MineHunter | vehicle | fires, no direct damage | - | no shots |
| Tank_ChinaVehicleTroopCrawlerPropaganda | vehicle | fires, no direct damage | - | ok 136/135 |
| Tank_ChinaVehicleTroopCrawlerSniper | vehicle | ok (air) | - | ok 43/44 |

### Civilian (1 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| ThunderGod | aircraft | ok (air) | - | ok 24/24 |

### GLA (29 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| GLAInfantryAlshain | infantry | fires, no direct damage | - | no shots |
| GLAInfantryAlshain_ControllableHeight | infantry | fires, no direct damage | - | no shots |
| GLAInfantryAlshain_Permanent | infantry | fires, no direct damage | - | no shots |
| GLAInfantryAngryMobMolotov02 | infantry | does not fire on order | - | no shots |
| GLAInfantryAngryMobPistol01 | infantry | does not fire on order | - | no shots |
| GLAInfantryAngryMobPistol03 | infantry | does not fire on order | - | no shots |
| GLAInfantryAngryMobPistol05 | infantry | does not fire on order | - | no shots |
| GLAInfantryAngryMobRock02 | infantry | does not fire on order | - | no shots |
| GLAInfantryAngryMobRock04 | infantry | does not fire on order | - | no shots |
| GLAInfantryRebel | infantry | ok (vehicle) | ok | ok 31/30 |
| GLAInfantryRebelAssault | infantry | ok (vehicle) | ok | ok 31/30 |
| GLAInfantryRebelDemo | infantry | ok (vehicle) | ok | ok 6/6 |
| GLAInfantryRebelToxin | infantry | ok (vehicle) | ok | ok 136/136 |
| GLAInfantryStingerSoldier | infantry | ok (vehicle) | ok | ok 5/5 |
| GLAInfantryTunnelDefender | infantry | ok (vehicle) | ok | ok 5/5 |
| GLATankScorpion | vehicle | ok (vehicle) | ok | ok 4/4 |
| GLATankScorpion_CINE | vehicle | ok (vehicle) | holds fire | ok 4/4 |
| GLATunnelCave | structure | fires, no direct damage | - | ok 34/34 |
| GLAVehicleQuadCannon | vehicle | ok (vehicle) | ok | ok 45/45 |
| GLAVehicleRocketBuggy | vehicle | ok (vehicle) | ok | ok 5/6 |
| GLAVehicleTechnical | vehicle | ok (vehicle) | holds fire | ok 45/45 |
| GLAVehicleTechnicalVar1 | vehicle | ok (vehicle) | holds fire | ok 45/45 |
| GLAVehicleTechnicalVar2 | vehicle | ok (vehicle) | holds fire | ok 45/45 |
| GLAVehicleTrainWagonAntiAir | vehicle | ok (vehicle) | ok | ok 136/136 |
| GLAVehicleTrainWagonAntiTank | vehicle | ok (vehicle) | ok | ok 15/14 |
| GLAVehicleTrainWagonArtillery | vehicle | fires, no direct damage | - | ok 4/4 |
| GLAVehicleTrainWagonMLRS | vehicle | fires, no direct damage | - | ok 24/24 |
| GLAVehicleTrainWagonMissile | vehicle | fires, no direct damage | - | no shots |
| MilitiaTank | vehicle | ok (vehicle) | holds fire | ok 3/3 |

### GLAAssaultGeneral (46 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| Aslt_GLAInfantryAngryMobNexus | infantry | ok (vehicle) | ok | ok 2/3 |
| Aslt_GLAInfantryJarmenKell | infantry | ok (infantry) | - | no shots |
| Aslt_GLAInfantryRebel | infantry | ok (vehicle) | ok | ok 32/31 |
| Aslt_GLAInfantryStingerSoldier | infantry | ok (air) | - | no shots |
| Aslt_GLAInfantryTerrorist | infantry | does not fire on order | - | ok 1/0 |
| Aslt_GLAInfantryTunnelDefender | infantry | ok (vehicle) | ok | ok 6/6 |
| Aslt_GLAMissileSilo | structure | few/uneven hits: vehicle flat/down/up 0/240/19 FLAT | - | no shots |
| Aslt_GLAObstacle | structure | does not fire on order | - | no shots |
| Aslt_GLAObstacleVar1 | structure | does not fire on order | - | no shots |
| Aslt_GLAObstacleVar2 | structure | does not fire on order | - | no shots |
| Aslt_GLAScudStorm | structure | does not fire on order | - | no shots |
| Aslt_GLAScudStorm_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| Aslt_GLAScudStorm_GC_Limit_Normal | structure | does not fire on order | - | no shots |
| Aslt_GLATankDestroyer | vehicle | ok (vehicle) | weaker | ok 12/12 |
| Aslt_GLATankDestroyer_GC_Limit_Hard | vehicle | ok (vehicle) | ok | ok 3/4 |
| Aslt_GLATankDestroyer_GC_Limit_Normal | vehicle | ok (vehicle) | ok | ok 3/3 |
| Aslt_GLATankMarauder | vehicle | ok (vehicle) | holds fire | ok 3/3 |
| Aslt_GLATankScorpion | vehicle | ok (vehicle) | holds fire | ok 4/4 |
| Aslt_GLATunnelCave | structure | fires, no direct damage | - | ok 34/34 |
| Aslt_GLATunnelNetwork | structure | fires, no direct damage | - | ok 34/34 |
| Aslt_GLAVehicleAladdin | vehicle | ok (vehicle) | ok | ok 9/9 |
| Aslt_GLAVehicleArtilleryCannon | vehicle | ok (vehicle) | ok | ok 91/91 |
| Aslt_GLAVehicleAttackDozer | vehicle | ok (infantry) | - | ok 1/1 |
| Aslt_GLAVehicleBTR50 | vehicle | does not fire on order | - | no shots |
| Aslt_GLAVehicleBTR50Engineer | vehicle | does not fire on order | - | no shots |
| Aslt_GLAVehicleBTR50Engineer_AI_MineHunter | vehicle | does not fire on order | - | no shots |
| Aslt_GLAVehicleCombatBike | vehicle | ok (vehicle) | ok | ok 41/41 |
| Aslt_GLAVehicleCombatBikeRocket | vehicle | ok (vehicle) | ok | ok 2/2 |
| Aslt_GLAVehicleCombatBikeStinger | vehicle | ok (air) | - | no shots |
| Aslt_GLAVehicleCombatBikeTerrorist | vehicle | does not fire on order | - | no shots |
| Aslt_GLAVehicleCommandTruck | vehicle | fires, no direct damage | - | ok 135/136 |
| Aslt_GLAVehicleMLRS | vehicle | ok (vehicle) | ok | ok 12/12 |
| Aslt_GLAVehicleQuadCannon | vehicle | ok (vehicle) | ok | ok 45/46 |
| Aslt_GLAVehicleRadarVan | vehicle | fires, no direct damage | - | ok 135/136 |
| Aslt_GLAVehicleRigLauncher | vehicle | does not fire on order | - | no shots |
| Aslt_GLAVehicleRigLauncher_AI | vehicle | fires, no direct damage | - | ok 1/1 |
| Aslt_GLAVehicleRocketBuggy | vehicle | ok (vehicle) | ok | ok 5/5 |
| Aslt_GLAVehicleTechnical | vehicle | ok (vehicle) | holds fire | ok 45/45 |
| Aslt_GLAVehicleTechnicalVar1 | vehicle | ok (vehicle) | ok | ok 45/45 |
| Aslt_GLAVehicleTechnicalVar2 | vehicle | ok (vehicle) | holds fire | ok 45/45 |
| Aslt_GLAVehicleToxinTruck | vehicle | ok (vehicle) | ok | ok 135/136 |
| Aslt_GLAVehicleZipper | aircraft | ok (air) | - | no shots |
| Asslt_GLADefenseSiteAntiTankCannon | structure | ok (vehicle) | holds fire | ok 3/3 |
| Asslt_GLADefenseSiteArtilleryCannon | structure | fires, no direct damage | - | ok 2/2 |
| Asslt_GLADefenseSiteQuadCannon | structure | ok (vehicle) | - | ok 68/68 |
| GLADemoTrap | structure | does not fire on order | - | no shots |

### GLABoss (69 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| Boss_GLADefenseSiteAntiTankCannon | structure | ok (vehicle) | holds fire | ok 3/3 |
| Boss_GLADefenseSiteArtilleryCannon | structure | fires, no direct damage | - | ok 1/1 |
| Boss_GLADefenseSiteNukeDetonator | structure | does not fire on order | - | no shots |
| Boss_GLADefenseSiteQuadCannon | structure | ok (vehicle) | ok | ok 67/68 |
| Boss_GLADemoTrap | structure | does not fire on order | - | no shots |
| Boss_GLAInfantryAngryMobNexus | infantry | ok (vehicle) | ok | ok 1/2 |
| Boss_GLAInfantryHijacker | infantry | does not fire on order | - | no shots |
| Boss_GLAInfantryJarmenKell | infantry | ok (infantry) | - | no shots |
| Boss_GLAInfantryRebel | infantry | ok (vehicle) | ok | ok 32/31 |
| Boss_GLAInfantryRebelCamouflaged | infantry | ok (vehicle) | ok | ok 4/4 |
| Boss_GLAInfantryRebelToxin | infantry | ok (vehicle) | ok | ok 135/136 |
| Boss_GLAInfantrySaboteur | infantry | does not fire on order | - | no shots |
| Boss_GLAInfantryStingerSoldier | infantry | ok (air) | - | no shots |
| Boss_GLAInfantryTerrorist | infantry | does not fire on order | - | ok 1/0 |
| Boss_GLAInfantryTunnelDefender | infantry | ok (vehicle) | ok | ok 3/3 |
| Boss_GLAInfantryWorker | infantry | does not fire on order | - | no shots |
| Boss_GLAMissileSilo | structure | few/uneven hits: vehicle flat/down/up 0/139/0 FLAT | - | no shots |
| Boss_GLAPowerPlant | structure | does not fire on order | - | no shots |
| Boss_GLAScudStorm | structure | does not fire on order | - | no shots |
| Boss_GLAScudStorm_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| Boss_GLAScudStorm_GC_Limit_Normal | structure | does not fire on order | - | no shots |
| Boss_GLAShaitanCannon | structure | fires, no direct damage | - | ok 1/1 |
| Boss_GLASniper | infantry | few/uneven hits: infantry flat/down/up 3/42/3 FLAT | - | no shots |
| Boss_GLASupplyStash | structure | does not fire on order | - | no shots |
| Boss_GLATankDesertCruiser | vehicle | ok (vehicle) | ok | no shots |
| Boss_GLATankDesertCruiser_GC_Limit_Hard | vehicle | ok (vehicle) | ok | no shots |
| Boss_GLATankDesertCruiser_GC_Limit_Normal | vehicle | ok (vehicle) | ok | no shots |
| Boss_GLATankMarauder | vehicle | ok (vehicle) | holds fire | ok 3/3 |
| Boss_GLATankMarauderUpgraded | vehicle | ok (vehicle) | holds fire | ok 3/3 |
| Boss_GLATankScorpion | vehicle | ok (vehicle) | holds fire | ok 1/1 |
| Boss_GLATemple | structure | does not fire on order | - | no shots |
| Boss_GLATempleNew | structure | does not fire on order | - | no shots |
| Boss_GLATempleNew_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| Boss_GLATempleNew_GC_Limit_Normal | structure | does not fire on order | - | no shots |
| Boss_GLATemple_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| Boss_GLATemple_GC_Limit_Normal | structure | does not fire on order | - | no shots |
| Boss_GLATunnelCave | structure | fires, no direct damage | - | ok 34/34 |
| Boss_GLATunnelNetwork | structure | ok (vehicle) | holds fire | no shots |
| Boss_GLAVehicleArtilleryCannon | vehicle | ok (vehicle) | ok | no shots |
| Boss_GLAVehicleBTR50 | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleBTR50Engineer | vehicle | fires, no direct damage | - | no shots |
| Boss_GLAVehicleBTR50Transport | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleBattleBus | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleBombTruck | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleCobraCannon | vehicle | few/uneven hits: vehicle flat/down/up 0/0/90 FLAT | - | no shots |
| Boss_GLAVehicleCombatBikeWorker | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleDemolisher | vehicle | ok (infantry) | - | ok 1/1 |
| Boss_GLAVehicleDozer | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleDozerForCapture | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleLuna | vehicle | fires, no direct damage | - | no shots |
| Boss_GLAVehicleMLRS | vehicle | ok (vehicle) | ok | ok 12/12 |
| Boss_GLAVehiclePoisoner | vehicle | ok (vehicle) | ok | ok 132/133 |
| Boss_GLAVehicleQuadCannon | vehicle | ok (vehicle) | ok | ok 45/46 |
| Boss_GLAVehicleRadarVan | vehicle | fires, no direct damage | - | ok 135/136 |
| Boss_GLAVehicleRigLauncher | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleRocketBuggy | vehicle | ok (vehicle) | ok | ok 5/6 |
| Boss_GLAVehicleRocketTruck | vehicle | ok (vehicle) | ok | ok 1/1 |
| Boss_GLAVehicleS60Gun | vehicle | ok (vehicle) | ok | ok 9/9 |
| Boss_GLAVehicleScudLauncherBallistic | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleScudLauncherBallistic_GC_Limit_Hard | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleScudLauncherBallistic_GC_Limit_Normal | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleSupplyTruck | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleTechnical | vehicle | ok (vehicle) | ok | ok 45/46 |
| Boss_GLAVehicleTechnicalVar1 | vehicle | ok (vehicle) | holds fire | ok 45/46 |
| Boss_GLAVehicleTechnicalVar2 | vehicle | ok (vehicle) | holds fire | ok 45/46 |
| Boss_GLAVehicleToxinTruck | vehicle | ok (vehicle) | ok | ok 135/136 |
| Boss_GLAVehicleTransportTruck | vehicle | does not fire on order | - | no shots |
| Boss_GLAVehicleWingedMissile | aircraft | ok (air) | - | no shots |
| Boss_GLAVehicleZipper | aircraft | ok (air) | - | no shots |

### GLADemolitionGeneral (53 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| Demo_GLABTR50AAMine | structure | ok (air) | - | no shots |
| Demo_GLABTR50AAMineGC | structure | ok (air) | - | no shots |
| Demo_GLABattleBusBigMine | structure | does not fire on order | - | no shots |
| Demo_GLADefenseSiteAntiTankCannon | structure | ok (vehicle) | - | ok 3/3 |
| Demo_GLADefenseSiteArtilleryCannon | structure | fires, no direct damage | - | ok 2/2 |
| Demo_GLADefenseSiteNukeDetonator | structure | does not fire on order | - | no shots |
| Demo_GLADefenseSiteQuadCannon | structure | ok (vehicle) | - | ok 68/68 |
| Demo_GLADemoTrap | structure | does not fire on order | - | no shots |
| Demo_GLADemoTrap_BTR | structure | does not fire on order | - | no shots |
| Demo_GLAInfantryJarmenKell | infantry | ok (infantry) | - | no shots |
| Demo_GLAInfantryRebel | infantry | ok (vehicle) | ok | ok 6/6 |
| Demo_GLAInfantrySaboteur | infantry | does not fire on order | - | no shots |
| Demo_GLAInfantryTerrorist | infantry | does not fire on order | - | ok 1/0 |
| Demo_GLAInfantryTunnelDefender | infantry | ok (vehicle) | ok | ok 5/5 |
| Demo_GLAMissileDemoTrap | structure | does not fire on order | - | no shots |
| Demo_GLAMissileDemoTrapPlusOne | structure | does not fire on order | - | no shots |
| Demo_GLAMissileDemoTrapPlusTwo | structure | does not fire on order | - | no shots |
| Demo_GLAQuadCannonAAMine | structure | ok (air) | - | no shots |
| Demo_GLAScudStorm | structure | does not fire on order | - | no shots |
| Demo_GLAScudStorm_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| Demo_GLAScudStorm_GC_Limit_Normal | structure | does not fire on order | - | no shots |
| Demo_GLASupplyStash | vehicle | does not fire on order | - | no shots |
| Demo_GLASupplyStashStructure | vehicle | does not fire on order | - | no shots |
| Demo_GLATankRatel | vehicle | ok (vehicle) | holds fire | ok 1/1 |
| Demo_GLATankScorpion | vehicle | ok (vehicle) | holds fire | no shots |
| Demo_GLATankScorpionDoubleBarelled | vehicle | ok (vehicle) | holds fire | ok 2/2 |
| Demo_GLATunnelNetwork | structure | fires, no direct damage | - | ok 4/4 |
| Demo_GLAVehicleAladdin | vehicle | ok (vehicle) | ok | ok 1/1 |
| Demo_GLAVehicleBTR50 | vehicle | does not fire on order | - | no shots |
| Demo_GLAVehicleBTR50Engineer | vehicle | does not fire on order | - | ok 8/7 |
| Demo_GLAVehicleBTR50Engineer_AI_MineHunter | vehicle | does not fire on order | - | no shots |
| Demo_GLAVehicleBTR50Engineer_GC | vehicle | fires, no direct damage | - | no shots |
| Demo_GLAVehicleBattleBus | vehicle | does not fire on order | - | no shots |
| Demo_GLAVehicleBombTruck | vehicle | does not fire on order | - | no shots |
| Demo_GLAVehicleCombatBike | vehicle | ok (vehicle) | ok | ok 3/4 |
| Demo_GLAVehicleCombatBikeRocket | vehicle | ok (vehicle) | ok | no shots |
| Demo_GLAVehicleCombatBikeSaboteur | vehicle | does not fire on order | - | no shots |
| Demo_GLAVehicleCombatBikeTerrorist | vehicle | does not fire on order | - | no shots |
| Demo_GLAVehicleCombatBikeWorker | vehicle | does not fire on order | - | no shots |
| Demo_GLAVehicleCommandTruck | vehicle | fires, no direct damage | - | ok 17/19 |
| Demo_GLAVehicleNukeBombTruck | vehicle | does not fire on order | - | ok 1/1 |
| Demo_GLAVehicleNukeBombTruck_GC_Limit_Hard | vehicle | does not fire on order | - | no shots |
| Demo_GLAVehicleNukeBombTruck_GC_Limit_Normal | vehicle | does not fire on order | - | ok 1/1 |
| Demo_GLAVehicleQuadCannon | vehicle | ok (vehicle) | ok | ok 6/7 |
| Demo_GLAVehicleRadarVan | vehicle | fires, no direct damage | - | 4/6 |
| Demo_GLAVehicleRocketBuggy | vehicle | ok (vehicle) | ok | no shots |
| Demo_GLAVehicleScourge | aircraft | few/uneven hits: air flat/down/up 300/0/300 DOWN | - | no shots |
| Demo_GLAVehicleScudLauncher | vehicle | fires, no direct damage | - | no shots |
| Demo_GLAVehicleTechnical | vehicle | ok (vehicle) | holds fire | ok 2/3 |
| Demo_GLAVehicleTechnicalVar1 | vehicle | ok (vehicle) | holds fire | ok 5/5 |
| Demo_GLAVehicleTechnicalVar2 | vehicle | ok (vehicle) | ok | ok 2/3 |
| Demo_GLAVehicleToxinTruck | vehicle | ok (vehicle) | ok | ok 73/75 |
| Demo_GLAVehicleWingedMissile | aircraft | ok (air) | - | no shots |

### GLAStealthGeneral (65 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| GLAJammerTower1 | structure | does not fire on order | - | no shots |
| GLAJammerTower2 | structure | does not fire on order | - | no shots |
| GLAJammerTower3 | structure | does not fire on order | - | no shots |
| Slth_FakeGLATankRatel | vehicle | fires, no direct damage | - | ok 3/3 |
| Slth_FakeGLATankScorpion | vehicle | fires, no direct damage | - | ok 1/1 |
| Slth_FakeGLATankSniper | vehicle | fires, no direct damage | - | ok 2/2 |
| Slth_FakeGLAVehicleBTR50Eng | vehicle | fires, no direct damage | - | ok 34/36 |
| Slth_FakeGLAVehicleGunBuggy | vehicle | fires, no direct damage | - | ok 45/45 |
| Slth_FakeGLAVehicleMortar | vehicle | fires, no direct damage | - | ok 1/1 |
| Slth_FakeGLAVehicleQuadCannon | vehicle | fires, no direct damage | - | ok 45/46 |
| Slth_FakeGLAVehicleRocketBuggy | vehicle | fires, no direct damage | - | ok 5/6 |
| Slth_FakeGLAVehicleS60Gun | vehicle | does not fire on order | - | no shots |
| Slth_FakeGLAVehicleTechnical | vehicle | fires, no direct damage | - | ok 28/29 |
| Slth_FakeGLAVehicleToxinTruck | vehicle | fires, no direct damage | - | ok 136/136 |
| Slth_GLAARML | structure | does not fire on order | - | no shots |
| Slth_GLADefenseSiteAntiTankCannon | structure | ok (vehicle) | holds fire | ok 3/3 |
| Slth_GLADefenseSiteArtilleryCannon | structure | fires, no direct damage | - | ok 1/1 |
| Slth_GLADefenseSiteQuadCannon | structure | ok (vehicle) | ok | ok 68/68 |
| Slth_GLADemoTrap | structure | does not fire on order | - | no shots |
| Slth_GLAInfantryAngryMobNexus | infantry | ok (vehicle) | ok | ok 1/2 |
| Slth_GLAInfantryHijackerPropelled | infantry | fires, no direct damage | - | ok 1/1 |
| Slth_GLAInfantryJarmenKell | infantry | ok (infantry) | - | no shots |
| Slth_GLAInfantryRebel | infantry | ok (vehicle) | ok | ok 4/4 |
| Slth_GLAInfantrySaboteur | infantry | does not fire on order | - | no shots |
| Slth_GLAInfantrySaboteurPropelled | infantry | does not fire on order | - | no shots |
| Slth_GLAInfantrySaboteur_AI | infantry | does not fire on order | - | no shots |
| Slth_GLAInfantrySniperSiteSoldier | infantry | ok (infantry) | - | no shots |
| Slth_GLAInfantryStingerSoldier | infantry | ok (vehicle) | ok | ok 3/3 |
| Slth_GLAInfantryTerrorist | infantry | does not fire on order | - | ok 1/0 |
| Slth_GLAInfantryTunnelDefender | infantry | ok (vehicle) | ok | ok 4/4 |
| Slth_GLAJammerStation | structure | does not fire on order | - | no shots |
| Slth_GLAMissileSilo | structure | does not fire on order | - | no shots |
| Slth_GLAScudStorm | structure | does not fire on order | - | no shots |
| Slth_GLAScudStorm_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| Slth_GLAScudStorm_GC_Limit_Normal | structure | does not fire on order | - | no shots |
| Slth_GLASniper | infantry | ok (infantry) | - | no shots |
| Slth_GLASniperTank | vehicle | ok (vehicle) | holds fire | no shots |
| Slth_GLASniperTank_GC_Limit_Hard | vehicle | ok (vehicle) | holds fire | ok 2/2 |
| Slth_GLASniperTank_GC_Limit_Normal | vehicle | ok (vehicle) | holds fire | no shots |
| Slth_GLASniper_AI | infantry | ok (infantry) | - | no shots |
| Slth_GLATankRatel2 | vehicle | ok (vehicle) | holds fire | ok 3/3 |
| Slth_GLATankScorpion | vehicle | ok (vehicle) | holds fire | ok 2/2 |
| Slth_GLATunnelNetwork | structure | fires, no direct damage | - | ok 34/34 |
| Slth_GLAVehicleBTR50Engineer | vehicle | fires, no direct damage | - | no shots |
| Slth_GLAVehicleBTR50Engineer_AI_MineHunter | vehicle | does not fire on order | - | no shots |
| Slth_GLAVehicleBombTruck | vehicle | does not fire on order | - | no shots |
| Slth_GLAVehicleCombatBike | vehicle | ok (vehicle) | ok | ok 4/4 |
| Slth_GLAVehicleCombatBikeHijacker | vehicle | does not fire on order | - | no shots |
| Slth_GLAVehicleCombatBikeRocket | vehicle | ok (vehicle) | ok | ok 2/2 |
| Slth_GLAVehicleCombatBikeSaboteur | vehicle | does not fire on order | - | no shots |
| Slth_GLAVehicleCombatBikeSniper | vehicle | few/uneven hits: infantry flat/down/up 3/45/3 FLAT | - | no shots |
| Slth_GLAVehicleCombatBikeTerrorist | vehicle | does not fire on order | - | no shots |
| Slth_GLAVehicleCommandTruck | vehicle | fires, no direct damage | - | ok 135/136 |
| Slth_GLAVehicleGunBuggy | vehicle | ok (vehicle) | holds fire | ok 45/45 |
| Slth_GLAVehicleGunBuggy_AI | vehicle | ok (vehicle) | ok | ok 45/46 |
| Slth_GLAVehicleMortar | vehicle | ok (vehicle) | ok | ok 1/1 |
| Slth_GLAVehicleQuadCannon | vehicle | ok (vehicle) | ok | ok 45/46 |
| Slth_GLAVehicleRadarVan | vehicle | fires, no direct damage | - | ok 135/136 |
| Slth_GLAVehicleRocketBuggy | vehicle | ok (vehicle) | ok | ok 5/6 |
| Slth_GLAVehicleS60Gun | vehicle | ok (air) | - | no shots |
| Slth_GLAVehicleScudLauncher | vehicle | ok (vehicle) | ok | no shots |
| Slth_GLAVehicleTechnical | vehicle | ok (vehicle) | holds fire | ok 45/45 |
| Slth_GLAVehicleTechnicalVar1 | vehicle | ok (vehicle) | holds fire | ok 45/45 |
| Slth_GLAVehicleTechnicalVar2 | vehicle | ok (vehicle) | holds fire | ok 46/45 |
| Slth_GLAVehicleToxinTruck | vehicle | ok (vehicle) | ok | ok 106/104 |

### GLAToxinGeneral (44 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| Chem_GLAAcidPump | structure | does not fire on order | - | no shots |
| Chem_GLAChemicalLab | structure | does not fire on order | - | no shots |
| Chem_GLAChemicalPump | structure | does not fire on order | - | no shots |
| Chem_GLADefenseSiteAntiTankCannon | structure | ok (vehicle) | - | ok 3/3 |
| Chem_GLADefenseSiteArtilleryCannon | structure | fires, no direct damage | - | ok 1/1 |
| Chem_GLADefenseSiteQuadCannon | structure | ok (vehicle) | ok | no shots |
| Chem_GLADefenseSiteRocketLauncher | structure | ok (vehicle) | ok | ok 7/7 |
| Chem_GLADemoTrap | structure | does not fire on order | - | no shots |
| Chem_GLAInfantryAngryMobNexus | infantry | ok (vehicle) | ok | ok 3/3 |
| Chem_GLAInfantryJarmenKell | infantry | ok (infantry) | - | no shots |
| Chem_GLAInfantryRebel | infantry | ok (vehicle) | ok | ok 135/136 |
| Chem_GLAInfantryStingerSoldier | infantry | ok (air) | - | no shots |
| Chem_GLAInfantryTerrorist | infantry | ok (infantry) | - | no shots |
| Chem_GLAInfantryTunnelDefender | infantry | ok (vehicle) | ok | ok 3/3 |
| Chem_GLAPoisonerBarrelTrap | structure | does not fire on order | - | no shots |
| Chem_GLAPoisonerBarrelTrapGamma | structure | does not fire on order | - | no shots |
| Chem_GLAScudStorm | structure | does not fire on order | - | no shots |
| Chem_GLAScudStorm_GC_Limit_Hard | structure | does not fire on order | - | no shots |
| Chem_GLAScudStorm_GC_Limit_Normal | structure | does not fire on order | - | no shots |
| Chem_GLATankAcid | vehicle | ok (vehicle) | ok | ok 136/136 |
| Chem_GLATankCobra | vehicle | ok (vehicle) | holds fire | ok 5/5 |
| Chem_GLATankCobra_GC_Limit_Hard | vehicle | ok (vehicle) | holds fire | ok 5/5 |
| Chem_GLATankCobra_GC_Limit_Normal | vehicle | ok (vehicle) | holds fire | ok 5/5 |
| Chem_GLATankScorpion | vehicle | ok (vehicle) | holds fire | ok 4/4 |
| Chem_GLATankSturm | vehicle | ok (vehicle) | ok | ok 91/91 |
| Chem_GLATunnelNetwork | structure | fires, no direct damage | - | ok 34/34 |
| Chem_GLAVehicleBTR50 | vehicle | does not fire on order | - | no shots |
| Chem_GLAVehicleBTR50Engineer | vehicle | fires, no direct damage | - | ok 20/20 |
| Chem_GLAVehicleBTR50Engineer_AI_MineHunter | vehicle | does not fire on order | - | no shots |
| Chem_GLAVehicleBombTruck | vehicle | ok (vehicle) | ok | no shots |
| Chem_GLAVehicleCombatBike | vehicle | ok (vehicle) | ok | ok 135/136 |
| Chem_GLAVehicleCombatBikeRocket | vehicle | ok (vehicle) | ok | ok 2/2 |
| Chem_GLAVehicleCombatBikeStinger | vehicle | ok (air) | - | no shots |
| Chem_GLAVehicleCombatBikeTerrorist | vehicle | ok (infantry) | - | no shots |
| Chem_GLAVehicleCommandTruck | vehicle | fires, no direct damage | - | ok 136/136 |
| Chem_GLAVehicleQuadCannon | vehicle | ok (vehicle) | ok | ok 45/45 |
| Chem_GLAVehicleRadarVan | vehicle | fires, no direct damage | - | ok 135/136 |
| Chem_GLAVehicleRocketBuggy | vehicle | ok (vehicle) | ok | ok 1/1 |
| Chem_GLAVehicleScudLauncher | vehicle | ok (vehicle) | ok | no shots |
| Chem_GLAVehicleTechnical | vehicle | ok (vehicle) | holds fire | ok 45/45 |
| Chem_GLAVehicleTechnicalVar1 | vehicle | ok (vehicle) | holds fire | ok 45/44 |
| Chem_GLAVehicleTechnicalVar2 | vehicle | ok (vehicle) | holds fire | ok 45/45 |
| Chem_GLAVehicleToxinTruck | vehicle | ok (vehicle) | ok | ok 135/136 |
| Chem_GLAVehicleWasp | vehicle | ok (vehicle) | ok | ok 7/7 |

### MapSkirmishAssets (5 armed)

| Unit | Type | Hits on flat / down / up | Down a cliff | Shots: server / shown on client |
|---|---|---|---|---|
| AmericaJetA10Thunderbolt_MSA | aircraft | ok (vehicle) | ok | ok 43/43 |
| Boss_AmericaTankChallenger_Unmanned | vehicle | does not fire on order | - | no shots |
| Boss_AmericaTankMammoth_Unmanned | vehicle | does not fire on order | - | no shots |
| MSA_Tech_Firebase | structure | fires, no direct damage | - | ok 1/1 |
| MSA_VehicleMLRS_Unmanned | vehicle | does not fire on order | - | no shots |

### Templates without a weapon

**America** (20): AmericaCheckpoint, AmericaInfantryOfficer, AmericaInfantrySecretService, AmericaVehicleBattleDrone, AmericaVehicleBuildingBattleDrone, AmericaVehicleBuildingPointDefenseDrone, AmericaVehicleBuildingScoutDrone, AmericaVehiclePointDefenseDrone, AmericaVehicleScoutDrone, AmericaVehicleStingerDrone, AmericaVehicleStingerDroneExpensive, AmericaWall, AmericaWallHub, AmphibiousTransport, Cybr_AmericaVehicleBattleDrone, Cybr_AmericaVehicleBattleDroneForAircrafts, Cybr_AmericaVehiclePointDefenseDrone, Cybr_AmericaVehicleScoutDrone, Cybr_AmericaVehicleStingerDrone, MoneyTransferReserveObjectUSA

**AmericaAirForceGeneral** (15): AirF_AmericaAirfield, AirF_AmericaBarracks, AirF_AmericaBigAirfield, AirF_AmericaStrategicCommandUplink, AirF_AmericaStrategicCommandUplink_GC_Limit_Hard, AirF_AmericaStrategicCommandUplink_GC_Limit_Normal, AirF_AmericaSupplyDropZone, AirF_AmericaVehicleChinook, AirF_AmericaVehicleDozer, AirF_AmericaVehicleSentryDrone, AirF_AmericaWarFactory, AirF_AmphibiousTransport, AmericaInfantryPilot, AmericaInfantryPilot_ELITE, AmericaInfantryPilot_HEROIC

**AmericaBoss** (25): Boss_AmericaAirfield, Boss_AmericaBarracks, Boss_AmericaCommandCenter, Boss_AmericaEMPTower, Boss_AmericaEMPTowerDisabled, Boss_AmericaEMPTowerSmall, Boss_AmericaInfantryBeetleMine, Boss_AmericaJetAurora_CINE, Boss_AmericaLaserFence, Boss_AmericaLaserFenceControlCenter, Boss_AmericaLaserFenceDisabled, Boss_AmericaLevitationPad, Boss_AmericaNuclearMissileLauncher, Boss_AmericaNuclearMissileLauncher_GC_Limit_Hard, Boss_AmericaNuclearMissileLauncher_GC_Limit_Normal, Boss_AmericaParticleCannonUplink, Boss_AmericaParticleCannonUplink_GC_Limit_Hard, Boss_AmericaParticleCannonUplink_GC_Limit_Normal, Boss_AmericaScientificLabMission, Boss_AmericaSupplyDropZone, Boss_AmericaVehicleDozer, Boss_AmericaVehicleHeavyDozer, Boss_AmericaVehicleSentryDrone, Boss_AmericaVehicleSupplyTruck, Boss_AmericaWarFactory

**AmericaCyberneticGeneral** (20): AmericaVehicleSeraphAttackDrone, AmericaVehicleSeraphGuardDrone, Cybr_AmericaAirfield, Cybr_AmericaBarracks, Cybr_AmericaCerberusTurret_AI, Cybr_AmericaDefenseNode, Cybr_AmericaDefenseNode_Random, Cybr_AmericaParticleCannonUplink, Cybr_AmericaParticleCannonUplink_GC_Limit_Hard, Cybr_AmericaParticleCannonUplink_GC_Limit_Normal, Cybr_AmericaSupplyDropZone, Cybr_AmericaTalonTurret_AI, Cybr_AmericaVehicleChinook, Cybr_AmericaVehicleDozer, Cybr_AmericaVehicleVorta, Cybr_AmericaWarFactory, Cybr_DefenseNodeCerberusTurretUpgradeUnit, Cybr_DefenseNodeTalonTurretUpgradeUnit, Cybr_DefenseNodeUpgradingToCerberusTurret, Cybr_DefenseNodeUpgradingToTalonTurret

**AmericaLaserGeneral** (55): Lazr_AmericaAirfield, Lazr_AmericaBarracks, Lazr_AmericaLaserControlStation, Lazr_AmericaLaserControlStation_GC, Lazr_AmericaParticleCannonUplink, Lazr_AmericaParticleCannonUplink_GC_Limit_Hard, Lazr_AmericaParticleCannonUplink_GC_Limit_Normal, Lazr_AmericaSupplyDropZone, Lazr_AmericaVehicleChinook, Lazr_AmericaVehicleDozer, Lazr_AmericaVehicleSentryDrone, Lazr_AmericaWarFactory, Lazr_AmphibiousTransport, Lazr_OrbitalD0, Lazr_OrbitalD1, Lazr_OrbitalD2, Lazr_OrbitalD3, Lazr_OrbitalD4, Lazr_OrbitalD5, Lazr_OrbitalD6, Lazr_OrbitalD7, Lazr_OrbitalD8, Lazr_OrbitalD9, Lazr_OrbitalPack1, Lazr_OrbitalPack2, Lazr_OrbitalU0, Lazr_OrbitalU1, Lazr_OrbitalU2, Lazr_OrbitalU3, Lazr_OrbitalU4, Lazr_OrbitalU5, Lazr_OrbitalU6, Lazr_OrbitalU7, Lazr_OrbitalU8, Lazr_OrbitalU9, Lazr_OrbitalUnitsD0, Lazr_OrbitalUnitsD1, Lazr_OrbitalUnitsD2, Lazr_OrbitalUnitsD3, Lazr_OrbitalUnitsD4, Lazr_OrbitalUnitsD5, Lazr_OrbitalUnitsD6, Lazr_OrbitalUnitsD7, Lazr_OrbitalUnitsD8, Lazr_OrbitalUnitsD9, Lazr_OrbitalUnitsU0, Lazr_OrbitalUnitsU1, Lazr_OrbitalUnitsU2, Lazr_OrbitalUnitsU3, Lazr_OrbitalUnitsU4, Lazr_OrbitalUnitsU5, Lazr_OrbitalUnitsU6, Lazr_OrbitalUnitsU7, Lazr_OrbitalUnitsU8, Lazr_OrbitalUnitsU9

**AmericaSuperWeaponGeneral** (42): SupW_AmericaAIDECoreDeploying, SupW_AmericaAIDECorePackingUp, SupW_AmericaAIDEOrBoltAIDECoreContainer, SupW_AmericaAIDEOrBoltAIDECoreContainer_AI, SupW_AmericaAirfield, SupW_AmericaBarracks, SupW_AmericaBoltMGCoreDeploying, SupW_AmericaBoltMGCorePackingUp, SupW_AmericaCrusaderOrCenturionContainer, SupW_AmericaCryoCoreDeploying, SupW_AmericaCryoCorePackingUp, SupW_AmericaFireBaseCoreDeploying, SupW_AmericaFireBaseCorePackingUp, SupW_AmericaFireBaseOrIonCoreContainer, SupW_AmericaFireBaseOrIonCoreContainer_AI, SupW_AmericaIonTowerCoreDeploying, SupW_AmericaIonTowerCorePackingUp, SupW_AmericaMissileBaseCoreDeploying, SupW_AmericaMissileBaseCorePackingUp, SupW_AmericaNuclearMissileLauncher, SupW_AmericaNuclearMissileLauncher_GC_Limit_Hard, SupW_AmericaNuclearMissileLauncher_GC_Limit_Normal, SupW_AmericaParticleCannonUplink, SupW_AmericaParticleCannonUplink_GC_Limit_Hard, SupW_AmericaParticleCannonUplink_GC_Limit_Normal, SupW_AmericaPatriotBatteryCoreDeploying, SupW_AmericaPatriotBatteryCorePackingUp, SupW_AmericaPatriotOrCryoCoreContainer, SupW_AmericaPatriotOrCryoCoreContainer_AI, SupW_AmericaPatriotOrSonicCoreContainer, SupW_AmericaPatriotOrSonicCoreContainer_AI, SupW_AmericaSonicTurretCoreDeploying, SupW_AmericaSonicTurretCorePackingUp, SupW_AmericaSupplyDropZone, SupW_AmericaVehicleChinook, SupW_AmericaVehicleDozer, SupW_AmericaVehicleHeavyDozer, SupW_AmericaVehicleLittleBird, SupW_AmericaVehicleLittleBirdCaller, SupW_AmericaVehicleSentryDrone, SupW_AmericaWarFactory, SupW_AmphibiousTransport

**China** (7): ChinaInfantryOfficer, ChinaMoat, ChinaVehicleTrainWagonECM, ChinaVehicleTroopCrawlerBunker, ChinaWall, ChinaWallHub, MoneyTransferReserveObjectChina

**ChinaBoss** (24): Boss_ChinaAirfield, Boss_ChinaBarracks, Boss_ChinaBunker, Boss_ChinaCommandCenter, Boss_ChinaECMTower, Boss_ChinaFlameLab, Boss_ChinaFlameLab_GC_Limit_Hard, Boss_ChinaFlameLab_GC_Limit_Normal, Boss_ChinaInfantryBlackLotus, Boss_ChinaInternetCenter, Boss_ChinaParticleCannonUplink, Boss_ChinaParticleCannonUplink_GC_Limit_Hard, Boss_ChinaParticleCannonUplink_GC_Limit_Normal, Boss_ChinaPropagandaCenter, Boss_ChinaSpeakerTower, Boss_ChinaVehicleBattleFortress, Boss_ChinaVehicleBattleFortress_GC_Limit_Hard, Boss_ChinaVehicleBattleFortress_GC_Limit_Normal, Boss_ChinaVehicleBixi, Boss_ChinaVehicleDozer, Boss_ChinaVehicleMiniTroopCrawler, Boss_ChinaVehicleSupplyTruck, Boss_ChinaWarFactory, Boss_ChinaWatchTower

**ChinaFlameGeneral** (20): Flam_ChinaAirfield, Flam_ChinaBarracks, Flam_ChinaBunker, Flam_ChinaCommandCenter, Flam_ChinaFlameLab, Flam_ChinaFlameLab_GC_Limit_Hard, Flam_ChinaFlameLab_GC_Limit_Normal, Flam_ChinaFuelTubeGroup, Flam_ChinaInfantryBlackLotus, Flam_ChinaInfantryHacker, Flam_ChinaInternetCenter, Flam_ChinaPropagandaCenter, Flam_ChinaSpeakerTower, Flam_ChinaVehicleDozer, Flam_ChinaVehicleFuelTank, Flam_ChinaVehicleSupplyTruck, Flam_ChinaVehicleTroopCrawler, Flam_ChinaWarFactory, Flm_ChinaNormalClusterBomb, Flm_ChinaNormalClusterBombHelix

**ChinaInfantryGeneral** (31): Infa_ChinaAirfield, Infa_ChinaBarracks, Infa_ChinaBunker, Infa_ChinaCloningVats, Infa_ChinaCommandCenter, Infa_ChinaInfantryAGLNexus, Infa_ChinaInfantryBiohazardTechNexus, Infa_ChinaInfantryDesignatorTrooperNexus, Infa_ChinaInfantryFN6Nexus, Infa_ChinaInfantryMiniGunnerNexus, Infa_ChinaInfantryMortarNexus, Infa_ChinaInfantryPONexus, Infa_ChinaInfantryPTRKNexus, Infa_ChinaInfantrySniperNexus, Infa_ChinaInfantryTankHunterNexus, Infa_ChinaInternetCenter, Infa_ChinaMineField, Infa_ChinaMineFieldUpgraded, Infa_ChinaNeutronClusterBomb, Infa_ChinaNormalClusterBomb, Infa_ChinaNuclearMissileLauncher, Infa_ChinaNuclearMissileLauncher_GC_Limit_Hard, Infa_ChinaNuclearMissileLauncher_GC_Limit_Normal, Infa_ChinaPropagandaCenter, Infa_ChinaSpeakerTower, Infa_ChinaVehicleBattleFortress, Infa_ChinaVehicleBattleFortress_GC_Limit_Hard, Infa_ChinaVehicleBattleFortress_GC_Limit_Normal, Infa_ChinaVehicleDozer, Infa_ChinaVehicleSupplyTruck, Infa_ChinaWarFactory

**ChinaNukeGeneral** (15): Nuke_ChinaAirfield, Nuke_ChinaApocalypseDevice, Nuke_ChinaBarracks, Nuke_ChinaInfantryBlackLotus, Nuke_ChinaInfantryHacker, Nuke_ChinaInternetCenter, Nuke_ChinaNuclearFacility, Nuke_ChinaPropagandaCenter, Nuke_ChinaSpeakerTower, Nuke_ChinaVehicleDozer, Nuke_ChinaVehicleSupplyTruck, Nuke_ChinaVehicleTroopCrawler, Nuke_ChinaVehicleTroopCrawlerUpgraded, Nuke_ChinaWarFactory, Nuke_ChinaWatchTower

**ChinaTankGeneral** (19): Tank_ChinaAirfield, Tank_ChinaBarracks, Tank_ChinaBunker, Tank_ChinaCommandCenter, Tank_ChinaECMTower, Tank_ChinaInfantryBlackLotus, Tank_ChinaInfantryHacker, Tank_ChinaInternetCenter, Tank_ChinaNuclearMissileLauncher, Tank_ChinaNuclearMissileLauncher_GC_Limit_Hard, Tank_ChinaNuclearMissileLauncher_GC_Limit_Normal, Tank_ChinaOverlordHeadquarters, Tank_ChinaPropagandaCenter, Tank_ChinaSpeakerTower, Tank_ChinaTankBunker, Tank_ChinaVehicleBixi, Tank_ChinaVehicleDozer, Tank_ChinaVehicleSupplyTruck, Tank_ChinaWarFactory

**Civilian** (1): PatriotBattery_PropOnly

**GLA** (47): Aslt_GLAHolePalace, Chem_GLAHolePalace, Demo_GLAHolePalace, GLABurningBarrier, GLAHole, GLAHoleArmsDealer, GLAHoleBarracks, GLAHoleBioRocketPad, GLAHoleBlackMarket, GLAHoleChemLab, GLAHoleCommandCenter, GLAHoleCommandCenterAssault, GLAHoleCommandCenterDemo, GLAHoleCommandCenterGLABoss, GLAHoleCommandCenterStealth, GLAHoleCommandCenterToxin, GLAHoleFactory, GLAHoleJammerStation, GLAHoleMissileSilo, GLAHoleNoCountForVictory, GLAHolePalace, GLAHolePalaceBoss, GLAHolePowerPlant, GLAHoleScrapF, GLAHoleScudStorm, GLAHoleScudStorm2, GLAHoleScudStorm2_GC_Hard, GLAHoleScudStorm2_GC_Normal, GLAHoleScudStorm3, GLAHoleScudStorm3_GC_Hard, GLAHoleScudStorm3_GC_Normal, GLAHoleScudStormNoLinkKey, GLAHoleScudStorm_GC_Hard, GLAHoleScudStorm_GC_Normal, GLAHoleShaitanCannon, GLAHoleStingerSite, GLAHoleSupplyStash, GLAHoleTunnelNetwork, GLAKredoRadar, GLATrap, GLAVehicleBattleBusHighDef, GLAWall, GLAWallHub, MoneyTransferReserveObjectGLA, Slth_GLADemoTunnelTrapDriller, Slth_GLAHolePalace, ToxicSupplyTruck

**GLAAssaultGeneral** (23): Aslt_GLAArmsDealer, Aslt_GLABarracks, Aslt_GLABlackMarket, Aslt_GLACommandCenter, Aslt_GLADemoTrapGroup, Aslt_GLAFactory, Aslt_GLAFactory_AI, Aslt_GLAGunnerPosition, Aslt_GLAInfantryHijacker, Aslt_GLAInfantryWorker, Aslt_GLAInfantryWorker2, Aslt_GLAInfantryWorker3, Aslt_GLAInfantryWorker4, Aslt_GLAInfantryWorker_AI, Aslt_GLAPalace, Aslt_GLAScrapFactory, Aslt_GLASupplyStash, Aslt_GLASupplyStashStructure, Aslt_GLAVehicleBattleBus, Aslt_GLAVehicleCombatBikeHijacker, Aslt_GLAVehicleCombatBikeWorker, GLAAntiTankObstacle, GLAAntiTankObstacleForGP

**GLABoss** (9): Boss_GLAAirfield, Boss_GLAAntiTankObstacle, Boss_GLAArmsDealer, Boss_GLABarracks, Boss_GLABlackMarket, Boss_GLACommandCenter, Boss_GLAMineField, Boss_GLAPalace, Boss_GLAStingerSite

**GLADemolitionGeneral** (19): Demo_GLAATMineField, Demo_GLAATMineFieldGC, Demo_GLAAirfield, Demo_GLAArmsDealer, Demo_GLABarracks, Demo_GLABlackMarket, Demo_GLACommandCenter, Demo_GLADemoTrapGroup, Demo_GLAFactory, Demo_GLAInfantryTerroristNexus, Demo_GLAInfantryWorker, Demo_GLAInfantryWorker2, Demo_GLAInfantryWorker3, Demo_GLAInfantryWorker4, Demo_GLAInfantryWorker_AI, Demo_GLAMineField, Demo_GLAMineFieldGroup, Demo_GLAPalace, Demo_GLAVehicleCombatBikeTerroristNexus

**GLAStealthGeneral** (26): Slth_FakeGLAVehicleBTR50, Slth_FakeGLAVehicleBombTruck, Slth_FakeGLAVehicleCommandTruck, Slth_FakeGLAVehicleRadarVan, Slth_FakeGLAVehicleScudLauncher, Slth_FakeGLAVehicleSupplyStash, Slth_GLAArmsDealer, Slth_GLABarracks, Slth_GLABlackMarket, Slth_GLACommandCenter, Slth_GLADemoTrapGroup, Slth_GLAFactory, Slth_GLAFactory_AI, Slth_GLAInfantryHijacker, Slth_GLAInfantryWorker, Slth_GLAInfantryWorker2, Slth_GLAInfantryWorker3, Slth_GLAInfantryWorker4, Slth_GLAInfantryWorker_AI, Slth_GLAPalace, Slth_GLASniperSite, Slth_GLAStingerSite, Slth_GLASupplyStash, Slth_GLASupplyStashStructure, Slth_GLAVehicleBTR50, Slth_GLAVehicleCombatBikeWorker

**GLAToxinGeneral** (18): Chem_GLAArmsDealer, Chem_GLABarracks, Chem_GLABlackMarket, Chem_GLACommandCenter, Chem_GLADemoTrapGroup, Chem_GLAFactory, Chem_GLAFactory_AI, Chem_GLAInfantryWorker, Chem_GLAInfantryWorker2, Chem_GLAInfantryWorker3, Chem_GLAInfantryWorker4, Chem_GLAInfantryWorker_AI, Chem_GLAPalace, Chem_GLASupplyStash, Chem_GLASupplyStashStructure, Chem_GLAVehicleBattleBus, Chem_GLAVehicleCombatBikeWorker, Chem_GLAVehicleCropDuster

**MapSkirmishAssets** (1): MSA_ICBMNuclearMissileLauncher_MD
