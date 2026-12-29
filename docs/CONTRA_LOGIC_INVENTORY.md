# Contra X: logic, purchases and animations of every unit (2026-12-29)

Made by `scripts/inventory/unit-inventory.ps1` (QA build): every buildable unit and building of Contra X Beta 2 Patch 1 is spawned on our
server, looked at in our client, and compared with the original single-player path running the same orders.

- **State**: command set, every button (available, blocked, active), upgrades that have run, weapons with range and reload, armor,
  movement type, passengers, disabled states. *same* = our client shows what the original has. *random variant* = the game picks one
  of several looks by chance (Humvee, Technical), so the two games had different ones. *gone at once* = spawners, mines and helpers that
  disappear by themselves.
- **Can buy**: each purchase was made in both games and compared right after the click and when finished (turret, new buttons, places inside).
- **Move, damage, death** and **Attack**: the same animation states on our server and in our client window. "-" = has no weapon.
- A short word instead of *same* is a state that lasted one or two frames, or a unit caught firing in one game and not in the other.

| Check | Same as the original |
|---|---|
| State, buttons, weapons | 1196 of 1199 |
| Purchases | 782 of 782 |
| Animation states | 3562 of 3562 |
| Attack states | 764 of 771 |

### America (39)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| AmericaBuildingCCDefenseGun | aircraft | StopOnlyGenericCommandSet | BuildingSecurityCCGun, BuildingSecurityCCGunAT | - | same | same | same |
| AmericaBuildingCCDefenseLaserGun | aircraft | StopOnlyGenericCommandSet | BuildingSecurityCCLaserGun, BuildingSecurityCCLaserGunAT | - | same | same | same |
| AmericaBuildingDefenseGun | aircraft | StopOnlyGenericCommandSet | BuildingSecurityGun, BuildingSecurityGunAT | - | same | same | same |
| AmericaBuildingDefenseLaserGun | aircraft | StopOnlyGenericCommandSet | BuildingSecurityLaserGun, BuildingSecurityLaserGunAT | - | same | same | same |
| AmericaCheckpoint | structure | - | - | - | same | same | - |
| AmericaInfantryCIAOfficer | infantry | AmericaInfantryCIAAgentCommandSet | ColonelBurtonSniperRifleWeapon | - | same | same | same |
| AmericaInfantryMissileDefender | infantry | GenericCommandSet | MissileDefenderMissileWeapon | - | same | same | same |
| AmericaInfantryOfficer | infantry | - | - | - | same | same | - |
| AmericaInfantryRanger | infantry | AmericaInfantryRangerCommandSet | RangerAdvancedCombatRifle | - | same | same | same |
| AmericaInfantrySecretService | infantry | - | - | - | same | same | - |
| AmericaTankCrusader | vehicle | AirF_AmericaGenericVehicleCommandSet | CrusaderTankGun | - | same | same | same |
| AmericaVehicleBattleDrone | vehicle | - | - | - | same | same | - |
| AmericaVehicleBuildingBattleDrone | vehicle | - | - | - | same | same | - |
| AmericaVehicleBuildingHellfireDrone | vehicle | - | HellfireMissileWeapon | - | same | same | same |
| AmericaVehicleBuildingMinigunDrone | vehicle | - | MinigunDroneMachineGun | - | same | same | same |
| AmericaVehicleBuildingPointDefenseDrone | vehicle | - | - | - | same | same | - |
| AmericaVehicleBuildingScoutDrone | vehicle | - | - | - | same | same | - |
| AmericaVehicleBuildingStingerDrone | vehicle | - | StingerDroneMissileWeaponAir | - | same | same | same |
| AmericaVehicleBuildingStingerDroneExpensive | vehicle | - | StingerDroneMissileWeaponAir | - | same | same | same |
| AmericaVehicleHellfireDrone | vehicle | - | HellfireMissileWeapon | - | same | same | same |
| AmericaVehicleHumveeVar1 | vehicle | Boss_AmericaVehicleHumveeCommandSet | HumveeGun | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| AmericaVehicleHumveeVar2 | vehicle | Boss_AmericaVehicleHumveeCommandSet | HumveeGun | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| AmericaVehicleMinigunDrone | vehicle | - | MinigunDroneMachineGun | - | same | same | same |
| AmericaVehiclePointDefenseDrone | vehicle | - | - | - | same | same | - |
| AmericaVehicleScoutDrone | vehicle | - | - | - | same | same | - |
| AmericaVehicleSquidDrone | vehicle | - | SquidDroneLaserWeapon, SquidDroneATLaserWeapon | - | same | same | same |
| AmericaVehicleStingerDrone | vehicle | - | - | - | same | same | - |
| AmericaVehicleStingerDroneExpensive | vehicle | - | - | - | same | same | - |
| AmericaWall | structure | - | - | - | same | same | - |
| AmericaWallHub | structure | - | - | - | same | same | - |
| AmphibiousTransport | vehicle | CivilianTransportCommandSet | - | - | same | same | - |
| Cybr_AmericaVehicleBattleDrone | vehicle | - | - | - | same | same | - |
| Cybr_AmericaVehicleBattleDroneForAircrafts | vehicle | - | - | - | same | same | - |
| Cybr_AmericaVehicleHellfireDrone | vehicle | - | HellfireMissileWeapon | - | same | same | same |
| Cybr_AmericaVehicleMinigunDrone | vehicle | - | MinigunDroneMachineGun | - | same | same | same |
| Cybr_AmericaVehiclePointDefenseDrone | vehicle | - | - | - | same | same | - |
| Cybr_AmericaVehicleScoutDrone | vehicle | - | - | - | same | same | - |
| Cybr_AmericaVehicleStingerDrone | vehicle | - | - | - | same | same | - |
| MoneyTransferReserveObjectUSA | structure | - | - | - | same | same | - |

### AmericaAirForceGeneral (69)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| AirF_AmericaAIDE | structure | StopOnlyGenericCommandSet | AIDEMachineGunWeapon | - | same | same | same |
| AirF_AmericaAirfield | structure | AirF_AmericaAirfieldCommandSet | - | - | same | same | - |
| AirF_AmericaBarracks | structure | AirF_AmericaBarracksCommandSet | - | - | same | same | - |
| AirF_AmericaBigAirfield | structure | AirF_AmericaBigAirfieldCommandSet | - | - | same | same | - |
| AirF_AmericaBomberB52 | aircraft | AirF_AmericaGenericBomberCommandSet | B52TomahawkMissileWeapon | - | same | same | same |
| AirF_AmericaCommandCenter | structure | AirF_AmericaCommandCenterCommandSet | AFG_SpecialPowerDecals | USABuildingDefense | same | same | same |
| AirF_AmericaFireBase | structure | AirF_AmericaFireBaseCommandSet | ColossusDroneWeapon | - | same | same | same |
| AirF_AmericaInfantryColonelBurton | infantry | AirF_AmericaInfantryColonelBurtonCommandSet | ColonelBurtonSniperRifleWeapon, ColonelBurtonKnifeWeapon, BurtonA10CallWeapon | - | same | same | same |
| AirF_AmericaInfantryMissileDefender | infantry | AmericaInfantryMissileDefenderCommandSet | MissileDefenderMissileWeapon | - | same | same | same |
| AirF_AmericaInfantryPathfinder | infantry | GenericCommandSet | USAPathfinderSniperRifle | - | same | same | same |
| AirF_AmericaInfantryRanger | infantry | AmericaInfantryRangerCommandSet | RangerAdvancedCombatRifle | - | same | same | same |
| AirF_AmericaInfantrySeal | infantry | SealCommandSet | SealGrenadeLauncherWeapon, DummyWeapon | - | same | same | same |
| AirF_AmericaJetAurora | aircraft | AirF_AmericaGenericCommandSet | AuroraAlphaBombWeapon | - | same | same | same |
| AirF_AmericaJetDarkStar | aircraft | AirF_AmericaDarkStarCommandSet | ComancheLaunchDroneWeapon | - | same | same | same |
| AirF_AmericaJetF16XL | aircraft | AirF_AmericaGenericBomberCommandSet | AirF_StealthJetMissileWeapon | - | same | same | same |
| AirF_AmericaJetF18 | aircraft | AirF_AmericaGenericCommandSet | AirF_F18MissileWeapon | - | same | same | same |
| AirF_AmericaJetF18AC | aircraft | AirF_AmericaGenericCommandSet | AirF_F18MissileWeapon | - | same | same | same |
| AirF_AmericaJetF18AW | aircraft | AirF_AmericaGenericCommandSet | AirF_F18MissileWeapon | - | same | same | same |
| AirF_AmericaJetF18EA | aircraft | AirF_AmericaGenericCommandSet | AirF_F18MissileWeapon | - | same | same | same |
| AirF_AmericaJetF18N | aircraft | AirF_AmericaGenericCommandSet | AirF_F18MissileWeapon | - | same | same | same |
| AirF_AmericaJetF18PG | aircraft | AirF_AmericaGenericCommandSet | AirF_F18MissileWeapon | - | same | same | same |
| AirF_AmericaJetF35 | aircraft | AirF_AmericaGenericCommandSet | AirF_F35JetBombWeapon | - | same | same | same |
| AirF_AmericaJetRaptor | aircraft | AirF_AmericaJetRaptorCommandSet | RaptorMissileWeapon | - | same | same | same |
| AirF_AmericaJetSparrowhawk | aircraft | - | SparrowhawkMissileWeapon | - | same | same | same |
| AirF_AmericaJetSuperBomber | aircraft | AirF_AmericaGenericBomberCommandSet | SuperBomberBombWeapon1 | - | same | same | same |
| AirF_AmericaJetSuperBomber_GC_Limit_Hard | aircraft | AirF_AmericaGenericBomberCommandSet | SuperBomberBombWeapon1 | - | same | same | same |
| AirF_AmericaJetSuperBomber_GC_Limit_Normal | aircraft | AirF_AmericaGenericBomberCommandSet | SuperBomberBombWeapon1 | - | same | same | same |
| AirF_AmericaPatriotBattery | structure | StopOnlyGenericCommandSet | PatriotMissileWeapon, PatriotMissileWeaponAir | - | same | same | same |
| AirF_AmericaPowerPlant | structure | AmericaPowerPlantCommandSet | SlowSelfdestructWeapon | AdvancedControlRods | same | same | same |
| AirF_AmericaStrategicCommandUplink | structure | AirF_AmericaStrategicCommandCommandSet | - | - | same | same | - |
| AirF_AmericaStrategicCommandUplink_GC_Limit_Hard | structure | AirF_AmericaStrategicCommandCommandSet | - | - | same | same | - |
| AirF_AmericaStrategicCommandUplink_GC_Limit_Normal | structure | AirF_AmericaStrategicCommandCommandSet | - | - | same | same | - |
| AirF_AmericaStrategyCenter | structure | AirF_AmericaStrategyCenterCommandSet | StrategyCenterGun | - | same | same | same |
| AirF_AmericaSupplyCenter | structure | AirF_AmericaSupplyCenterCommandSet | SlowSelfdestructWeapon | USABuildingDefense | same | same | same |
| AirF_AmericaSupplyDropZone | structure | - | - | - | same | same | - |
| AirF_AmericaTankAvenger | vehicle | AirF_AmericaTankAvengerCommandSet | AvengerTargetDesignator, AvengerAirLaserDummy | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| AirF_AmericaTankMCV | vehicle | AirF_AmericaGenericVehicleCommandSet | MCVTankGun | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| AirF_AmericaVehicleAPC | vehicle | AirF_AmericaVehicleAPCCommandSet | M113MGGun, M113MGGunAir | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| AirF_AmericaVehicleBlackhawk | aircraft | AmericaVehicleBlackHawkCommandSet | BlackHawkDummyWeapon | - | same | same | same |
| AirF_AmericaVehicleChinook | aircraft | AmericaVehicleChinookCommandSet | - | - | same | same | - |
| AirF_AmericaVehicleComanche | aircraft | AirF_AmericaVehicleComancheCommandSet | Comanche20mmCannonWeapon, ComancheAntiTankMissileWeapon | ComancheRocketPods | same | same | same |
| AirF_AmericaVehicleCombatPuma | aircraft | AirF_AmericaVehicleCombatChinookCommandSet | ChinookAutomaticGrenadeLauncherWeapon | - | same | same | same |
| AirF_AmericaVehicleDozer | vehicle | AirF_AmericaDozerCommandSet | - | - | same | same | - |
| AirF_AmericaVehicleEyeDesignator | vehicle | AirF_AmericaGenericVehicleCommandSet | AvengerLongRangeTargetDesignator | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| AirF_AmericaVehicleHumvee | vehicle | AirF_AmericaVehicleHumveeCommandSet | HumveeGun, HumveeMissileWeapon | - | random variant | same | same |
| AirF_AmericaVehicleHumveeVar1 | vehicle | AirF_AmericaVehicleHumveeCommandSet | HumveeGun, HumveeMissileWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| AirF_AmericaVehicleHumveeVar2 | vehicle | AirF_AmericaVehicleHumveeCommandSet | HumveeGun, HumveeMissileWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| AirF_AmericaVehiclePaveLow | aircraft | HeavyArtilleryHoldFireCommandSet | PaveLowMissileWeapon, DummyWeapon | - | same | same | same |
| AirF_AmericaVehiclePuma | aircraft | GenericCommandSet | ChinookAutomaticGrenadeLauncherWeapon | - | same | same | same |
| AirF_AmericaVehicleSLID | vehicle | AirF_AmericaGenericVehicleCommandSet | AvengerTargetDesignator | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| AirF_AmericaVehicleSentryDrone | vehicle | SentryDroneGenericCommandSet | - | - | same | same | - |
| AirF_AmericaVehicleStrykerEng | vehicle | AirF_AmericaTankStrykerEngCommandSet | BioHazardTechCleanHazardWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| AirF_AmericaVehicleStrykerEng_AI_MineHunter | vehicle | AirF_AmericaTankStrykerEngCommandSet | AI_MineClearerHuntWeapon, BioHazardTechCleanHazardWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| AirF_AmericaWarFactory | structure | AirF_AmericaWarFactoryCommandSet | - | - | same | same | - |
| AirF_AmphibiousTransport | vehicle | CivilianTransportCommandSet | - | - | same | same | - |
| AirF_BurtonFighter | aircraft | AirF_AmericaGenericCommandSet | AirF_BurtonPlaneWeapon | - | same | same | same |
| Airf_AmericaJetDropPlane | aircraft | AmericaDropPlaneCommandSet | AirF_DropPlaneWeapon | - | same | same | same |
| AmericaInfantryPilot | infantry | StopOnlyGenericCommandSet | - | - | same | same | - |
| AmericaInfantryPilot_ELITE | infantry | StopOnlyGenericCommandSet | - | - | same | same | - |
| AmericaInfantryPilot_HEROIC | infantry | StopOnlyGenericCommandSet | - | - | same | same | - |
| AuroraMoneyCrate | aircraft | - | - | - | gone at once | same | - |
| ChimeraMoneyCrate | aircraft | - | - | - | same | same | - |
| DarkStarMoneyCrate | aircraft | - | - | - | gone at once | same | - |
| F16XLMoneyCrate | aircraft | - | - | - | same | same | - |
| F18MoneyCrate | aircraft | - | - | - | gone at once | same | - |
| F22MoneyCrate | aircraft | - | - | - | gone at once | same | - |
| F35MoneyCrate | aircraft | - | - | - | differs: lo | same | - |
| SpartanMoneyCrate | aircraft | - | - | - | gone at once | same | - |
| WyvernMoneyCrate | aircraft | - | - | - | gone at once | same | - |

### AmericaBoss (69)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Boss_AmericaAirfield | structure | Boss_AmericaAirfieldCommandSet | - | - | same | same | - |
| Boss_AmericaAtlas | structure | SupW_AmericaMissileBaseCommandSet | PowerBulletWeapon, DummyWeapon | - | same | same | same |
| Boss_AmericaBarracks | structure | Boss_AmericaBarracksCommandSet | - | - | same | same | - |
| Boss_AmericaCommandCenter | structure | Boss_AmericaCommandCenterCommandSet | - | - | same | same | - |
| Boss_AmericaEMPTower | structure | - | - | - | same | same | - |
| Boss_AmericaEMPTowerDisabled | structure | - | - | - | same | same | - |
| Boss_AmericaEMPTowerSmall | structure | - | - | - | same | same | - |
| Boss_AmericaFireBase | structure | Boss_AmericaFireBaseCommandSet | Boss_AirStrikeDesignatorGun, DummyWeapon | - | same | same | same |
| Boss_AmericaGrendelATCannon | structure | StopOnlyGenericCommandSet | GrendelCannonGun | - | same | same | same |
| Boss_AmericaInfantryBeetleMine | other | StopOnlyGenericCommandSet | - | - | same | same | - |
| Boss_AmericaInfantryColonelBurton | infantry | Boss_AmericaInfantryColonelBurtonCommandSet | ColonelBurtonSniperRifleWeapon, ColonelBurtonKnifeWeapon, ColonelBurtonTomahawkCallWeapon | - | same | same | same |
| Boss_AmericaInfantryMissileDefender | infantry | AmericaInfantryMissileDefenderCommandSet | MissileDefenderMissileWeapon | - | same | same | same |
| Boss_AmericaInfantryPathfinder | infantry | GenericCommandSet | USAPathfinderSniperRifle | - | same | same | same |
| Boss_AmericaInfantryRanger | infantry | AmericaInfantryRangerCommandSet | RangerAdvancedCombatRifle | - | same | same | same |
| Boss_AmericaInfantrySeal | infantry | SealCommandSet | SealGrenadeLauncherWeapon, DummyWeapon | - | same | same | same |
| Boss_AmericaJetAurora | aircraft | GenericCommandSet | AuroraAlphaBombWeapon | - | same | same | same |
| Boss_AmericaJetAurora_CINE | aircraft | GenericCommandSet | - | - | same | same | - |
| Boss_AmericaJetF35 | aircraft | GenericCommandSet | Boss_F35MissileWeapon1 | - | same | same | same |
| Boss_AmericaJetLaserPlane | aircraft | GenericCommandSet | ABLDummyWeapon | - | same | same | same |
| Boss_AmericaJetRaptor | aircraft | AntiAirGenericCommandSet | RaptorMissileWeapon | - | same | same | same |
| Boss_AmericaJetStealthFighter | aircraft | GenericCommandSet | Boss_StealthJetMissileWeapon | - | same | same | same |
| Boss_AmericaJetSuicideDrone | aircraft | AntiAirGenericCommandSet | Boss_DroneSuicideWeapon | - | same | same | same |
| Boss_AmericaLaserFence | structure | - | - | - | same | same | - |
| Boss_AmericaLaserFenceControlCenter | structure | GenericNoButtonsCommandSet | - | - | same | same | - |
| Boss_AmericaLaserFenceDisabled | structure | - | - | - | same | same | - |
| Boss_AmericaLeoMech | other | Boss_AmericaGenericCommandSet | LeoLongGunWeapon, LeoSeekerMissileWeapon, LeoSDIAntiTankWeapon | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaLevitationPad | structure | Boss_AmericaAirfieldCommandSet | - | - | same | same | - |
| Boss_AmericaNuclearMissileLauncher | structure | Boss_AmericaICBMMissileCommandSet | - | - | same | same | - |
| Boss_AmericaNuclearMissileLauncher_GC_Limit_Hard | structure | Boss_AmericaICBMMissileCommandSet | - | - | same | same | - |
| Boss_AmericaNuclearMissileLauncher_GC_Limit_Normal | structure | Boss_AmericaICBMMissileCommandSet | - | - | same | same | - |
| Boss_AmericaParticleCannonUplink | structure | Boss_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| Boss_AmericaParticleCannonUplink_GC_Limit_Hard | structure | Boss_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| Boss_AmericaParticleCannonUplink_GC_Limit_Normal | structure | Boss_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| Boss_AmericaPowerPlant | structure | Boss_AmericaPowerPlantCommandSet | SlowSelfdestructWeapon | AdvancedControlRodsBoss | same | same | same |
| Boss_AmericaScientificLabMission | structure | - | - | - | same | same | - |
| Boss_AmericaSpiderWeb | structure | StopOnlyGenericCommandSet | ReleaseSpidersWeapon, PatriotMissileWeapon, PatriotMissileWeaponAir | - | same | same | same |
| Boss_AmericaStixAACannon | structure | StopOnlyGenericCommandSet | StixCannonGun, StixCannonGunAir | - | same | same | same |
| Boss_AmericaStixAACannon_AAONLY | structure | StopOnlyGenericCommandSet | StixCannonGunAir | - | same | same | same |
| Boss_AmericaStrategyCenter | structure | Boss_AmericaStrategyCenterCommandSet | StrategyCenterGun | - | same | same | same |
| Boss_AmericaStrategyCenterRevealToAll | structure | Boss_AmericaStrategyCenterCommandSet | StrategyCenterGun | - | same | same | same |
| Boss_AmericaSupplyCenter | structure | Boss_AmericaSupplyCenterCommandSet | SlowSelfdestructWeapon | - | same | same | same |
| Boss_AmericaSupplyDropZone | structure | - | - | - | same | same | - |
| Boss_AmericaTankAvenger | vehicle | Boss_AmericaTankAvengerCommandSet | AvengerTargetDesignator, AvengerAirLaserDummy | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaTankChallenger | vehicle | Boss_AmericaGenericCommandSet | ChallengerTankGun | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaTankMammoth | vehicle | Boss_AmericaGenericCommandSet | MammothTankGun | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaTankMicrowave | vehicle | Boss_AmericaGenericCommandSet | MicrowaveTankBuildingDisabler, MicrowaveTankBuildingClearer, MicrowaveTankInfantryKiller | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaTankPaladin | vehicle | Boss_AmericaGenericCommandSet | BossPaladinTankGun | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaTomahawkStorm | structure | Boss_AmericaTomahawkStormCommandSet | TomahawkStormWeapon | - | same | same | same |
| Boss_AmericaTomahawkStorm_GC_Limit_Hard | structure | Boss_AmericaTomahawkStormCommandSet | TomahawkStormWeapon | - | same | same | same |
| Boss_AmericaTomahawkStorm_GC_Limit_Normal | structure | Boss_AmericaTomahawkStormCommandSet | TomahawkStormWeapon | - | same | same | same |
| Boss_AmericaVehicleAMOS | vehicle | Boss_AmericaVehicleAMOSCommandSet | AMOSMortarWeapon, AMOSDisableFiringWhileMovingWeapon | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaVehicleAmbulance | vehicle | Boss_AmericaVehicleAmbulanceCommandSet | AmbulanceCleanHazardWeapon | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaVehicleBREM | vehicle | Boss_AmericaGenericCommandSet | HumveeGun | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaVehicleBlackhawk | aircraft | AmericaVehicleBlackHawkCommandSet | BlackHawkDummyWeapon | - | same | same | same |
| Boss_AmericaVehicleComanche | aircraft | AirF_AmericaVehicleComancheCommandSet | Comanche20mmCannonWeapon, ComancheAntiTankMissileWeaponBoss | ComancheRocketPods | same | same | same |
| Boss_AmericaVehicleDozer | vehicle | Boss_AmericaDozerCommandSet | - | WorkerRealCommandSet | same | same | - |
| Boss_AmericaVehicleHeavyDozer | vehicle | Boss_AmericaDozerCommandSet | - | - | same | same | - |
| Boss_AmericaVehicleHumvee | vehicle | Boss_AmericaVehicleHumveeCommandSet | HumveeGun, HumveeMissileWeapon | - | same | same | same |
| Boss_AmericaVehicleHumveeVar1 | vehicle | Boss_AmericaVehicleHumveeCommandSet | HumveeGun, HumveeMissileWeapon | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaVehicleHumveeVar2 | vehicle | Boss_AmericaVehicleHumveeCommandSet | HumveeGun, HumveeMissileWeapon | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaVehicleMLRS | vehicle | Boss_AmericaArtilleryCommandSet | Boss_M270MLRSWeapon | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaVehicleMTHEL | vehicle | Boss_AmericaGenericCommandSet | MTHELWeaponAARed, MTHELWeaponAMRed | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaVehicleSLID | vehicle | Boss_AmericaGenericCommandSet | AvengerTargetDesignator | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaVehicleSentryDrone | vehicle | SentryDroneGenericCommandSet | - | - | same | same | - |
| Boss_AmericaVehicleShield | vehicle | SupW_AmericaVehicleShieldCommandSet | EnergyShieldActivationWeapon, DummyWeapon | - | same | same | same |
| Boss_AmericaVehicleStrykerEMP | vehicle | Boss_AmericaArtilleryCommandSet | StrykerEMPWeaponBoss, HydraDisableFiringWhileMovingWeapon | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaVehicleSupplyTruck | vehicle | StopOnlyGenericCommandSet | - | - | same | same | - |
| Boss_AmericaVehicleTomahawk | vehicle | Boss_AmericaArtilleryCommandSet | TomahawkMissileWeapon | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaWarFactory | structure | Boss_AmericaWarFactoryCommandSet | - | - | same | same | - |

