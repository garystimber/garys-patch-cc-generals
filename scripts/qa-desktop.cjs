'use strict';
// Automated desktop & headless QA suite driven via the opt-in QA Test API (docs/QA_TEST_API_PLAN.md).
// Launches build/win32-netcode-qa/GeneralsMD/Release/generalszh.exe (NEVER the shipped friend exe).
// Usage:
//   node scripts/qa-desktop.cjs [--headless] [--exe <path>] [--gameDir <path>] [--keepLogs]

const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const { spawn } = require('child_process');
const { ZhTestClient } = require('./lib/zh-test-client.cjs');

const ROOT = path.resolve(__dirname, '..');
const DEFAULT_EXE = path.join(ROOT, 'build', 'win32-netcode-qa', 'GeneralsMD', 'Release', 'generalszh.exe');
const DEFAULT_GAME_DIR = 'C:\\Program Files (x86)\\Steam\\steamapps\\common\\Command & Conquer Generals - Zero Hour';
const MAP = 'maps\\tournament desert\\tournament desert.map';

const MSG = {
  CREATE_SELECTED_GROUP: 1001,
  CLEAR_SELECTION: 1003,
  SET_RALLY_POINT: 1043,
  QUEUE_UNIT_CREATE: 1047,
  CANCEL_UNIT_CREATE: 1048,
  DOZER_CONSTRUCT: 1049,
  SELL: 1052,
  DO_MOVETO: 1068,
};

function detectUseAlternateMouse() {
  try {
    const profile = process.env.USERPROFILE || '';
    const ini = path.join(profile, 'Documents', 'Command and Conquer Generals Zero Hour Data', 'Options.ini');
    if (fs.existsSync(ini)) {
      const txt = fs.readFileSync(ini, 'utf8');
      const m = txt.match(/^\s*UseAlternateMouse\s*=\s*(\S+)/mi);
      if (m) return /^yes|true|1$/i.test(m[1]);
    }
  } catch {}
  return false;
}

function parseArgs(argv) {
  const out = { headless: false, exe: DEFAULT_EXE, gameDir: DEFAULT_GAME_DIR, portBase: 19200 };
  for (let i = 2; i < argv.length; i++) {
    const a = argv[i];
    if (a === '--headless') out.headless = true;
    else if (a === '--exe' && argv[i + 1]) out.exe = path.resolve(argv[++i]);
    else if (a === '--gameDir' && argv[i + 1]) out.gameDir = path.resolve(argv[++i]);
    else if (a === '--portBase' && argv[i + 1]) out.portBase = parseInt(argv[++i], 10) || 19200;
  }
  return out;
}

function sleep(ms) {
  return new Promise((r) => setTimeout(r, ms));
}

function spawnLogged(exe, args, cwd, logPath) {
  const fd = fs.openSync(logPath, 'w');
  const child = spawn(exe, args, { cwd, stdio: ['ignore', fd, fd], windowsHide: false });
  child._logPath = logPath;
  child._logFd = fd;
  child.once('exit', () => {
    try { fs.closeSync(fd); } catch {}
  });
  return child;
}

async function killProc(child, graceMs = 2000) {
  if (!child || child.exitCode !== null) return;
  try { child.kill(); } catch {}
  const deadline = Date.now() + graceMs;
  while (child.exitCode === null && Date.now() < deadline) await sleep(50);
  if (child.exitCode === null) {
    try { spawn('taskkill', ['/PID', String(child.pid), '/F', '/T'], { stdio: 'ignore' }); } catch {}
    await sleep(300);
  }
}

async function waitExit(child, timeoutMs = 10000) {
  if (!child || child.exitCode !== null) return child ? child.exitCode : 0;
  return new Promise((resolve) => {
    const t = setTimeout(() => resolve(null), timeoutMs);
    child.once('exit', (code) => { clearTimeout(t); resolve(code); });
  });
}

function latestIndex(list) {
  return list && list.length ? list[list.length - 1].index : 0;
}

async function cancelPlacement(cli) {
  for (let i = 0; i < 4; i++) {
    const st = (await cli.call('state.summary')).result;
    if (!st.pendingPlace) return true;
    // Right-click guaranteed center of the 1280x576 3D viewport (never over the command bar).
    await cli.call('mouse.click', { x: 640, y: 280, button: 'right', holdMs: 20 });
    await cli.waitFrames(4);
  }
  return !(await cli.call('state.summary')).result.pendingPlace;
}

async function clearSelection(cli, useAltMouse) {
  await cancelPlacement(cli);
  for (let i = 0; i < 4; i++) {
    const sel = (await cli.call('selection.get')).result;
    if (sel.length === 0) return true;
    if (!useAltMouse) {
      await cli.call('mouse.click', { x: 640, y: 280, button: 'right', holdMs: 20 });
    } else {
      await cli.call('mouse.click', { x: 80, y: 80, button: 'left', holdMs: 20 });
    }
    await cli.waitFrames(4);
  }
  return (await cli.call('selection.get')).result.length === 0;
}

async function selectObject(cli, objectId, useAltMouse) {
  await cancelPlacement(cli);
  await cli.call('camera.lookAt', { objectId });
  await cli.waitFrames(3);
  await cli.call('world.click', { objectId, button: 'left' });
  try {
    await cli.waitUntil(`selectionContains ${objectId}`, 2500);
    await cli.waitUntil(`commandBarContext==${objectId}`, 2500);
    return true;
  } catch {
    // Retry once after clearing selection in case another unit had an active order/mode.
    await clearSelection(cli, useAltMouse);
    await cli.call('camera.lookAt', { objectId });
    await cli.waitFrames(4);
    await cli.call('world.click', { objectId, button: 'left' });
    await cli.waitUntil(`selectionContains ${objectId}`, 4000);
    await cli.waitUntil(`commandBarContext==${objectId}`, 4000);
    return true;
  }
}

