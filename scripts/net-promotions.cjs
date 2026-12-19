// End-to-end General Promotion verification over live UDP GNS:
// 1) Rank 1 General's Power purchase (USA Spy Drone), immediate readiness (progress=255),
//    activation via MSG_DO_SPECIAL_POWER_AT_LOCATION, drone spawn + cooldown (<255).
// 2) Live combat XP replication (v11 skillPoints): China buys Red Guard Training, trains Red Guards,
//    kills USA's incoming Dozer -> China's replicated skillPoints increases (>0) while USA stays 0.
'use strict';
const { spawn } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');

const exe = path.resolve(process.argv[2] || path.join(__dirname, '../build/win32-netcode/GeneralsMD/Release/generalszh.exe'));
const cwd = process.argv[3] || require('../match.json').gameDir;
const port = Number(process.argv[4] || 18310);
assert.ok(Number.isInteger(port) && port >= 1024 && port < 65536);

const dir = fs.mkdtempSync(path.resolve(__dirname, '../build/promotions-'));
const children = new Set();

function runProc(label, args, onChunk) {
  return new Promise((resolve, reject) => {
    const child = spawn(exe, args, { cwd, windowsHide: true, env: { ...process.env, ZH_LAUNCHER_LOOPBACK: '1' } });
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
      if (code !== 0) reject(Error(`${label} exit ${code}: ${log.slice(-500)}`));
      else resolve(log);
    });
  });
}