### AmericaCyberneticGeneral (72)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| AmericaVehicleCarrierBattleDroneGuardian | aircraft | - | MedusaDroneMissileWeapon | - | same | same | same |
| AmericaVehicleSeraphAttackDrone | vehicle | - | - | - | same | same | - |
| AmericaVehicleSeraphGuardDrone | vehicle | - | - | - | same | same | - |
| Cybr_AmericaAirfield | structure | Cybr_AmericaAirfieldCommandSet | - | - | same | same | - |
| Cybr_AmericaAssaultDog | vehicle | CyberneticDogCommandSet | CyDogGuardWeapon, CyDogBite | - | same | same | same |
| Cybr_AmericaBarracks | structure | Cybr_AmericaBarracksCommandSet | - | - | same | same | - |
| Cybr_AmericaCerberusTurret | structure | Cybr_AmericaDefenseTurretCommandSet | CyberDefenseSiteTankGun | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaCerberusTurret_AI | structure | Cybr_AmericaDefenseTurretCommandSet | - | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | - |
| Cybr_AmericaCommandCenter | structure | Cybr_AmericaCommandCenterCommandSet | CYBR_SpecialPowerDecals | USABuildingDefense | same | same | same |
| Cybr_AmericaDefenseNode | structure | Cybr_DefenseNodeCommandSet | - | - | same | same | - |
| Cybr_AmericaDefenseNode_Random | infantry | Cybr_AmericaDefenseTurretCommandSet | - | - | same | same | - |
| Cybr_AmericaFireBase | structure | Cybr_AmericaFireBaseCommandSet | Cybr_FireBaseHowitzerGun, Cybr_FireBaseLaunchDroneGun | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaGatlingDefenseSystem | structure | Cybr_AmericaDefenseTurretCommandSet | Cybr_MachineGunTurretWeapon, Cybr_MachineGunTurretWeaponAir | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaInfantryAndroid | vehicle | GenericCommandSet | CyborgEliteWeapon | - | same | same | same |
| Cybr_AmericaInfantryColonelBurton | infantry | Cybr_AmericaInfantryColonelBurtonCommandSet | TerminatorBFGWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaInfantryCyborgComando | vehicle | Cybr_AmericaCyborgComandoCommandSet1 | CyborgCommandoWeapon, CyborgCommandoLongRangeWeapon | - | same | same | same |
| Cybr_AmericaInfantryCylon | vehicle | GenericCommandSet | StormTrooperGunAI, StormTrooperGunAV | - | same | same | same |
| Cybr_AmericaInfantryMissileDefender | infantry | Cybr_AmericaGenericCommandSet | MissileDefenderMissileWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaInfantryRanger | infantry | Cybr_AmericaInfantryRangerCommandSet | Cybr_RangerAdvancedCombatRifle | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaJetRoboRaptor | aircraft | AircraftGenericCommandSet | Cybr_RaptorJetMissileWeapon | - | same | same | same |
| Cybr_AmericaJetStealthFighter | aircraft | HeavyArtilleryCommandSet | Cybr_StealthJetMissileWeapon | - | same | same | same |
| Cybr_AmericaMechFafnir | vehicle | Cybr_AmericaGenericCommandSet | FafnirTankGun, HeavyGaussBlasterWeapon, FafnirMissileWeaponAirDummy | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaMechHadriel | vehicle | Cybr_AmericaATACMSCommandSet | AngelHadrielWeaponShoulders, AngelHadrielWeaponHands | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaMechRemiel | vehicle | Cybr_AmericaGenericCommandSet | AngelRemielWeaponHands, AngelRemielWeaponShoulders | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaMechSeraphim | vehicle | Cybr_AmericaSeraphCommandSet | SeraphRailgun, SeraphMissileWeapon, SeraphLasersWeapon | ToFireAtWill, ToHoldFire | same | same | same |
| Cybr_AmericaMechSeraphim_GC_Limit_Hard | vehicle | Cybr_AmericaSeraphCommandSet | SeraphRailgun, SeraphMissileWeapon, SeraphLasersWeapon | - | same | same | same |
| Cybr_AmericaMechSeraphim_GC_Limit_Normal | vehicle | Cybr_AmericaSeraphCommandSet | SeraphRailgun, SeraphMissileWeapon, SeraphLasersWeapon | - | same | same | same |
| Cybr_AmericaMechUriel | vehicle | Cybr_AmericaGenericCommandSet | AngelUrielWeaponHands, AngelUrielWeaponShoulders | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaMissileDefenseSystem | structure | Cybr_AmericaPatriotBatteryCommandSet | Cybr_MissileTurretWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaParticleCannonUplink | structure | Cybr_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| Cybr_AmericaParticleCannonUplink_GC_Limit_Hard | structure | Cybr_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| Cybr_AmericaParticleCannonUplink_GC_Limit_Normal | structure | Cybr_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| Cybr_AmericaPatriotBattery | structure | Cybr_AmericaPatriotBatteryCommandSet | Cybr_PatriotMissileWeapon, Cybr_PatriotMissileAssistWeapon, Cybr_PatriotMissileWeaponAir | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaPowerPlant | structure | Cybr_AmericaPowerPlantCommandSet | SlowSelfdestructWeapon | AdvancedControlRods | same | same | same |
| Cybr_AmericaSpiderNest | structure | SpiderNestCommandSet | ReleaseSpiderNestWeapon, DummyWeapon | - | same | same | same |
| Cybr_AmericaStrategyCenter | structure | Cybr_AmericaStrategyCenterCommandSet | StrategyCenterGun | - | same | same | same |
| Cybr_AmericaSupplyCenter | structure | Cybr_AmericaSupplyCenterCommandSet | SlowSelfdestructWeapon | USABuildingDefense | same | same | same |
| Cybr_AmericaSupplyDropZone | structure | - | - | - | same | same | - |
| Cybr_AmericaTalonTurret | structure | Cybr_AmericaDefenseTurretCommandSet | CyberQuadDefense, CyberQuadDefenseAir | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaTalonTurret_AI | structure | Cybr_AmericaDefenseTurretCommandSet | - | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | - |
| Cybr_AmericaTankAvenger | vehicle | Cybr_AmericaAvengerCommandSet | ListeningOutpostDummyWeapon, AvengerAirLaserDummy | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaTankMicrowave | vehicle | Cybr_AmericaGenericCommandSet | CircularSawWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleAMOS | vehicle | Cybr_AmericaVehicleAMOSCommandSet | PhobosWeapon, LibraDisableFiringWhileMovingWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleAMOS2 | vehicle | Cybr_AmericaVehicleAMOSCommandSet | PhobosWeapon, LibraDisableFiringWhileMovingWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleChinook | aircraft | AmericaVehicleChinookCommandSet | - | - | same | same | - |
| Cybr_AmericaVehicleComanche | aircraft | AircraftGenericCommandSet | Cybr_Raven20mmCannonWeapon, Cybr_RavenAntiAirMissileWeapon | - | same | same | same |
| Cybr_AmericaVehicleDozer | vehicle | Cybr_AmericaDozerCommandSet | - | - | same | same | - |
| Cybr_AmericaVehicleDroneCarrier | vehicle | Cybr_DroneCarrierCommandSet | DroneCarrierWeapon, DummyWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleDroneCarrier_PadVariant | vehicle | Cybr_DroneCarrierCommandSet | DroneCarrierWeapon, DummyWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleGuardianDrone | vehicle | Cybr_AmericaGenericCommandSet | GuardianDroneGun | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleLancerWalker | vehicle | Cybr_AmericaAvengerCommandSet | Cybr_AvengerAirLaserOne, Cybr_AvengerAirLaserTwo | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleLeech | vehicle | Cybr_AmericaLeechCommandSet | SupportVehicleDummyWeapon, LeechMoneyStealingWeapon | - | same | same | same |
| Cybr_AmericaVehicleMedic | vehicle | MedicDroidCommandSet | MedicDroidMG, BioHazardTechCleanHazardWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleNemN2 | aircraft | NemesisN2CommandSet | YpulseLaserCannon11, YpulseLaserCannon12 | - | same | same | same |
| Cybr_AmericaVehicleNemesis | aircraft | NemesisCommandSet | Cybr_NemezisOwnageWeapon, Cybr_NemezisAntiAirMissileWeapon | - | same | same | same |
| Cybr_AmericaVehicleRepairDrone | vehicle | Cybr_AmericaRepairDroneCommandSet | RepairDroidWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleRepairDrone_AI_MineHunter | vehicle | Cybr_AmericaRepairDroneCommandSet | AI_MineClearerHuntWeapon, RepairDroidWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleSentryDrone | vehicle | Cybr_AmericaGenericCommandSet | SentryDroneGun | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleSkybreaker | vehicle | Cybr_AmericaAvengerCommandSet | SkyBreakerMachineGun, SkyBreakerMissile | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleSpider | vehicle | Cybr_AmericaGenericCommandSet | SpiderAntiTankGun | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleSpiderMine | other | GenericCommandSet | SpiderMineSuicideWeapon | - | same | same | - |
| Cybr_AmericaVehicleStingerDroneGuardian | aircraft | - | StingerDroneMissileWeaponAir | - | same | same | same |
| Cybr_AmericaVehicleTomahawk | vehicle | Cybr_AmericaATACMSCommandSet | Cybr_TomahawkMissileWeapon | CyberBattleDrone, HellfireDrone, MinigunDrone, ScoutDrone, StingerDrone | same | same | same |
| Cybr_AmericaVehicleVorta | aircraft | AmericaVehicleVortaCommandSet | - | - | same | same | - |
| Cybr_AmericaVehicleWidow | vehicle | Cybr_WidowCommandSet | WidowRailgun, WidowJumpDeployWeapon | ToFireAtWill, ToHoldFire | same | same | same |
| Cybr_AmericaVehicleWidow_GC_Limit_Hard | vehicle | Cybr_WidowCommandSet | WidowRailgun, WidowJumpDeployWeapon | - | same | same | same |
| Cybr_AmericaVehicleWidow_GC_Limit_Normal | vehicle | Cybr_WidowCommandSet | WidowRailgun, WidowJumpDeployWeapon | - | same | same | same |
| Cybr_AmericaWarFactory | structure | Cybr_AmericaWarFactoryCommandSet | - | - | same | same | - |
| Cybr_DefenseNodeCerberusTurretUpgradeUnit | other | - | - | - | gone at once | - | - |
| Cybr_DefenseNodeTalonTurretUpgradeUnit | other | - | - | - | gone at once | - | - |
| Cybr_DefenseNodeUpgradingToCerberusTurret | other | - | - | - | same | same | - |
| Cybr_DefenseNodeUpgradingToTalonTurret | other | - | - | - | same | same | - |

### AmericaLaserGeneral (105)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Lazr_AmericaAIDE | structure | StopOnlyGenericCommandSet | AIDELaserWeapon | - | same | same | same |
| Lazr_AmericaAirfield | structure | Lazr_AmericaAirfieldCommandSet | - | - | same | same | - |
| Lazr_AmericaBarracks | structure | Lazr_AmericaBarracksCommandSet | - | - | same | same | - |
| Lazr_AmericaCommandCenter | structure | Lazr_AmericaCommandCenterCommandSet | LASR_DesignationSatDecal | USABuildingDefenseLaser | same | same | same |
| Lazr_AmericaFireBase | structure | Lazr_AmericaFireBaseCommandSet | AnnihilatorGun, AnnihilatorBeamWeapon, DummyWeapon | - | same | same | same |
| Lazr_AmericaInfantryColonelBurton | infantry | Lazr_AmericaInfantryColonelBurtonCommandSet | ColonelBurtonLaserRifleWeapon, ColonelBurtonKnifeWeapon | - | same | same | same |
| Lazr_AmericaInfantryMissileDefender | infantry | GenericCommandSet | MissileDefenderLaserWeaponRed | - | same | same | same |
| Lazr_AmericaInfantryPathfinder | infantry | GenericCommandSet | Lazr_USAPathfinderSniperRifle | - | same | same | same |
| Lazr_AmericaInfantryRanger | infantry | AmericaInfantryRangerCommandSet | Lasr_RangerAdvancedCombatRifle, RangerFlashBangGrenadeWeapon | - | same | same | same |
| Lazr_AmericaJetAurora | aircraft | GenericCommandSet | Lazr_AuroraBombWeapon | - | same | same | same |
| Lazr_AmericaJetF6 | aircraft | AircraftGenericCommandSet | F6Weapon | - | same | same | same |
| Lazr_AmericaLaserControlStation | structure | Lazr_AmericaResearchLabCommandSet | - | - | same | same | - |
| Lazr_AmericaLaserControlStation_GC | structure | Lazr_AmericaResearchLabCommandSet | - | - | same | same | - |
| Lazr_AmericaParticleCannonUplink | structure | Lazr_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| Lazr_AmericaParticleCannonUplink_GC_Limit_Hard | structure | Lazr_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| Lazr_AmericaParticleCannonUplink_GC_Limit_Normal | structure | Lazr_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| Lazr_AmericaPatriotBattery | structure | StopOnlyGenericCommandSet | Lazr_PatriotMissileWeapon, Lazr_PatriotMissileWeaponAir | - | same | same | same |
| Lazr_AmericaPowerPlant | structure | Lazr_AmericaPowerPlantCommandSet | SlowSelfdestructWeapon | AdvancedControlRodsLaser | same | same | same |
| Lazr_AmericaStrategyCenter | structure | Lazr_AmericaStrategyCenterCommandSet | StrategyCenterGun | - | same | same | same |
| Lazr_AmericaSuperPowerPlant | structure | Lazr_AmericaPlasmaGeneratorCommandSet | SlowSelfdestructWeapon | - | same | same | same |
| Lazr_AmericaSupplyCenter | structure | Lazr_AmericaSupplyCenterCommandSet | SlowSelfdestructWeapon | USABuildingDefenseLaser | same | same | same |
| Lazr_AmericaSupplyDropZone | structure | - | - | - | same | same | - |
| Lazr_AmericaTankAvenger | vehicle | Lazr_AmericaAvengerCommandSet | AvengerAirLaserOneRed | BattleDrone, PointDefenseDrone, ScoutDrone, SquidDrone, StingerDroneExpensive | same | same | same |
| Lazr_AmericaTankCrusader | vehicle | Lazr_AmericaGenericCommandSet | Lazr_CrusaderTankGunRed | BattleDrone, PointDefenseDrone, ScoutDrone, SquidDrone, StingerDroneExpensive | same | same | same |
| Lazr_AmericaTankLibra | vehicle | Lazr_AmericaArtilleryCommandSet | LibraWeaponRed, LibraDisableFiringWhileMovingWeapon | BattleDrone, PointDefenseDrone, ScoutDrone, SquidDrone, StingerDroneExpensive | same | same | BETWEEN_FIRING_SHOTS_C |
| Lazr_AmericaTankMicrowave | vehicle | Lazr_AmericaGenericCommandSet | MicrowaveTankBuildingDisabler, MicrowaveTankBuildingClearer, MicrowaveTankInfantryKiller | BattleDrone, PointDefenseDrone, ScoutDrone, SquidDrone, StingerDroneExpensive | same | same | same |
| Lazr_AmericaTankPaladin | vehicle | Lazr_AmericaGenericCommandSet | Lazr_PaladinTankGunRed | BattleDrone, PointDefenseDrone, ScoutDrone, SquidDrone, StingerDroneExpensive | same | same | same |
| Lazr_AmericaVehicleBREM | vehicle | Lazr_AmericaARVCommandSet | BioHazardTechCleanHazardWeapon | BattleDrone, PointDefenseDrone, ScoutDrone, SquidDrone, StingerDroneExpensive | same | same | same |
| Lazr_AmericaVehicleBREM_AI_MineHunter | vehicle | Lazr_AmericaARVCommandSet | AI_MineClearerHuntWeapon, BioHazardTechCleanHazardWeapon | BattleDrone, PointDefenseDrone, ScoutDrone, SquidDrone, StingerDroneExpensive | same | same | same |
| Lazr_AmericaVehicleChinook | aircraft | AmericaVehicleChinookCommandSet | - | - | same | same | - |
| Lazr_AmericaVehicleComanche | aircraft | GenericCommandSet | ThorDummyWeapon, ComancheAntiTankLaserWeaponLeftRed, ComancheAntiTankLaserWeaponRightRed | - | same | same | same |
| Lazr_AmericaVehicleDozer | vehicle | Lazr_AmericaDozerCommandSet | - | - | same | same | - |
| Lazr_AmericaVehicleHumvee | vehicle | Lazr_AmericaVehicleHumveeCommandSet | HumveeLaserGun, HumveeAntiTankLaserWeapon | - | same | same | same |
| Lazr_AmericaVehicleHumveeVar1 | vehicle | Lazr_AmericaVehicleHumveeCommandSet | HumveeLaserGun, HumveeAntiTankLaserWeapon | BattleDrone, PointDefenseDrone, ScoutDrone, SquidDrone, StingerDroneExpensive | same | same | same |
| Lazr_AmericaVehicleHumveeVar2 | vehicle | Lazr_AmericaVehicleHumveeCommandSet | HumveeLaserGun, HumveeAntiTankLaserWeapon | BattleDrone, PointDefenseDrone, ScoutDrone, SquidDrone, StingerDroneExpensive | same | same | same |
| Lazr_AmericaVehicleMTHEL | vehicle | Lazr_AmericaMTHELCommandSet | MTHELWeaponAARed, MTHELWeaponAMRed | BattleDrone, PointDefenseDrone, ScoutDrone, SquidDrone, StingerDroneExpensive | same | same | same |
| Lazr_AmericaVehiclePenetrator | vehicle | Lazr_AmericaPenetratorCommandSet | OmegaCannonPrismWeapon | ToFireAtWill, ToHoldFire | same | same | same |
| Lazr_AmericaVehiclePenetrator_GC_Limit_Hard | vehicle | Lazr_AmericaPenetratorCommandSet | OmegaCannonPrismWeapon | - | same | same | same |
| Lazr_AmericaVehiclePenetrator_GC_Limit_Normal | vehicle | Lazr_AmericaPenetratorCommandSet | OmegaCannonPrismWeapon | - | same | same | same |
| Lazr_AmericaVehicleSentryDrone | vehicle | GenericCommandSet | - | - | same | same | - |
| Lazr_AmericaVehicleSirius | vehicle | Lazr_AmericaSiriusCommandSet | SiriusTargetDesignator, SiriusWeaponRed, DeployWithSoundLoopLimitWeapon | BattleDrone, PointDefenseDrone, ScoutDrone, SquidDrone, StingerDroneExpensive, ToFireAtWill, ToHoldFire | same | same | same |
| Lazr_AmericaWarFactory | structure | Lazr_AmericaWarFactoryCommandSet | - | - | same | same | - |
| Lazr_AmphibiousTransport | vehicle | CivilianTransportCommandSet | - | - | same | same | - |
| Lazr_Orbital0 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_Orbital1 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_Orbital2 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_Orbital3 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_Orbital4 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_Orbital5 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_Orbital6 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_Orbital7 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_Orbital8 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_Orbital9 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_OrbitalD0 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalD1 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalD2 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalD3 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalD4 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalD5 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalD6 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalD7 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalD8 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalD9 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalPack1 | other | - | - | - | same | same | - |
| Lazr_OrbitalPack2 | other | - | - | - | same | same | - |
| Lazr_OrbitalU0 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalU1 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalU2 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalU3 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalU4 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalU5 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalU6 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalU7 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalU8 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalU9 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnits0 | aircraft | - | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_OrbitalUnits1 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_OrbitalUnits2 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_OrbitalUnits3 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_OrbitalUnits4 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_OrbitalUnits5 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_OrbitalUnits6 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_OrbitalUnits7 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_OrbitalUnits8 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_OrbitalUnits9 | aircraft | GenericCommandSet | SatelliteGridSatelliteWeapon | - | same | same | same |
| Lazr_OrbitalUnitsD0 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsD1 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsD2 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsD3 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsD4 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsD5 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsD6 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsD7 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsD8 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsD9 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsU0 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsU1 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsU2 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsU3 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsU4 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsU5 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsU6 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsU7 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsU8 | other | GenericCommandSet | - | - | same | same | - |
| Lazr_OrbitalUnitsU9 | other | GenericCommandSet | - | - | same | same | - |