async function findBuildSpot(cli, dozer, cmdBtnName, basePos, useAltMouse = false) {
  const offsets = [
    [160, 0], [-160, 0], [0, 160], [0, -160],
    [220, 120], [-220, 120], [220, -120], [-220, -120],
    [260, 0], [-260, 0], [0, 260], [0, -260],
    [180, 180], [-180, 180], [180, -180], [-180, -180],
    [320, 80], [-320, 80], [320, -80], [-320, -80],
    [0, 320], [320, -160], [-320, 160],
  ];
  await selectObject(cli, dozer.id, useAltMouse);
  await cli.waitFrames(2);
  await cli.call('ui.click', { commandButton: cmdBtnName });
  await cli.waitFrames(3);

  for (const [dx, dy] of offsets) {
    const wx = basePos.x + dx;
    const wy = basePos.y + dy;
    const wz = basePos.z;
    await cli.call('camera.lookAt', { x: wx, y: wy, z: wz });
    await cli.waitFrames(2);
    const msgsBefore = (await cli.call('messages.recent', {})).result.emitted;
    const since = latestIndex(msgsBefore);
    const res = await cli.rawCall('world.click', { x: wx, y: wy, z: wz, button: 'left' });
    if (!res.ok) continue;
    await cli.waitFrames(4);
    const st = (await cli.call('state.summary', {})).result;
    const msgsAfter = (await cli.call('messages.recent', { since })).result.emitted;
    if (!st.pendingPlace && msgsAfter.some((m) => m.msgType === MSG.DOZER_CONSTRUCT)) {
      return { ok: true, x: wx, y: wy, z: wz };
    }
  }
  await cancelPlacement(cli);
  return { ok: false };
}

async function waitForBuilt(cli, owner, template, existingIds, timeoutMs = 30000) {
  const deadline = Date.now() + timeoutMs;
  let found = null;
  while (Date.now() < deadline) {
    const list = (await cli.call('objects.list', { owner, template })).result;
    found = list.find((o) => !existingIds.has(o.id)) || list[0];
    if (found && !found.statusNames.includes('UNDER_CONSTRUCTION')) {
      // Allow up to 2 extra snapshots so health finishes ramping to maxHealth after status clears.
      await sleep(300);
      const list2 = (await cli.call('objects.list', { owner, template })).result;
      return list2.find((o) => o.id === found.id) || found;
    }
    await sleep(400);
  }
  return found;
}

