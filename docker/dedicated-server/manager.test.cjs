'use strict';

const { test } = require('node:test');
const assert = require('node:assert/strict');
const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const { createManager, validateMapName, validatePlayers } = require('./manager.js');

function reqJson(port, method, urlPath, headers = {}, body = null) {
  return new Promise((resolve, reject) => {
    const payload = body !== null ? JSON.stringify(body) : null;
    const req = http.request({
      hostname: '127.0.0.1',
      port,
      path: urlPath,
      method,
      headers: {
        ...(payload ? { 'Content-Type': 'application/json', 'Content-Length': Buffer.byteLength(payload) } : {}),
        ...headers,
      },
    }, res => {
      let raw = '';
      res.on('data', c => { raw += c; });
      res.on('end', () => {
        let json = null;
        try { json = JSON.parse(raw); } catch (_) {}
        resolve({ status: res.statusCode, raw, json });
      });
    });
    req.on('error', reject);
    if (payload) req.write(payload);
    req.end();
  });
}

test('input validation rejects traversal, shell chars, bad players', () => {
  assert.equal(validateMapName('Tournament Desert'), 'Tournament Desert');
  assert.equal(validateMapName('maps\\armoredfury\\armoredfury.map'), 'maps\\armoredfury\\armoredfury.map');
  for (const bad of ['', '../secret', 'C:\\evil.map', 'map;rm -rf /', 'map"quote']) {
    assert.throws(() => validateMapName(bad));
  }
  const ok = validatePlayers(['human:usa@1', 'human:china_nuke@1', 'ai_hard:gla_demo@2']);
  assert.equal(ok.humanSlots, 2);
  assert.equal(ok.csv, 'human:usa@1,human:china_nuke@1,ai_hard:gla_demo@2');
  assert.throws(() => validatePlayers(['ai_hard:usa@1', 'ai_hard:china@2'])); // 0 humans
  assert.throws(() => validatePlayers(['human:usa@1'])); // < 2 slots
  assert.throws(() => validatePlayers(['human:invalidfaction@1', 'ai_hard:usa@2']));
});