### AmericaSuperWeaponGeneral (116)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| SupW_AmericaAIDE | structure | SupW_AmericaPatriotBatteryCommandSet | AIDEMachineGunWeapon | - | same | same | same |
| SupW_AmericaAIDECoreDeploying | structure | - | - | - | same | same | - |
| SupW_AmericaAIDECorePackingUp | structure | - | - | - | same | same | - |
| SupW_AmericaAIDEOrBoltAIDECoreContainer | vehicle | - | - | - | gone at once | - | - |
| SupW_AmericaAIDEOrBoltAIDECoreContainer_AI | vehicle | - | - | - | gone at once | - | - |
| SupW_AmericaAirfield | structure | SupW_TechnologyPathCommandSet | - | - | same | same | - |
| SupW_AmericaAtlas | structure | SupW_AmericaMissileBaseCommandSet | PowerBulletWeapon, DummyWeapon | - | same | same | same |
| SupW_AmericaBarracks | structure | SupW_TechnologyPathCommandSet | - | - | same | same | - |
| SupW_AmericaBlackoutMissileLauncher | structure | SupW_AmericaEMPStormCommandSet | SupW_MissileWeapon_EMP | - | same | same | same |
| SupW_AmericaBoltMGCoreDeploying | structure | - | - | - | same | same | - |
| SupW_AmericaBoltMGCorePackingUp | structure | - | - | - | same | same | - |
| SupW_AmericaCommandCenter | structure | SupW_AmericaCommandCenterCommandSet | SUPW_EMPPulseDecal | USABuildingDefense | same | same | same |
| SupW_AmericaCrusaderOrCenturionContainer | vehicle | - | - | - | gone at once | - | - |
| SupW_AmericaCryoCoreDeploying | structure | - | - | - | same | same | - |
| SupW_AmericaCryoCorePackingUp | structure | - | - | - | same | same | - |
| SupW_AmericaCryoTurret | structure | SupW_AmericaPatriotBatteryCommandSet | SupW_CryoDefenseTurretWeapon | - | same | same | same |
| SupW_AmericaCycloneBattery | structure | SupW_AmericaCycloneCommandSet | CycloneWeaponAG, CycloneWeaponAA | - | same | same | same |
| SupW_AmericaFireBase | structure | SupW_AmericaFireBaseCommandSet | FireBaseHowitzerGun, DummyWeapon | - | same | same | same |
| SupW_AmericaFireBaseCoreDeploying | structure | - | - | - | same | same | - |
| SupW_AmericaFireBaseCorePackingUp | structure | - | - | - | same | same | - |
| SupW_AmericaFireBaseOrIonCoreContainer | vehicle | - | - | - | gone at once | - | - |
| SupW_AmericaFireBaseOrIonCoreContainer_AI | vehicle | - | - | - | gone at once | - | - |
| SupW_AmericaInfantryColonelBurton | infantry | SupW_AmericaInfantryTanyaCommandSet | TanyaPistolsWeapon | - | same | same | same |
| SupW_AmericaInfantryColonelBurtonFuturistic | infantry | SupW_AmericaInfantryColonelBurtonFuturisticCommandSet | SupW_BurtonCryoWeapon, SupW_BurtonCryoMissileWeapon | - | same | same | same |
| SupW_AmericaInfantryMissileDefender | infantry | AmericaInfantryMissileDefenderCommandSet | MissileDefenderMissileWeapon | - | same | same | same |
| SupW_AmericaInfantryMissileDefenderFuturistic | infantry | GenericCommandSet | MissileDefenderFuturisticMissileWeapon | - | same | same | same |
| SupW_AmericaInfantryPathfinder | infantry | GenericCommandSet | USAPathfinderSniperRifle | - | same | same | same |
| SupW_AmericaInfantryRanger | infantry | SupW_AmericaInfantryRangerCommandSet | RangerAdvancedCombatRifle | - | same | same | same |
| SupW_AmericaInfantryRangerFuturistic | infantry | SupW_AmericaInfantryVoltRangerCommandSet | VoltRangerWeapon, FutureGrenadeLauncher | - | same | same | same |
| SupW_AmericaIonTower | structure | SupW_AmericaIonCommandSet | DefenseIonStrikeCallWeapon, DummyWeapon | - | same | same | same |
| SupW_AmericaIonTowerCoreDeploying | structure | - | - | - | same | same | - |
| SupW_AmericaIonTowerCorePackingUp | structure | - | - | - | same | same | - |
| SupW_AmericaJetAurora | aircraft | GenericCommandSet | AuroraImpulseBombWeapon | - | same | same | same |
| SupW_AmericaJetAuroraCryo | aircraft | GenericCommandSet | AuroraCryoBombWeapon | - | same | same | same |
| SupW_AmericaJetRaptor | aircraft | AmericaJetRaptorCommandSet | RaptorJetMissileWeapon | - | same | same | same |
| SupW_AmericaJetStealthFighter | aircraft | HeavyArtilleryCommandSet | SupW_StealthJetMissileWeapon | - | same | same | same |
| SupW_AmericaLightningAIDE | structure | SupW_AmericaPatriotBatteryCommandSet | AIDELightningBoltWeapon | - | same | same | same |
| SupW_AmericaMissileBase | structure | SupW_AmericaMissileBaseCommandSet | TomahawkFireBaseWeapon, DummyWeapon | - | same | same | same |
| SupW_AmericaMissileBaseCoreDeploying | structure | - | - | - | same | same | - |
| SupW_AmericaMissileBaseCorePackingUp | structure | - | - | - | same | same | - |
| SupW_AmericaNuclearMissileLauncher | structure | SupW_AmericaICBMMissileCommandSet | - | - | same | same | - |
| SupW_AmericaNuclearMissileLauncher_GC_Limit_Hard | structure | SupW_AmericaICBMMissileCommandSet | - | - | same | same | - |
| SupW_AmericaNuclearMissileLauncher_GC_Limit_Normal | structure | SupW_AmericaICBMMissileCommandSet | - | - | same | same | - |
| SupW_AmericaParticleCannonUplink | structure | SupW_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| SupW_AmericaParticleCannonUplink_GC_Limit_Hard | structure | SupW_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| SupW_AmericaParticleCannonUplink_GC_Limit_Normal | structure | SupW_AmericaParticleUplinkCannonCommandSet | - | - | same | same | - |
| SupW_AmericaPatriotBattery | structure | SupW_AmericaPatriotBatteryCommandSet | PatriotMissileWeapon, PatriotMissileWeaponAir | - | same | same | same |
| SupW_AmericaPatriotBatteryCoreDeploying | structure | - | - | - | same | same | - |
| SupW_AmericaPatriotBatteryCorePackingUp | structure | - | - | - | same | same | - |
| SupW_AmericaPatriotOrCryoCoreContainer | vehicle | - | - | - | gone at once | - | - |
| SupW_AmericaPatriotOrCryoCoreContainer_AI | vehicle | - | - | - | gone at once | - | - |
| SupW_AmericaPatriotOrSonicCoreContainer | vehicle | - | - | - | gone at once | - | - |
| SupW_AmericaPatriotOrSonicCoreContainer_AI | vehicle | - | - | - | gone at once | - | - |
| SupW_AmericaPowerGenerator | structure | SupW_AmericaPowerPlantCommandSet | SlowSelfdestructWeapon | - | same | same | same |
| SupW_AmericaPowerPlant | structure | SupW_AmericaPowerPlantCommandSet | SlowSelfdestructWeapon | - | same | same | same |
| SupW_AmericaSDI | structure | SupW_AmericaSDICommandSet | SDIAntiMissileWeapon | - | same | same | same |
| SupW_AmericaSonicTurret | structure | SupW_AmericaPatriotBatteryCommandSet | SonicWaveWeapon | - | same | same | same |
| SupW_AmericaSonicTurretCoreDeploying | structure | - | - | - | same | same | - |
| SupW_AmericaSonicTurretCorePackingUp | structure | - | - | - | same | same | - |
| SupW_AmericaStrategyCenter | structure | SupW_AmericaStrategyCenterCommandSet | StrategyCenterGun | - | same | same | same |
| SupW_AmericaSuperPowerPlant | structure | Lazr_AmericaPlasmaGeneratorCommandSet | SlowSelfdestructWeapon | - | same | same | same |
| SupW_AmericaSupplyCenter | structure | SupW_AmericaSupplyCenterCommandSet | SlowSelfdestructWeapon | USABuildingDefense | same | same | same |
| SupW_AmericaSupplyDropZone | structure | - | - | - | same | same | - |
| SupW_AmericaTankAvenger | vehicle | SupW_AmericaTankAvengerCommandSet | AvengerTargetDesignator, AvengerAirLaserDummy | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaTankCenturion | vehicle | AirF_AmericaGenericVehicleCommandSet | SonicWaveTankWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaTankCrusader | vehicle | AirF_AmericaGenericVehicleCommandSet | CrusaderTankGun | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaTomahawkStorm | structure | SupW_AmericaTomahawkStormCommandSet | TomahawkStormWeapon | - | same | same | same |
| SupW_AmericaTomahawkStorm_GC_Limit_Hard | structure | SupW_AmericaTomahawkStormCommandSet | TomahawkStormWeapon | - | same | same | same |
| SupW_AmericaTomahawkStorm_GC_Limit_Normal | structure | SupW_AmericaTomahawkStormCommandSet | TomahawkStormWeapon | - | same | same | same |
| SupW_AmericaVehicleAIDECore | vehicle | DefenseCoreCommandSet | DefenseCoreSuicideWeapon | - | same | same | same |
| SupW_AmericaVehicleAIDECore_AI | vehicle | StopOnlyGenericCommandSet | AI_AIDECoreSuicideWeapon | - | same | same | - |
| SupW_AmericaVehicleAMOS | vehicle | SupW_AmericaVehicleAMOSCommandSet | AMOSMortarWeapon, AMOSDisableFiringWhileMovingWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | differs: cur | same | same |
| SupW_AmericaVehicleBoltAIDECore | vehicle | DefenseCoreCommandSet | DefenseCoreSuicideWeapon | - | same | same | same |
| SupW_AmericaVehicleBoltAIDECore_AI | vehicle | StopOnlyGenericCommandSet | AI_AIDECoreSuicideWeapon | - | same | same | - |
| SupW_AmericaVehicleCOLD | vehicle | SupW_AmericaVehicleCOLDCommandSet | COLDArtilleryGun, DeployWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive, ToFireAtWill, ToHoldFire | differs: st | same | same |
| SupW_AmericaVehicleChinook | aircraft | AmericaVehicleChinookCommandSet | - | - | same | same | - |
| SupW_AmericaVehicleComanche | aircraft | GenericCommandSet | ThorDummyWeapon, ThorAntiTankMissileWeapon | - | same | same | same |
| SupW_AmericaVehicleCryoCore | vehicle | DefenseCoreCommandSet | DefenseCoreSuicideWeapon | - | same | same | same |
| SupW_AmericaVehicleCryoCore_AI | vehicle | StopOnlyGenericCommandSet | AI_PatriotCoreSuicideWeapon | - | same | same | - |
| SupW_AmericaVehicleDozer | vehicle | SupW_TechnologyPathCommandSet | - | - | same | same | - |
| SupW_AmericaVehicleFireBaseCore | vehicle | DefenseCoreCommandSet | DefenseCoreSuicideWeapon | - | same | same | same |
| SupW_AmericaVehicleFireBaseCore_AI | vehicle | StopOnlyGenericCommandSet | AI_IonCoreSuicideWeapon | - | same | same | - |
| SupW_AmericaVehicleHeavyDozer | vehicle | SupW_TechnologyPathCommandSet | - | - | same | same | - |
| SupW_AmericaVehicleHumvee | vehicle | AirF_AmericaVehicleHumveeCommandSet | HumveeGun, HumveeMissileWeapon | - | same | same | same |
| SupW_AmericaVehicleHumveeVar1 | vehicle | AirF_AmericaVehicleHumveeCommandSet | HumveeGun, HumveeMissileWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaVehicleHumveeVar2 | vehicle | AirF_AmericaVehicleHumveeCommandSet | HumveeGun, HumveeMissileWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaVehicleIonCore | vehicle | DefenseCoreCommandSet | DefenseCoreSuicideWeapon | - | same | same | same |
| SupW_AmericaVehicleIonCore_AI | vehicle | StopOnlyGenericCommandSet | AI_IonCoreSuicideWeapon | - | same | same | - |
| SupW_AmericaVehicleLightningThor | aircraft | GenericCommandSet | ThorDummyWeapon, ThorLightningBallWeapon | - | same | same | same |
| SupW_AmericaVehicleLittleBird | aircraft | Tank_ChinaVehicleBixiCommandSet | - | - | same | same | - |
| SupW_AmericaVehicleLittleBirdCaller | other | - | - | - | gone at once | - | - |
| SupW_AmericaVehicleMARP | vehicle | SupW_AmericaVehicleMARPCommandSet | MARPGun, MARPRepairWeapon, MARPTomahawkWeapon | - | same | same | same |
| SupW_AmericaVehicleMARP_GC_Limit_Hard | vehicle | SupW_AmericaVehicleMARPCommandSet | MARPGun, MARPRepairWeapon, MARPTomahawkWeapon | - | same | same | same |
| SupW_AmericaVehicleMARP_GC_Limit_Normal | vehicle | SupW_AmericaVehicleMARPCommandSet | MARPGun, MARPRepairWeapon, MARPTomahawkWeapon | - | same | same | same |
| SupW_AmericaVehicleMedic | vehicle | SupW_AmericaVehicleAmbulanceCommandSet | AmbulanceCleanHazardWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaVehiclePatriotCore | vehicle | DefenseCoreCommandSet | DefenseCoreSuicideWeapon | - | same | same | same |
| SupW_AmericaVehiclePatriotCore_AI | vehicle | StopOnlyGenericCommandSet | AI_PatriotCoreSuicideWeapon | - | same | same | - |
| SupW_AmericaVehicleSaturn | vehicle | SaturnCommandSet | SaturnBeamWeaponAG, SaturnBeamWeaponAA | ToFireAtWill, ToHoldFire | same | same | same |
| SupW_AmericaVehicleSaturn_GC_Limit_Hard | vehicle | SaturnCommandSet | SaturnBeamWeaponAG, SaturnBeamWeaponAA | - | same | same | same |
| SupW_AmericaVehicleSaturn_GC_Limit_Normal | vehicle | SaturnCommandSet | SaturnBeamWeaponAG, SaturnBeamWeaponAA | - | same | same | same |
| SupW_AmericaVehicleSentryDrone | vehicle | GenericCommandSet | - | - | same | same | - |
| SupW_AmericaVehicleSonicCore | vehicle | DefenseCoreCommandSet | DefenseCoreSuicideWeapon | - | same | same | same |
| SupW_AmericaVehicleSonicCore_AI | vehicle | StopOnlyGenericCommandSet | AI_PatriotCoreSuicideWeapon | - | same | same | - |
| SupW_AmericaVehicleStrykerEMP | vehicle | SupW_AmericaVehicleAMOSCommandSet | StrykerEMPWeapon, HydraDisableFiringWhileMovingWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaVehicleStrykerEng | vehicle | AirF_AmericaTankStrykerEngCommandSet | BioHazardTechCleanHazardWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaVehicleStrykerEng_AI_MineHunter | vehicle | AirF_AmericaTankStrykerEngCommandSet | AI_MineClearerHuntWeapon, BioHazardTechCleanHazardWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaVehicleTomahawk | vehicle | SupW_AmericaVehicleAMOSCommandSet | SupW_TomahawkMissileWeapon, LibraDisableFiringWhileMovingWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaVehicleValanx | vehicle | AirF_AmericaVehicleHumveeCommandSet | ValanxWeapon | - | same | same | same |
| SupW_AmericaVehicleValanxVar1 | vehicle | AirF_AmericaVehicleHumveeCommandSet | ValanxWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaVehicleValanxVar2 | vehicle | AirF_AmericaVehicleHumveeCommandSet | ValanxWeapon | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaVehicleWuldor | vehicle | SupW_AmericaTankAvengerCommandSet | AvengerAirLaserDummy, WuldorGroundDummy | BattleDrone, ScoutDrone, StingerDroneExpensive | same | same | same |
| SupW_AmericaWarFactory | structure | SupW_TechnologyPathCommandSet | - | - | same | same | - |
| SupW_AmericaWeatherStormDevice | structure | SupW_AmericaEMPStormCommandSet | SupW_WeatherStorm_StormCarrierWeapon | - | same | same | same |
| SupW_AmericaWeatherStormDevice_GC_Limit_Hard | structure | SupW_AmericaEMPStormCommandSet | SupW_WeatherStorm_StormCarrierWeapon | - | same | same | same |
| SupW_AmericaWeatherStormDevice_GC_Limit_Normal | structure | SupW_AmericaEMPStormCommandSet | SupW_WeatherStorm_StormCarrierWeapon | - | same | same | same |
| SupW_AmphibiousTransport | vehicle | CivilianTransportCommandSet | - | - | same | same | - |

### China (22)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| ChinaInfantryAGL2 | infantry | GenericCommandSet | AutomaticGrenadeLauncherWeapon | - | same | same | same |
| ChinaInfantryAgent | infantry | GenericCommandSet | SentryDroneGun | - | same | same | same |
| ChinaInfantryDesignatorTrooper2 | infantry | ChinaJammerTrooperCommandSet | InfantryECMWeapon, ChinaJammerWeapon | - | same | same | same |
| ChinaInfantryFN62 | infantry | GenericCommandSet | RedArrowMissileWeaponAir | - | same | same | same |
| ChinaInfantryMiniGunner2 | infantry | Infa_ChinaInfantryMiniGunnerCommandSet | Infa_MiniGunnerGunWeak | - | same | same | same |
| ChinaInfantryOfficer | infantry | - | - | - | same | same | - |
| ChinaInfantryPTRK2 | infantry | GenericCommandSet | PTRKGun | - | same | same | same |
| ChinaInfantryRedguard2 | infantry | ChinaInfantryRedguardCommandSet | Tank_RedguardMachineGun | - | same | same | same |
| ChinaInfantrySniper2 | infantry | GenericCommandSet | ChinaAPSniperRifle | - | same | same | same |
| ChinaInfantryTankHunter2 | infantry | GenericCommandSet | ChinaInfantryTankHunterMissileLauncher | - | same | same | same |
| ChinaInfantryTankHunterNuke2 | infantry | ChinaInfantryNuclearTankHunterCommandSet | ChinaInfantryTankHunterNuclearMissileLauncher | - | same | same | same |
| ChinaMoat | structure | - | - | - | same | same | - |
| ChinaSatHack3Launcher | other | - | China_HackThreeDecal | - | same | same | same |
| ChinaVehicleTrainWagonAntiAir | vehicle | StopOnlyGenericCommandSet | OverlordOctaTankGun, OverlordOctaTankGun | - | same | same | same |
| ChinaVehicleTrainWagonAntiTank | vehicle | StopOnlyGenericCommandSet | OverlordTankGunForTrain, OverlordTankGunForTrain | - | same | same | same |
| ChinaVehicleTrainWagonECM | vehicle | StopOnlyGenericCommandSet | - | - | same | same | - |
| ChinaVehicleTrainWagonNuke | vehicle | StopOnlyGenericCommandSet | DualNukeCannonGun | - | same | same | same |
| ChinaVehicleTroopCrawlerBunker | vehicle | Tank_ChinaTroopCrawlerCommandSetBunker | - | - | same | same | - |
| ChinaVehicleTroopCrawlerGattling | vehicle | Tank_ChinaTroopCrawlerCommandSetUpgraded | GattlingBuildingGun, GattlingBuildingGunAir | - | same | same | same |
| ChinaWall | structure | - | - | - | same | same | - |
| ChinaWallHub | structure | - | - | - | same | same | - |
| MoneyTransferReserveObjectChina | structure | - | - | - | same | same | - |

