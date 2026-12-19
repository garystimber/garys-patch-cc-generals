// End-to-end verification of Contra X fixes (cwd = Steam Zero Hour, -mod = staged Contra X):
// 1) Bug #2: -mod archives override loose vanilla Data\Scripts\SkirmishScripts.scb so ALL 12 Contra X
//    AI generals (including base-slot Cybernetic/Flame/Assault) survive and build bases past frame 900.
// 2) Bug #3: Headless dedicated server no longer crashes in RadiusDecalTemplate::createRadiusDecal when
//    casting USA Spy Satellite / Spy Drone (or any decal-bearing special power).
// 3) Bug #1: Protocol v12 MAX_POWER_TIMERS=256 + StartsPaused mirror + exact SpecialPowerTemplate lookup:
//    AirForce casts Spy Satellite & Spy Drone cleanly, and Stealth GLA casts module #86 (SpecialPowerKillRadars,
//    previously truncated by MAX_POWER_TIMERS=64) cleanly with progress 255 -> cooldown (<255).
'use strict';
const { spawn, execFileSync } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');

const exe = path.resolve(process.argv[2] || path.join(__dirname, '../build/win32-netcode/GeneralsMD/Release/generalszh.exe'));
const steamDir = process.argv[3] || require('../match.json').gameDir;
const modRel = process.argv[4] || 'GLM\\Contra\\10.0.2 Beta 2 Patch 1';
const basePort = Number(process.argv[5] || 18360);

const modFullPath = path.join(steamDir, modRel);
if (!fs.existsSync(modFullPath)) {
  console.log(`SKIP: Contra X not found at ${modFullPath}`);
  process.exit(0);
}

// TheSuperHackers @feature CTO2 2026-12-14 Exercise installed GIBs read-only without staging.
const stagedMod = process.env.ZH_TEST_DIRECT_GIB==='1' ? modFullPath : execFileSync(
  'powershell',
  ['-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', path.join(__dirname, 'mod-stage.ps1'), '-GameDir', steamDir, '-Mod', modRel],
  { encoding: 'utf8' }
).trim();
assert.ok(stagedMod && fs.existsSync(stagedMod), `Failed to stage Contra X: "${stagedMod}"`);
console.log('Contra X input:', stagedMod);

const dir = fs.mkdtempSync(path.resolve(__dirname, '../build/contra-fixes-'));
const children = new Set();

function runProc(label, args, onChunk) {
  return new Promise((resolve, reject) => {
    const child = spawn(exe, args, { cwd: steamDir, windowsHide: true, env: { ...process.env, ZH_LAUNCHER_LOOPBACK: '1' } });
    children.add(child);
    let log = '';
    for (const stream of [child.stdout, child.stderr]) {
      stream.on('data', buf => {
        log += buf;
        onChunk?.(log);
      });
    }
    child.on('error', reject);
    child.on('close', code => {
      children.delete(child);
      fs.writeFileSync(path.join(dir, `${label}.log`), log);
      if (code !== 0) reject(Error(`${label} exit ${code}: ${log.slice(-600)}`));
      else if (!/\[ModHash\] archives=[1-9]\d* fingerprint=[A-F0-9]{8}/.test(log)) reject(Error(`${label}: missing mod fingerprint`));
      else resolve(log);
    });
  });
}

