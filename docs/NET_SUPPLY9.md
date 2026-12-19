# 5D – Supply Warehouse Mirror & Depletion (Protocol v9)

Baseline `02425d8` (v8) → Protocol v9 (`PROTOCOL_VERSION = 9`).

## Changes

- **Wire format (`GROUP_SUPPLY`, bit 14):** `NetObjectState::supplyBoxes` (`int32_t`, `-1` for non-warehouses) encoded as varuint (`supplyBoxes + 1`, rejected outside `[-1, 0x00ffffff]`). Group mask widened from 14 to 15 bits. Included in snapshot delta diffing, full/ghost emission, and `computeSnapshotStateHash`.
- **Server extraction (`NetServerManager::extractSingleObject`):** Reads `SupplyWarehouseDockUpdate::getBoxesStored()` into `supplyBoxes` (or `-1` if absent).
- **Client mirror (`ClientSnapshotApplier::applyObjectState` & `SupplyWarehouseDockUpdate::mirrorBoxes`):** Mirrors `m_boxesStored` on live proxies and initial ghosts and refreshes drawable supply fill visuals (`onObjectCreated()`). Existing ghosts remain frozen at their last seen stock count until re-revealed.
- **Headless Miles audio fix (`MilesAudioManager.cpp`, `CommandLine.cpp`):** `-dedicated` and `-headless -netclient` skip `AIL_quick_startup()` in `MilesAudioManager::openDevice()` (guarded under `RTS_ZEROHOUR`) and guard `AIL_set_file_callbacks` / `getFileLengthMS` on `m_milesLoaded`, preventing `mss32.dll` startup crashes (`0xC0000005`) in interactive Windows sessions while preserving `-connect` GUI client audio and `-headless -replay` `getFileLengthMS()` behavior.
- **Test hooks:** Added `stocks` script probe in `NetClientStub.cpp` and isolated `ZH_TEST_SUPPLY_DEPLETION=1` cap (4 boxes, active only in offline AI-only `-dedicated -fast` mode) with `[SupplyProbe]` logging for deterministic depletion/retargeting verification.
- **Launcher & scripts:** Updated `scripts/local-match.cjs` (`Play Zero Hour.cmd`), `scripts/net-basics.cjs`, `scripts/net-proxy-lifecycle.cjs`, and `scripts/net-supply.cjs` to target `generalszh_supply9.exe` (protocol v9).

## Verification

Build via `link_supply9.bat` in `build/win32-netcode`. All checks passed on `generalszh_supply9.exe` / `net_protocol_supply9.exe`:

- `net_protocol_supply9.exe`: PASS (including `GROUP_SUPPLY` roundtrip `400 / 0 / -1`, delta diff, and invalid bounds `-2` / `0x01000000` rejection).
- `node scripts/net-proxy-lifecycle.cjs`: PASS (selection actions, 64 aircraft cycles, passenger checks, and `[ProxyTest] supply mirror PASS`: `320 -> 0 -> ghost frozen despite 50 -> unghost to 50 -> destroy`).
- `node scripts/net-supply.cjs`: PASS (Tournament Desert, seed 42):
  - **China:** `10000 -> 9000` (Power Plant) `-> 7500` (Supply Center) `-> 8400` (`+900` income), mirrored warehouse `id=70` boxes `530 -> 522`, 4/4 orders accepted, 127 hash checks, 0 mismatches/resyncs/decode errors.
  - **USA:** `10000 -> 9200` (Power Plant) `-> 7200` (Supply Center) `-> 8400` (`+1200` income), mirrored warehouse `id=70` boxes `526 -> 510`, 4/4 orders accepted, 127 hash checks, 0 mismatches/resyncs/decode errors.
  - **GLA:** `10000 -> 8500` (Supply Stash) `-> 8650` (`+150` income), mirrored warehouse `id=70` boxes `534 -> 532`, 2/2 orders accepted, 81 hash checks, 0 mismatches/resyncs/decode errors.
  - **Depletion & retargeting (`ZH_TEST_SUPPLY_DEPLETION=1`):** `unit=173 (AmericaVehicleChinook)` depleted dock `71` to `0` and automatically retargeted dock `127`.
- `node scripts/net-basics.cjs`: PASS (7/7 scenarios under 200 ms lag + 15% loss and two-owner loopback, 0 hash mismatches/resyncs/decode errors).
- `node scripts/local-match.cjs --smoke` and `node --test scripts/local-match.test.cjs`: PASS (5/5 including two-human co-op on Twilight Flame).

## Remaining interactive checks

Rendered warehouse box visual fill levels under live mouse hover/selection, manual gather click orders, and rendered audio/animation checks in `-connect` GUI mode.