### ChinaBoss (74)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Boss_ChinaAirfield | structure | Boss_ChinaAirfieldCommandSet | - | Mines, EMPMines | same | same | - |
| Boss_ChinaBarracks | structure | Boss_ChinaBarracksCommandSet | - | Mines, EMPMines | same | same | - |
| Boss_ChinaBattery | structure | ChinaArtilleryBatteryCommandSet | BatteryArtilleryCannon | Mines, EMPMines | same | same | same |
| Boss_ChinaBunker | structure | Boss_ChinaBunkerCommandSet | - | Mines, EMPMines | same | same | - |
| Boss_ChinaCommandCenter | structure | Boss_ChinaCommandCenterCommandSet | - | Mines, Radar, EMPMines | same | same | - |
| Boss_ChinaECMTower | structure | ChinaSpeakerTowerCommandSet | - | - | same | same | - |
| Boss_ChinaFlameLab | structure | Boss_ChinaFlameLabCommandSet | - | Mines, EMPMines | same | same | - |
| Boss_ChinaFlameLab_GC_Limit_Hard | structure | Boss_ChinaFlameLabCommandSet | - | - | same | same | - |
| Boss_ChinaFlameLab_GC_Limit_Normal | structure | Boss_ChinaFlameLabCommandSet | - | - | same | same | - |
| Boss_ChinaGattlingCannon | structure | ChinaGattlingCannonCommandSet | DoubleGattlingBuildingGun, DoubleGattlingBuildingGunAir | Mines, EMPMines | same | same | same |
| Boss_ChinaInfantryBiohazardTech | infantry | Nuke_ChinaInfantryHazMatCommandSet | BioHazardTechCleanHazardWeapon_ForInfantry, BioHazardTechCleanHazardWeaponDummy_ForInfantry | - | same | same | same |
| Boss_ChinaInfantryBlackLotus | infantry | Boss_ChinaInfantryBlackLotusCommandSet | - | - | same | same | - |
| Boss_ChinaInfantryDesignatorTrooper | infantry | ChinaJammerTrooperCommandSet | InfantryECMWeapon, ChinaJammerWeapon | - | same | same | same |
| Boss_ChinaInfantryFN6 | infantry | AircraftGenericCommandSet | SuperRedArrowMissileWeaponAir | - | same | same | same |
| Boss_ChinaInfantryFlameThrower | infantry | ChinaInfantryRedguardCommandSet | InfantryFlameWeapon | - | same | same | same |
| Boss_ChinaInfantryHacker | infantry | Infa_ChinaInfantryHackerCommandSet | HackerDisableVehicleWeapon | - | same | same | same |
| Boss_ChinaInfantryMiniGunner | infantry | ChinaInfantryRedguardCommandSet | Infa_MiniGunnerGunWeak | - | same | same | same |
| Boss_ChinaInfantryNukeHunter | infantry | ChinaInfantryNuclearTankHunterCommandSet | ChinaInfantryTankHunterNuclearMissileLauncher | - | same | same | same |
| Boss_ChinaInfantryPTRK | infantry | GenericCommandSet | PTRKGun | - | same | same | same |
| Boss_ChinaInfantryPathfinder | infantry | GenericCommandSet | USAPathfinderSniperRifle | - | same | same | same |
| Boss_ChinaInfantryTankHunter | infantry | Boss_ChinaInfantryTankHunterCommandSet | ChinaInfantryTankHunterMissileLauncher | - | same | same | same |
| Boss_ChinaInternetCenter | structure | Boss_ChinaInternetCenterCommandSet | - | Mines, EMPMines | same | same | - |
| Boss_ChinaJetJ10 | aircraft | GenericCommandSet | J10MissileWeapon | - | same | same | same |
| Boss_ChinaJetMIG | aircraft | GenericCommandSet | MiGNapalmMissileWeapon | - | same | same | same |
| Boss_ChinaJetMiG31 | aircraft | AircraftGenericCommandSet | Mig31MissileWeapon | - | same | same | same |
| Boss_ChinaNuclearMissileLauncher | structure | Boss_ChinaNuclearMissileCommandSet | NeutronMissileWeaponBoss | Boss_Command_UpgradeChinaAdvancedNuke, Mines, EMPMines | same | same | same |
| Boss_ChinaNuclearMissileLauncher_GC_Limit_Hard | structure | Boss_ChinaNuclearMissileCommandSet | NeutronMissileWeaponBoss | - | same | same | same |
| Boss_ChinaNuclearMissileLauncher_GC_Limit_Normal | structure | Boss_ChinaNuclearMissileCommandSet | NeutronMissileWeaponBoss | - | same | same | same |
| Boss_ChinaNuclearStormLauncher | structure | Nuke_ChinaNuclearStormCommandSet | Nuke_NuclearStormWeapon | Mines, EMPMines | same | same | same |
| Boss_ChinaParticleCannonUplink | structure | Boss_ChinaParticleUplinkCannonCommandSet | - | Mines, EMPMines | same | same | - |
| Boss_ChinaParticleCannonUplink_GC_Limit_Hard | structure | Boss_ChinaParticleUplinkCannonCommandSet | - | - | same | same | - |
| Boss_ChinaParticleCannonUplink_GC_Limit_Normal | structure | Boss_ChinaParticleUplinkCannonCommandSet | - | - | same | same | - |
| Boss_ChinaPatriotBattery | structure | Boss_AmericaPatriotBatteryCommandSet | PatriotMissileWeapon, PatriotMissileAssistWeapon, PatriotMissileWeaponAir | Mines, EMPMines | same | same | same |
| Boss_ChinaPowerPlant | structure | ChinaPowerPlantCommandSet | SlowSelfdestructWeapon | Mines, EMPMines | same | same | same |
| Boss_ChinaPropagandaCenter | structure | Boss_ChinaPropagandaCenterCommandSet | - | Mines, EMPMines | same | same | - |
| Boss_ChinaSpeakerTower | structure | ChinaSpeakerTowerCommandSet | - | - | same | same | - |
| Boss_ChinaSupplyCenter | structure | Boss_ChinaSupplyCenterCommandSet | SlowSelfdestructWeapon | Mines, EMPMines | same | same | same |
| Boss_ChinaTankDragon | vehicle | ChinaTankDragonCommandSet | IntenseFlameWeapon, IntenseFlameBallWeapon, DummyWeapon | - | same | same | same |
| Boss_ChinaTankDualBattleMaster | vehicle | GenericCommandSet | DoubleBattleMasterTankGun | - | same | same | same |
| Boss_ChinaTankECM | vehicle | GenericCommandSet | ECMTankWeapon | - | same | same | same |
| Boss_ChinaTankEmperor | vehicle | Boss_ChinaTankEmperorCommandSet | EmperorTankGun | Armor, BattleBunker, BattleBunkerNoHotkey, ECM, Flamethrower, GattlingCannon, Radar, Sniper | same | same | same |
| Boss_ChinaTankGattling | vehicle | AircraftGenericCommandSet | DoubleGattlingTankGun, DoubleGattlingTankGunAir | - | same | same | same |
| Boss_ChinaTankImmolator | vehicle | Boss_ChinaTankImmolatorCommandSet | ImmolatorTankFlameWeaponUnupgraded, ImmolatorFireWallWeaponUnupgraded | Armor, BattleBunker, BattleBunkerNoHotkey, ECM, GattlingCannon, PropagandaTower, Radar, _ChinaOverlordMagmaCannon | same | same | same |
| Boss_ChinaTankManticore | vehicle | AircraftGenericCommandSet | OverlordQuadTankGun, OverlordQuadTankGunAir | - | same | same | same |
| Boss_ChinaTankOverlord | vehicle | Boss_ChinaTankOverlordCommandSet | OverlordTankGun | Armor, BattleBunker, BattleBunkerNoHotkey, ECM, Flamethrower, GattlingCannon, PropagandaTower, Radar, Sniper | same | same | same |
| Boss_ChinaTankRetaliator | vehicle | AircraftGenericCommandSet | RetaliatorMissileWeapon | - | same | same | same |
| Boss_ChinaTankSuperOverlord | vehicle | Boss_ChinaTankShaitanCommandSet | SuperOverlordTankGun, SuperOverlordTankGunAir | BattleBunkerFiveSlots, GaussCannon, PropagandaTower, Radar, Sniper, ShaitanImmortality | same | same | same |
| Boss_ChinaTankSuperOverlord_GC_Limit_Hard | vehicle | Boss_ChinaTankShaitanCommandSet | SuperOverlordTankGun, SuperOverlordTankGunAir | - | same | same | same |
| Boss_ChinaTankSuperOverlord_GC_Limit_Normal | vehicle | Boss_ChinaTankShaitanCommandSet | SuperOverlordTankGun, SuperOverlordTankGunAir | - | same | same | same |
| Boss_ChinaTankTBMortar | vehicle | Boss_ChinaMortarCommandSet | ZhuRongWeapon, ZhuRongWeaponShaft | BattleBunkerSixSlots, PropagandaTower, Radar, VortexCannon, ToFireAtWill, ToHoldFire | same | same | same |
| Boss_ChinaTankTBMortar_GC_Limit_Hard | vehicle | Boss_ChinaMortarCommandSet | ZhuRongWeapon, ZhuRongWeaponShaft | - | same | same | same |
| Boss_ChinaTankTBMortar_GC_Limit_Normal | vehicle | Boss_ChinaMortarCommandSet | ZhuRongWeapon, ZhuRongWeaponShaft | - | same | same | same |
| Boss_ChinaTomahawkStorm | structure | Boss_ChinaTomahawkStormCommandSet | TomahawkStormWeapon | Mines, EMPMines | same | same | same |
| Boss_ChinaVehicleBattleFortress | vehicle | Infa_ChinaBattleFortressCommandSet | - | - | same | same | - |
| Boss_ChinaVehicleBattleFortress_GC_Limit_Hard | vehicle | Infa_ChinaBattleFortressCommandSet | - | - | same | same | - |
| Boss_ChinaVehicleBattleFortress_GC_Limit_Normal | vehicle | Infa_ChinaBattleFortressCommandSet | - | - | same | same | - |
| Boss_ChinaVehicleBixi | aircraft | Tank_ChinaVehicleBixiCommandSet | - | - | same | same | - |
| Boss_ChinaVehicleDozer | vehicle | Boss_ChinaDozerCommandSet | - | - | same | same | - |
| Boss_ChinaVehicleHelix | aircraft | Boss_ChinaVehicleHelixCommandSet | HelixMissileWeapon | BattleBunker, BattleBunkerNoHotkey, BombModule, ECM, GattlingCannon, NukeRL, PropagandaTower, Radar | same | same | same |
| Boss_ChinaVehicleListeningOutpost | vehicle | ChinaListeningOutpostCommandSet | ListeningOutpostDummyWeapon | - | same | same | same |
| Boss_ChinaVehicleMiniTroopCrawler | vehicle | ChinaStandardTroopCrawlerCommandSet | - | - | same | same | - |
| Boss_ChinaVehicleNukeLauncher | vehicle | Nuke_ChinaVehicleNukeCannonCommandSetGeneric | NukeCannonGun, DeployWeapon | ToFireAtWill, ToHoldFire | same | same | same |
| Boss_ChinaVehicleSentryDrone | vehicle | GenericCommandSet | SentryDroneGun | - | same | same | same |
| Boss_ChinaVehicleSmerch | vehicle | ChinaVehicleSmerchCommandSet | SmerchMissileWeaponBossUnupgraded, SmerchMissileWeaponShortBossUnupgraded | - | same | same | same |
| Boss_ChinaVehicleSuperNukeCannon | vehicle | Boss_ChinaVehicleSuperNukeCannonCommandSet | SuperNukeCannonGun | - | same | same | same |
| Boss_ChinaVehicleSuperNukeCannon_GC_Limit_Hard | vehicle | Boss_ChinaVehicleSuperNukeCannonCommandSet | SuperNukeCannonGun | - | same | same | same |
| Boss_ChinaVehicleSuperNukeCannon_GC_Limit_Normal | vehicle | Boss_ChinaVehicleSuperNukeCannonCommandSet | SuperNukeCannonGun | - | same | same | same |
| Boss_ChinaVehicleSupplyTruck | vehicle | StopOnlyGenericCommandSet | - | - | same | same | - |
| Boss_ChinaVehicleTripleInferno | vehicle | HeavyArtilleryCommandSet | TripleArtilleryCannonGun | - | same | same | same |
| Boss_ChinaVehicleWangHou | vehicle | Flam_ChinaVehicleWangHouCommandSet | WangHouMissileWeapon | - | same | same | same |
| Boss_ChinaVehicleWangHou_GC_Limit_Hard | vehicle | Flam_ChinaVehicleWangHouCommandSet | WangHouMissileWeapon | - | same | same | same |
| Boss_ChinaVehicleWangHou_GC_Limit_Normal | vehicle | Flam_ChinaVehicleWangHouCommandSet | WangHouMissileWeapon | - | same | same | same |
| Boss_ChinaWarFactory | structure | Boss_ChinaWarFactoryCommandSet | - | Mines, EMPMines | same | same | - |
| Boss_ChinaWatchTower | structure | Nuke_TowerCommandSet | - | Mines, EMPMines | same | same | - |

### ChinaFlameGeneral (52)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Flam_ChinaAirfield | structure | Flam_ChinaAirfieldCommandSet | - | Mines | same | same | - |
| Flam_ChinaBarracks | structure | Flam_ChinaBarracksCommandSet | - | Mines | same | same | - |
| Flam_ChinaBunker | structure | ChinaBunkerCommandSet | - | Mines | same | same | - |
| Flam_ChinaCommandCenter | structure | Flam_ChinaCommandCenterCommandSet | - | Mines, Radar | same | same | - |
| Flam_ChinaDragonsLair | structure | Flam_ChinaDragonsLairCommandSet | DragonsLairProjectileWeapon | Mines | same | same | same |
| Flam_ChinaFlameLab | structure | Flam_ChinaFlameLabCommandSet | - | Mines | same | same | - |
| Flam_ChinaFlameLab_GC_Limit_Hard | structure | Flam_ChinaFlameLabCommandSet | - | - | same | same | - |
| Flam_ChinaFlameLab_GC_Limit_Normal | structure | Flam_ChinaFlameLabCommandSet | - | - | same | same | - |
| Flam_ChinaFlameTower | structure | ChinaGattlingCannonCommandSet | FlameTowerWeapon | Mines | same | same | same |
| Flam_ChinaFuelTube | structure | ChinaFuelTubeCommandSet | FuelTubeActivationWeapon, DummyWeapon | - | same | same | same |
| Flam_ChinaFuelTubeGroup | other | - | - | - | same | same | - |
| Flam_ChinaGattlingCannon | structure | ChinaGattlingCannonCommandSet | VortexBuildingGun, VortexBuildingGunAir | Mines | same | same | same |
| Flam_ChinaInfantryBlackLotus | infantry | Flam_ChinaInfantryBlackLotusCommandSet | - | - | same | same | - |
| Flam_ChinaInfantryDesignatorTrooper | infantry | ChinaJammerTrooperCommandSet | InfantryECMWeapon, ChinaJammerWeapon | - | same | same | - |
| Flam_ChinaInfantryFlamethrower | infantry | ChinaInfantryRedguardCommandSet | InfantryFlameWeaponUpgraded | - | same | same | same |
| Flam_ChinaInfantryFlamethrowerRocket | infantry | ChinaInfantryRedguardCommandSet | ChinaInfantryFlamethrowerMissileLauncher | - | same | same | same |
| Flam_ChinaInfantryHacker | infantry | Tank_ChinaInfantryHackerCommandSet | - | - | same | same | - |
| Flam_ChinaInfantryTankHunter | infantry | GenericCommandSet | ChinaInfantryTankHunterMissileLauncher | - | same | same | same |
| Flam_ChinaInternetCenter | structure | Flam_ChinaInternetCenterCommandSet | - | Mines | same | same | - |
| Flam_ChinaJetJ10 | aircraft | GenericCommandSet | J10MissileWeapon | - | same | same | same |
| Flam_ChinaJetMIG | aircraft | GenericCommandSet | MiGNapalmMissileWeapon | - | same | same | same |
| Flam_ChinaJetMiG31 | aircraft | AircraftGenericCommandSet | Mig31MissileWeapon | - | same | same | same |
| Flam_ChinaPowerPlant | structure | ChinaPowerPlantCommandSet | SlowSelfdestructWeapon | Mines | same | same | same |
| Flam_ChinaPropagandaCenter | structure | Flam_ChinaPropagandaCenterCommandSet | - | Mines | same | same | - |
| Flam_ChinaSpeakerTower | structure | ChinaSpeakerTowerCommandSet | - | - | same | same | - |
| Flam_ChinaSupplyCenter | structure | Flam_ChinaSupplyCenterCommandSet | SlowSelfdestructWeapon | Mines | same | same | same |
| Flam_ChinaTankBattleMaster | vehicle | GenericCommandSet | BattleMasterTankGun, BattleMasterTankGun | - | same | same | same |
| Flam_ChinaTankDragon | vehicle | Flam_ChinaTankDragonCommandSet | DragonTankFlameWeaponUpgraded | - | same | same | same |
| Flam_ChinaTankECM | vehicle | GenericCommandSet | ECMTankWeapon | - | same | same | same |
| Flam_ChinaTankGattling | vehicle | AircraftGenericCommandSet | VortexWeapon, VortexWeaponAir | - | same | same | same |
| Flam_ChinaTankOverlord | vehicle | ChinaTankImmolatorCommandSet | ImmolatorTankFlameWeapon, ImmolatorFireWallWeapon | Armor, BattleBunker, PropagandaTower, Radar, VortexCannon, _ChinaOverlordMagmaCannon | same | same | same |
| Flam_ChinaTankTBMortar | vehicle | Flam_ChinaMortarCommandSet | ZhuRongWeapon, ZhuRongWeaponShaft | BattleBunkerSixSlots, PropagandaTower, Radar, VortexCannon, ToFireAtWill, ToHoldFire | same | same | same |
| Flam_ChinaTankTBMortar_GC_Limit_Hard | vehicle | Flam_ChinaMortarCommandSet | ZhuRongWeapon, ZhuRongWeaponShaft | - | same | same | same |
| Flam_ChinaTankTBMortar_GC_Limit_Normal | vehicle | Flam_ChinaMortarCommandSet | ZhuRongWeapon, ZhuRongWeaponShaft | - | same | same | same |
| Flam_ChinaVehicleDozer | vehicle | Flam_ChinaDozerCommandSet | - | - | same | same | - |
| Flam_ChinaVehicleFuelTank | vehicle | Flam_ChinaVehicleFuelTankCommandSet | - | - | same | same | - |
| Flam_ChinaVehicleHelix | aircraft | Flam_ChinaVehicleHelixCommandSet | HelixMinigunWeapon | ECM, PropagandaTower, Radar, VortexCannon | same | same | same |
| Flam_ChinaVehicleInfernoCannon | vehicle | HeavyArtilleryCommandSet | InfernoArtilleryGunUpgraded, InfernoCannonDisableFiringWhileMovingWeapon | - | same | same | same |
| Flam_ChinaVehicleListeningOutpost | vehicle | ChinaListeningOutpostCommandSet | ListeningOutpostDummyWeapon | - | same | same | same |
| Flam_ChinaVehicleSmerch | vehicle | ChinaVehicleSmerchCommandSet | SmerchMissileWeapon | - | same | same | same |
| Flam_ChinaVehicleSmerch_PadVariant | vehicle | ChinaVehicleSmerchCommandSet | SmerchMissileWeapon | - | same | same | same |
| Flam_ChinaVehicleSupplyTruck | vehicle | StopOnlyGenericCommandSet | - | - | same | same | - |
| Flam_ChinaVehicleTroopCrawler | vehicle | ChinaStandardTroopCrawlerCommandSet | - | - | same | same | - |
| Flam_ChinaVehicleTroopCrawlerEnginering | vehicle | Tank_ChinaTroopCrawlerCommandSetUpgradedMineClearer | BioHazardTechCleanHazardWeapon | - | same | same | same |
| Flam_ChinaVehicleTroopCrawlerEnginering_AI_MineHunter | vehicle | Tank_ChinaTroopCrawlerCommandSetUpgradedMineClearer | AI_MineClearerHuntWeapon2, BioHazardTechCleanHazardWeapon | - | same | same | same |
| Flam_ChinaVehicleTroopCrawlerPropaganda | vehicle | ChinaStandardTroopCrawlerCommandSet | SupportVehicleDummyWeapon | - | same | same | - |
| Flam_ChinaVehicleWangHou | vehicle | Flam_ChinaVehicleWangHouCommandSet | WangHouMissileWeapon | - | same | same | same |
| Flam_ChinaVehicleWangHou_GC_Limit_Hard | vehicle | Flam_ChinaVehicleWangHouCommandSet | WangHouMissileWeapon | - | same | same | same |
| Flam_ChinaVehicleWangHou_GC_Limit_Normal | vehicle | Flam_ChinaVehicleWangHouCommandSet | WangHouMissileWeapon | - | same | same | same |
| Flam_ChinaWarFactory | structure | Flam_ChinaWarFactoryCommandSet | - | Mines | same | same | - |
| Flm_ChinaNormalClusterBomb | other | - | - | - | gone at once | - | - |
| Flm_ChinaNormalClusterBombHelix | other | - | - | - | gone at once | - | - |