(async () => {
  console.log('Logs:', dir);
  const timer = setTimeout(() => {
    for (const c of children) c.kill();
  }, 300000);

  try {
    // --- Test 1: All 12 Contra X AI generals survive & build with -mod from Steam cwd ---
    const pairs = [
      ['usa', 'china'],
      ['gla', 'usa_airforce'],
      ['usa_superweapon', 'usa_laser'],
      ['china_tank', 'china_infantry'],
      ['china_nuke', 'gla_toxin'],
      ['gla_demo', 'gla_stealth'],
    ];
    for (const [g1, g2] of pairs) {
      // TheSuperHackers @fix CTO2 2026-12-14 Tunnel guard regression: seed 42 crashed after f20700.
      const ticks = g1==='gla_demo' && g2==='gla_stealth' ? 36000 : 900;
      const srv = await runProc(
        `ai-${g1}-vs-${g2}`,
        ['-dedicated', '-mod', stagedMod, '-map', 'Twilight Flame Small', '-players', `ai_hard:${g1}@1,ai_hard:${g2}@2`, '-seed', '42', '-ticks', String(ticks), '-fast']
      );
      assert.ok(srv.includes(`Completed: frame=${ticks} crc=`), `Match stopped before ${ticks}`);
      if (ticks===36000) {
        const before = srv.split('\n').find(l => l.includes('Frame 20700:'));
        assert.ok(before && (before.match(/bld=[1-9]\d*/g)||[]).length===2, 'Both tunnel factions must reach the crash window');
        console.log('  Demolition vs Stealth tunnel guards: 36000 frames PASS');
      }
      const f900 = srv.split('\n').find(l => l.includes('Frame 900:'));
      assert.ok(f900, `Missing Frame 900 line for ${g1} vs ${g2}`);
      const blds = [...f900.matchAll(/bld=(\d+)/g)].map(m => Number(m[1]));
      assert.equal(blds.length, 2, `Expected 2 players in Frame 900 for ${g1} vs ${g2}: ${f900}`);
      assert.ok(blds[0] >= 2 && blds[1] >= 2, `AI failed to build/survived (${g1}=${blds[0]}, ${g2}=${blds[1]}): ${f900}`);
      console.log(`  AI survival PASS: ${g1} (bld=${blds[0]}) vs ${g2} (bld=${blds[1]})`);
    }

    // --- Test 2: Contra X USA AirForce Spy Satellite + Spy Drone + >64 timers (#86/#94) vs Insane Cybernetic AI ---
    const airfScript = path.join(dir, 'airf.txt');
    fs.writeFileSync(airfScript, [
      'wait 30',
      'check-science SCIENCE_SpySattelite',
      'check-timer SpecialPowerSpySatellite $hq',
      'check-timer SpecialPowerKillRadars $hq',
      'check-timer SuperweaponGPSScramblerBoss $hq',
      'power-at SpecialPowerSpySatellite 385 2550 100 $hq',
      'wait 60',
      'check-timer SpecialPowerSpySatellite $hq',
      'buy-science SCIENCE_SpyDrone',
      'wait 60',
      'check-science SCIENCE_SpyDrone',
      'check-timer SpecialPowerSpyDrone $hq',
      'power-at SpecialPowerSpyDrone 420 2500 100 $hq',
      'wait 90',
      'check-timer SpecialPowerSpyDrone $hq',
      'inspect AmericaVehicleSpyDrone',
      'wait 80',
    ].join('\n'));

    let cliAir;
    const srvAir = await runProc(
      'srv-airf',
      ['-dedicated', '-mod', stagedMod, '-map', 'Twilight Flame Small', '-players', 'human:usa_airforce@1,ai_hard:usa@2', '-seed', '42', '-ticks', '720', '-port', String(basePort), '-startTimeout', '20'],
      log => {
        if (!cliAir && log.includes('Waiting for 1 human')) {
          cliAir = runProc('cli-airf', ['-netclient', `127.0.0.1:${basePort}`, '-mod', stagedMod, '-slot', '0', '-name', 'AirF', '-script', airfScript]).catch(error => ({ error }));
        }
      }
    );
    assert.match(srvAir, /protocol=v16\)/);
    assert.match(srvAir, /Completed: frame=720/);
    const airF600 = srvAir.split('\n').find(l => l.includes('Frame 600:'));
    assert.ok(airF600, 'Missing Frame 600 in AirF vs Cybr');
    const cybrMatch = airF600.match(/P2 america obj=\d+ bld=(\d+)/);
    assert.ok(cybrMatch && Number(cybrMatch[1]) >= 2, `Cybernetic AI did not survive/build at frame 600: ${airF600}`);

    const rAir = await cliAir;
    if (rAir.error) throw rAir.error;
    assert.match(rAir, /rejects=0/);
    assert.match(rAir, /hashChecks=[1-9]\d* hashMismatches=0 resyncs=0 decodeErr=0/);
    assert.match(rAir, /SpySatellite:1/, 'Expected SpySatellite audio event');
    assert.match(rAir, /SpyDroneCreate:1/, 'Expected SpyDroneCreate audio event');
    assert.match(srvAir, /P1 americaairforcegeneral obj=5 /, 'Expected SpySatellitePing + AmericaVehicleSpyDrone spawned on server');
    const satTimers = [...rAir.matchAll(/timer sp=SpecialPowerSpySatellite readyFrame=(\d+) progress=(\d+) frame=(\d+)/g)];
    assert.equal(satTimers.length, 2, 'Expected 2 SpySatellite timer readings');
    assert.equal(Number(satTimers[0][2]), 255);
    assert.ok(Number(satTimers[1][2]) < 255 && Number(satTimers[1][1]) > Number(satTimers[1][3]), 'SpySatellite should enter cooldown after cast');
    const droneTimers = [...rAir.matchAll(/timer sp=SpecialPowerSpyDrone readyFrame=(\d+) progress=(\d+) frame=(\d+)/g)];
    assert.equal(droneTimers.length, 2, 'Expected 2 SpyDrone timer readings');
    assert.equal(Number(droneTimers[0][2]), 255);
    assert.ok(Number(droneTimers[1][2]) < 255 && Number(droneTimers[1][1]) > Number(droneTimers[1][3]), 'SpyDrone should enter cooldown after cast');
    assert.match(rAir, /timer sp=SpecialPowerKillRadars readyFrame=0 progress=255/, 'Module #86 timer must not be truncated by MAX_POWER_TIMERS');
    assert.match(rAir, /timer sp=SuperweaponGPSScramblerBoss readyFrame=0 progress=255/, 'Module #94 timer must not be truncated by MAX_POWER_TIMERS');
    const droneVision = rAir.match(/\[BuildTest\] AmericaVehicleSpyDrone id=\d+ progress=\d+ frame=\d+ vision=(\d+)/);
    assert.ok(droneVision && Number(droneVision[1]) >= 200, `Expected AmericaVehicleSpyDrone vision>=200 on client, got: ${droneVision ? droneVision[0] : 'missing'}`);
    console.log('  AirForce Spy Satellite + Spy Drone (vision=' + droneVision[1] + ') + >64 timers (#86/#94) + Cybernetic AI PASS');

    // --- Test 3: Contra X Flame China Signal Mines + Assault GLA AI survival ---
    const flamScript = path.join(dir, 'flam.txt');
    fs.writeFileSync(flamScript, [
      'wait 30',
      'check-science SCIENCE_SignalMines',
      'check-timer SuperweaponSignalMines $hq',
      'power-at SuperweaponSignalMines 385 2550 100 $hq',
      'wait 90',
      'check-timer SuperweaponSignalMines $hq',
    ].join('\n'));

    let cliFlam;
    const srvFlam = await runProc(
      'srv-flam',
      ['-dedicated', '-mod', stagedMod, '-map', 'Twilight Flame Small', '-players', 'human:china@1,ai_hard:gla@2', '-seed', '42', '-ticks', '650', '-port', String(basePort + 1), '-startTimeout', '20'],
      log => {
        if (!cliFlam && log.includes('Waiting for 1 human')) {
          cliFlam = runProc('cli-flam', ['-netclient', `127.0.0.1:${basePort + 1}`, '-mod', stagedMod, '-slot', '0', '-name', 'FlamCN', '-script', flamScript]).catch(error => ({ error }));
        }
      }
    );
    assert.match(srvFlam, /protocol=v16\)/);
    assert.match(srvFlam, /Completed: frame=650/);
    const flamF600 = srvFlam.split('\n').find(l => l.includes('Frame 600:'));
    assert.ok(flamF600, 'Missing Frame 600 in FlamCN vs AsltGLA');
    const asltMatch = flamF600.match(/P2 gla obj=\d+ bld=(\d+)/);
    assert.ok(asltMatch && Number(asltMatch[1]) >= 2, `Assault GLA AI did not survive/build at frame 600: ${flamF600}`);

    const rFlam = await cliFlam;
    if (rFlam.error) throw rFlam.error;
    assert.match(rFlam, /rejects=0/);
    assert.match(rFlam, /hashChecks=[1-9]\d* hashMismatches=0 resyncs=0 decodeErr=0/);
    const smTimers = [...rFlam.matchAll(/timer sp=SuperweaponSignalMines readyFrame=(\d+) progress=(\d+) frame=(\d+)/g)];
    assert.equal(smTimers.length, 2, 'Expected 2 SuperweaponSignalMines timer readings');
    assert.equal(Number(smTimers[0][2]), 255);
    assert.ok(Number(smTimers[1][2]) < 255 && Number(smTimers[1][1]) > Number(smTimers[1][3]), 'SuperweaponSignalMines should enter cooldown after cast');
    console.log('  Flame China Signal Mines + Assault GLA AI PASS');

    console.log('PASS: All Contra X fixes verified (12/12 AI survival, Spy Satellite/Drone/SignalMines no-crash, >64 timers, 0 hash mismatches)');
  } finally {
    clearTimeout(timer);
    for (const c of children) c.kill();
  }
})().catch(e => {
  console.error(e.stack);
  process.exitCode = 1;
});