test('public status, auth gates, and live generalszh.exe start/waiting/stop lifecycle', async () => {
  const root = path.resolve(__dirname, '../..');
  const binDir = path.join(root, 'build/win32-netcode/GeneralsMD/Release');
  const steamDir = require(path.join(root, 'match.json')).gameDir;
  const tmpLogs = fs.mkdtempSync(path.join(os.tmpdir(), 'zh-mgr-test-'));

  const mgr = createManager({
    serverName: 'UnitTest VDS',
    publicHost: '203.0.113.10',
    gamePort: 18940,
    statusPort: 0, // ephemeral TCP port
    bindHost: '127.0.0.1',
    adminToken: 'super-secret-test-token',
    binDir,
    dataDir: steamDir,
    modsDir: path.join(tmpLogs, 'mods'),
    logsDir: tmpLogs,
    useWine: false,
    autoStart: false,
  });

  try {
    const addr = await mgr.listen();
    const port = addr.port;

    // 1. Public endpoints work without auth
    const health = await reqJson(port, 'GET', '/health');
    assert.equal(health.status, 200);
    assert.equal(health.json.ok, true);
    assert.equal(health.json.protocol, 13);

    const status = await reqJson(port, 'GET', '/status');
    assert.equal(status.status, 200);
    assert.equal(status.json.online, true);
    assert.equal(status.json.protocol, 13);
    assert.equal(status.json.state, 'idle');
    assert.equal(status.json.dataReady, true);
    assert.equal(status.json.gamePort, 18940);

    const html = await reqJson(port, 'GET', '/');
    assert.equal(html.status, 200);
    assert.match(html.raw, /UnitTest VDS/);
    assert.match(html.raw, /203\.0\.113\.10:18940/);

    const maps = await reqJson(port, 'GET', '/maps');
    assert.equal(maps.status, 200);
    assert.ok(maps.json.maps.length > 20, 'Expected MapCache.ini maps from MapsZH.big');

    // 2. Admin endpoints reject missing or wrong token
    const noAuth = await reqJson(port, 'POST', '/match/start', {}, { map: 'Tournament Desert' });
    assert.equal(noAuth.status, 401);
    const badAuth = await reqJson(port, 'POST', '/match/start', { 'X-Admin-Token': 'wrong' }, { map: 'Tournament Desert' });
    assert.equal(badAuth.status, 401);

    // 3. Admin starts a real generalszh.exe -dedicated lobby and sees state transition to 'waiting'
    const startRes = await reqJson(port, 'POST', '/match/start', { 'X-Admin-Token': 'super-secret-test-token' }, {
      map: 'Tournament Desert',
      players: ['human:usa@1', 'ai_hard:china@2'],
      seed: 42,
      startTimeout: 60,
    });
    assert.equal(startRes.status, 200);
    assert.ok(startRes.json.match && startRes.json.match.humanSlots === 1);

    // Wait up to 10s for dedicated server to print 'Waiting for 1 human player(s)'
    let waiting = false;
    const deadline = Date.now() + 10000;
    while (Date.now() < deadline) {
      const s = await reqJson(port, 'GET', '/status');
      if (s.json.state === 'waiting') { waiting = true; break; }
      await new Promise(r => setTimeout(r, 200));
    }
    assert.equal(waiting, true, 'Dedicated server should reach waiting state');

    // Starting a second match without force=true must return 409 Conflict
    const dup = await reqJson(port, 'POST', '/match/start', { Authorization: 'Bearer super-secret-test-token' }, {
      map: 'Tournament Desert',
      players: ['human:usa@1', 'ai_hard:china@2'],
    });
    assert.equal(dup.status, 409);

    // Logs endpoint returns live server output
    const logs = await reqJson(port, 'GET', '/logs?tail=50', { 'X-Admin-Token': 'super-secret-test-token' });
    assert.equal(logs.status, 200);
    assert.ok(logs.json.lines.some(l => l.includes('protocol=v13')));

    // Stop match cleanly -> state returns to idle
    const stopRes = await reqJson(port, 'POST', '/match/stop', { 'X-Admin-Token': 'super-secret-test-token' });
    assert.equal(stopRes.status, 200);
    assert.equal(stopRes.json.state, 'idle');
  } finally {
    await mgr.close();
    fs.rmSync(tmpLogs, { recursive: true, force: true });
  }
});