### ChinaInfantryGeneral (67)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Infa_ChinaAirfield | structure | Infa_ChinaAirfieldCommandSet | - | Mines, EMPMines | same | same | - |
| Infa_ChinaBarracks | structure | Infa_ChinaBarracksCommandSet | - | Mines, EMPMines | same | same | - |
| Infa_ChinaBattery | structure | ChinaArtilleryBatteryCommandSet | BatteryArtilleryCannon | Mines, EMPMines | same | same | same |
| Infa_ChinaBunker | structure | Infa_ChinaBunkerCommandSet | - | Mines, EMPMines | same | same | - |
| Infa_ChinaCloningVats | structure | Infa_ChinaCloningVatsCommandSet | - | Mines, EMPMines | same | same | - |
| Infa_ChinaCommandCenter | structure | Infa_ChinaCommandCenterCommandSet | - | Mines, Radar, EMPMines | same | same | - |
| Infa_ChinaGattlingCannon | structure | ChinaGattlingCannonCommandSet | GattlingBuildingGun, GattlingBuildingGunAir | Mines, EMPMines | same | same | same |
| Infa_ChinaInfantryAGL | infantry | Infa_ChinaInfantryTankHunterCommandSet | AutomaticGrenadeLauncherWeapon | - | same | same | same |
| Infa_ChinaInfantryAGLNexus | other | - | - | - | gone at once | - | - |
| Infa_ChinaInfantryBiohazardTech | infantry | Nuke_ChinaInfantryHazMatCommandSet | BioHazardTechCleanHazardWeapon_ForInfantry, BioHazardTechCleanHazardWeaponDummy_ForInfantry | - | same | same | same |
| Infa_ChinaInfantryBiohazardTechNexus | other | - | - | - | gone at once | - | - |
| Infa_ChinaInfantryBiohazardTech_AI_MineHunter | infantry | Nuke_ChinaInfantryHazMatCommandSet | AI_MineClearerHuntWeapon, BioHazardTechCleanHazardWeapon_ForInfantry, BioHazardTechCleanHazardWeaponDummy_ForInfantry | - | same | same | same |
| Infa_ChinaInfantryBlackLotus | infantry | Infa_ChinaInfantryBlackLotusCommandSet | Lotus_BlitzWeapon | - | same | same | same |
| Infa_ChinaInfantryDesignatorTrooper | infantry | ChinaJammerTrooperCommandSet | InfantryECMWeapon, ChinaJammerWeapon | - | same | same | same |
| Infa_ChinaInfantryDesignatorTrooperNexus | other | - | - | - | gone at once | - | - |
| Infa_ChinaInfantryFN6 | infantry | AircraftGenericCommandSet | SuperRedArrowMissileWeaponAir | - | same | same | same |
| Infa_ChinaInfantryFN6Nexus | other | - | - | - | gone at once | - | - |
| Infa_ChinaInfantryHacker | infantry | Infa_ChinaInfantryHackerCommandSet | HackerDisableVehicleWeapon | - | same | same | same |
| Infa_ChinaInfantryMiniGunner | infantry | Infa_ChinaInfantryMiniGunnerCommandSet | Infa_MiniGunnerGun | - | same | same | same |
| Infa_ChinaInfantryMiniGunnerNexus | other | - | - | - | gone at once | - | - |
| Infa_ChinaInfantryMortar | infantry | HeavyArtilleryCommandSet | MortarGunInf | - | same | same | same |
| Infa_ChinaInfantryMortarNexus | other | - | - | - | gone at once | - | - |
| Infa_ChinaInfantryPONexus | other | - | - | - | gone at once | - | - |
| Infa_ChinaInfantryPTRK | infantry | GenericCommandSet | PTRKGun | - | same | same | same |
| Infa_ChinaInfantryPTRKNexus | other | - | - | - | gone at once | - | - |
| Infa_ChinaInfantryPropagandaOfficer | infantry | AircraftGenericCommandSet | PropagandaOfficerDummyWeapon | - | same | same | BETWEEN_FIRING_SHOTS_A RELOADING_A |
| Infa_ChinaInfantrySniper | infantry | GenericCommandSet | USAPathfinderSniperRifle | - | same | same | same |
| Infa_ChinaInfantrySniperNexus | other | - | - | - | gone at once | - | - |
| Infa_ChinaInfantryTankHunter | infantry | Infa_ChinaInfantryTankHunterCommandSet | ChinaInfantryTankHunterMissileLauncher | - | same | same | same |
| Infa_ChinaInfantryTankHunterNexus | other | - | - | - | gone at once | - | - |
| Infa_ChinaInternetCenter | structure | Infa_ChinaInternetCenterCommandSet | - | Mines, EMPMines | same | same | - |
| Infa_ChinaJetMIG | aircraft | GenericCommandSet | NapalmMissileWeapon | - | same | same | same |
| Infa_ChinaMineField | structure | - | - | - | same | same | - |
| Infa_ChinaMineFieldUpgraded | structure | - | - | - | same | same | - |
| Infa_ChinaNeutronClusterBomb | other | - | - | - | gone at once | - | - |
| Infa_ChinaNormalClusterBomb | other | - | - | - | gone at once | - | - |
| Infa_ChinaNuclearMissileLauncher | structure | Infa_ChinaNuclearMissileCommandSet | - | Mines, EMPMines | same | same | - |
| Infa_ChinaNuclearMissileLauncher_GC_Limit_Hard | structure | Infa_ChinaNuclearMissileCommandSet | - | - | same | same | - |
| Infa_ChinaNuclearMissileLauncher_GC_Limit_Normal | structure | Infa_ChinaNuclearMissileCommandSet | - | - | same | same | - |
| Infa_ChinaPowerPlant | structure | ChinaPowerPlantCommandSet | SlowSelfdestructWeapon | Mines, EMPMines | same | same | same |
| Infa_ChinaPropagandaCenter | structure | Infa_ChinaPropagandaCenterCommandSet | - | Mines, EMPMines | same | same | - |
| Infa_ChinaSpeakerTower | structure | ChinaSpeakerTowerCommandSet | - | - | same | same | - |
| Infa_ChinaSupplyCenter | structure | Infa_ChinaSupplyCenterCommandSet | SlowSelfdestructWeapon | Mines, EMPMines | same | same | same |
| Infa_ChinaTankDragon | vehicle | GenericCommandSetHoldFire | InfaDragonTankFlameWeapon, DummyWeapon | - | same | same | same |
| Infa_ChinaTankECM | vehicle | GenericCommandSet | ECMTankWeapon | - | same | same | same |
| Infa_ChinaTankMangusta | vehicle | GenericCommandSet | InfaDragonTankMissileWeapon | - | same | same | same |
| Infa_ChinaVehicleAPC | vehicle | Tank_ChinaTroopCrawlerCommandSetBunker | TroopCrawlerAssault | - | same | same | same |
| Infa_ChinaVehicleArtilleryCaller | vehicle | Infa_ChinaDesignatorCommandSet | ArtilleryCallerWeaponNew | WorkerRealCommandSet | same | same | same |
| Infa_ChinaVehicleArtilleryCaller_PadVariant | vehicle | Infa_ChinaDesignatorCommandSet | ArtilleryCallerWeaponNew | WorkerRealCommandSet | same | same | same |
| Infa_ChinaVehicleBattleFortress | vehicle | Infa_ChinaBattleFortressCommandSet | - | - | same | same | - |
| Infa_ChinaVehicleBattleFortress_GC_Limit_Hard | vehicle | Infa_ChinaBattleFortressCommandSet | - | - | same | same | - |
| Infa_ChinaVehicleBattleFortress_GC_Limit_Normal | vehicle | Infa_ChinaBattleFortressCommandSet | - | - | same | same | - |
| Infa_ChinaVehicleDozer | vehicle | Infa_ChinaDozerCommandSet | - | - | same | same | - |
| Infa_ChinaVehicleHarbin | aircraft | Infa_ChinaVehicleHelixCommandSet | HelixMinigunWeapon | - | same | same | same |
| Infa_ChinaVehicleHelix | aircraft | Infa_ChinaVehicleHelixCommandSetNew | HelixMinigunWeapon | - | same | same | same |
| Infa_ChinaVehicleInfernoCannon | vehicle | HeavyArtilleryCommandSet | Infa_ArtilleryCannonGun, InfernoCannonDisableFiringWhileMovingWeapon | - | same | same | same |
| Infa_ChinaVehicleInfernoCannon2 | vehicle | HeavyArtilleryCommandSet | Infa_ArtilleryCannonGun, InfernoCannonDisableFiringWhileMovingWeapon | - | same | same | same |
| Infa_ChinaVehicleListeningOutpost | vehicle | ChinaStandardTroopCrawlerCommandSet | ListeningOutpostDummyWeapon | - | same | same | same |
| Infa_ChinaVehicleSupplyTruck | vehicle | StopOnlyGenericCommandSet | - | - | same | same | - |
| Infa_ChinaVehicleTroopCrawlerAT | vehicle | ChinaStandardTroopCrawlerCommandSet | Inf_APCATGun | - | same | same | same |
| Infa_ChinaVehicleTroopCrawlerArty | vehicle | ChinaStandardTroopCrawlerWithReloadIndicatorCommandSet | ArTCMortarWeapon, SniperCannonDisableFiringWhileMovingWeapon | - | same | same | same |
| Infa_ChinaVehicleTroopCrawlerECM | vehicle | ChinaStandardTroopCrawlerCommandSet | ECMTankWeapon | - | same | same | same |
| Infa_ChinaVehicleTroopCrawlerFL | vehicle | ChinaStandardTroopCrawlerCommandSet | DragonCrawlerFlameWeapon | - | same | same | same |
| Infa_ChinaVehicleTroopCrawlerGrenade | vehicle | ChinaStandardTroopCrawlerWithReloadIndicatorCommandSet | AutomaticTCGrenadeLauncherWeapon | - | same | same | same |
| Infa_ChinaVehicleTroopCrawlerMG | vehicle | ChinaGattlingTroopCrawlerCommandSet | Inf_APCMachineGun, Inf_APCMachineGunAir | - | same | same | same |
| Infa_ChinaVehicleTroopCrawlerPropaganda | vehicle | ChinaStandardTroopCrawlerCommandSet | ListeningOutpostDummyWeapon | - | same | same | BETWEEN_FIRING_SHOTS_A RELOADING_A |
| Infa_ChinaWarFactory | structure | Infa_ChinaWarFactoryCommandSet | - | Mines, EMPMines | same | same | - |

### ChinaNukeGeneral (47)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Nuke_ChinaAirfield | structure | Nuke_ChinaAirfieldCommandSet | - | Mines, EMPMines | same | same | - |
| Nuke_ChinaApocalypseDevice | structure | - | - | EMPMines | same | same | - |
| Nuke_ChinaBarracks | structure | Nuke_ChinaBarracksCommandSet | - | Mines, EMPMines | same | same | - |
| Nuke_ChinaCommandCenter | structure | Nuke_ChinaCommandCenterCommandSet | NUKE_NeutronBombDecal | Mines, Radar, EMPMines | same | same | same |
| Nuke_ChinaInfantryBlackLotus | infantry | Nuke_ChinaInfantryBlackLotusCommandSet | - | - | same | same | - |
| Nuke_ChinaInfantryDesignatorTrooper | infantry | ChinaJammerTrooperCommandSet | InfantryECMWeapon, ChinaJammerWeapon | - | same | same | same |
| Nuke_ChinaInfantryFN6 | infantry | AircraftGenericCommandSet | RedArrowMissileWeaponAir | - | same | same | same |
| Nuke_ChinaInfantryHacker | infantry | Tank_ChinaInfantryHackerCommandSet | - | - | same | same | - |
| Nuke_ChinaInfantryRedguard | infantry | ChinaInfantryRedguardCommandSet | RedguardMachineGun | - | same | same | same |
| Nuke_ChinaInfantryTankHunter | infantry | GenericCommandSet | ChinaInfantryTankHunterMissileLauncher | - | same | same | same |
| Nuke_ChinaInfantryTankHunterUpgraded | infantry | ChinaInfantryNuclearTankHunterCommandSet | ChinaInfantryTankHunterNuclearMissileLauncher | - | same | same | same |
| Nuke_ChinaInternetCenter | structure | Nuke_ChinaInternetCenterCommandSet | - | Mines, EMPMines | same | same | - |
| Nuke_ChinaJetIronDragon | aircraft | GenericCommandSet | IronDragonWeapon | - | same | same | same |
| Nuke_ChinaJetMIG | aircraft | GenericCommandSet | MiGNukeMissileWeapon | - | same | same | same |
| Nuke_ChinaJetMiG31 | aircraft | AircraftGenericCommandSet | Mig31MissileWeapon | - | same | same | same |
| Nuke_ChinaNuclearFacility | structure | Nuke_ChinaNuclearFacilityCommandSet | - | Mines, EMPMines | same | same | - |
| Nuke_ChinaNuclearMissileLauncher | structure | Nuke_ChinaNuclearMissileCommandSet | MultiWarheadNuclearMissileWeapon | Mines, EMPMines, Nuke_Command_UpgradeChinaAdvancedNuke | same | same | same |
| Nuke_ChinaNuclearMissileLauncher_GC_Limit_Hard | structure | Nuke_ChinaNuclearMissileCommandSet | MultiWarheadNuclearMissileWeapon | - | same | same | same |
| Nuke_ChinaNuclearMissileLauncher_GC_Limit_Normal | structure | Nuke_ChinaNuclearMissileCommandSet | MultiWarheadNuclearMissileWeapon | - | same | same | same |
| Nuke_ChinaNuclearStormLauncher | structure | Nuke_ChinaNuclearStormCommandSet | Nuke_NuclearStormWeapon | Mines, EMPMines | same | same | same |
| Nuke_ChinaPowerPlant | structure | Nuke_ChinaPowerPlantCommandSet | SlowSelfdestructWeapon | Mines, EMPMines | same | same | same |
| Nuke_ChinaPropagandaCenter | structure | Nuke_ChinaPropagandaCenterCommandSet | - | Mines, EMPMines | same | same | - |
| Nuke_ChinaSpeakerTower | structure | ChinaSpeakerTowerCommandSet | - | - | same | same | - |
| Nuke_ChinaSupplyCenter | structure | Nuke_ChinaSupplyCenterCommandSet | SlowSelfdestructWeapon | Mines, EMPMines | same | same | same |
| Nuke_ChinaTankBattleMaster | vehicle | GenericCommandSet | NuclearBattleMasterTankGun, NuclearBattleMasterTankGun | - | same | same | same |
| Nuke_ChinaTankDragon | vehicle | Nuke_ChinaTankIrradiatorCommandSet | IrradiatorBeam, IrradiatorBeamAntiGarrison | - | same | same | same |
| Nuke_ChinaTankGattling | vehicle | AircraftGenericCommandSet | GattlingTankGun, GattlingTankGunAir | - | same | same | same |
| Nuke_ChinaTankOverlord | vehicle | Nuke_ChinaTankOverlordCommandSet | OverlordTankGun | GattlingCannon, Irradiator, NukeRL, PropagandaTower, Radar | same | same | same |
| Nuke_ChinaVehicleDozer | vehicle | Nuke_ChinaDozerCommandSet | - | - | same | same | - |
| Nuke_ChinaVehicleHelix | aircraft | Nuke_ChinaVehicleHelixCommandSet | HelixMinigunWeapon | BombModule, GattlingCannon, NukeRL, PropagandaTower, Radar | same | same | same |
| Nuke_ChinaVehicleInfernoCannon | vehicle | HeavyArtilleryCommandSet | ArtilleryCannonGun, InfernoCannonDisableFiringWhileMovingWeapon | - | same | same | same |
| Nuke_ChinaVehicleInterContinentalNukeLauncher | vehicle | Nuke_ChinaVehicleICNukeCannonCommandSet | ICNukeCannonGun | - | same | same | same |
| Nuke_ChinaVehicleInterContinentalNukeLauncher_GC_Limit_Hard | vehicle | Nuke_ChinaVehicleICNukeCannonCommandSet | ICNukeCannonGun | - | same | same | same |
| Nuke_ChinaVehicleInterContinentalNukeLauncher_GC_Limit_Normal | vehicle | Nuke_ChinaVehicleICNukeCannonCommandSet | ICNukeCannonGun | - | same | same | same |
| Nuke_ChinaVehicleListeningOutpost | vehicle | ChinaListeningOutpostCommandSet | ListeningOutpostDummyWeapon | - | same | same | same |
| Nuke_ChinaVehicleNukeLauncher | vehicle | Nuke_ChinaVehicleNukeCannonCommandSetGeneric | NukeCannonGun, DeployWeapon | ToFireAtWill, ToHoldFire | same | same | same |
| Nuke_ChinaVehicleNukeLauncher_PadVariant | vehicle | Nuke_ChinaVehicleNukeCannonCommandSetGeneric | NukeCannonGun, DeployWeapon | ToFireAtWill, ToHoldFire | same | same | same |
| Nuke_ChinaVehicleSuperNukeCannon | vehicle | Nuke_ChinaVehicleSuperNukeCannonCommandSet | SuperNukeCannonGun | ToFireAtWill, ToHoldFire, Nuke_Command_UpgradeChinaAdvancedNukeYW | same | same | same |
| Nuke_ChinaVehicleSuperNukeCannon_GC_Limit_Hard | vehicle | Nuke_ChinaVehicleSuperNukeCannonCommandSet | SuperNukeCannonGun | - | same | same | same |
| Nuke_ChinaVehicleSuperNukeCannon_GC_Limit_Normal | vehicle | Nuke_ChinaVehicleSuperNukeCannonCommandSet | SuperNukeCannonGun | - | same | same | same |
| Nuke_ChinaVehicleSupplyTruck | vehicle | StopOnlyGenericCommandSet | - | - | same | same | - |
| Nuke_ChinaVehicleTroopCrawler | vehicle | ChinaStandardTroopCrawlerCommandSet | - | - | same | same | - |
| Nuke_ChinaVehicleTroopCrawlerEnginering | vehicle | Tank_ChinaTroopCrawlerCommandSetUpgradedMineClearer | BioHazardTechCleanHazardWeapon | - | same | same | same |
| Nuke_ChinaVehicleTroopCrawlerEnginering_AI_MineHunter | vehicle | Tank_ChinaTroopCrawlerCommandSetUpgradedMineClearer | AI_MineClearerHuntWeapon2, BioHazardTechCleanHazardWeapon | - | same | same | same |
| Nuke_ChinaVehicleTroopCrawlerUpgraded | vehicle | ChinaStandardTroopCrawlerCommandSet | - | - | same | same | - |
| Nuke_ChinaWarFactory | structure | Nuke_ChinaWarFactoryCommandSet | - | Mines, EMPMines | same | same | - |
| Nuke_ChinaWatchTower | structure | Nuke_TowerCommandSet | - | Mines, EMPMines | same | same | - |

### ChinaTankGeneral (44)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Tank_ChinaAirfield | structure | Tank_ChinaAirfieldCommandSet | - | Mines | same | same | - |
| Tank_ChinaBarracks | structure | Tank_ChinaBarracksCommandSet | - | Mines | same | same | - |
| Tank_ChinaBattery | structure | ChinaArtilleryBatteryCommandSet | BatteryArtilleryCannon | Mines | same | same | same |
| Tank_ChinaBunker | structure | ChinaBunkerCommandSet | - | Mines | same | same | - |
| Tank_ChinaCommandCenter | structure | Tank_ChinaCommandCenterCommandSet | - | Mines, Radar | same | same | - |
| Tank_ChinaECMTower | structure | ChinaSpeakerTowerCommandSet | - | - | same | same | - |
| Tank_ChinaGattlingCannon | structure | ChinaGattlingCannonCommandSet | Tank_GattlingBuildingGun, Tank_GattlingBuildingGunAir | Mines | same | same | same |
| Tank_ChinaInfantryBlackLotus | infantry | Tank_ChinaInfantryBlackLotusCommandSet | - | - | same | same | - |
| Tank_ChinaInfantryHacker | infantry | Tank_ChinaInfantryHackerCommandSet | - | - | same | same | - |
| Tank_ChinaInfantryRedguard | infantry | ChinaInfantryRedguardCommandSet | RedguardMachineGun | - | same | same | same |
| Tank_ChinaInfantryTankHunter | infantry | GenericCommandSet | ChinaInfantryTankHunterMissileLauncher | - | same | same | same |
| Tank_ChinaInternetCenter | structure | Tank_ChinaInternetCenterCommandSet | - | Mines | same | same | - |
| Tank_ChinaJetMIG | aircraft | GenericCommandSet | NapalmMissileWeapon | - | same | same | same |
| Tank_ChinaNuclearMissileLauncher | structure | Tank_ChinaNuclearMissileCommandSet | - | Mines | same | same | - |
| Tank_ChinaNuclearMissileLauncher_GC_Limit_Hard | structure | Tank_ChinaNuclearMissileCommandSet | - | - | same | same | - |
| Tank_ChinaNuclearMissileLauncher_GC_Limit_Normal | structure | Tank_ChinaNuclearMissileCommandSet | - | - | same | same | - |
| Tank_ChinaOverlordHeadquarters | structure | Tank_ChinaWarFactoryBMCommandSet | - | Mines | same | same | - |
| Tank_ChinaPowerPlant | structure | ChinaPowerPlantCommandSet | SlowSelfdestructWeapon | Mines | same | same | same |
| Tank_ChinaPropagandaCenter | structure | Tank_ChinaPropagandaCenterCommandSet | - | Mines | same | same | - |
| Tank_ChinaSpeakerTower | structure | ChinaSpeakerTowerCommandSet | - | - | same | same | - |
| Tank_ChinaSupplyCenter | structure | Tank_ChinaSupplyCenterCommandSet | SlowSelfdestructWeapon | Mines | same | same | same |
| Tank_ChinaTankBattleMaster | vehicle | ChinaZTZ104CommandSet | WarMasterTankGun, WarMasterTankGunLongRange | - | same | same | same |
| Tank_ChinaTankBunker | structure | TBunkerCommandSet | - | Mines | same | same | - |
| Tank_ChinaTankDragon | vehicle | ChinaTankDragonCommandSet | IntenseFlameWeapon, IntenseFlameBallWeapon, DummyWeapon | - | same | same | same |
| Tank_ChinaTankECM | vehicle | GenericCommandSet | BansheeECMWeapon, BansheeGun | - | same | same | same |
| Tank_ChinaTankEarthShaker | vehicle | HeavyArtilleryHoldFireNewCommandSet | SeismicTankGunSD, InfernoCannonDisableFiringWhileMovingWeapon | ToFireAtWill, ToHoldFire | same | same | same |
| Tank_ChinaTankEmperor | vehicle | Tank_ChinaTankEmperorCommandSet | EmperorTankGun | Armor, BattleBunker, BiohazardCleaner, Flamethrower, Radar, Sniper | same | same | same |
| Tank_ChinaTankGattling | vehicle | AircraftGenericCommandSet | Tank_GattlingTankGun, Tank_GattlingTankGunAir | - | same | same | same |
| Tank_ChinaTankManticore | vehicle | AircraftGenericCommandSet | OverlordQuadTankGun, OverlordQuadTankGunAir | - | same | same | same |
| Tank_ChinaTankSuperOverlord | vehicle | Tank_ChinaTankShaitanCommandSet | SuperOverlordTankGun, SuperOverlordTankGunAir | BattleBunkerFiveSlots, GaussCannon, PropagandaTower, Radar, Sniper, ShaitanImmortality | same | same | same |
| Tank_ChinaTankSuperOverlord_GC_Limit_Hard | vehicle | Tank_ChinaTankShaitanCommandSet | SuperOverlordTankGun, SuperOverlordTankGunAir | - | same | same | same |
| Tank_ChinaTankSuperOverlord_GC_Limit_Normal | vehicle | Tank_ChinaTankShaitanCommandSet | SuperOverlordTankGun, SuperOverlordTankGunAir | - | same | same | same |
| Tank_ChinaVehicleBixi | aircraft | Tank_ChinaVehicleBixiCommandSet | - | - | same | same | - |
| Tank_ChinaVehicleDozer | vehicle | Tank_ChinaDozerCommandSet | - | - | same | same | - |
| Tank_ChinaVehicleHelix | aircraft | Tank_ChinaVehicleHelixCommandSet | HelixMinigunWeapon | ECM, GaussCannon, PropagandaTower, Radar | same | same | same |
| Tank_ChinaVehicleListeningOutpost | vehicle | ChinaListeningOutpostCommandSet | ListeningOutpostDummyWeapon | - | same | same | same |
| Tank_ChinaVehicleSupplyTruck | vehicle | StopOnlyGenericCommandSet | - | - | same | same | - |
| Tank_ChinaVehicleTroopCrawlerECM | vehicle | GenericCommandSet | ECMTankWeapon | - | same | same | same |
| Tank_ChinaVehicleTroopCrawlerECM2 | vehicle | GenericCommandSet | ECMTankWeapon | - | same | same | same |
| Tank_ChinaVehicleTroopCrawlerEnginering | vehicle | Tank_ChinaTroopCrawlerCommandSetUpgradedMineClearer | BioHazardTechCleanHazardWeapon | - | same | same | same |
| Tank_ChinaVehicleTroopCrawlerEnginering_AI_MineHunter | vehicle | Tank_ChinaTroopCrawlerCommandSetUpgradedMineClearer | AI_MineClearerHuntWeapon2, BioHazardTechCleanHazardWeapon | - | same | same | same |
| Tank_ChinaVehicleTroopCrawlerPropaganda | vehicle | ChinaStandardTroopCrawlerCommandSet | SupportVehicleDummyWeapon | - | same | same | same |
| Tank_ChinaVehicleTroopCrawlerSniper | vehicle | HeavyArtilleryCommandSet | EmperorSniperGun, SniperCannonDisableFiringWhileMovingWeapon | - | same | same | same |
| Tank_ChinaWarFactory | structure | Tank_ChinaWarFactoryCommandSet | - | Mines | same | same | - |

