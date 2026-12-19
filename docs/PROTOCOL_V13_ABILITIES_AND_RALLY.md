# Protocol v13 — Rally Points, Vision Replication & All General's Abilities (Vanilla + Contra X)

Commit: `f9c3479` (branch `netcode/main`, 2026-12-14).  
Supersedes: Protocol v12 (`MAX_POWER_TIMERS = 256`, `StartsPaused` mirror, exact `SpecialPowerTemplate` lookup, `-mod` script precedence, `RadiusDecal` headless null guards).

---

## 1. Rally Point Visuals & Dedicated-Server Feedback

### Root cause
1. On `-connect` clients, production factories (`Barracks`, `War Factory`, `Airfield`, etc.) are frozen proxy objects whose authoritative rally point is stored in the network mirror (`displayRally()`), while native `getRallyPoint()` returns `nullptr`. `W3dWaypointBuffer::drawWaypoints()` previously queried `getRallyPoint()`, so the blue line from the selected building to its rally point and the `SCMNode` waypoint pucks never rendered.
2. `ControlBar::showRallyPoint()` cached `m_rallyPointDrawableID` and assumed `findDrawableByID()` stayed valid across client proxy rebuilds/rejoins without recreating the `RallyPointMarker` pole if stale.
3. `GameLogicDispatch.cpp` gated `RallyPointSet` audio and `UnableToSetRallyPoint` audio + `GUI:RallyPointNoPath` text behind `obj->isLocallyControlled()`, which is always `FALSE` on the headless dedicated server.

### Changes
- **`GeneralsMD/Code/GameEngineDevice/Source/W3DDevice/GameClient/W3dWaypointBuffer.cpp`**: Under `#if defined(RTS_HAS_NETCODE) && defined(RTS_ZEROHOUR)`, switched `exitInterface->getRallyPoint()` to `exitInterface->displayRally()` when drawing rally lines and waypoint pucks.
- **`Core/GameEngine/Source/GameClient/GUI/ControlBar/ControlBar.cpp`**: Hardened `ControlBar::showRallyPoint()` to verify `findDrawableByID(m_rallyPointDrawableID)` and recreate the `RallyPointMarker` drawable if missing/null instead of dereferencing null.
- **`Core/GameEngine/Source/GameLogic/System/GameLogicDispatch.cpp`**: Emitted `NetEventAudience::OWNER` `RallyPointSet` audio and `UnableToSetRallyPoint` audio + `GUI:RallyPointNoPath` text events on the dedicated server.

---

## 2. Protocol v13 Wire Format (`GROUP_VISION`)

`PROTOCOL_VERSION` bumped `12 -> 13` in `GeneralsMD/Code/GameEngine/Include/GameNetwork/Net/NetProtocol.h`. Both server and clients must run v13.

### Bit-level snapshot extension (`SnapshotCodec.h/.cpp`)
- Widened per-object delta `groupMask` on the wire from **15 bits** to **16 bits**.
- Added **`GROUP_VISION = 1u << 15`** carrying three per-object fields in `NetObjectState`:
  - `shroudClearingRange` (`uint16_t`, **13 bits**, range `0..8191`, quantized via `floor(r + 0.5f)` clamped to `[0, 8191]`)
  - `visionSpied` (`bool`, **1 bit**)
  - `overridableActive` (`bool`, **1 bit**)
- Covered all three fields in `diffObjectGroups()`, `emitCreateOrFullGhost()`, `computeSnapshotStateHash()`, and bit-packed snapshot encode/decode.

### Fog-of-war safety rules (`NetServerManager.cpp`)
In `NetServerManager::extractSingleObject()`:
- Reads `obj->getShroudClearingRange()`.
- Checks `SpecialPowerUpdateInterface::doesSpecialPowerHaveOverridableDestination()` + `isPowerCurrentlyInUse()` across update modules -> `overridableActive`.

In `NetServerManager::buildClientView()` (per viewer):
- **Owner (`isOwn`):** keeps `shroudClearingRange` and `overridableActive`; `visionSpied = false`.
- **Allied (`isAllied`):** keeps `shroudClearingRange`; zeroes `overridableActive` and `visionSpied`.
- **Spied enemy (`(obj->getVisionSpiedMask() & viewerMask) != 0`, live non-ghost):** keeps `shroudClearingRange` and sets `visionSpied = true`; zeroes `overridableActive`.
- **Ordinary enemy or ghost structure:** zeroes `shroudClearingRange`, `visionSpied`, and `overridableActive` (zero fog/ability leaks).