test('authoritative lobby: player claim/faction/ready, admin config/kick/start, stale cleanup', async () => {
  const root = path.resolve(__dirname, '../..');
  const binDir = path.join(root, 'build/win32-netcode/GeneralsMD/Release');
  const steamDir = require(path.join(root, 'match.json')).gameDir;
  const tmpLogs = fs.mkdtempSync(path.join(os.tmpdir(), 'zh-lobby-test-'));

  const mgr = createManager({
    serverName: 'LobbyTest VDS',
    gamePort: 18941,
    statusPort: 0,
    bindHost: '127.0.0.1',
    adminToken: 'admin-xyz',
    binDir,
    dataDir: steamDir,
    modsDir: path.join(tmpLogs, 'mods'),
    logsDir: tmpLogs,
    useWine: false,
    autoStart: false,
    defaultMap: 'Twilight Flame',
    defaultPlayers: 'human:usa@1,human:china@1,ai_hard:gla@2',
    lobbyTimeoutMs: 400,
  });

  try {
    const { port } = await mgr.listen();

    // Regular player checks status without token -> isAdmin=false, sees 3 lobby slots
    const stPlayer = await reqJson(port, 'GET', '/status?clientId=friend01');
    assert.equal(stPlayer.status, 200);
    assert.equal(stPlayer.json.isAdmin, false);
    assert.equal(stPlayer.json.lobby.slots.length, 3);

    // Admin checks status with token -> isAdmin=true
    const stAdmin = await reqJson(port, 'GET', '/status', { 'X-Admin-Token': 'admin-xyz' });
    assert.equal(stAdmin.json.isAdmin, true);

    // Regular player cannot edit lobby config or start match (401)
    assert.equal((await reqJson(port, 'POST', '/lobby/config', {}, { map: 'Tournament Desert' })).status, 401);
    assert.equal((await reqJson(port, 'POST', '/lobby/start', {}, {})).status, 401);

    // Regular player claims slot 1, picks faction + ready (NO admin token!)
    const claim = await reqJson(port, 'POST', '/lobby/claim', {}, { clientId: 'friend01', playerName: 'Alex', slotIndex: 1 });
    assert.equal(claim.status, 200);
    assert.equal(claim.json.lobby.slots[1].playerName, 'Alex');
    assert.equal(claim.json.lobby.slots[1].ready, false);

    // Second player cannot steal slot 1 (409), claims slot 0 instead
    const steal = await reqJson(port, 'POST', '/lobby/claim', {}, { clientId: 'alice001', playerName: 'Alice', slotIndex: 1 });
    assert.equal(steal.status, 409);
    const claim0 = await reqJson(port, 'POST', '/lobby/claim', { 'X-Admin-Token': 'admin-xyz' }, { clientId: 'alice001', playerName: 'Alice', slotIndex: 0 });
    assert.equal(claim0.status, 200);
    assert.equal(claim0.json.isAdmin, true);

    // Friend changes own faction to china_nuke and marks Ready
    const upd = await reqJson(port, 'POST', '/lobby/player', {}, { clientId: 'friend01', faction: 'china_nuke', team: 1, ready: true });
    assert.equal(upd.status, 200);
    assert.equal(upd.json.lobby.slots[1].faction, 'china_nuke');
    assert.equal(upd.json.lobby.slots[1].ready, true);

    // Admin updates map to Tournament Desert and converts slot 1 to AI while keeping Alice in slot 0
    const cfgRes = await reqJson(port, 'POST', '/lobby/config', { 'X-Admin-Token': 'admin-xyz' }, {
      map: 'Tournament Desert',
      seed: 77,
      slots: [
        { role: 'human', faction: 'usa_airforce', team: 1 },
        { role: 'ai_hard', faction: 'gla_demo', team: 2 },
      ],
    });
    assert.equal(cfgRes.status, 200);
    assert.equal(cfgRes.json.lobby.map, 'Tournament Desert');
    assert.equal(cfgRes.json.lobby.slots.length, 2);
    assert.equal(cfgRes.json.lobby.slots[0].playerName, 'Alice'); // preserved!

    // Admin starts match straight from lobby state
    const startRes = await reqJson(port, 'POST', '/lobby/start', { 'X-Admin-Token': 'admin-xyz' }, { startTimeout: 60 });
    assert.equal(startRes.status, 200);
    assert.equal(startRes.json.matchId, 1);
    assert.deepEqual(startRes.json.match.players, ['human:usa_airforce@1', 'ai_hard:gla_demo@2']);

    let waiting = false;
    const deadline = Date.now() + 10000;
    while (Date.now() < deadline) {
      const s = await reqJson(port, 'GET', '/status?clientId=alice001');
      if (s.json.state === 'waiting') { waiting = true; break; }
      await new Promise(r => setTimeout(r, 200));
    }
    assert.equal(waiting, true);

    // Stop match -> returns to idle lobby with Alice still in slot 0 (ready=false)
    await reqJson(port, 'POST', '/match/stop', { 'X-Admin-Token': 'admin-xyz' });
    const afterStop = await reqJson(port, 'GET', '/status');
    assert.equal(afterStop.json.state, 'idle');
    assert.equal(afterStop.json.lobby.slots[0].playerName, 'Alice');
    assert.equal(afterStop.json.lobby.slots[0].ready, false);

    // Stale player auto-releases after lobbyTimeoutMs (400ms)
    await new Promise(r => setTimeout(r, 500));
    const reaped = await reqJson(port, 'GET', '/status');
    assert.equal(reaped.json.lobby.slots[0].playerName, '');
  } finally {
    await mgr.close();
    fs.rmSync(tmpLogs, { recursive: true, force: true });
  }
});