### Civilian (2)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| PatriotBattery_PropOnly | structure | - | - | - | same | same | - |
| ThunderGod | aircraft | GenericCommandSet | ThunderGodWeapon | - | same | same | same |

### GLA (87)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Aslt_GLAHolePalace | structure | - | - | - | same | same | - |
| Chem_GLAAcidContainerSpawner1 | other | - | - | - | gone at once | same | - |
| Chem_GLAHolePalace | structure | - | - | - | same | same | - |
| Chem_GLAToxinContainerSpawner1 | other | - | - | - | gone at once | same | - |
| Demo_GLAAAMineSpawner | structure | - | - | - | same | same | - |
| Demo_GLAAAMineSpawner1 | other | - | - | - | gone at once | same | - |
| Demo_GLAATMineSpawner | structure | - | - | - | same | same | - |
| Demo_GLAATMineSpawner1 | other | - | - | - | gone at once | same | - |
| Demo_GLAClusterMineSpawner | structure | - | - | - | same | same | - |
| Demo_GLAClusterTrapSpawner | other | - | - | - | gone at once | same | - |
| Demo_GLADemoTrapSpawner | other | - | - | - | gone at once | same | - |
| Demo_GLAHolePalace | structure | - | - | - | same | same | - |
| GLABurningBarrier | structure | - | - | - | same | same | - |
| GLAHole | structure | - | - | - | same | same | - |
| GLAHoleArmsDealer | structure | - | - | - | same | same | - |
| GLAHoleBarracks | structure | - | - | - | same | same | - |
| GLAHoleBioRocketPad | structure | - | - | - | same | same | - |
| GLAHoleBlackMarket | structure | - | - | - | same | same | - |
| GLAHoleChemLab | structure | - | - | - | same | same | - |
| GLAHoleCommandCenter | structure | - | - | - | same | same | - |
| GLAHoleCommandCenterAssault | structure | - | - | - | same | same | - |
| GLAHoleCommandCenterDemo | structure | - | - | - | same | same | - |
| GLAHoleCommandCenterGLABoss | structure | - | - | - | same | same | - |
| GLAHoleCommandCenterStealth | structure | - | - | - | same | same | - |
| GLAHoleCommandCenterToxin | structure | - | - | - | same | same | - |
| GLAHoleFactory | structure | - | - | - | same | same | - |
| GLAHoleJammerStation | structure | - | - | - | same | same | - |
| GLAHoleMissileSilo | structure | - | - | - | same | same | - |
| GLAHoleNoCountForVictory | structure | - | - | - | same | same | - |
| GLAHolePalace | structure | - | - | - | same | same | - |
| GLAHolePalaceBoss | structure | - | - | - | same | same | - |
| GLAHolePowerPlant | structure | - | - | - | same | same | - |
| GLAHoleScrapF | structure | - | - | - | same | same | - |
| GLAHoleScudStorm | structure | - | - | - | same | same | - |
| GLAHoleScudStorm2 | structure | - | - | - | same | same | - |
| GLAHoleScudStorm2_GC_Hard | structure | - | - | - | same | same | - |
| GLAHoleScudStorm2_GC_Normal | structure | - | - | - | same | same | - |
| GLAHoleScudStorm3 | structure | - | - | - | same | same | - |
| GLAHoleScudStorm3_GC_Hard | structure | - | - | - | same | same | - |
| GLAHoleScudStorm3_GC_Normal | structure | - | - | - | same | same | - |
| GLAHoleScudStormNoLinkKey | structure | - | - | - | same | same | - |
| GLAHoleScudStorm_GC_Hard | structure | - | - | - | same | same | - |
| GLAHoleScudStorm_GC_Normal | structure | - | - | - | same | same | - |
| GLAHoleShaitanCannon | structure | - | - | - | same | same | - |
| GLAHoleStingerSite | structure | - | - | - | same | same | - |
| GLAHoleSupplyStash | structure | - | - | - | same | same | - |
| GLAHoleTunnelNetwork | structure | - | - | - | same | same | - |
| GLAInfantryAlshain | infantry | StopOnlyGenericCommandSet | ThorDummyWeapon | - | same | same | same |
| GLAInfantryAlshain_ControllableHeight | infantry | StopOnlyGenericTakeOffCommandSet | ThorDummyWeapon | - | same | same | same |
| GLAInfantryAlshain_Permanent | infantry | StopOnlyGenericCommandSet | ThorDummyWeapon | - | same | same | same |
| GLAInfantryAngryMobMolotov02 | infantry | - | - | - | gone at once | same | - |
| GLAInfantryAngryMobPistol01 | infantry | - | - | - | gone at once | same | - |
| GLAInfantryAngryMobPistol03 | infantry | - | - | - | gone at once | same | - |
| GLAInfantryAngryMobPistol05 | infantry | - | - | - | gone at once | same | - |
| GLAInfantryAngryMobRock02 | infantry | - | - | - | gone at once | same | - |
| GLAInfantryAngryMobRock04 | infantry | - | - | - | gone at once | same | - |
| GLAInfantryRebel | infantry | GLAInfantryRebelCommandSet | GLARebelMachineGun | - | same | same | same |
| GLAInfantryRebelAssault | infantry | GLAInfantryRebelCommandSet | GLARebelMachineGun, DummyWeapon | - | same | same | same |
| GLAInfantryRebelDemo | infantry | Demo_GLAInfantryRebelCommandSet | GLARebelGrenadeWeapon, DummyWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| GLAInfantryRebelToxin | infantry | Chem_GLAInfantryRebelCommandSet | GLARebelGunBeta, DummyWeapon | - | same | same | same |
| GLAInfantryStingerSoldier | infantry | - | StingerSiteStingerMissileWeapon, StingerSiteStingerMissileWeaponAA | - | same | same | same |
| GLAInfantryTunnelDefender | infantry | GenericCommandSet | TunnelDefenderRocketWeapon | - | same | same | same |
| GLAKredoRadar | structure | - | - | - | same | same | - |
| GLAKredoRadarSpawner | structure | - | - | - | same | same | - |
| GLATankScorpion | vehicle | GLATankScorpionCommandSet | ScorpionTankGun | - | same | same | same |
| GLATankScorpion_CINE | vehicle | GLATankScorpionCommandSet | ScorpionTankGun | - | same | same | same |
| GLATrap | structure | - | - | - | same | same | - |
| GLATunnelCave | structure | GLATunnelNetworkCommandSet | TunnelNetworkGunDummy, TunnelNetworkGunDummyAir | CamoNetting | same | same | same |
| GLAVehicleBattleBusHighDef | vehicle | GLAVehicleBattleBusCommandSet | - | - | same | same | - |
| GLAVehicleQuadCannon | vehicle | AircraftGenericCommandSet | QuadCannonGun, QuadCannonGunAir | - | same | same | same |
| GLAVehicleRocketBuggy | vehicle | HeavyArtilleryCommandSet | BuggyRocketWeaponUpgraded | - | same | same | same |
| GLAVehicleTechnical | vehicle | GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | - | same | same | same |
| GLAVehicleTechnicalVar1 | vehicle | GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | - | same | same | same |
| GLAVehicleTechnicalVar2 | vehicle | GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | - | same | same | same |
| GLAVehicleTrainWagonAntiAir | vehicle | StopOnlyGenericCommandSet | OctaCannonGun, OctaCannonGun | - | same | same | BETWEEN_FIRING_SHOTS_B |
| GLAVehicleTrainWagonAntiTank | vehicle | StopOnlyGenericCommandSet | MarauderTankGunForTrain, MarauderTankGunForTrain | - | same | same | same |
| GLAVehicleTrainWagonArtillery | vehicle | StopOnlyGenericCommandSet | DanaHowitzerGunPlusOne, DanaHowitzerGunPlusOne | - | same | same | same |
| GLAVehicleTrainWagonMLRS | vehicle | StopOnlyGenericCommandSet | GLA_MLRSRocketWeaponPlusOne, GLA_MLRSRocketWeaponPlusOne | - | same | same | same |
| GLAVehicleTrainWagonMissile | vehicle | StopOnlyGenericCommandSet | GLATrainMissileWeapon | - | same | same | same |
| GLAWall | structure | - | - | - | same | same | - |
| GLAWallHub | structure | - | - | - | same | same | - |
| MilitiaTank | vehicle | GenericCommandSet | MilitiaTankGun | - | same | same | same |
| MoneyTransferReserveObjectGLA | structure | - | - | - | same | same | - |
| Slth_GLADemoTunnelTrapDriller | other | - | - | - | gone at once | same | - |
| Slth_GLADemoTunnelTrapSpawner | other | - | - | - | gone at once | same | - |
| Slth_GLAHolePalace | structure | - | - | - | same | same | - |
| ToxicSupplyTruck | vehicle | StopOnlyGenericCommandSet | - | - | same | same | - |

### GLAAssaultGeneral (70)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Aslt_GLAArmsDealer | structure | Aslt_GLAArmsDealerCommandSet | - | - | same | same | - |
| Aslt_GLABarracks | structure | Aslt_GLABarracksCommandSet | - | - | same | same | - |
| Aslt_GLABlackMarket | structure | Aslt_GLABlackMarketCommandSet | - | - | same | same | - |
| Aslt_GLACommandCenter | structure | Aslt_GLACommandCenterCommandSet | - | - | same | same | - |
| Aslt_GLADemoTrapGroup | other | - | - | - | same | same | - |
| Aslt_GLAFactory | structure | Aslt_GLAFactoryCommandSet | - | - | same | same | - |
| Aslt_GLAFactory_AI | structure | Aslt_GLAFactoryCommandSet | - | - | same | same | - |
| Aslt_GLAGunnerPosition | structure | Aslt_GLAGunnerPositionCommandSet | - | CamoNetting | same | same | - |
| Aslt_GLAInfantryAngryMobNexus | infantry | GenericCommandSet | GLAAngryMobNexusHarmlessWeapon, GLAAngryMobNexusHarmlessWeapon, GLAAngryMobNexusHarmlessWeapon | - | same | same | same |
| Aslt_GLAInfantryHijacker | infantry | GLAInfantryHijackerCommandSet | - | - | same | same | - |
| Aslt_GLAInfantryJarmenKell | infantry | Aslt_GLAInfantryJarmenKellCommandSet | GLAJarmenKellRifle, GLAJarmenKellVehiclePilotSniperRifle | - | same | same | same |
| Aslt_GLAInfantryRebel | infantry | GLAInfantryRebelCommandSet | GLARebelMachineGun | - | same | same | same |
| Aslt_GLAInfantryStingerSoldier | infantry | AircraftGenericCommandSet | StingerMissileWeaponAir | - | same | same | same |
| Aslt_GLAInfantryTerrorist | infantry | GLAInfantryTerroristCommandSet | TerroristSuicideWeapon | - | same | same | same |
| Aslt_GLAInfantryTunnelDefender | infantry | GenericCommandSet | TunnelDefenderRocketWeapon | - | same | same | same |
| Aslt_GLAInfantryWorker | infantry | Aslt_GLAWorkerCommandSet | - | - | same | same | - |
| Aslt_GLAInfantryWorker2 | infantry | Aslt_GLAWorkerCommandSet | - | - | same | same | - |
| Aslt_GLAInfantryWorker3 | infantry | Aslt_GLAWorkerCommandSet | - | - | same | same | - |
| Aslt_GLAInfantryWorker4 | infantry | Aslt_GLAWorkerCommandSet | - | - | same | same | - |
| Aslt_GLAInfantryWorker_AI | infantry | Aslt_GLAWorkerCommandSet | - | - | same | same | - |
| Aslt_GLAMissileSilo | structure | Aslt_GLAMissileSiloCommandSet | SiloSCUDLauncherGunExplosive, SiloSCUDLauncherGunToxin | CamoNetting | same | same | same |
| Aslt_GLAObstacle | structure | DemolishableObstacleCommandSet | CTruckSelfdestructWeapon | - | same | same | same |
| Aslt_GLAObstacleSpawner | structure | - | - | - | same | same | - |
| Aslt_GLAObstacleVar1 | structure | DemolishableObstacleCommandSet | CTruckSelfdestructWeapon | - | same | same | same |
| Aslt_GLAObstacleVar2 | structure | DemolishableObstacleCommandSet | CTruckSelfdestructWeapon | - | same | same | same |
| Aslt_GLAPalace | structure | Aslt_GLAPalaceCommandSet | - | - | same | same | - |
| Aslt_GLAScrapFactory | structure | SalvageFactoryCommandSet | - | - | same | same | - |
| Aslt_GLAScudStorm | structure | Aslt_GLAScudStormCommandSet | Aslt_ScudStormWeaponOLD | - | same | same | same |
| Aslt_GLAScudStorm_GC_Limit_Hard | structure | Aslt_GLAScudStormCommandSet | Aslt_ScudStormWeaponOLD | - | same | same | same |
| Aslt_GLAScudStorm_GC_Limit_Normal | structure | Aslt_GLAScudStormCommandSet | Aslt_ScudStormWeaponOLD | - | same | same | same |
| Aslt_GLASupplyStash | vehicle | Aslt_GLAVehicleStashTruckCommandSet | - | AI_Command_UpgradeSupplyTruckDummyWeapon | same | same | - |
| Aslt_GLASupplyStashStructure | vehicle | Aslt_GLAVehicleStashTruckCommandSet | - | AI_Command_UpgradeSupplyTruckDummyWeapon | same | same | - |
| Aslt_GLATankDestroyer | vehicle | Aslt_GLADestroyerCommandSet | DestroyerArtilleryBattery, DestroyerArtilleryBattery | ToFireAtWill, ToHoldFire | same | same | same |
| Aslt_GLATankDestroyer_GC_Limit_Hard | vehicle | Aslt_GLADestroyerCommandSet | DestroyerArtilleryBattery, DestroyerArtilleryBattery | - | same | same | same |
| Aslt_GLATankDestroyer_GC_Limit_Normal | vehicle | Aslt_GLADestroyerCommandSet | DestroyerArtilleryBattery, DestroyerArtilleryBattery | - | same | same | same |
| Aslt_GLATankMarauder | vehicle | GLATankMarauderCommandSet | MarauderTankGun | - | same | same | same |
| Aslt_GLATankScorpion | vehicle | GLATankScorpionWithSmokeCommandSet | ScorpionTankGun | - | same | same | same |
| Aslt_GLATunnelCave | structure | Slth_GLATunnelNetworkCommandSet | TunnelNetworkGunDummy, TunnelNetworkGunDummyAir | CamoNetting | same | same | same |
| Aslt_GLATunnelNetwork | structure | Slth_GLATunnelNetworkCommandSet | TunnelNetworkGunDummy, TunnelNetworkGunDummyAir | CamoNetting | same | same | same |
| Aslt_GLAVehicleAladdin | vehicle | AircraftGenericCommandSet | AladdinWeapon, AladdinWeaponAir | - | same | same | same |
| Aslt_GLAVehicleArtilleryCannon | vehicle | HeavyArtilleryCommandSet | DanaHowitzerGun, DanaDisableFiringWhileMovingWeapon | - | same | same | same |
| Aslt_GLAVehicleAttackDozer | vehicle | GenericCommandSet | AttackDozerWeapon | - | same | same | same |
| Aslt_GLAVehicleBTR50 | vehicle | Aslt_GLAVehicleRigCommandSet | PlaceTunnelWeapon, PlaceTunnelWeaponStealth | - | same | same | same |
| Aslt_GLAVehicleBTR50Engineer | vehicle | GLAVehicleBTR50AsltEngCommandSet | BioHazardTechCleanHazardWeapon | - | same | same | same |
| Aslt_GLAVehicleBTR50Engineer_AI_MineHunter | vehicle | GLAVehicleBTR50AsltEngCommandSet | AI_MineClearerHuntWeapon, BioHazardTechCleanHazardWeapon | - | same | same | same |
| Aslt_GLAVehicleBattleBus | vehicle | GLAVehicleBattleBusCommandSet | - | - | same | same | - |
| Aslt_GLAVehicleCombatBike | vehicle | GLAInfantryRebelCommandSet | GLARebelBikerMachineGun | - | same | same | same |
| Aslt_GLAVehicleCombatBikeHijacker | vehicle | GLAInfantryHijackerCommandSet | - | - | same | same | - |
| Aslt_GLAVehicleCombatBikeRocket | vehicle | GenericCommandSet | BikeTunnelDefenderRocketWeapon | - | same | same | same |
| Aslt_GLAVehicleCombatBikeStinger | vehicle | AircraftGenericCommandSet | StingerMissileWeaponAirForBike | - | same | same | same |
| Aslt_GLAVehicleCombatBikeTerrorist | vehicle | GLAInfantryBikeTerroristCommandSet | TerroristSuicideWeaponBiker | - | same | same | same |
| Aslt_GLAVehicleCombatBikeWorker | vehicle | GLAVehicleCombatBikeDefaultCommandSet | - | - | same | same | - |
| Aslt_GLAVehicleCommandTruck | vehicle | Aslt_GLAVehicleCommandTruckCommandSet | SupportVehicleDummyWeapon, CTruckSelfdestructWeapon | - | same | same | same |
| Aslt_GLAVehicleMLRS | vehicle | HeavyArtilleryCommandSet | GLA_MLRSRocketWeapon | - | same | same | same |
| Aslt_GLAVehicleQuadCannon | vehicle | AircraftGenericCommandSet | QuadCannonGun, QuadCannonGunAir | - | same | same | same |
| Aslt_GLAVehicleRadarVan | vehicle | Aslt_GLAVehicleRadarVanCommandSet | SupportVehicleDummyWeapon | CamoNettingRadarVan | same | same | same |
| Aslt_GLAVehicleRigLauncher | vehicle | GLAVehicleRigLauncherCommandSet | RigLauncherGun, RigLauncherGunStealth | - | same | same | same |
| Aslt_GLAVehicleRigLauncher_AI | vehicle | GLAVehicleRigLauncherCommandSet | RigLauncherGun_AI | - | same | same | same |
| Aslt_GLAVehicleRocketBuggy | vehicle | HeavyArtilleryCommandSet | BuggyRocketWeaponUpgraded | - | same | same | same |
| Aslt_GLAVehicleTechnical | vehicle | GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | - | same | same | same |
| Aslt_GLAVehicleTechnicalVar1 | vehicle | GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | - | same | same | same |
| Aslt_GLAVehicleTechnicalVar2 | vehicle | GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | - | same | same | same |
| Aslt_GLAVehicleToxinTruck | vehicle | GLAVehicleToxinTruckCommandSet | ToxinTruckGun, DummyWeapon | - | same | same | same |
| Aslt_GLAVehicleZipper | aircraft | AsltZipperCommandSet | ZipperWeapon | - | same | same | same |
| Asslt_GLADefenseSiteAntiTankCannon | structure | Asslt_UpgradedDefeseSiteCommandSet | DefenseSiteTankGun | CamoNetting | same | same | same |
| Asslt_GLADefenseSiteArtilleryCannon | structure | Asslt_UpgradedDefeseSiteCommandSet | FireBaseHowitzerGun | CamoNetting | same | same | same |
| Asslt_GLADefenseSiteQuadCannon | structure | Asslt_UpgradedDefeseSiteCommandSet | DefenseSiteQuadCannonGun, DefenseSiteQuadCannonGunAir | CamoNetting | same | same | same |
| GLAAntiTankObstacle | structure | - | - | - | same | same | - |
| GLAAntiTankObstacleForGP | structure | - | - | - | same | same | - |
| GLADemoTrap | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |

### GLABoss (79)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Boss_GLAAirfield | structure | Boss_GLAAirfieldCommandSet | - | CamoNetting | same | same | - |
| Boss_GLAAntiTankObstacle | structure | - | - | - | same | same | - |
| Boss_GLAArmsDealer | structure | Boss_GLAArmsDealerCommandSet | - | CamoNetting | same | same | - |
| Boss_GLABarracks | structure | Boss_GLABarracksCommandSet | - | CamoNetting | same | same | - |
| Boss_GLABlackMarket | structure | Boss_GLABlackMarketCommandSet | - | CamoNetting | same | same | - |
| Boss_GLACommandCenter | structure | Boss_GLACommandCenterCommandSet | - | CamoNetting | same | same | - |
| Boss_GLADefenseSiteAntiTankCannon | structure | Boss_GLADefenseSiteCommandSet | DefenseSiteTankGun, TerroristSuicideNotARealWeapon | CamoNetting | same | same | same |
| Boss_GLADefenseSiteArtilleryCannon | structure | Boss_GLADefenseSiteCommandSet | FireBaseHowitzerGun, TerroristSuicideNotARealWeapon | CamoNetting | same | same | same |
| Boss_GLADefenseSiteNukeDetonator | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |
| Boss_GLADefenseSiteQuadCannon | structure | Boss_GLADefenseSiteCommandSet | DefenseSiteQuadCannonGun, DefenseSiteQuadCannonGunAir, TerroristSuicideNotARealWeapon | CamoNetting | same | same | same |
| Boss_GLADemoTrap | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |
| Boss_GLAInfantryAngryMobNexus | infantry | GenericCommandSet | GLAAngryMobNexusHarmlessWeapon, GLAAngryMobNexusHarmlessWeapon, GLAAngryMobNexusHarmlessWeapon | - | same | same | REALLYDAMAGED |
| Boss_GLAInfantryHijacker | infantry | Boss_GLAInfantryHijackerCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAInfantryJarmenKell | infantry | Boss_GLAInfantryJarmenKellCommandSet | GLAJarmenKellRifle, GLAJarmenKellVehiclePilotSniperRifle, GLAJarmenKellPowerLinkSniperRifle | - | same | same | same |
| Boss_GLAInfantryRebel | infantry | Boss_GLAInfantryRebelCommandSet | GLARebelMachineGun, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAInfantryRebelCamouflaged | infantry | Slth_GLAInfantryRebelCommandSet | Slth_GLARebelShotgun, DummyWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAInfantryRebelToxin | infantry | Boss_GLAInfantryRebelCommandSet | GLARebelGunBeta, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAInfantrySaboteur | infantry | Boss_GLAInfantrySaboteurCommandSet | TerroristSuicideWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAInfantryStingerSoldier | infantry | Boss_GLAInfantryStingerCommandSet | StingerMissileWeaponAir, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAInfantryTerrorist | infantry | GLAInfantryTerroristCommandSet | TerroristSuicideWeapon, TerroristForceDesignationWeapon | - | same | same | same |
| Boss_GLAInfantryTunnelDefender | infantry | Boss_GLAInfantryRPGTrooperCommandSet | TunnelDefenderRocketWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAInfantryWorker | infantry | Boss_GLAWorkerCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAMineField | structure | - | - | - | same | same | - |
| Boss_GLAMissileSilo | structure | Boss_GLAMissileSiloCommandSet | SiloSCUDLauncherGunExplosive, SiloSCUDLauncherGunToxin, TerroristSuicideNotARealWeapon | CamoNetting | same | same | same |
| Boss_GLAPalace | structure | Boss_PalaceCommandSet | - | CamoNetting | same | same | - |
| Boss_GLAPowerPlant | structure | Boss_GLAPowerPlantCommandSet | SlowSelfdestructWeapon | CamoNetting | same | same | same |
| Boss_GLAScudStorm | structure | Boss_GLAScudStormCommandSet | Boss_ScudStormWeapon | CamoNetting | same | same | same |
| Boss_GLAScudStorm_GC_Limit_Hard | structure | Boss_GLAScudStormCommandSet | Boss_ScudStormWeapon | CamoNetting | same | same | same |
| Boss_GLAScudStorm_GC_Limit_Normal | structure | Boss_GLAScudStormCommandSet | Boss_ScudStormWeapon | CamoNetting | same | same | same |
| Boss_GLAShaitanCannon | structure | StopOnlyGenericCommandSet | ShaitanCannonWeapon | - | same | same | same |
| Boss_GLASniper | infantry | Boss_GLAInfantrySniperCommandSet | GLA_USAPathfinderSniperRifle, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAStingerSite | structure | GLAStingerSiteCommandSet | - | CamoNetting | same | same | - |
| Boss_GLAStingerSiteSpawner | structure | - | - | - | same | same | - |
| Boss_GLASupplyStash | structure | Boss_GLASupplyStashCommandSet | SlowSelfdestructWeapon | CamoNetting | same | same | same |
| Boss_GLATankDesertCruiser | vehicle | Boss_GLACruiserCommandSet | DesertCruiserMortarGun, DesertCruiserMissileWeapon, AvengerRocketWeapon | - | same | same | same |
| Boss_GLATankDesertCruiser_GC_Limit_Hard | vehicle | Boss_GLACruiserCommandSet | DesertCruiserMortarGun, DesertCruiserMissileWeapon, AvengerRocketWeapon | - | same | same | same |
| Boss_GLATankDesertCruiser_GC_Limit_Normal | vehicle | Boss_GLACruiserCommandSet | DesertCruiserMortarGun, DesertCruiserMissileWeapon, AvengerRocketWeapon | - | same | same | same |
| Boss_GLATankMarauder | vehicle | Boss_GLATankMarauderWithSmokeCommandSet | MarauderTankGun, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLATankMarauderUpgraded | vehicle | Boss_GLATankMarauderWithSmokeCommandSet | MarauderTankGunUpgradeOne, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLATankScorpion | vehicle | Boss_GLATankScorpionWithSmokeCommandSet | ScorpionTankGun, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLATemple | structure | Boss_GLATempleCommandSet | Aslt_ScudStormWeapon | - | same | same | same |
| Boss_GLATempleNew | structure | Boss_GLATempleNewCommandSet | HatfVMissileWeaponPrimary | - | same | same | same |
| Boss_GLATempleNew_GC_Limit_Hard | structure | Boss_GLATempleNewCommandSet | HatfVMissileWeaponPrimary | - | same | same | same |
| Boss_GLATempleNew_GC_Limit_Normal | structure | Boss_GLATempleNewCommandSet | HatfVMissileWeaponPrimary | - | same | same | same |
| Boss_GLATemple_GC_Limit_Hard | structure | Boss_GLATempleCommandSet | Aslt_ScudStormWeapon | - | same | same | same |
| Boss_GLATemple_GC_Limit_Normal | structure | Boss_GLATempleCommandSet | Aslt_ScudStormWeapon | - | same | same | same |
| Boss_GLATunnelCave | structure | Slth_GLATunnelNetworkCommandSet | TunnelNetworkGunDummy, TunnelNetworkGunDummyAir | CamoNetting | same | same | same |
| Boss_GLATunnelNetwork | structure | Slth_GLATunnelNetworkCommandSet | ScorpionTankGunPlusOne | CamoNetting | same | same | same |
| Boss_GLAVehicleArtilleryCannon | vehicle | Boss_GLAVehicleArtilleryCannonCommandSet | DanaHowitzerGun, DanaDisableFiringWhileMovingWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleBTR50 | vehicle | Boss_GLAVehicleRigCommandSet | TerroristSuicideNotARealWeapon, PlaceTunnelWeapon, PlaceTunnelWeaponStealth | - | same | same | same |
| Boss_GLAVehicleBTR50Engineer | vehicle | GLAVehicleBTR50BossEngCommandSet | BioHazardTechCleanHazardWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleBTR50Transport | vehicle | GLAVehicleBTR50BossCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleBattleBus | vehicle | Boss_GLAVehicleBattleBusCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleBombTruck | vehicle | GLAVehicleBombTruckCommandSet | SuicideWeapon, TerroristForceDesignationWeapon | - | same | same | same |
| Boss_GLAVehicleCobraCannon | vehicle | Boss_GLAVehicleCobraCannonCommandSet | GLACobraCannonWeapon, DeployWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleCombatBikeWorker | vehicle | Boss_GLAVehicleCombatBikeDefaultCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleDemolisher | vehicle | Boss_GLAVehicleDemolisherCommandSet | AttackDozerWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleDozer | vehicle | Boss_GLADozerCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleDozerForCapture | vehicle | Boss_GLAWorkerCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleLuna | vehicle | Boss_GLAVehicleScudLauncherCommandSet | SCUDLauncherGunExplosive, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleMLRS | vehicle | Boss_GLAVehicleMLRSCommandSet | GLA_MLRSRocketWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehiclePoisoner | vehicle | Boss_GLAVehicleToxinTruckBetaCommandSet | ToxinTruckGunUpgraded, DummyWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleQuadCannon | vehicle | Boss_GLAQuadCannonCommandSet | QuadCannonGunNoVisualRecoil, QuadCannonGunAirNoVisualRecoil, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleRadarVan | vehicle | Boss_GLAVehicleRadarVanCommandSet | SupportVehicleDummyWeapon, TerroristSuicideNotARealWeapon | CamoNettingRadarVan | same | same | same |
| Boss_GLAVehicleRigLauncher | vehicle | Boss_GLAVehicleRigLauncherCommandSet | TerroristSuicideNotARealWeapon, RigLauncherGun, RigLauncherGunStealth | - | same | same | same |
| Boss_GLAVehicleRocketBuggy | vehicle | Boss_GLAVehicleRocketBuggyCommandSet | BuggyRocketWeaponUpgraded, DummyWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleRocketTruck | vehicle | Boss_GLAQuadCannonCommandSet | RocketTruckGun, RocketTruckGunAA, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleS60Gun | vehicle | Boss_GLAQuadCannonCommandSet | AladdinWeapon, AladdinWeaponAir, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleScudLauncherBallistic | vehicle | Boss_GLAVehicleScudLauncherBallisticCommandSet | Boss_ScudStormWeaponSmall, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleScudLauncherBallistic_GC_Limit_Hard | vehicle | Boss_GLAVehicleScudLauncherBallisticCommandSet | Boss_ScudStormWeaponSmall, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleScudLauncherBallistic_GC_Limit_Normal | vehicle | Boss_GLAVehicleScudLauncherBallisticCommandSet | Boss_ScudStormWeaponSmall, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleSupplyTruck | vehicle | Boss_GLAVehicleSupplyTruckCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleTechnical | vehicle | Boss_GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleTechnicalVar1 | vehicle | Boss_GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleTechnicalVar2 | vehicle | Boss_GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleToxinTruck | vehicle | Boss_GLAVehicleToxinTruckCommandSet | ToxinTruckGun, DummyWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleTransportTruck | vehicle | GLATransportTruckCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Boss_GLAVehicleWingedMissile | aircraft | GenericCommandSet | Boss_GLAWingedMissileWeapon | - | same | same | same |
| Boss_GLAVehicleZipper | aircraft | Boss_GLAVehicleZipperCommandSet | ZipperWeapon, GLAScourgeWeapon | - | same | same | same |

### GLADemolitionGeneral (72)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Demo_GLAATMineField | structure | - | - | - | gone at once | - | - |
| Demo_GLAATMineFieldGC | structure | - | - | - | gone at once | - | - |
| Demo_GLAAirfield | structure | Demo_GLAAirfieldCommandSet | - | Mines | same | same | - |
| Demo_GLAArmsDealer | structure | Demo_GLAArmsDealerCommandSet | - | Mines | same | same | - |
| Demo_GLABTR50AAMine | structure | GenericCommandSet | DemoAAMineSuicideWeapon | - | same | same | same |
| Demo_GLABTR50AAMineGC | structure | GenericCommandSet | DemoAAMineSuicideWeapon | - | same | same | same |
| Demo_GLABarracks | structure | Demo_GLABarracksCommandSet | - | Mines | same | same | - |
| Demo_GLABattleBusBigMine | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |
| Demo_GLABlackMarket | structure | Demo_GLABlackMarketCommandSet | - | Mines | same | same | - |
| Demo_GLACommandCenter | structure | Demo_GLACommandCenterCommandSet | - | - | same | same | - |
| Demo_GLADefenseSiteAntiTankCannon | structure | Demo_UpgradedDefeseSiteCommandSet | DefenseSiteTankGunDemo, TerroristSuicideNotARealWeapon | CamoNetting, Mines | same | same | same |
| Demo_GLADefenseSiteArtilleryCannon | structure | Demo_UpgradedDefeseSiteCommandSet | Demo_FireBaseHowitzer, TerroristSuicideNotARealWeapon | CamoNetting, Mines | same | same | same |
| Demo_GLADefenseSiteNukeDetonator | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |
| Demo_GLADefenseSiteQuadCannon | structure | Demo_UpgradedDefeseSiteCommandSet | DefenseSiteQuadCannonGun, DefenseSiteQuadCannonGunAir, TerroristSuicideNotARealWeapon | CamoNetting, Mines | same | same | same |
| Demo_GLADemoTrap | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |
| Demo_GLADemoTrapGroup | structure | - | - | - | same | same | - |
| Demo_GLADemoTrap_BTR | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |
| Demo_GLAFactory | structure | Demo_GLAFactoryCommandSet | - | Mines | same | same | - |
| Demo_GLAInfantryJarmenKell | infantry | Demo_GLAInfantryJarmenKellCommandSet | GLAJarmenKellRifle, GLAJarmenKellVehiclePilotSniperRifle, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAInfantryRebel | infantry | Demo_GLAInfantryRebelCommandSet | GLARebelGrenadeWeapon, DummyWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAInfantrySaboteur | infantry | Demo_GLAInfantrySaboteurCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAInfantryTerrorist | infantry | GLAInfantryTerroristCommandSet | TerroristSuicideWeapon | - | same | same | same |
| Demo_GLAInfantryTerroristNexus | other | - | - | - | gone at once | - | - |
| Demo_GLAInfantryTunnelDefender | infantry | Demo_GLARPGTrooperCommandSet | TunnelDefenderRocketWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAInfantryWorker | infantry | Demo_GLAWorkerCommandSet | - | - | same | same | - |
| Demo_GLAInfantryWorker2 | infantry | Demo_GLAWorkerCommandSet | - | - | same | same | - |
| Demo_GLAInfantryWorker3 | infantry | Demo_GLAWorkerCommandSet | - | - | same | same | - |
| Demo_GLAInfantryWorker4 | infantry | Demo_GLAWorkerCommandSet | - | - | same | same | - |
| Demo_GLAInfantryWorker_AI | infantry | Demo_GLAWorkerCommandSet | - | - | same | same | - |
| Demo_GLAMineField | structure | - | - | - | same | same | - |
| Demo_GLAMineFieldGroup | structure | - | - | - | same | same | - |
| Demo_GLAMissileDemoTrap | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |
| Demo_GLAMissileDemoTrapPlusOne | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |
| Demo_GLAMissileDemoTrapPlusTwo | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |
| Demo_GLAPalace | structure | Demo_GLAPalaceCommandSet | - | Mines | same | same | - |
| Demo_GLAQuadCannonAAMine | structure | GenericCommandSet | DemoAAMineSuicideWeapon | - | same | same | same |
| Demo_GLAScudStorm | structure | Demo_GLAScudStormCommandSet | Demo_ScudStormWeapon | Mines | same | same | same |
| Demo_GLAScudStorm_GC_Limit_Hard | structure | Demo_GLAScudStormCommandSet | Demo_ScudStormWeapon | Mines | same | same | same |
| Demo_GLAScudStorm_GC_Limit_Normal | structure | Demo_GLAScudStormCommandSet | Demo_ScudStormWeapon | Mines | same | same | same |
| Demo_GLASupplyStash | vehicle | Demo_GLAVehicleStashTruckCommandSet | TerroristSuicideNotARealWeapon | AI_Command_UpgradeSupplyTruckDummyWeapon | same | same | same |
| Demo_GLASupplyStashStructure | vehicle | Demo_GLAVehicleStashTruckCommandSet | TerroristSuicideNotARealWeapon | AI_Command_UpgradeSupplyTruckDummyWeapon | same | same | same |
| Demo_GLATankRatel | vehicle | Demo_RatelCommandSet | RatelATGun, RatelSuicideWeapon | - | same | same | same |
| Demo_GLATankScorpion | vehicle | Demo_TankCockroachCommandSet | DemoScorpionTankGun | - | same | same | same |
| Demo_GLATankScorpionDoubleBarelled | vehicle | Demo_TankCockroachCommandSet | CockroachTankGun, CockroachSuicideWeapon1 | - | same | same | same |
| Demo_GLATunnelNetwork | structure | Slth_GLATunnelNetworkCommandSet | TunnelNetworkGunDummy, TunnelNetworkGunDummyAir | CamoNetting | same | same | same |
| Demo_GLAVehicleAladdin | vehicle | Demo_GLAAladdinCommandSet | AladdinWeapon, AladdinWeaponAir, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleBTR50 | vehicle | GLAVehicleBTR50DemoCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleBTR50Engineer | vehicle | GLAVehicleBTR50DemoEngCommandSet | BioHazardTechCleanHazardWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleBTR50Engineer_AI_MineHunter | vehicle | GLAVehicleBTR50DemoEngCommandSet | AI_MineClearerHuntWeapon, BioHazardTechCleanHazardWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleBTR50Engineer_GC | vehicle | GLAVehicleBTR50DemoEngGCCommandSet | BioHazardTechCleanHazardWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleBattleBus | vehicle | Demo_GLAVehicleBattleBusCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleBombTruck | vehicle | GLAVehicleBombTruckCommandSet | SuicideWeapon, TerroristForceDesignationWeapon | - | same | same | same |
| Demo_GLAVehicleCombatBike | vehicle | Demo_GLAInfantryRebelCommandSet | GLARebelBikerMachineGun, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleCombatBikeRocket | vehicle | Demo_GLARPGTrooperCommandSet | BikeTunnelDefenderRocketWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleCombatBikeSaboteur | vehicle | Demo_GLAInfantrySaboteurCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleCombatBikeTerrorist | vehicle | GLAInfantryBikeTerroristCommandSet | TerroristSuicideWeaponBiker | - | same | same | same |
| Demo_GLAVehicleCombatBikeTerroristNexus | other | - | - | - | gone at once | - | - |
| Demo_GLAVehicleCombatBikeWorker | vehicle | GLAVehicleCombatBikeDefaultCommandSet | TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleCommandTruck | vehicle | Demo_GLAVehicleCommandTruckCommandSetNoDemoTrap | SupportVehicleDummyWeapon, CTruckSelfdestructWeapon | - | same | same | same |
| Demo_GLAVehicleNukeBombTruck | vehicle | CivilianTransportWithNukeCommandSet | SuicideWeapon | - | same | same | same |
| Demo_GLAVehicleNukeBombTruck_GC_Limit_Hard | vehicle | CivilianTransportWithNukeCommandSet | SuicideWeapon | - | same | same | same |
| Demo_GLAVehicleNukeBombTruck_GC_Limit_Normal | vehicle | CivilianTransportWithNukeCommandSet | SuicideWeapon | - | same | same | same |
| Demo_GLAVehicleQuadCannon | vehicle | Demo_GLAQuadCannonCommandSet | QuadCannonGun, QuadCannonGunAir, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleRadarVan | vehicle | Demo_GLAVehicleRadarVanCommandSet | SupportVehicleDummyWeapon, TerroristSuicideNotARealWeapon | CamoNettingRadarVan | same | same | same |
| Demo_GLAVehicleRocketBuggy | vehicle | Demo_GLAVehicleRocketBuggyCommandSet | Demo_MortarGun | - | same | same | same |
| Demo_GLAVehicleScourge | aircraft | Demo_GLAVehicleZipperCommandSet | GLAScourgeWeapon | - | same | same | same |
| Demo_GLAVehicleScudLauncher | vehicle | Demo_GLAVehicleScudLauncherCommandSet | SCUDLauncherGunExplosive, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleTechnical | vehicle | Demo_GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon, TerroristSuicideNotARealWeapon | - | random variant | same | same |
| Demo_GLAVehicleTechnicalVar1 | vehicle | Demo_GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleTechnicalVar2 | vehicle | Demo_GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleToxinTruck | vehicle | GLADemoVehicleToxinTruckCommandSet | ToxinTruckGun, TerroristSuicideNotARealWeapon | - | same | same | same |
| Demo_GLAVehicleWingedMissile | aircraft | GenericCommandSet | GLAWingedMissileWeapon | - | same | same | same |