### Client proxy mirroring (`ClientSnapshotApplier.h/.cpp`, `Object.h`, `SpecialPowerUpdateModule.h`)
- Added `Object::getVisionSpiedMask()` (`GeneralsMD/Code/GameEngine/Include/GameLogic/Object.h`).
- Added `ProxyRecord` tracking fields: `visionSpiedPlayer`, `wasUnderConstruction`, `lastShroudClearingRange`.
- **Dynamic shroud clearing:** Mirrors `obj->setShroudClearingRange()` on live own/allied/spied proxies and calls `obj->handlePartitionCellMaintenance()` whenever `posChanged || ownerChanged || underConstChanged` and partition cells were not already refreshed by a range change.
  - Fixes **USA Spy Drone** (`AmericaVehicleSpyDrone` has INI `ShroudClearingRange = 0` and expands via server-only `DynamicShroudClearingRangeUpdate { FinalVision = 250.0 }`), **Spy Satellite**, **Radar Van Scan**, **USA Search & Destroy** sight bonus, building construction-completion shroud expansion, and ~55 Contra X `ViewObjectRange` powers.
- **Enemy vision spying:** Edge-triggers `obj->setVisionSpied(TRUE/FALSE, viewerIdx)` on enter/exit, with guaranteed `setVisionSpied(FALSE, ...)` cleanup on ghost transition, proxy replacement, and proxy destruction so partition vision-spied refcounts never leak.
  - Fixes **CIA Intelligence**, **Satellite Hack 1 & 2**, and Contra X enemy-spy powers.
- **Overridable destination powers:** Added `mirrorOverridableActive(bool)` / `isMirroredOverridableActive()` on `SpecialPowerUpdateInterface` and wired `ParticleUplinkCannonUpdate::isPowerCurrentlyInUse()` and `SpectreGunshipUpdate::isPowerCurrentlyInUse()` on frozen client proxies so players can steer active Particle Cannon beams and Spectre Gunships.

---

## 3. Full Vanilla + Contra X `ActionManager` & `CommandValidator` Audit

Audited all **265 `SpecialPower`** templates and **2,267 `CommandButton`** definitions across `INIZH.big` + `!ContraXBeta2_INI.gib` + `!!ContraXBeta2_Patch1.gib`.

### Findings & Fixes
1. **Contra X GLA Sneak Attack (all 4 GLA Generals) & USA Laser Fence Support 1/2/3 (`ActionManager.cpp`):**
   - Under `RETAIL_COMPATIBLE_CRC`, `ActionManager::canDoSpecialPowerAtLocation()` checked `referenceThing` for `SPECIAL_SNEAK_ATTACK` and returned `FALSE` when `referenceThing == nullptr`.
   - Fixed: When `!referenceThing`, falls back to the retail shroud check (`ThePartitionManager->getShroudStatusForPlayer(...) != CELLSHROUD_SHROUDED`) instead of returning `FALSE`. Vanilla behavior is unchanged because vanilla `SPECIAL_SNEAK_ATTACK` supplies a non-null `referenceThing`.
2. **28 location-targeted weapon abilities (`CommandValidator.cpp`):**
   - `MSG_DO_WEAPON_AT_LOCATION` (`FIRE_WEAPON + NEED_TARGET_POS` CommandButtons) can emit either **3 args** `(WeaponSlot, Location, MaxShots)` or **4 args** `(WeaponSlot, Location, MaxShots, TargetObjectID)`.
   - Moved `MSG_DO_WEAPON_AT_LOCATION` from the fixed 3-arg schema to a dedicated validation rule accepting **3 or 4 args** `(Integer, Location, Integer [, ObjectID])`.
3. **Zero other enum/target-mode mismatches** existed across the remaining 265 `SpecialPower` templates.

---

## 4. Diagnostics & Automated Regression Coverage

- **`NetClientStub.cpp`**: Appended `vision=%u` after `frame=%u` in `inspect <Template>` output so headless tests verify live mirrored shroud-clearing radius without breaking existing parsers.
- **`NetProtocolTests.cpp`**: Added v13 `GROUP_VISION` full/delta round-trip and state-hash unit tests.
- **`ProxyLifecycleRegression.inl`**: Added `v13 vision, abilities & rally` live-engine regression testing:
  - Spy Drone `0 -> 250` dynamic shroud clearing on client proxy
  - Enemy `visionSpied` reveal & clean expiry with refcount hygiene
  - Building construction completion shroud expansion
  - `ParticleUplinkCannonUpdate` `overridableActive` steering mirror
  - `MSG_DO_WEAPON_AT_LOCATION` 3-arg and 4-arg validation acceptance
  - `AmericaBarracks` `displayRally()` and `RallyPointMarker` visibility
- **`scripts/net-contra-fixes.cjs`**: Extended AirForce check to assert `AmericaVehicleSpyDrone` `vision>=200` (measured `vision=233`) alongside Spy Satellite, >64 timers (`#86`/`#94`), Signal Mines, 12/12 AI survival, and 36000-frame Demo vs Stealth tunnel-guard soak.
- **Vanilla parity verified:** `scripts/dedicated-soak.ps1` (9000 ticks x2) matched baseline CRC `0xEC5F888A` identically.