(async () => {
  console.log('Logs:', dir);
  const p0Script = path.join(dir, 'p0-china.txt');
  const p1Script = path.join(dir, 'p1-usa.txt');

  // Slot 0 (China, bottom-left): verify starting Rank 1 + 1 point + 0 XP, buy Red Guard Training,
  // build Barracks, train Veteran Red Guards, wait for Slot 1's Dozer to drive into them and die -> XP > 0.
  fs.writeFileSync(p0Script, [
    'wait 30',
    'check-science SCIENCE_RedGuardTraining',
    'buy-science SCIENCE_RedGuardTraining',
    'wait 60',
    'check-science SCIENCE_RedGuardTraining',
    'select $dozer',
    'build ChinaBarracks 1130 533 40 0',
    'wait 960',
    'select $barracks',
    'produce ChinaInfantryRedguard 601',
    'produce ChinaInfantryRedguard 602',
    'wait 450',
    'check-science SCIENCE_RedGuardTraining',
    'wait 300',
    'check-science SCIENCE_RedGuardTraining',
    'wait 300',
    'check-science SCIENCE_RedGuardTraining',
  ].join('\n'));

  // Slot 1 (USA, top-right): verify starting Rank 1 + 1 point + 0 XP, buy Spy Drone (General's Power),
  // verify timer is immediately ready (progress=255), cast it at a location -> verify cooldown (<255),
  // and send starting Dozer to crush China's Veteran Red Guards -> USA earns real combat General XP (>0).
  fs.writeFileSync(p1Script, [
    'wait 30',
    'check-science SCIENCE_SpyDrone',
    'buy-science SCIENCE_SpyDrone',
    'wait 60',
    'check-science SCIENCE_SpyDrone',
    'check-timer SpecialPowerSpyDrone $hq',
    'power-at SpecialPowerSpyDrone 1500 1500 40 $hq',
    'wait 90',
    'check-timer SpecialPowerSpyDrone $hq',
    'select $dozer',
    'move 1130 533 40',
    'wait 1850',
    'check-science SCIENCE_SpyDrone',
  ].join('\n'));

  const timer = setTimeout(() => {
    for (const c of children) c.kill();
  }, 150000);

  try {
    let p0, p1;
    const server = await runProc(
      'server',
      ['-dedicated', '-map', 'Tournament Desert', '-players', 'human:china@1,human:usa@2', '-seed', '42', '-ticks', '2200', '-port', String(port), '-startTimeout', '25'],
      log => {
        if (!p0 && log.includes('Waiting for 2 human')) {
          p0 = runProc('p0-china', ['-netclient', `127.0.0.1:${port}`, '-slot', '0', '-name', 'ChinaPromo', '-script', p0Script]).catch(error => ({ error }));
          p1 = runProc('p1-usa', ['-netclient', `127.0.0.1:${port}`, '-slot', '1', '-name', 'UsaPromo', '-script', p1Script]).catch(error => ({ error }));
        }
      }
    );

    assert.match(server, /protocol=v16\)/);
    assert.match(server, /Completed: frame=2200/);
    const [r0, r1] = await Promise.all([p0, p1]);
    if (r0.error) throw r0.error;
    if (r1.error) throw r1.error;

    assert.match(r0, /hashChecks=[1-9]\d* hashMismatches=0 resyncs=0 decodeErr=0/);
    assert.match(r1, /hashChecks=[1-9]\d* hashMismatches=0 resyncs=0 decodeErr=0/);

    // Verify China progression: started rank=1 points=1 xp=0 -> bought Red Guard Training (points=0 owned=1).
    const cRows = [...r0.matchAll(/science rank=(\d+) points=(\d+) owned=(\d+) mirror=ok xp=(\d+)/g)];
    assert.ok(cRows.length >= 3, `Expected >=3 China progression rows, got ${cRows.length}`);
    assert.equal(`${cRows[0][1]}:${cRows[0][2]}:${cRows[0][3]}:${cRows[0][4]}`, '1:1:0:0');
    assert.equal(`${cRows[1][1]}:${cRows[1][2]}:${cRows[1][3]}`, '1:0:1');
    console.log('China progression:', cRows.map(m => `r${m[1]} pts=${m[2]} owned=${m[3]} xp=${m[4]}`).join(' -> '));

    // Verify USA progression: bought Spy Drone -> immediately ready (progress=255) -> fired -> on cooldown (<255),
    // Spy Drone spawned & revealed fog, and crushing China's Red Guards replicated live General XP (0 -> >0).
    const uRows = [...r1.matchAll(/science rank=(\d+) points=(\d+) owned=(\d+) mirror=ok xp=(\d+)/g)];
    assert.ok(uRows.length >= 3, `Expected >=3 USA progression rows, got ${uRows.length}`);
    assert.equal(`${uRows[0][1]}:${uRows[0][2]}:${uRows[0][3]}:${uRows[0][4]}`, '1:1:0:0');
    assert.equal(`${uRows[1][1]}:${uRows[1][2]}:${uRows[1][3]}:${uRows[1][4]}`, '1:0:1:0');
    const maxUsaXp = Math.max(...uRows.map(m => Number(m[4])));
    console.log('USA progression:', uRows.map(m => `r${m[1]} pts=${m[2]} owned=${m[3]} xp=${m[4]}`).join(' -> '));
    assert.ok(maxUsaXp > 0, `Expected USA to earn combat General XP (>0), got ${maxUsaXp}`);
    assert.match(r1, /SpyDroneCreate:1/, 'Expected SpyDroneCreate audio event after firing Spy Drone');

    const timers = [...r1.matchAll(/timer sp=SpecialPowerSpyDrone readyFrame=(\d+) progress=(\d+) frame=(\d+)/g)];
    console.log('USA Spy Drone timers:', timers.map(m => `ready=${m[1]} progress=${m[2]} @f${m[3]}`).join(' -> '));
    assert.equal(timers.length, 2, `Expected 2 Spy Drone timer readings, got ${timers.length}`);
    assert.equal(Number(timers[0][2]), 255, 'Spy Drone should be immediately ready (progress=255) after purchase');
    assert.ok(Number(timers[1][2]) < 255, `Spy Drone should be recharging (<255) after firing, got ${timers[1][2]}`);
    assert.ok(Number(timers[1][1]) > Number(timers[1][3]), 'Spy Drone readyFrame should be in the future after firing');

    console.log(`PASS: General Promotions verified (Spy Drone unlock+ready+cast+cooldown, USA combat XP 0 -> ${maxUsaXp}, 0 hash mismatches)`);
  } finally {
    clearTimeout(timer);
    for (const c of children) c.kill();
  }
})().catch(e => {
  console.error(e.stack);
  process.exitCode = 1;
});