### GLAStealthGeneral (94)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| GLAJammerTower1 | structure | Slth_GLAJammerAntennaCommandSet | JammerTowerPulseWeapon | - | same | same | same |
| GLAJammerTower2 | structure | Slth_GLAJammerAntennaLvl2CommandSet | JammerTowerLvl2PulseWeapon | - | same | same | same |
| GLAJammerTower3 | structure | Slth_GLAJammerAntennaLvl3CommandSet | JammerTowerLvl3PulseWeapon | - | same | same | same |
| GLAJammerTowerSpawner1 | structure | - | - | - | same | same | - |
| GLAJammerTowerSpawner2 | structure | - | - | - | same | same | - |
| GLAJammerTowerSpawner3 | structure | - | - | - | same | same | - |
| Slth_FakeGLATankRatel | vehicle | GenericCommandSet | RatelIITankGunFake | - | same | same | same |
| Slth_FakeGLATankScorpion | vehicle | GenericCommandSet | Slth_ScorpionRecoillessGunFake | - | same | same | same |
| Slth_FakeGLATankSniper | vehicle | GenericCommandSet | GLATankSniperGunAVFake, GLATankSniperGunAIFake | - | same | same | same |
| Slth_FakeGLAVehicleBTR50 | vehicle | GenericCommandSet | - | - | same | same | - |
| Slth_FakeGLAVehicleBTR50Eng | vehicle | GenericCommandSet | BioHazardTechCleanHazardFakeWeapon | - | same | same | same |
| Slth_FakeGLAVehicleBombTruck | vehicle | GenericCommandSet | - | - | same | same | - |
| Slth_FakeGLAVehicleCommandTruck | vehicle | GenericCommandSet | - | - | same | same | - |
| Slth_FakeGLAVehicleGunBuggy | vehicle | GenericCommandSet | TechnicalMachineGunWeaponFake | - | same | same | same |
| Slth_FakeGLAVehicleMortar | vehicle | GenericCommandSet | MortarGunFake, DummyWeapon | - | same | same | same |
| Slth_FakeGLAVehicleQuadCannon | vehicle | GenericCommandSet | QuadCannonGunFake, QuadCannonGunAirFake | - | same | same | same |
| Slth_FakeGLAVehicleRadarVan | vehicle | GenericCommandSet | - | - | same | same | - |
| Slth_FakeGLAVehicleRocketBuggy | vehicle | GenericCommandSet | BuggyRocketWeaponUpgradedFake | - | same | same | same |
| Slth_FakeGLAVehicleS60Gun | vehicle | Slth_GLAVehicleS60GunFakeCommandSet | DeployWeapon, DeployAtPositionWeapon | - | same | same | same |
| Slth_FakeGLAVehicleScudLauncher | vehicle | GenericCommandSet | - | - | same | same | - |
| Slth_FakeGLAVehicleSupplyStash | vehicle | GenericCommandSet | - | - | same | same | - |
| Slth_FakeGLAVehicleTechnical | vehicle | GenericCommandSet | TechnicalMachineGunWeaponFake | - | same | same | same |
| Slth_FakeGLAVehicleToxinTruck | vehicle | GenericCommandSet | ToxinTruckGunFake, DummyWeapon | - | same | same | same |
| Slth_GLAARML | structure | GLAARMLCommandSet | ARMLMissileWeapon, DummyWeapon | CamoNetting | same | same | same |
| Slth_GLAArmsDealer | structure | Slth_GLAArmsDealerCommandSet | - | CamoNetting | same | same | - |
| Slth_GLABarracks | structure | Slth_GLABarracksCommandSet | - | CamoNetting | same | same | - |
| Slth_GLABlackMarket | structure | Slth_GLABlackMarketCommandSet | - | CamoNetting | same | same | - |
| Slth_GLACommandCenter | structure | Slth_GLACommandCenterCommandSet | - | CamoNetting | same | same | - |
| Slth_GLADefenseSiteAntiTankCannon | structure | Asslt_UpgradedDefeseSiteCommandSet | DefenseSiteTankGun | CamoNetting | same | same | same |
| Slth_GLADefenseSiteArtilleryCannon | structure | Asslt_UpgradedDefeseSiteCommandSet | FireBaseHowitzerGun | CamoNetting | same | same | same |
| Slth_GLADefenseSiteQuadCannon | structure | Asslt_UpgradedDefeseSiteCommandSet | DefenseSiteQuadCannonGun, DefenseSiteQuadCannonGunAir | CamoNetting | same | same | same |
| Slth_GLADemoTrap | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |
| Slth_GLADemoTrapGroup | other | - | - | - | same | same | - |
| Slth_GLAFactory | structure | Slth_GLAFactoryCommandSet | - | CamoNetting | same | same | - |
| Slth_GLAFactory_AI | structure | Slth_GLAFactoryCommandSet | - | CamoNetting | same | same | - |
| Slth_GLAInfantryAngryMobNexus | infantry | Slth_GLAAngryMobCommandSet | GLAAngryMobNexusHarmlessWeapon, GLAAngryMobNexusHarmlessWeapon, GLAAngryMobNexusHarmlessWeapon | - | same | same | REALLYDAMAGED |
| Slth_GLAInfantryHijacker | infantry | GLAInfantryHijackerCommandSet | - | - | same | same | - |
| Slth_GLAInfantryHijackerPropelled | infantry | GLAInfantryHijackerPropelledCommandSet2 | HijackVehicleDive, FlyingTroopEjectionDiveWeapon, HijackVehicleDiveRanged | - | same | same | same |
| Slth_GLAInfantryJarmenKell | infantry | Slth_GLAInfantryJarmenKellCommandSet | Slth_GLAJarmenKellRifle, GLAJarmenKellVehiclePilotSniperRifle, GLAJarmenKellPowerLinkSniperRifle | - | same | same | same |
| Slth_GLAInfantryRebel | infantry | Slth_GLAInfantryRebelCommandSet | Slth_GLARebelShotgun, DummyWeapon | - | same | same | same |
| Slth_GLAInfantrySaboteur | infantry | GLAInfantrySaboteurCommandSet | SaboteurSabotageWeapon | - | same | same | same |
| Slth_GLAInfantrySaboteurPropelled | infantry | GLAInfantrySaboteurCommandSet2 | FlyingTroopEjectionDiveWeapon | - | same | same | same |
| Slth_GLAInfantrySaboteur_AI | infantry | GLAInfantrySaboteurCommandSet | SaboteurSabotageWeapon | - | same | same | same |
| Slth_GLAInfantrySniperSiteSoldier | infantry | - | GLA_USAPathfinderSniperRifle | - | same | same | same |
| Slth_GLAInfantryStingerSoldier | infantry | - | StingerMissileWeapon, StingerMissileWeaponAir | - | same | same | same |
| Slth_GLAInfantryTerrorist | infantry | GLAInfantryTerroristCommandSet | TerroristSuicideWeapon | - | same | same | same |
| Slth_GLAInfantryTunnelDefender | infantry | Slth_GLARPGTrooperCommandSet | TunnelDefenderRocketWeapon, DummyWeapon | - | same | same | same |
| Slth_GLAInfantryWorker | infantry | Slth_GLAWorkerCommandSet | - | - | same | same | - |
| Slth_GLAInfantryWorker2 | infantry | Slth_GLAWorkerCommandSet | - | - | same | same | - |
| Slth_GLAInfantryWorker3 | infantry | Slth_GLAWorkerCommandSet | - | - | same | same | - |
| Slth_GLAInfantryWorker4 | infantry | Slth_GLAWorkerCommandSet | - | - | same | same | - |
| Slth_GLAInfantryWorker_AI | infantry | Slth_GLAWorkerCommandSet | - | - | same | same | - |
| Slth_GLAJammerStation | structure | Slth_GLAJammerStationCommandSet | JammerStationPulseWeapon | CamoNetting | same | same | same |
| Slth_GLAMissileSilo | structure | Slth_GLAVehicleScudLauncherCommandSet | Slth_ScudStormWeaponSmall | - | same | same | same |
| Slth_GLAPalace | structure | Slth_GLAPalaceCommandSet | - | CamoNetting | same | same | - |
| Slth_GLAScudStorm | structure | Slth_GLAScudStormCommandSet | Slth_ScudStormWeapon | CamoNetting | same | same | same |
| Slth_GLAScudStorm_GC_Limit_Hard | structure | Slth_GLAScudStormCommandSet | Slth_ScudStormWeapon | CamoNetting | same | same | same |
| Slth_GLAScudStorm_GC_Limit_Normal | structure | Slth_GLAScudStormCommandSet | Slth_ScudStormWeapon | CamoNetting | same | same | same |
| Slth_GLASniper | infantry | GLAAssassinCommandSet | GLA_USAPathfinderSniperRifle | ToFireAtWill, ToHoldFire | same | same | same |
| Slth_GLASniperSite | structure | GLAStingerSiteCommandSet | - | CamoNetting | same | same | - |
| Slth_GLASniperTank | vehicle | Slth_GLAVehicleTankSniperCommandSet | GLATankSniperGunAV, GLATankSniperGunAI, GLATankSniperPiercingShotWeapon | ToFireAtWill, ToHoldFire, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLASniperTank_GC_Limit_Hard | vehicle | Slth_GLAVehicleTankSniperCommandSet | GLATankSniperGunAV, GLATankSniperGunAI, GLATankSniperPiercingShotWeapon | - | same | same | same |
| Slth_GLASniperTank_GC_Limit_Normal | vehicle | Slth_GLAVehicleTankSniperCommandSet | GLATankSniperGunAV, GLATankSniperGunAI, GLATankSniperPiercingShotWeapon | - | same | same | same |
| Slth_GLASniper_AI | infantry | GLAAssassinCommandSet | GLA_USAPathfinderSniperRifle | ToFireAtWill, ToHoldFire | same | same | same |
| Slth_GLAStingerSite | structure | GLAStingerSiteCommandSet | - | CamoNetting | same | same | - |
| Slth_GLASupplyStash | vehicle | Slth_GLAVehicleStashTruckCommandSet | - | AI_Command_UpgradeSupplyTruckDummyWeapon, Slth_Command_ConstructGLAVehicleFake | same | same | - |
| Slth_GLASupplyStashStructure | vehicle | Slth_GLAVehicleStashTruckCommandSet | - | AI_Command_UpgradeSupplyTruckDummyWeapon, Slth_Command_ConstructGLAVehicleFake | same | same | - |
| Slth_GLATankRatel2 | vehicle | Slth_RatelCommandSet | RatelIITankGun | ToFireAtWill, ToHoldFire, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLATankScorpion | vehicle | Slth_GLATankScorpionCommandSet | Slth_ScorpionRecoillessGun | ToFireAtWill, ToHoldFire, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLATunnelNetwork | structure | Slth_GLATunnelNetworkCommandSet | TunnelNetworkGunDummy, TunnelNetworkGunDummyAir | CamoNetting | same | same | same |
| Slth_GLAVehicleBTR50 | vehicle | GLAVehicleBTR50SlthCommandSet | - | Slth_Command_ConstructGLAVehicleFake | same | same | - |
| Slth_GLAVehicleBTR50Engineer | vehicle | GLAVehicleBTR50SlthEngCommandSet | BioHazardTechCleanHazardWeapon | Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleBTR50Engineer_AI_MineHunter | vehicle | GLAVehicleBTR50SlthEngCommandSet | AI_MineClearerHuntWeapon, BioHazardTechCleanHazardWeapon | Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleBombTruck | vehicle | Slth_GLAVehicleBombTruckCommandSet | SuicideWeapon, TerroristForceDesignationWeapon | Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleCombatBike | vehicle | Chem_GLAInfantryRebelCommandSet | Slth_GLARebelShotgunBiker | - | same | same | same |
| Slth_GLAVehicleCombatBikeHijacker | vehicle | GLAInfantryHijackerCommandSet | HijackVehicle | - | same | same | same |
| Slth_GLAVehicleCombatBikeRocket | vehicle | GenericCommandSet | BikeTunnelDefenderRocketWeapon | - | same | same | same |
| Slth_GLAVehicleCombatBikeSaboteur | vehicle | GLAInfantrySaboteurCommandSet | SaboteurSabotageWeapon | - | same | same | same |
| Slth_GLAVehicleCombatBikeSniper | vehicle | GLAAssassinCommandSet | GLA_USAPathfinderSniperRifle | ToFireAtWill, ToHoldFire | same | same | same |
| Slth_GLAVehicleCombatBikeTerrorist | vehicle | GLAInfantryBikeTerroristCommandSet | TerroristSuicideWeaponBiker | - | same | same | same |
| Slth_GLAVehicleCombatBikeWorker | vehicle | GLAVehicleCombatBikeDefaultCommandSet | - | - | same | same | - |
| Slth_GLAVehicleCommandTruck | vehicle | Slth_GLAVehicleCommandTruckCommandSet | SupportVehicleDummyWeapon, CTruckSelfdestructWeapon | Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleGunBuggy | vehicle | Slth_GLAVehicleGunBuggyCommandSet | GunBuggyMachineGunWeapon | CamoNettingGunBuggy, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleGunBuggy_AI | vehicle | Slth_GLAVehicleGunBuggyCommandSet | GunBuggyMachineGunWeapon | CamoNettingGunBuggy, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleMortar | vehicle | Slth_GLAVehicleMortarCommandSet | MortarGun | ToFireAtWill, ToHoldFire, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleQuadCannon | vehicle | Slth_GLAVehicleQuadCannonCommandSet | QuadCannonGun, QuadCannonGunAir | ToFireAtWill, ToHoldFire, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleRadarVan | vehicle | Slth_GLAVehicleRadarVanCommandSet | SupportVehicleDummyWeapon | Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleRocketBuggy | vehicle | Slth_GLAVehicleRocketBuggyCommandSet | BuggyRocketWeaponUpgraded | ToFireAtWill, ToHoldFire, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleS60Gun | vehicle | Slth_GLAVehicleS60GunCommandSet | S60GunWeaponAir, DeployWeapon, DeployAtPositionWeapon | ToFireAtWill, ToHoldFire, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleScudLauncher | vehicle | Slth_GLAVehicleScudLauncher2CommandSet | SCUDLauncherGunExplosiveSlth | Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleTechnical | vehicle | Slth_GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | - | same | same | same |
| Slth_GLAVehicleTechnicalVar1 | vehicle | Slth_GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | ToFireAtWill, ToHoldFire, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleTechnicalVar2 | vehicle | Slth_GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | ToFireAtWill, ToHoldFire, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Slth_GLAVehicleToxinTruck | vehicle | Slth_GLAVehicleToxinTruckCommandSet | ToxinTruckGun | ToFireAtWill, ToHoldFire, Slth_Command_ConstructGLAVehicleFake | same | same | same |

### GLAToxinGeneral (62)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| Chem_GLAAcidPump | structure | AcidPumpCommandSet | ChemPumpAcidActivationWeapon, DummyWeapon | - | same | same | same |
| Chem_GLAArmsDealer | structure | Chem_GLAArmsDealerCommandSet | - | - | same | same | - |
| Chem_GLABarracks | structure | Chem_GLABarracksCommandSet | - | - | same | same | - |
| Chem_GLABlackMarket | structure | Chem_GLABlackMarketCommandSet | - | - | same | same | - |
| Chem_GLAChemicalLab | structure | Chem_GLAChemLabCommandSet | DefilerSiliconWeapon, DefilerToxinWeapon, DefilerAcidWeapon | - | same | same | same |
| Chem_GLAChemicalPump | structure | ChemicalPumpBetaCommandSet | ChemPumpToxinActivationWeapon, DummyWeapon | - | same | same | same |
| Chem_GLACommandCenter | structure | Chem_GLACommandCenterCommandSet | - | - | same | same | - |
| Chem_GLADefenseSiteAntiTankCannon | structure | GLAStingerSiteCommandSet | DefenseSiteTankGun | CamoNetting | same | same | same |
| Chem_GLADefenseSiteArtilleryCannon | structure | GLAStingerSiteCommandSet | FireBaseHowitzerGun | CamoNetting | same | same | same |
| Chem_GLADefenseSiteQuadCannon | structure | GLAStingerSiteCommandSet | DefenseSiteQuadCannonGun, DefenseSiteQuadCannonGunAir | CamoNetting | same | same | same |
| Chem_GLADefenseSiteRocketLauncher | structure | GLAStingerSiteCommandSet | DefenseSiteRocketLauncher, DefenseSiteRocketLauncherAir | CamoNetting | same | same | same |
| Chem_GLADemoTrap | structure | GLADemoTrapCommandSet | DummyWeapon, DummyWeapon, DummyWeapon | - | same | same | same |
| Chem_GLADemoTrapGroup | other | - | - | - | same | same | - |
| Chem_GLAFactory | structure | Chem_GLAFactoryCommandSet | - | - | same | same | - |
| Chem_GLAFactory_AI | structure | Chem_GLAFactoryCommandSet | - | - | same | same | - |
| Chem_GLAInfantryAngryMobNexus | infantry | GenericCommandSet | GLAAngryMobNexusHarmlessWeapon, GLAAngryMobNexusHarmlessWeapon, GLAAngryMobNexusHarmlessWeapon | - | same | same | REALLYDAMAGED |
| Chem_GLAInfantryJarmenKell | infantry | Chem_GLAInfantryJarmenKellCommandSet | GLAJarmenKellRifleBeta, GLAJarmenKellVehiclePilotSniperRifle | - | same | same | same |
| Chem_GLAInfantryRebel | infantry | Chem_GLAInfantryRebelCommandSet | GLARebelGunBeta | - | same | same | same |
| Chem_GLAInfantryStingerSoldier | infantry | AircraftGenericCommandSet | ChemStingerMissileWeaponAir | - | same | same | same |
| Chem_GLAInfantryTerrorist | infantry | GLAInfantryTerroristCommandSet | TerroristSuicideWeapon | - | same | same | same |
| Chem_GLAInfantryTunnelDefender | infantry | GenericCommandSet | Chem_TunnelDefenderRocketWeapon | - | same | same | same |
| Chem_GLAInfantryWorker | infantry | Chem_GLAWorkerCommandSet | - | - | same | same | - |
| Chem_GLAInfantryWorker2 | infantry | Chem_GLAWorkerCommandSet | - | - | same | same | - |
| Chem_GLAInfantryWorker3 | infantry | Chem_GLAWorkerCommandSet | - | - | same | same | - |
| Chem_GLAInfantryWorker4 | infantry | Chem_GLAWorkerCommandSet | - | - | same | same | - |
| Chem_GLAInfantryWorker_AI | infantry | Chem_GLAWorkerCommandSet | - | - | same | same | - |
| Chem_GLAPalace | structure | Chem_GLAPalaceCommandSet | - | - | same | same | - |
| Chem_GLAPoisonerBarrelTrap | structure | ChemicalPumpBetaCommandSet | ChemPumpToxinActivationWeapon, DummyWeapon | - | same | same | same |
| Chem_GLAPoisonerBarrelTrapGamma | structure | ChemicalPumpBetaCommandSet | ChemPumpToxinActivationWeapon, DummyWeapon | - | same | same | same |
| Chem_GLAScudStorm | structure | Chem_GLAScudStormCommandSet | Chem_ScudStormWeapon | - | same | same | same |
| Chem_GLAScudStorm_GC_Limit_Hard | structure | Chem_GLAScudStormCommandSet | Chem_ScudStormWeapon | - | same | same | same |
| Chem_GLAScudStorm_GC_Limit_Normal | structure | Chem_GLAScudStormCommandSet | Chem_ScudStormWeapon | - | same | same | same |
| Chem_GLASupplyStash | vehicle | Chem_GLAVehicleStashTruckCommandSet | - | AI_Command_UpgradeSupplyTruckDummyWeapon | same | same | - |
| Chem_GLASupplyStashStructure | vehicle | Chem_GLAVehicleStashTruckCommandSet | - | AI_Command_UpgradeSupplyTruckDummyWeapon | same | same | - |
| Chem_GLATankAcid | vehicle | GLAVehicleAcidTankCommandSet | AcidTankGun, DummyWeapon | - | same | same | same |
| Chem_GLATankCobra | vehicle | Chem_GLATankCobraCommandSet | GLATankCobraMissileLauncher, GLATankCobraStingerWeapon | - | same | same | same |
| Chem_GLATankCobra_GC_Limit_Hard | vehicle | Chem_GLATankCobraCommandSet | GLATankCobraMissileLauncher, GLATankCobraStingerWeapon | - | same | same | same |
| Chem_GLATankCobra_GC_Limit_Normal | vehicle | Chem_GLATankCobraCommandSet | GLATankCobraMissileLauncher, GLATankCobraStingerWeapon | - | same | same | same |
| Chem_GLATankScorpion | vehicle | GLATankScorpionCommandSet | ScorpionTankGun | - | same | same | same |
| Chem_GLATankSturm | vehicle | HeavyArtilleryCommandSet | SturmMissileWeapon, SniperCannonDisableFiringWhileMovingWeapon | - | same | same | same |
| Chem_GLATunnelNetwork | structure | Slth_GLATunnelNetworkCommandSet | TunnelNetworkGunDummy, TunnelNetworkGunDummyAir | CamoNetting | same | same | same |
| Chem_GLAVehicleBTR50 | vehicle | GLAVehicleRigCommandSet | PlaceTunnelWeapon, PlaceTunnelWeaponStealth | - | same | same | same |
| Chem_GLAVehicleBTR50Engineer | vehicle | GLAVehicleBTR50AsltEngCommandSet | BioHazardTechCleanHazardWeapon | - | same | same | same |
| Chem_GLAVehicleBTR50Engineer_AI_MineHunter | vehicle | GLAVehicleBTR50AsltEngCommandSet | AI_MineClearerHuntWeapon, BioHazardTechCleanHazardWeapon | - | same | same | same |
| Chem_GLAVehicleBattleBus | vehicle | GLAVehicleBattleBusCommandSet | - | - | same | same | - |
| Chem_GLAVehicleBombTruck | vehicle | GLAVehicleBombTruckCommandSet | SuicideWeapon, TerroristForceDesignationWeapon | - | same | same | same |
| Chem_GLAVehicleCombatBike | vehicle | Chem_GLAInfantryRebelCommandSet | GLARebelGunBeta | - | same | same | same |
| Chem_GLAVehicleCombatBikeRocket | vehicle | GenericCommandSet | Chem_BikeTunnelDefenderRocketWeapon | - | same | same | same |
| Chem_GLAVehicleCombatBikeStinger | vehicle | AircraftGenericCommandSet | ChemStingerMissileWeaponAirForBike | - | same | same | same |
| Chem_GLAVehicleCombatBikeTerrorist | vehicle | GLAInfantryBikeTerroristCommandSet | TerroristSuicideWeaponBiker | - | same | same | same |
| Chem_GLAVehicleCombatBikeWorker | vehicle | GLAVehicleCombatBikeDefaultCommandSet | - | - | same | same | - |
| Chem_GLAVehicleCommandTruck | vehicle | Chem_GLAVehicleCommandTruckCommandSet | SupportVehicleDummyWeapon, CTruckSelfdestructWeapon | - | same | same | same |
| Chem_GLAVehicleCropDuster | aircraft | Chem_CropDusterCommandSet | DummyWeapon, DummyWeapon | - | same | same | same |
| Chem_GLAVehicleQuadCannon | vehicle | Slth_GLAVehicleQuadCannonCommandSet | QuadCannonGun, QuadCannonGunAir | ToFireAtWill, ToHoldFire, Slth_Command_ConstructGLAVehicleFake | same | same | same |
| Chem_GLAVehicleRadarVan | vehicle | Chem_GLAVehicleRadarVanCommandSet | SupportVehicleDummyWeapon | CamoNettingRadarVan | same | same | same |
| Chem_GLAVehicleRocketBuggy | vehicle | HeavyArtilleryCommandSet | MortarGun | - | same | same | same |
| Chem_GLAVehicleScudLauncher | vehicle | HeavyArtilleryCommandSet | SCUDLauncherGunAcid | - | same | same | same |
| Chem_GLAVehicleTechnical | vehicle | GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | - | random variant | same | same |
| Chem_GLAVehicleTechnicalVar1 | vehicle | GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | - | same | same | same |
| Chem_GLAVehicleTechnicalVar2 | vehicle | GLAVehicleTechnicalCommandSet | TechnicalMachineGunWeapon | - | same | same | same |
| Chem_GLAVehicleToxinTruck | vehicle | GLAVehiclePoisonerBetaCommandSet | ToxinTruckGunUpgraded, DummyWeapon | - | same | same | same |
| Chem_GLAVehicleWasp | vehicle | GLAWaspCommandSet | QuadCannonRocketLauncher, QuadCannonRocketLauncherAir, QuadCannonRocketLauncherAirAbility | - | same | same | same |

### MapSkirmishAssets (6)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| AmericaJetA10Thunderbolt_MSA | aircraft | GenericCommandSet | A10VulcanWeapon_MSA, A10JetMissileWeapon_MSA | - | same | same | same |
| Boss_AmericaTankChallenger_Unmanned | vehicle | Boss_AmericaGenericCommandSet | ChallengerTankGun | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| Boss_AmericaTankMammoth_Unmanned | vehicle | Boss_AmericaGenericCommandSet | MammothTankGun | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |
| MSA_ICBMNuclearMissileLauncher_MD | structure | MSA_Tech_ICBMMissileCommandSet | - | - | same | same | - |
| MSA_Tech_Firebase | structure | Boss_AmericaFireBaseCommandSet | Boss_AirStrikeDesignatorGun, DummyWeapon | - | same | same | same |
| MSA_VehicleMLRS_Unmanned | vehicle | Boss_AmericaArtilleryCommandSet | Boss_M270MLRSWeapon | BattleDrone, HellfireDrone, MinigunDrone, PointDefenseDrone, ScoutDrone, StingerDrone | same | same | same |

### Tech (1)

| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |
|---|---|---|---|---|---|---|---|
| TechObstacle | structure | - | - | - | same | same | - |