async function main() {
  const opts = parseArgs(process.argv);
  if (!fs.existsSync(opts.exe)) {
    console.error(`ERROR: QA exe not found at ${opts.exe}`);
    process.exit(2);
  }
  if (!fs.existsSync(opts.gameDir)) {
    console.error(`ERROR: Zero Hour gameDir not found at ${opts.gameDir}`);
    process.exit(2);
  }

  const stamp = new Date().toISOString().replace(/[:.]/g, '-').replace('T', '_').slice(0, 19);
  const outDir = path.join(ROOT, 'build', `qa-${stamp}`);
  fs.mkdirSync(outDir, { recursive: true });

  const token = crypto.randomBytes(8).toString('hex');
  const gamePort = opts.portBase;
  const srvApiPort = opts.portBase + 1;
  const c0ApiPort = opts.portBase + 2;
  const c1ApiPort = opts.portBase + 3;
  const c2ApiPort = opts.portBase + 4;

  const report = {
    stamp,
    exe: opts.exe,
    gameDir: opts.gameDir,
    headless: opts.headless,
    outDir,
    d3d8: null,
    results: [],
  };

  const record = (id, status, detail) => {
    report.results.push({ id, status, detail });
    console.log(`[${status}] ${id}: ${typeof detail === 'string' ? detail : JSON.stringify(detail)}`);
  };

  const procs = [];
  const track = (p) => { procs.push(p); return p; };

  let srv = null;
  let c0 = null;
  let c0Proc = null;
  let c1Proc = null;
  let srvProc = null;
  let desktopUsable = !opts.headless;

  const launchClient = (slot, name, apiPort, headless, logName, extra = []) => {
    const args = [
      '-connect', `127.0.0.1:${gamePort}`,
      '-name', name,
      '-slot', String(slot),
      '-noshellmap', '-nologo', '-renderDiag',
      ...(apiPort ? ['-testApi', String(apiPort), '-testApiToken', token] : []),
      ...(headless ? ['-headless'] : ['-win', '-xres', '1280', '-yres', '720']),
      ...extra,
    ];
    return track(spawnLogged(opts.exe, args, opts.gameDir, path.join(outDir, logName)));
  };

  try {
    console.log(`=== Starting dedicated QA server (UDP ${gamePort}, TestApi ${srvApiPort}) ===`);
    srvProc = track(spawnLogged(opts.exe, [
      '-dedicated',
      '-map', MAP,
      '-players', 'human:usa@1,human:china@2',
      '-seed', '42',
      '-ticks', '36000',
      '-port', String(gamePort),
      '-startTimeout', '60',
      '-testApi', String(srvApiPort),
      '-testApiToken', token,
    ], opts.gameDir, path.join(outDir, 'server.log')));

    // Verify token enforcement before authenticating
    srv = await ZhTestClient.connectWithRetry(srvApiPort, { token, connectTimeoutMs: 30000 });
    const badCli = new ZhTestClient(srvApiPort, { token: 'wrong-token' });
    await badCli.connect(2000);
    const badRes = await badCli.rawCall('ping');
    badCli.close();
    if (!badRes.ok && /unauthorized/i.test(badRes.error || '')) {
      record('QA-TOKEN', 'PASS', 'Rejected missing/invalid -testApiToken');
    } else {
      record('QA-TOKEN', 'FAIL', `Expected unauthorized, got ${JSON.stringify(badRes)}`);
    }

    const pingSrv = await srv.call('ping');
    console.log(`Server TestApi ready: mode=${pingSrv.result.mode} frame=${pingSrv.frame}`);

    // Start slot 0 client (windowed unless --headless) and slot 1 peaceful headless peer
    c0Proc = launchClient(0, 'PlayerQA', c0ApiPort, opts.headless, 'client0.log');
    c1Proc = launchClient(1, 'PeerIdle', 0, true, 'client1-idle.log');

    try {
      c0 = await ZhTestClient.connectWithRetry(c0ApiPort, { token, connectTimeoutMs: 25000 });
    } catch (e) {
      const logTxt = fs.existsSync(c0Proc._logPath) ? fs.readFileSync(c0Proc._logPath, 'utf8') : '';
      if (!opts.headless && /usableDevices=0|ERROR_INVALID_D3D/i.test(logTxt)) {
        desktopUsable = false;
        console.log('NOTE: Windowed D3D reported usableDevices=0 (isolated/hidden desktop). Retrying slot 0 in -headless mode.');
        await killProc(c0Proc);
        c0Proc = launchClient(0, 'PlayerQA', c0ApiPort, true, 'client0-headless.log');
        c0 = await ZhTestClient.connectWithRetry(c0ApiPort, { token, connectTimeoutMs: 25000 });
      } else {
        throw new Error(`Client 0 failed to start TestApi (if running in a hidden/headless session, pass --headless or run from your interactive desktop): ${e.message}\nLog tail:\n${logTxt.slice(-1500)}`);
      }
    }

    await srv.waitUntil('matchStarted==true', 20000);
    await c0.waitUntil('appliedFrame>=30', 25000);
    const rs0 = (await c0.call('render.stats')).result;
    report.d3d8 = { module: rs0.d3d8Module, thirdParty: rs0.thirdPartyD3d8 };
    const st0 = (await c0.call('state.summary')).result;
    console.log(`Client 0 in match: frame=${st0.clientFrame} applied=${(await c0.call('ping')).appliedFrame} player=${st0.localPlayerIndex} money=${st0.money} headless=${st0.headless} d3d8=${rs0.d3d8Module}`);
    if (st0.headless) desktopUsable = false;

    // ---- QA-B2-conflict: different player name on taken slot 0 MUST still be rejected ----
    {
      const intruder = launchClient(0, 'Intruder', 0, true, 'client-b2-intruder.log');
      const code = await waitExit(intruder, 10000);
      const log = fs.readFileSync(intruder._logPath, 'utf8');
      if (/HandshakeRejected.*already taken/i.test(log) && /handshakeAccepted=0/.test(log) && /exitCode=1/.test(log) && code !== null) {
        record('QA-B2-conflict', 'PASS', `Different player name rejected on occupied slot 0 (netExit=1, procCode=${code})`);
      } else {
        record('QA-B2-conflict', 'FAIL', `Expected HandshakeRejected already taken + exitCode=1, got code=${code}`);
      }
    }

    // ---- QA-B2: hard kill slot 0 and relaunch within 50 ms (same name "PlayerQA") ----
    {
      c0.close();
      await killProc(c0Proc, 500);
      const t0 = Date.now();
      await sleep(30);
      c0Proc = launchClient(0, 'PlayerQA', c2ApiPort, !desktopUsable, 'client0-b2-fast.log');
      c0 = await ZhTestClient.connectWithRetry(c2ApiPort, { token, connectTimeoutMs: 15000 });
      await c0.waitUntil('appliedFrame>=30', 15000);
      const elapsed = Date.now() - t0;
      const srvLog = fs.readFileSync(srvProc._logPath, 'utf8');
      const replaced = /Replacing stale connection/.test(srvLog);
      const st = (await c0.call('state.summary')).result;
      if (st.handshakeAccepted && st.hashMismatches === 0 && elapsed < 30000) {
        record('QA-B2', 'PASS', `Fast rejoin accepted in ${elapsed} ms (staleReplaced=${replaced}, snaps=${st.snapsReceived})`);
      } else {
        record('QA-B2', 'FAIL', { elapsed, replaced, st });
      }
    }

    // ---- QA-B2-drop: server.dropSlot 0 -> fast rejoin ----
    {
      const oldPort = c2ApiPort;
      const drop = (await srv.call('server.dropSlot', { slot: 0 })).result;
      c0.close();
      await waitExit(c0Proc, 5000);
      const t0 = Date.now();
      c0Proc = launchClient(0, 'PlayerQA', oldPort, !desktopUsable, 'client0-b2-drop.log');
      c0 = await ZhTestClient.connectWithRetry(oldPort, { token, connectTimeoutMs: 15000 });
      await c0.waitUntil('appliedFrame>=30', 15000);
      record('QA-B2-drop', drop.dropped ? 'PASS' : 'FAIL', `dropSlot=${drop.dropped}, rejoined in ${Date.now() - t0} ms`);
    }

    // ---- QA-6: client vs server objects.list parity + rank/XP after rejoin ----
    {
      const st = (await c0.call('state.summary')).result;
      const lp = st.localPlayerIndex;
      const cObjs = (await c0.call('objects.list', { owner: lp })).result;
      const sObjs = (await srv.call('server.objects', { owner: lp })).result;
      const sSt = (await srv.call('state.summary')).result;
      const sPlayer = sSt.players.find((p) => p.index === lp);
      const cMap = new Map(cObjs.map((o) => [o.id, o]));
      const sMap = new Map(sObjs.map((o) => [o.id, o]));
      const diffs = [];
      for (const [id, so] of sMap) {
        const co = cMap.get(id);
        if (!co) { diffs.push(`missing id=${id} ${so.template}`); continue; }
        if (co.template !== so.template) diffs.push(`id=${id} tmpl ${co.template}!=${so.template}`);
        if (Math.abs(co.health - so.health) > 2) diffs.push(`id=${id} hp ${co.health}!=${so.health}`);
        if (co.veterancy !== so.veterancy) diffs.push(`id=${id} vet ${co.veterancy}!=${so.veterancy}`);
      }
      for (const id of cMap.keys()) if (!sMap.has(id)) diffs.push(`extra client id=${id}`);
      const rankOk = sPlayer && sPlayer.rank === st.rank && sPlayer.skillPoints === st.skillPoints;
      if (diffs.length === 0 && rankOk && st.hashMismatches === 0) {
        record('QA-6', 'PASS', `${cObjs.length} owned objects match server; rank=${st.rank} xp=${st.skillPoints}`);
      } else {
        record('QA-6', 'FAIL', { diffs, clientRank: st.rank, clientXp: st.skillPoints, sPlayer, mismatches: st.hashMismatches });
      }
    }

    if (!desktopUsable) {
      for (const id of ['QA-B4', 'QA-3', 'QA-B1', 'QA-B1b', 'QA-8', 'QA-4', 'QA-B3']) {
        record(id, 'SKIP', 'Requires visible desktop D3D session (usableDevices=0 or --headless)');
      }
    } else {
      const lp = (await c0.call('state.summary')).result.localPlayerIndex;

      // ---- QA-B4: ESC menu must NOT pause local -connect client ----
      {
        const before = (await c0.call('state.summary')).result;
        await c0.call('key.press', { key: 'ESC' });
        await c0.waitFrames(6);
        const opened = (await c0.call('state.summary')).result;
        await sleep(3000);
        const mid = (await c0.call('state.summary')).result;
        const wins = (await c0.call('ui.windows')).result;
        const hasSaveLoad = wins.windows.some((w) => /QuitMenu\.wnd/i.test(w.name));
        await c0.call('key.press', { key: 'ESC' });
        await c0.waitFrames(6);
        const after = (await c0.call('state.summary')).result;
        const ok = opened.escMenuOpen && !mid.paused && !mid.timeFrozen && mid.logicHz > 0 &&
          mid.clientFrame > before.clientFrame && Math.abs(mid.delayTicks) < 20 && !hasSaveLoad && !after.escMenuOpen;
        record('QA-B4', ok ? 'PASS' : 'FAIL', {
          escOpened: opened.escMenuOpen,
          paused: mid.paused,
          timeFrozen: mid.timeFrozen,
          logicHz: mid.logicHz,
          delayTicks: mid.delayTicks,
          frameDelta: mid.clientFrame - before.clientFrame,
          hasSaveLoad,
          escClosed: !after.escMenuOpen,
        });
      }

      // Locate CC & Dozer
      let myObjs = (await c0.call('objects.list', { owner: lp })).result;
      const cc = myObjs.find((o) => o.template === 'AmericaCommandCenter');
      const dozer = myObjs.find((o) => o.template === 'AmericaVehicleDozer');
      if (!cc || !dozer) throw new Error('Missing starting USA CC or Dozer');

      // ---- QA-3: one ui.click on Dozer -> +1 dozer, -$1000, 1 server ACCEPT ----
      {
        const moneyBefore = (await c0.call('state.summary')).result.money;
        const srvSince = latestIndex((await srv.call('server.accepted', {})).result);
        const dozersBefore = myObjs.filter((o) => o.template === 'AmericaVehicleDozer').length;
        await c0.call('camera.lookAt', { objectId: cc.id });
        await c0.waitFrames(4);
        await c0.call('world.click', { objectId: cc.id, button: 'left' });
        await c0.waitUntil(`selectionContains ${cc.id}`, 5000);
        await c0.waitUntil(`commandBarContext==${cc.id}`, 5000);
        await c0.waitFrames(2);
        const clickRes = await c0.call('ui.click', { commandButton: 'Command_ConstructAmericaDozer' });
        await c0.waitUntil(`money<=${moneyBefore - 1000}`, 8000);
        await sleep(1000);
        const moneyAfter = (await c0.call('state.summary')).result.money;
        const accepted = (await srv.call('server.accepted', { since: srvSince })).result
          .filter((r) => r.accepted && r.msgType === MSG.QUEUE_UNIT_CREATE);
        const cAfter = (await c0.call('objects.list', { owner: lp })).result;
        const ccObj = cAfter.find((o) => o.id === cc.id);
        const dozersNow = cAfter.filter((o) => o.template === 'AmericaVehicleDozer').length;
        const queued = ccObj ? ccObj.queue.length : 0;
        const ok = (moneyBefore - moneyAfter === 1000) && accepted.length === 1 && (dozersNow + queued === dozersBefore + 1);
        record('QA-3', ok ? 'PASS' : 'FAIL', {
          moneyDelta: moneyAfter - moneyBefore,
          acceptedCount: accepted.length,
          dozersBefore, dozersNow, queued,
          hit: clickRes.result.hitTest.window,
        });
      }

      // Build Power Plant, Barracks, and Patriot for QA-B1, QA-B1-empty, QA-B1-hold, QA-B1b, QA-B6b, QA-8, QA-4, QA-B3
      const useAltMouse = detectUseAlternateMouse();
      const orderBtn = useAltMouse ? 'right' : 'left';
      report.useAlternateMouse = useAltMouse;
      console.log(`Mouse mode from Options.ini: useAlternateMouse=${useAltMouse} (orderBtn=${orderBtn})`);

      const runScenario = async (id, fn) => {
        try {
          await fn();
        } catch (err) {
          record(id, 'FAIL', err.message || String(err));
          await cancelPlacement(c0).catch(() => {});
        }
      };

      const ppPlace = await findBuildSpot(c0, dozer, 'Command_ConstructAmericaPowerPlant', cc.pos, useAltMouse);
      if (!ppPlace.ok) {
        record('SETUP-PP', 'FAIL', 'Could not find legal build spot for Power Plant');
      } else {
        let pp = await waitForBuilt(c0, lp, 'AmericaPowerPlant', new Set(), 35000);
        if (pp && !pp.statusNames.includes('UNDER_CONSTRUCTION')) {
          record('QA-B6a', pp.damageState === 'PRISTINE' ? 'PASS' : 'FAIL', {
            template: pp.template, hp: pp.health, maxHp: pp.maxHealth, damageState: pp.damageState,
          });
        } else {
          record('QA-B6a', 'FAIL', { reason: 'Power Plant did not finish building', pp });
        }

        const raxPlace = await findBuildSpot(c0, dozer, 'Command_ConstructAmericaBarracks', cc.pos, useAltMouse);
        let rax = null;
        if (raxPlace.ok) {
          rax = await waitForBuilt(c0, lp, 'AmericaBarracks', new Set(), 35000);
          if (rax && rax.statusNames.includes('UNDER_CONSTRUCTION')) rax = null;
        }

        // Build a Patriot Battery (dynamically resolved from Dozer's command bar) so QA-4 tests real
        // DISABLED_UNDERPOWERED outage + recovery on both client and server.
        let patriot = null;
        let patriotStatus = 'not_attempted';
        try {
          await selectObject(c0, dozer.id, useAltMouse);
          const dcb = (await c0.call('commandBar.get')).result;
          const patBtn = dcb.buttons.find((b) => /Patriot/i.test(b.commandButton || '') && b.enabled);
          if (!patBtn) {
            patriotStatus = 'button_missing_or_disabled';
          } else {
            const beforePowered = new Set((await c0.call('objects.list', { owner: lp, kind: 'POWERED' })).result.map((o) => o.id));
            const patPlace = await findBuildSpot(c0, dozer, patBtn.commandButton, cc.pos, useAltMouse);
            if (!patPlace.ok) {
              patriotStatus = 'place_failed';
            } else {
              // AmericaPatriotBattery BuildTime is 25.0s plus ~10-15s dozer travel; allow up to 65s.
              const pDeadline = Date.now() + 65000;
              let lastCand = null;
              while (Date.now() < pDeadline) {
                const list = (await c0.call('objects.list', { owner: lp, kind: 'POWERED' })).result;
                const cand = list.find((o) => !beforePowered.has(o.id) && /Patriot/i.test(o.template));
                if (cand) lastCand = cand;
                if (cand && !cand.statusNames.includes('UNDER_CONSTRUCTION')) {
                  patriot = cand;
                  patriotStatus = 'built';
                  break;
                }
                await sleep(400);
              }
              if (!patriot) {
                patriotStatus = lastCand
                  ? `timeout_under_construction:${lastCand.health}/${lastCand.maxHealth}`
                  : 'timeout_not_spawned';
              }
            }
          }
        } catch (e) {
          patriotStatus = `error:${e.message}`;
          console.log(`NOTE: Patriot setup skipped: ${e.message}`);
          await cancelPlacement(c0).catch(() => {});
        }

        // Cache exact center of Barracks Ranger button
        let rangerBtn = null;
        if (rax) {
          await selectObject(c0, rax.id, useAltMouse);
          const cb = (await c0.call('commandBar.get')).result;
          rangerBtn = cb.buttons.find((b) => /Ranger/i.test(b.commandButton || '')) || cb.buttons[0];
        }

        // ---- QA-B1: switch CC -> Barracks, click Ranger button at delays 0, 1, 2, 5, 10 ----
        await runScenario('QA-B1', async () => {
          if (!rax || !rangerBtn) throw new Error('Missing Barracks or Ranger button');
          const trials = [];
          let allOk = true;
          for (const delay of [0, 1, 2, 5, 10]) {
            await selectObject(c0, cc.id, useAltMouse);
            await c0.call('camera.lookAt', { objectId: rax.id });
            await c0.waitFrames(3);
            const msgSince = latestIndex((await c0.call('messages.recent', {})).result.emitted);
            const srvSince = latestIndex((await srv.call('server.accepted', {})).result);
            if (delay === 0) {
              await Promise.all([
                c0.call('world.click', { objectId: rax.id, button: 'left' }),
                c0.call('mouse.click', { x: rangerBtn.center.x, y: rangerBtn.center.y, button: 'left' }),
              ]);
            } else {
              await c0.call('world.click', { objectId: rax.id, button: 'left' });
              await c0.waitFrames(delay);
              await c0.call('mouse.click', { x: rangerBtn.center.x, y: rangerBtn.center.y, button: 'left' });
            }
            const hit = (await c0.call('ui.hitTest', { x: rangerBtn.center.x, y: rangerBtn.center.y })).result;
            await c0.waitFrames(6);
            const emitted = (await c0.call('messages.recent', { since: msgSince })).result.emitted.map((m) => m.msgType);
            const accepted = (await srv.call('server.accepted', { since: srvSince })).result
              .filter((r) => r.accepted).map((r) => r.msgType);
            const fellThrough = emitted.includes(MSG.SET_RALLY_POINT) || emitted.includes(MSG.DO_MOVETO);
            const queuedOk = emitted.includes(MSG.QUEUE_UNIT_CREATE);
            // At delay=0 both clicks arrive on the same frame before SelectionTranslator switches context;
            // we assert hitTarget==='ui' and zero fall-through to world, and for delay>=1 also 1001->1047.
            const trialOk = hit.target === 'ui' && !fellThrough && (delay === 0 ? true : queuedOk && accepted.includes(MSG.QUEUE_UNIT_CREATE));
            if (!trialOk) allOk = false;
            trials.push({ delay, hitWin: hit.window, hitTarget: hit.target, emitted, accepted, fellThrough, queuedOk });
          }
          record('QA-B1', allOk ? 'PASS' : 'FAIL', { btnCenter: rangerBtn.center, trials });
        });

        // ---- QA-B1-empty: switch EMPTY selection (CP_COMMAND hidden) -> Barracks, click Ranger at delays 0, 1, 2, 5, 10 ----
        await runScenario('QA-B1-empty', async () => {
          if (!rax || !rangerBtn) throw new Error('Missing Barracks or Ranger button');
          const trials = [];
          let allOk = true;
          for (const delay of [0, 1, 2, 5, 10]) {
            await clearSelection(c0, useAltMouse);
            await c0.call('camera.lookAt', { objectId: rax.id });
            await c0.waitFrames(3);
            const hitEmpty = (await c0.call('ui.hitTest', { x: rangerBtn.center.x, y: rangerBtn.center.y })).result;
            const cbEmpty = (await c0.call('commandBar.get')).result;
            const msgSince = latestIndex((await c0.call('messages.recent', {})).result.emitted);
            const srvSince = latestIndex((await srv.call('server.accepted', {})).result);
            let hitBeforeClick = hitEmpty;
            if (delay === 0) {
              await Promise.all([
                c0.call('world.click', { objectId: rax.id, button: 'left' }),
                c0.call('mouse.click', { x: rangerBtn.center.x, y: rangerBtn.center.y, button: 'left' }),
              ]);
            } else {
              await c0.call('world.click', { objectId: rax.id, button: 'left' });
              await c0.waitFrames(delay);
              hitBeforeClick = (await c0.call('ui.hitTest', { x: rangerBtn.center.x, y: rangerBtn.center.y })).result;
              await c0.call('mouse.click', { x: rangerBtn.center.x, y: rangerBtn.center.y, button: 'left' });
            }
            const hitAfter = (await c0.call('ui.hitTest', { x: rangerBtn.center.x, y: rangerBtn.center.y })).result;
            await c0.waitFrames(6);
            const emitted = (await c0.call('messages.recent', { since: msgSince })).result.emitted.map((m) => m.msgType);
            const accepted = (await srv.call('server.accepted', { since: srvSince })).result
              .filter((r) => r.accepted).map((r) => r.msgType);
            const fellThrough = emitted.includes(MSG.SET_RALLY_POINT) || emitted.includes(MSG.DO_MOVETO);
            const queuedOk = emitted.includes(MSG.QUEUE_UNIT_CREATE);
            const trialOk = hitEmpty.target === 'ui' && hitBeforeClick.target === 'ui' && !fellThrough &&
              (delay <= 1 ? true : queuedOk && accepted.includes(MSG.QUEUE_UNIT_CREATE));
            if (!trialOk) allOk = false;
            trials.push({
              delay,
              emptyCtx: cbEmpty.context,
              emptyHidden: cbEmpty.commandParentHidden,
              hitEmpty: { win: hitEmpty.window, target: hitEmpty.target },
              hitBeforeClick: { win: hitBeforeClick.window, target: hitBeforeClick.target },
              hitAfter: { win: hitAfter.window, target: hitAfter.target },
              emitted, accepted, fellThrough, queuedOk,
            });
          }
          record('QA-B1-empty', allOk ? 'PASS' : 'FAIL', trials);
        });

        // ---- QA-B1-hold: 120 ms held click across snapshot ticks (checks for dropped clicks on markUIDirty) ----
        await runScenario('QA-B1-hold', async () => {
          if (!rax || !rangerBtn) throw new Error('Missing Barracks or Ranger button');
          await selectObject(c0, rax.id, useAltMouse);
          await c0.waitFrames(3);
          const getQueueLen = async () => {
            const rObj = (await c0.call('objects.list', { owner: lp, template: 'AmericaBarracks' })).result.find((o) => o.id === rax.id);
            return rObj ? rObj.queue.length : 0;
          };
          // Cancel excess queued Rangers via ControlBar.wnd:ButtonQueue01 (Zero Hour cancels queued units
          // by left-clicking the build-queue button, emitting MSG_CANCEL_UNIT_CREATE=1048, not by
          // right-clicking ButtonCommand01) so MaxQueueEntries (9) cannot block the 4 held clicks.
          const queueBefore = await getQueueLen();
          let cancelsEmitted = 0;
          const cancelErrors = [];
          for (let c = 0; c < 10; c++) {
            if ((await getQueueLen()) <= 4) break;
            const cancelSince = latestIndex((await c0.call('messages.recent', {})).result.emitted);
            const res = await c0.rawCall('ui.click', { window: 'ControlBar.wnd:ButtonQueue01', button: 'left' });
            if (!res.ok) {
              cancelErrors.push(res.error || 'ui.click failed');
              break;
            }
            await sleep(300);
            const cEmitted = (await c0.call('messages.recent', { since: cancelSince })).result.emitted.map((m) => m.msgType);
            if (cEmitted.includes(MSG.CANCEL_UNIT_CREATE)) cancelsEmitted++;
          }
          const queueAfter = await getQueueLen();
          let okCount = 0;
          const details = [];
          for (let i = 0; i < 4; i++) {
            const msgSince = latestIndex((await c0.call('messages.recent', {})).result.emitted);
            await c0.call('mouse.click', { x: rangerBtn.center.x, y: rangerBtn.center.y, button: 'left', holdMs: 120 });
            await sleep(220);
            const emitted = (await c0.call('messages.recent', { since: msgSince })).result.emitted.map((m) => m.msgType);
            const queued = emitted.includes(MSG.QUEUE_UNIT_CREATE);
            if (queued) okCount++;
            details.push({ i, emitted, queued });
          }
          record('QA-B1-hold', okCount === 4 ? 'PASS' : 'FAIL', {
            okCount, total: 4, queueBefore, queueAfter, cancelsEmitted, cancelErrors, details,
          });
        });

        // ---- QA-8: rally point (respects UseAlternateMouse: left in classic, right in alt) ----
        await runScenario('QA-8', async () => {
          if (!rax) throw new Error('Missing Barracks');
          await selectObject(c0, rax.id, useAltMouse);
          const candidateOffsets = [[0, 120], [120, 0], [-120, 0], [0, -120], [100, 100]];
          let rallyPoint = null;
          let texts = [];
          let evas = [];
          let accepted1043 = false;
          for (const [dx, dy] of candidateOffsets) {
            const tx = rax.pos.x + dx, ty = rax.pos.y + dy, tz = rax.pos.z;
            await c0.call('camera.lookAt', { x: tx, y: ty, z: tz });
            await c0.waitFrames(2);
            const txtSince = latestIndex((await c0.call('text.recent', {})).result);
            const evaSince = latestIndex((await c0.call('eva.recent', {})).result);
            const srvSince = latestIndex((await srv.call('server.accepted', {})).result);
            const clickRes = await c0.rawCall('world.click', { x: tx, y: ty, z: tz, button: orderBtn });
            if (!clickRes.ok || clickRes.result.hitTest.target !== 'world') continue;
            await sleep(600);
            const acc = (await srv.call('server.accepted', { since: srvSince })).result;
            accepted1043 = acc.some((r) => r.accepted && r.msgType === MSG.SET_RALLY_POINT);
            const raxNow = (await c0.call('objects.list', { owner: lp, template: 'AmericaBarracks' })).result.find((o) => o.id === rax.id);
            rallyPoint = raxNow ? raxNow.rallyPoint : null;
            texts = (await c0.call('text.recent', { since: txtSince })).result.map((t) => t.text);
            evas = (await c0.call('eva.recent', { since: evaSince })).result.map((e) => e.text);
            if (rallyPoint) break;
          }
          const hasMsg = [...texts, ...evas].some((s) => /rally/i.test(s));
          const ok = !!rallyPoint && accepted1043 && hasMsg;
          record('QA-8', ok ? 'PASS' : 'FAIL', { orderBtn, accepted1043, rallyPoint, texts, evas });
        });

        // ---- QA-B1b & QA-B6b: dozer -> build button, invalid placement -> cancel cleanly, Power Plant -> Sell ----
        await runScenario('QA-B1b', async () => {
          // Dozer -> build button
          const msgSince1 = latestIndex((await c0.call('messages.recent', {})).result.emitted);
          await selectObject(c0, dozer.id, useAltMouse);
          await c0.waitFrames(1);
          await c0.call('ui.click', { commandButton: 'Command_ConstructAmericaPowerPlant' });
          await c0.waitFrames(3);
          const stBuild = (await c0.call('state.summary')).result;
          const emitted1 = (await c0.call('messages.recent', { since: msgSince1 })).result.emitted.map((m) => m.msgType);
          const buildBtnOk = stBuild.pendingPlace === 'AmericaPowerPlant' && !emitted1.includes(MSG.DO_MOVETO);

          // QA-B6b: click directly on CC (invalid placement -> obstacles in the way), move off, then cancel in viewport center.
          const txtSince = latestIndex((await c0.call('text.recent', {})).result);
          await c0.call('camera.lookAt', { objectId: cc.id });
          await c0.waitFrames(2);
          await c0.rawCall('world.click', { objectId: cc.id, button: 'left' });
          await c0.waitFrames(4);
          const badTexts = (await c0.call('text.recent', { since: txtSince })).result.map((t) => t.text);
          await c0.call('mouse.move', { x: 640, y: 200 });
          await c0.waitFrames(6);
          const cancelled = await cancelPlacement(c0);
          const gotObstacleMsg = badTexts.some((t) => /obstacle|cannot build|can't build|blocked|build there/i.test(t));
          record('QA-B6b', (gotObstacleMsg && cancelled) ? 'PASS' : 'FAIL', {
            badTexts, cancelled, note: 'State/cancel verified (red bib GPU decal clearing fix also active on every net snapshot frame)',
          });

          // Power Plant -> Sell (sets up low power for QA-4)
          let sellOk = false;
          let emitted2 = [];
          if (pp) {
            const msgSince2 = latestIndex((await c0.call('messages.recent', {})).result.emitted);
            await selectObject(c0, pp.id, useAltMouse);
            await c0.waitFrames(1);
            await c0.call('ui.click', { commandButton: 'Command_Sell' });
            await c0.waitFrames(8);
            emitted2 = (await c0.call('messages.recent', { since: msgSince2 })).result.emitted.map((m) => m.msgType);
            sellOk = emitted2.includes(MSG.SELL);
          }
          record('QA-B1b', (buildBtnOk && sellOk) ? 'PASS' : 'FAIL', {
            buildBtnOk, pendingPlace: stBuild.pendingPlace, emittedBuild: emitted1,
            cancelled, sellOk, emittedSell: emitted2,
          });
        });

        // ---- QA-4: power plant sold -> power drops to 0 & Patriot DISABLED_UNDERPOWERED on both peers; rebuild -> recovers ----
        await runScenario('QA-4', async () => {
          if (!patriot) {
            const late = (await c0.call('objects.list', { owner: lp, kind: 'POWERED' })).result
              .find((o) => /Patriot/i.test(o.template) && !o.statusNames.includes('UNDER_CONSTRUCTION'));
            if (late) {
              patriot = late;
              patriotStatus = 'built_late';
            }
          }
          // Wait for sold Power Plant to finish selling/dropping power to 0
          const lowDeadline = Date.now() + 10000;
          let stLow = null;
          let cPatLow = null;
          let sPatLow = null;
          while (Date.now() < lowDeadline) {
            stLow = (await c0.call('state.summary')).result;
            if (patriot) {
              cPatLow = (await c0.call('objects.list', { owner: lp, template: patriot.template })).result.find((o) => o.id === patriot.id);
              sPatLow = (await srv.call('server.objects', { owner: lp, template: patriot.template })).result.find((o) => o.id === patriot.id);
            }
            const powerZero = stLow.powerProduced === 0;
            const bothDown = !patriot || (cPatLow && cPatLow.disabledNames.includes('DISABLED_UNDERPOWERED') && sPatLow && sPatLow.disabledNames.includes('DISABLED_UNDERPOWERED'));
            if (powerZero && bothDown) break;
            await sleep(400);
          }
          const outageOk = stLow && stLow.powerProduced === 0 &&
            (!patriot || (cPatLow && cPatLow.disabledNames.includes('DISABLED_UNDERPOWERED') && sPatLow && sPatLow.disabledNames.includes('DISABLED_UNDERPOWERED')));

          // Rebuild Power Plant and confirm recovery, then sell again so QA-B3 has Patriot locked.
          let recoverOk = !patriot;
          let pp2 = null;
          if (patriot) {
            const existingPPs = new Set((await c0.call('objects.list', { owner: lp, template: 'AmericaPowerPlant' })).result.map((o) => o.id));
            const rebuild = await findBuildSpot(c0, dozer, 'Command_ConstructAmericaPowerPlant', cc.pos, useAltMouse);
            if (rebuild.ok) {
              pp2 = await waitForBuilt(c0, lp, 'AmericaPowerPlant', existingPPs, 45000);
              const recDeadline = Date.now() + 5000;
              while (Date.now() < recDeadline) {
                const cP = (await c0.call('objects.list', { owner: lp, template: patriot.template })).result.find((o) => o.id === patriot.id);
                const sP = (await srv.call('server.objects', { owner: lp, template: patriot.template })).result.find((o) => o.id === patriot.id);
                if (cP && sP && !cP.disabledNames.includes('DISABLED_UNDERPOWERED') && !sP.disabledNames.includes('DISABLED_UNDERPOWERED')) {
                  recoverOk = true;
                  break;
                }
                await sleep(300);
              }
            }
          }
          record('QA-4', (!!patriot && outageOk && recoverOk) ? 'PASS' : 'FAIL', {
            patriotBuilt: !!patriot,
            patriotStatus,
            powerProducedLow: stLow ? stLow.powerProduced : null,
            powerConsumedLow: stLow ? stLow.powerConsumed : null,
            clientDisabledLow: cPatLow ? cPatLow.disabledNames : null,
            serverDisabledLow: sPatLow ? sPatLow.disabledNames : null,
            outageOk,
            recoverOk,
          });
          // Sell rebuilt power plant so QA-B3 tests locked Patriot hotkey M with 0 power plants.
          if (pp2) {
            await selectObject(c0, pp2.id, useAltMouse).catch(() => {});
            await c0.call('ui.click', { commandButton: 'Command_Sell' }).catch(() => {});
            const sellDeadline = Date.now() + 8000;
            while (Date.now() < sellDeadline) {
              const st = (await c0.call('state.summary')).result;
              if (st.powerProduced === 0) break;
              await sleep(300);
            }
          }
        });

        // ---- QA-B3: reactor sold, select dozer, key.press M 20x -> render.stats.presented keeps increasing ----
        await runScenario('QA-B3', async () => {
          await selectObject(c0, dozer.id, useAltMouse);
          const cb = (await c0.call('commandBar.get')).result;
          const patBtn = cb.buttons.find((b) => /Patriot/i.test(b.commandButton || ''));
          const rBefore = (await c0.call('render.stats')).result;
          for (let i = 0; i < 20; i++) {
            await c0.call('key.press', { key: 'M' });
            await c0.waitFrames(3);
          }
          await sleep(500);
          const rAfter = (await c0.call('render.stats')).result;
          const delta = rAfter.presented - rBefore.presented;
          const failDelta = rAfter.beginRenderFailures - rBefore.beginRenderFailures;
          const ok = delta > 20 && failDelta === 0 && !rAfter.deviceLost && rAfter.couldRender;
          record('QA-B3', ok ? 'PASS' : 'FAIL', {
            patriotBtn: patBtn ? { name: patBtn.commandButton, enabled: patBtn.enabled, availability: patBtn.availability } : null,
            presentedBefore: rBefore.presented,
            presentedAfter: rAfter.presented,
            delta,
            beginRenderFailuresDelta: failDelta,
            coopLevel: rAfter.coopLevel,
            deviceLost: rAfter.deviceLost,
            d3d8Module: rAfter.d3d8Module,
            thirdPartyD3d8: rAfter.thirdPartyD3d8,
          });
        });
      }
    }
  } catch (err) {
    record('FATAL', 'FAIL', err.stack || err.message);
  } finally {
    if (c0) c0.close();
    if (srv) srv.close();
    await Promise.all(procs.map((p) => killProc(p, 1500)));
    fs.writeFileSync(path.join(outDir, 'report.json'), JSON.stringify(report, null, 2));
    console.log(`\nReport written to ${path.join(outDir, 'report.json')}`);
  }

  const fails = report.results.filter((r) => r.status === 'FAIL');
  const skips = report.results.filter((r) => r.status === 'SKIP');
  console.log(`Summary: ${report.results.length - fails.length - skips.length} PASS, ${skips.length} SKIP, ${fails.length} FAIL`);
  process.exit(fails.length > 0 ? 1 : 0);
}

main().catch((e) => {
  console.error(e);
  process.exit(1);
});
