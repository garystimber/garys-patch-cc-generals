'use strict';

// Zero-dependency always-on manager & public status API for Zero Hour headless dedicated server.
// Runs inside Debian Bookworm amd64 Docker (spawning generalszh.exe via wine) or directly on Windows for local tests.

const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const crypto = require('node:crypto');
const { spawn } = require('node:child_process');

const PROTOCOL_VERSION = 13;
const MAX_LOG_LINES = 500;
const MAX_BODY_BYTES = 32 * 1024;
const DEFAULT_LOBBY_TIMEOUT_MS = 45 * 1000;

const FACTION_CANON = {
  usa: 'usa', america: 'usa',
  usa_superweapon: 'usa_superweapon', superweapon: 'usa_superweapon', swg: 'usa_superweapon',
  usa_laser: 'usa_laser', laser: 'usa_laser',
  usa_airforce: 'usa_airforce', airforce: 'usa_airforce', afg: 'usa_airforce',
  china: 'china',
  china_tank: 'china_tank', tank: 'china_tank',
  china_infantry: 'china_infantry', infantry: 'china_infantry', inf: 'china_infantry',
  china_nuke: 'china_nuke', nuke: 'china_nuke',
  gla: 'gla',
  gla_toxin: 'gla_toxin', toxin: 'gla_toxin', tox: 'gla_toxin',
  gla_demo: 'gla_demo', demolition: 'gla_demo', demo: 'gla_demo',
  gla_stealth: 'gla_stealth', stealth: 'gla_stealth',
  random: "random", rnd: "random",
};
const VALID_FACTIONS = new Set(Object.keys(FACTION_CANON));
const ROLE_CANON = {
  human: 'human',
  ai_easy: 'ai_easy', easy: 'ai_easy',
  ai_medium: 'ai_medium', medium: 'ai_medium', med: 'ai_medium',
  ai_hard: 'ai_hard', hard: 'ai_hard',
};
const VALID_ROLES = new Set(Object.keys(ROLE_CANON));

function normalizeRole(r) {
  const k = String(r ?? '').trim().toLowerCase();
  if (!ROLE_CANON[k]) throw new Error(`invalid role "${r}"`);
  return ROLE_CANON[k];
}

function normalizeFaction(f) {
  const k = String(f ?? '').trim().toLowerCase();
  if (!FACTION_CANON[k]) throw new Error(`invalid faction "${f}"`);
  return FACTION_CANON[k];
}

function normalizeTeam(t) {
  const n = Number(t);
  if (!Number.isInteger(n) || n < 0 || n > 4) throw new Error(`invalid team "${t}" (expected 0..4)`);
  return n;
}

function sanitizeClientId(id) {
  const s = String(id ?? '').trim();
  if (!/^[a-zA-Z0-9_-]{3,48}$/.test(s)) throw new Error('invalid clientId (expected 3..48 alphanumeric/_/- chars)');
  return s;
}

function sanitizePlayerName(name) {
  const s = String(name ?? '').replace(/[\r\n\0\t"\\]/g, '').trim().slice(0, 24);
  return s || 'Player';
}

function parseSlotSpec(spec, index) {
  const m = String(spec).trim().match(/^([a-zA-Z_]+):([a-zA-Z_]+)(?:@([0-4]))?$/);
  if (!m) throw new Error(`invalid player spec "${spec}"`);
  const role = normalizeRole(m[1]);
  const faction = normalizeFaction(m[2]);
  const team = m[3] !== undefined ? normalizeTeam(m[3]) : 0;
  return {
    index,
    role,
    faction,
    team,
    clientId: '',
    playerName: '',
    ready: role !== 'human',
    lastSeenMs: 0,
  };
}

function slotToSpec(slot) {
  return slot.team > 0 ? `${slot.role}:${slot.faction}@${slot.team}` : `${slot.role}:${slot.faction}`;
}

function parseBool(v, fallback = false) {
  if (typeof v === 'boolean') return v;
  if (v === undefined || v === null || v === '') return fallback;
  return ['1', 'true', 'yes', 'on'].includes(String(v).trim().toLowerCase());
}

function timingSafeTokenEqual(provided, expected) {
  if (!expected || !provided) return false;
  const a = Buffer.from(String(provided), 'utf8');
  const b = Buffer.from(String(expected), 'utf8');
  if (a.length !== b.length) return false;
  return crypto.timingSafeEqual(a, b);
}

function validateMapName(map) {
  if (typeof map !== 'string') throw new Error('map must be a string');
  const trimmed = map.trim();
  if (!trimmed || trimmed.length > 200) throw new Error('map name is empty or too long');
  if (trimmed.includes('..') || /[\r\n\0"`$|;&<>]/.test(trimmed)) {
    throw new Error('map contains disallowed characters');
  }
  if (/^[a-zA-Z]:/.test(trimmed) || trimmed.startsWith('/') || trimmed.startsWith('\\')) {
    throw new Error('map must not be an absolute path');
  }
  return trimmed;
}

function validatePlayers(playersInput) {
  const list = Array.isArray(playersInput)
    ? playersInput.map(s => String(s).trim()).filter(Boolean)
    : typeof playersInput === 'string'
      ? playersInput.split(',').map(s => s.trim()).filter(Boolean)
      : [];
  if (list.length < 2 || list.length > 8) {
    throw new Error('players must contain between 2 and 8 slots');
  }
  let humanSlots = 0;
  for (const spec of list) {
    const m = spec.match(/^([a-zA-Z_]+):([a-zA-Z_]+)(?:@([1-4]))?$/);
    if (!m) throw new Error(`invalid player spec "${spec}" (expected role:faction[@1..4])`);
    const role = m[1].toLowerCase();
    const faction = m[2].toLowerCase();
    if (!VALID_ROLES.has(role)) throw new Error(`invalid role "${role}" in "${spec}"`);
    if (!VALID_FACTIONS.has(faction)) throw new Error(`invalid faction "${faction}" in "${spec}"`);
    if (role === 'human') humanSlots++;
  }
  if (humanSlots < 1) {
    throw new Error('at least 1 human slot is required');
  }
  return { list, csv: list.join(','), humanSlots };
}

function scanBigMapCache(archivePath) {
  const maps = [];
  if (!fs.existsSync(archivePath)) return maps;
  let fd;
  try {
    fd = fs.openSync(archivePath, 'r');
    const hdr = Buffer.alloc(16);
    if (fs.readSync(fd, hdr, 0, 16, 0) < 16) return maps;
    const magic = hdr.toString('ascii', 0, 4);
    if (magic !== 'BIGF' && magic !== 'BIG4') return maps;
    const count = hdr.readUInt32BE(8);
    const firstOff = hdr.readUInt32BE(12);
    const dirLen = Math.min(Math.max(firstOff - 16, 0), 8 * 1024 * 1024);
    if (dirLen <= 0) return maps;
    const dir = Buffer.alloc(dirLen);
    const got = fs.readSync(fd, dir, 0, dirLen, 16);
    let pos = 0;
    for (let i = 0; i < count && pos + 9 <= got; i++) {
      const off = dir.readUInt32BE(pos);
      const sz = dir.readUInt32BE(pos + 4);
      pos += 8;
      let end = pos;
      while (end < got && dir[end] !== 0) end++;
      const name = dir.toString('latin1', pos, end);
      pos = end + 1;
      if (name.toLowerCase().endsWith('mapcache.ini') && sz > 0 && sz < 8 * 1024 * 1024) {
        const buf = Buffer.alloc(sz);
        fs.readSync(fd, buf, 0, sz, off);
        const text = buf.toString('latin1');
        let curKey = null;
        let isMp = false;
        let numPlayers = 0;
        let displayName = '';
        for (const rawLine of text.split(/\r?\n/)) {
          const line = rawLine.trim();
          if (line.startsWith('MapCache ')) {
            curKey = line.slice(9).trim();
            isMp = false;
            numPlayers = 0;
            displayName = '';
          } else if (curKey) {
            if (line === 'END') {
              if (isMp && numPlayers >= 2) {
                const decoded = curKey.replace(/_([0-9A-Fa-f]{2})/g, (_, h) => String.fromCharCode(parseInt(h, 16)));
                const baseName = path.basename(decoded, path.extname(decoded));
                maps.push({
                  path: decoded.replace(/\//g, '\\'),
                  name: displayName || baseName,
                  players: numPlayers,
                });
              }
              curKey = null;
            } else if (/^isMultiplayer\s*=\s*yes/i.test(line)) {
              isMp = true;
            } else if (/^numPlayers\s*=/i.test(line)) {
              numPlayers = parseInt(line.split('=')[1], 10) || 0;
            } else if (/^displayName\s*=/i.test(line)) {
              const m = line.match(/displayName\s*=\s*(?:\$[A-Za-z0-9_]+:)?(.+)/i);
              if (m) displayName = m[1].trim().replace(/^"|"$/g, '');
            }
          }
        }
      }
    }
  } catch (_) {
    // Non-fatal: fallback to empty list
  } finally {
    if (fd !== undefined) {
      try { fs.closeSync(fd); } catch (_) {}
    }
  }
  return maps;
}

function listAvailableMods(modsDir) {
  if (!modsDir || !fs.existsSync(modsDir)) return [];
  const mods = [];
  for (const entry of fs.readdirSync(modsDir, { withFileTypes: true })) {
    if (entry.name.startsWith('.')) continue;
    const full = path.join(modsDir, entry.name);
    let isDir = entry.isDirectory();
    if (!isDir && entry.isSymbolicLink()) {
      try { isDir = fs.statSync(full).isDirectory(); } catch (_) { isDir = false; }
    }
    if (!isDir) continue;
    const files = fs.readdirSync(full).filter(f => /\.(big|gib)$/i.test(f));
    if (files.length > 0) {
      mods.push({ name: entry.name, archives: files.length });
    }
  }
  mods.sort((a, b) => a.name.localeCompare(b.name));
  return mods;
}

function escapeHtml(s) {
  return String(s ?? '')
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;');
}

function createManager(opts = {}) {
  const isWin = process.platform === 'win32';
  const cfg = {
    serverName: opts.serverName ?? process.env.SERVER_NAME ?? 'Zero Hour Dedicated Server',
    publicHost: opts.publicHost ?? process.env.PUBLIC_HOST ?? '',
    gamePort: Number(opts.gamePort ?? process.env.GAME_PORT ?? 8088),
    statusPort: Number(opts.statusPort ?? process.env.STATUS_PORT ?? 8088),
    bindHost: opts.bindHost ?? process.env.BIND_HOST ?? '0.0.0.0',
    adminToken: opts.adminToken ?? process.env.ADMIN_TOKEN ?? '',
    binDir: opts.binDir ?? process.env.ZH_BIN_DIR ?? '/srv/zh/bin',
    dataDir: opts.dataDir ?? process.env.ZH_DATA_DIR ?? '/srv/zh/data',
    modsDir: opts.modsDir ?? process.env.ZH_MODS_DIR ?? '/srv/zh/mods',
    logsDir: opts.logsDir ?? process.env.ZH_LOGS_DIR ?? '/srv/zh/logs',
    useWine: opts.useWine !== undefined ? Boolean(opts.useWine) : !isWin,
    wineBin: opts.wineBin ?? process.env.WINE_BIN ?? 'wine',
    autoStart: parseBool(opts.autoStart ?? process.env.AUTO_START, false),
    defaultMap: opts.defaultMap ?? process.env.DEFAULT_MAP ?? 'Tournament Desert',
    defaultPlayers: opts.defaultPlayers ?? process.env.DEFAULT_PLAYERS ?? 'human:usa@1,human:china@1,ai_hard:gla@2',
    defaultMod: opts.defaultMod ?? process.env.DEFAULT_MOD ?? '',
    defaultSeed: Number(opts.defaultSeed ?? process.env.DEFAULT_SEED ?? 42),
    defaultStartTimeout: Number(opts.defaultStartTimeout ?? process.env.DEFAULT_START_TIMEOUT ?? 900),
    lobbyTimeoutMs: Number(opts.lobbyTimeoutMs ?? process.env.LOBBY_TIMEOUT_MS ?? DEFAULT_LOBBY_TIMEOUT_MS),
  };

  const startedAtMs = Date.now();
  let proc = null;
  let state = 'idle'; // idle | starting | waiting | in_match
  let match = null;
  let matchId = 0;
  let lastExit = null;
  let manualStop = false;
  let autoRestartTimer = null;
  let logLines = [];
  let logStream = null;
  let cachedMaps = new Map();

  // Authoritative Lobby state ruled by the headless server
  const initPlayers = validatePlayers(cfg.defaultPlayers).list;
  const lobby = {
    revision: 1,
    map: validateMapName(cfg.defaultMap),
    mod: String(cfg.defaultMod || '').trim(),
    seed: Number.isInteger(cfg.defaultSeed) ? cfg.defaultSeed : 42,
    allowSpectators: true,
    slots: initPlayers.map((spec, idx) => parseSlotSpec(spec, idx)),
  };

  function pruneStaleLobbyClients() {
    if (state !== 'idle') return;
    const now = Date.now();
    let changed = false;
    for (const s of lobby.slots) {
      if (s.role === 'human' && s.clientId && s.lastSeenMs > 0 && (now - s.lastSeenMs) > cfg.lobbyTimeoutMs) {
        s.clientId = '';
        s.playerName = '';
        s.ready = false;
        s.lastSeenMs = 0;
        changed = true;
      }
    }
    if (changed) lobby.revision++;
  }

  function touchLobbyClient(clientId) {
    if (!clientId) return;
    const now = Date.now();
    for (const s of lobby.slots) {
      if (s.clientId && s.clientId === clientId) {
        s.lastSeenMs = now;
      }
    }
  }

  function serializeLobby() {
    pruneStaleLobbyClients();
    return {
      revision: lobby.revision,
      map: lobby.map,
      mod: lobby.mod,
      seed: lobby.seed,
      allowSpectators: lobby.allowSpectators,
      slots: lobby.slots.map((s, idx) => ({
        index: idx,
        role: s.role,
        faction: s.faction,
        team: s.team,
        clientId: s.clientId || '',
        playerName: s.playerName || '',
        ready: s.role === 'human' ? Boolean(s.ready) : true,
      })),
    };
  }

  function resetLobbyReadyAfterMatch() {
    const now = Date.now();
    for (const s of lobby.slots) {
      if (s.role === 'human') {
        s.ready = false;
        if (s.clientId) s.lastSeenMs = now;
      }
    }
    lobby.revision++;
  }

  function claimLobbySlot({ clientId, playerName, slotIndex }) {
    pruneStaleLobbyClients();
    const cid = sanitizeClientId(clientId);
    const pname = sanitizePlayerName(playerName);
    const idx = Number(slotIndex);
    if (!Number.isInteger(idx) || idx < 0 || idx >= lobby.slots.length) {
      throw Object.assign(new Error(`invalid slotIndex ${slotIndex}`), { statusCode: 400 });
    }
    const target = lobby.slots[idx];
    if (target.role !== 'human') {
      throw Object.assign(new Error(`slot ${idx} is an AI slot`), { statusCode: 409 });
    }
    if (target.clientId && target.clientId !== cid) {
      throw Object.assign(new Error(`slot ${idx} is already taken by ${target.playerName}`), { statusCode: 409 });
    }
    // Release any previous slot held by this client (unless match is running and they already hold a different slot)
    for (const s of lobby.slots) {
      if (s.clientId === cid && s !== target) {
        if (state !== 'idle') {
          throw Object.assign(new Error('cannot switch slots while a match is running'), { statusCode: 409 });
        }
        s.clientId = '';
        s.playerName = '';
        s.ready = false;
        s.lastSeenMs = 0;
      }
    }
    target.clientId = cid;
    target.playerName = pname;
    if (state === 'idle') target.ready = false;
    target.lastSeenMs = Date.now();
    lobby.revision++;
    return getStatus(false);
  }

  function leaveLobbySlot({ clientId }) {
    const cid = sanitizeClientId(clientId);
    let changed = false;
    for (const s of lobby.slots) {
      if (s.clientId === cid) {
        s.clientId = '';
        s.playerName = '';
        s.ready = false;
        s.lastSeenMs = 0;
        changed = true;
      }
    }
    if (changed) lobby.revision++;
    return getStatus(false);
  }

  function updatePlayerLobbySlot({ clientId, faction, team, ready, playerName }) {
    pruneStaleLobbyClients();
    if (state !== 'idle') {
      throw Object.assign(new Error('cannot change lobby choices while match is running'), { statusCode: 409 });
    }
    const cid = sanitizeClientId(clientId);
    const slot = lobby.slots.find(s => s.role === 'human' && s.clientId === cid);
    if (!slot) {
      throw Object.assign(new Error('you must claim a human slot first'), { statusCode: 404 });
    }
    if (faction !== undefined) slot.faction = normalizeFaction(faction);
    if (team !== undefined) slot.team = normalizeTeam(team);
    if (ready !== undefined) slot.ready = Boolean(ready);
    if (playerName !== undefined) slot.playerName = sanitizePlayerName(playerName);
    slot.lastSeenMs = Date.now();
    lobby.revision++;
    return getStatus(false);
  }

  function updateLobbyConfig(body = {}) {
    pruneStaleLobbyClients();
    if (state !== 'idle') {
      throw Object.assign(new Error('stop the running match before editing lobby settings'), { statusCode: 409 });
    }
    if (body.map !== undefined) {
      lobby.map = validateMapName(body.map);
    }
    if (body.mod !== undefined) {
      const m = String(body.mod || '').trim();
      if (m) resolveModDir(m); // validate installed
      const modChanged = m.toLowerCase() !== (lobby.mod || '').toLowerCase();
      lobby.mod = m;
      if (modChanged && body.map === undefined) {
        // Ensure current map exists under the newly selected mod (e.g. switching from Contra back to Vanilla)
        const availMaps = getMaps(m);
        const curLow = (lobby.map || '').toLowerCase();
        const exists = availMaps.some(x => x.path.toLowerCase() === curLow || x.name.toLowerCase() === curLow);
        if (!exists && availMaps.length > 0) {
          lobby.map = 'Twilight Flame';
        }
      }
    }
    if (body.allowSpectators !== undefined) lobby.allowSpectators = Boolean(body.allowSpectators);
    if (body.seed !== undefined) {
      const sd = Number(body.seed);
      if (!Number.isInteger(sd)) throw Object.assign(new Error('seed must be an integer'), { statusCode: 400 });
      lobby.seed = sd;
      lobby.seedFixed = true;
    }
    if (Array.isArray(body.slots)) {
      if (body.slots.length < 2 || body.slots.length > 8) {
        throw Object.assign(new Error('lobby must have between 2 and 8 slots'), { statusCode: 400 });
      }
      const nextSlots = [];
      let humans = 0;
      const prevByClient = new Map();
      for (const ps of lobby.slots) {
        if (ps.clientId) prevByClient.set(ps.clientId, ps);
      }
      for (let i = 0; i < body.slots.length; i++) {
        const raw = body.slots[i] || {};
        const role = normalizeRole(raw.role || 'human');
        const faction = normalizeFaction(raw.faction || 'usa');
        const team = raw.team !== undefined ? normalizeTeam(raw.team) : 1;
        if (role === 'human') humans++;
        let cid = '';
        let pname = '';
        let ready = role !== 'human';
        let lastSeenMs = 0;
        if (role === 'human' && !raw.clearOccupant) {
          const prevSameIdx = lobby.slots[i];
          if (raw.clientId && prevByClient.has(String(raw.clientId))) {
            const p = prevByClient.get(String(raw.clientId));
            cid = p.clientId; pname = p.playerName; ready = p.ready; lastSeenMs = p.lastSeenMs;
          } else if (raw.clientId === undefined && prevSameIdx && prevSameIdx.role === 'human' && prevSameIdx.clientId) {
            cid = prevSameIdx.clientId; pname = prevSameIdx.playerName; ready = prevSameIdx.ready; lastSeenMs = prevSameIdx.lastSeenMs;
          }
        }
        nextSlots.push({ index: i, role, faction, team, clientId: cid, playerName: pname, ready, lastSeenMs });
      }
      if (humans < 1) {
        throw Object.assign(new Error('at least 1 human slot is required'), { statusCode: 400 });
      }
      lobby.slots = nextSlots;
    }
    lobby.revision++;
    return getStatus(true);
  }

  function kickLobbySlot({ slotIndex }) {
    const idx = Number(slotIndex);
    if (!Number.isInteger(idx) || idx < 0 || idx >= lobby.slots.length) {
      throw Object.assign(new Error(`invalid slotIndex ${slotIndex}`), { statusCode: 400 });
    }
    const s = lobby.slots[idx];
    s.clientId = '';
    s.playerName = '';
    s.ready = s.role !== 'human';
    s.lastSeenMs = 0;
    lobby.revision++;
    return getStatus(true);
  }

  function exePath() {
    return path.join(cfg.binDir, 'generalszh.exe');
  }

  function dataStatus() {
    const hasExe = fs.existsSync(exePath());
    const hasIni = fs.existsSync(path.join(cfg.dataDir, 'INIZH.big'));
    const hasMaps = fs.existsSync(path.join(cfg.dataDir, 'MapsZH.big'));
    return { ready: hasExe && hasIni && hasMaps, hasExe, hasIni, hasMaps };
  }

  function appendLog(line) {
    const clean = line.replace(/\r$/, '');
    if (!clean) return;
    logLines.push(clean);
    if (logLines.length > MAX_LOG_LINES) {
      logLines.splice(0, logLines.length - MAX_LOG_LINES);
    }
    if (logStream) {
      try { logStream.write(clean + '\n'); } catch (_) {}
    }
  }

  function parseServerLine(line) {
    if (!match) return;
    if (line.includes('Waiting for ') && line.includes('human player')) {
      state = 'waiting';
    } else if (line.includes('All human slots filled') || line.includes('Broadcast MatchStart')) {
      state = 'in_match';
    }
    const hs = line.match(/Handshake accepted:.*name="([^"]*)"\s*->\s*slot=(\d+)/);
    if (hs) {
      const slotNum = Number(hs[2]);
      match.connectedSlots[slotNum] = hs[1] || `Slot ${slotNum}`;
    }
    const dc = line.match(/Client disconnected:.*slot=(\d+)/);
    if (dc) {
      delete match.connectedSlots[Number(dc[1])];
    }
    const fr = line.match(/\[Dedicated\]\s+Frame\s+(\d+):/);
    if (fr) {
      match.frame = Number(fr[1]);
      if (state !== 'in_match') state = 'in_match';
    }
    const dh = line.match(/dataHash=(0x[0-9A-Fa-f]+)/);
    if (dh) match.dataHash = dh[1];
    const mc = line.match(/mapCRC=(0x[0-9A-Fa-f]+)/);
    if (mc) match.mapCRC = mc[1];
  }

  function isRequestAdmin(req) {
    if (!cfg.adminToken) return false;
    const auth = (req && req.headers && req.headers.authorization) || '';
    const bearer = auth.toLowerCase().startsWith('bearer ') ? auth.slice(7).trim() : '';
    const token = bearer || (req && req.headers && req.headers['x-admin-token']) || '';
    return timingSafeTokenEqual(token, cfg.adminToken);
  }

  function getStatus(isAdmin = false) {
    const mods = listAvailableMods(cfg.modsDir);
    const ds = dataStatus();
    return {
      online: true,
      service: 'zh-dedicated',
      lobbyMode: 'online',
      protocol: PROTOCOL_VERSION,
      serverName: cfg.serverName,
      publicHost: cfg.publicHost || null,
      gamePort: cfg.gamePort,
      statusPort: cfg.statusPort,
      state,
      matchId,
      isAdmin: Boolean(isAdmin),
      dataReady: ds.ready,
      dataChecks: ds,
      adminConfigured: Boolean(cfg.adminToken),
      uptimeSec: Math.floor((Date.now() - startedAtMs) / 1000),
      serverTimeMs: Date.now(),
      availableMods: mods,
      lobby: serializeLobby(),
      match: match ? {
        matchId,
        map: match.map,
        mod: match.mod,
        seed: match.seed,
        players: match.players,
        humanSlots: match.humanSlots,
        connectedHumans: Object.keys(match.connectedSlots).length,
        connectedNames: Object.values(match.connectedSlots),
        connectedSlots: { ...match.connectedSlots },
        frame: match.frame,
        mapCRC: match.mapCRC || null,
        dataHash: match.dataHash || null,
        startedAt: match.startedAt,
      } : null,
      lastExit,
    };
  }

  function getMaps(modName) {
    const key = modName || '__vanilla__';
    if (cachedMaps.has(key)) return cachedMaps.get(key);
    const byPath = new Map();
    for (const m of scanBigMapCache(path.join(cfg.dataDir, 'MapsZH.big'))) {
      byPath.set(m.path.toLowerCase(), m);
    }
    if (modName) {
      const modDir = resolveModDir(modName);
      if (modDir) {
        const files = fs.readdirSync(modDir)
          .filter(f => /\.(big|gib)$/i.test(f))
          .sort((a, b) => b.localeCompare(a));
        for (const f of files) {
          for (const m of scanBigMapCache(path.join(modDir, f))) {
            byPath.set(m.path.toLowerCase(), m);
          }
        }
      }
    }
    const list = [...byPath.values()].sort((a, b) => a.name.localeCompare(b.name));
    cachedMaps.set(key, list);
    return list;
  }

  function resolveModDir(modName) {
    if (!modName) return '';
    const trimmed = String(modName).trim();
    if (!trimmed) return '';
    const available = listAvailableMods(cfg.modsDir);
    const found = available.find(m => m.name.toLowerCase() === trimmed.toLowerCase());
    if (!found) throw new Error(`unknown mod "${trimmed}" (installed: ${available.map(m => m.name).join(', ') || 'none'})`);
    return path.join(cfg.modsDir, found.name);
  }

  async function stopMatch(reason = 'stopped by admin') {
    if (autoRestartTimer) {
      clearTimeout(autoRestartTimer);
      autoRestartTimer = null;
    }
    if (!proc) {
      state = 'idle';
      match = null;
      return { ok: true, wasRunning: false, state };
    }
    manualStop = true;
    const child = proc;
    appendLog(`[Manager] Stopping dedicated server (${reason})...`);
    await new Promise(resolve => {
      let done = false;
      const finish = () => { if (!done) { done = true; resolve(); } };
      child.once('close', finish);
      try { child.kill('SIGTERM'); } catch (_) { finish(); }
      setTimeout(() => {
        if (!done) {
          try { child.kill('SIGKILL'); } catch (_) {}
          setTimeout(finish, 500);
        }
      }, 4000);
    });
    return { ok: true, wasRunning: true, state };
  }

  async function startMatch(params = {}) {
    const ds = dataStatus();
    if (!ds.ready) {
      throw new Error(`server bundle incomplete (hasExe=${ds.hasExe}, hasIni=${ds.hasIni}, hasMaps=${ds.hasMaps})`);
    }
    if (proc) {
      if (params.force) {
        await stopMatch('restarting for new match');
      } else {
        const err = new Error('a match is already running (stop it first or pass force=true)');
        err.statusCode = 409;
        throw err;
      }
    }

    const map = validateMapName(params.map ?? cfg.defaultMap);
    const players = validatePlayers(params.players ?? cfg.defaultPlayers);
    const modName = String(params.mod ?? cfg.defaultMod ?? '').trim();
    const modDir = modName ? resolveModDir(modName) : '';
    const seed = Number.isInteger(Number(params.seed ?? cfg.defaultSeed))
      ? Number(params.seed ?? cfg.defaultSeed)
      : 42;
    const startTimeout = Math.max(30, Math.min(7200, Number(params.startTimeout ?? cfg.defaultStartTimeout) || 900));
    const ticks = Number.isInteger(Number(params.ticks)) && Number(params.ticks) > 0 ? Number(params.ticks) : 0;

    let effectiveLogsDir = cfg.logsDir;
    try {
      fs.mkdirSync(effectiveLogsDir, { recursive: true });
      fs.accessSync(effectiveLogsDir, fs.constants.W_OK);
    } catch (_) {
      effectiveLogsDir = path.join(os.tmpdir(), 'zh-logs');
      try { fs.mkdirSync(effectiveLogsDir, { recursive: true }); } catch (_) {}
    }
    const ts = new Date().toISOString().replace(/[:.]/g, '-');
    const logPath = path.join(effectiveLogsDir, `${ts}-match.log`);
    if (logStream) { try { logStream.end(); } catch (_) {} }
    logLines = [];
    try {
      logStream = fs.createWriteStream(logPath, { flags: 'a' });
      logStream.on('error', () => { logStream = null; });
    } catch (_) {
      logStream = null;
    }

    const gameArgs = [
      '-dedicated',
      '-map', map,
      '-players', players.csv,
      '-seed', String(seed),
      '-port', String(cfg.gamePort),
      '-startTimeout', String(startTimeout),
    ];
    if (ticks > 0) gameArgs.push('-ticks', String(ticks));
    if (modDir) {
      // Under Wine, map Linux path to Z:\... so Win32 FindFirstFile resolves cleanly
      const wireMod = cfg.useWine ? ('Z:' + modDir.replace(/\//g, '\\')) : modDir;
      gameArgs.push('-mod', wireMod);
    }

    const bin = cfg.useWine ? cfg.wineBin : exePath();
    const spawnArgs = cfg.useWine ? [exePath(), ...gameArgs] : gameArgs;

    manualStop = false;
    matchId++;
    state = 'starting';
    match = {
      matchId,
      map,
      mod: modName || '',
      seed,
      players: players.list,
      humanSlots: players.humanSlots,
      connectedSlots: {},
      frame: 0,
      mapCRC: null,
      dataHash: null,
      startedAt: new Date().toISOString(),
      logFile: path.basename(logPath),
    };
    lobby.revision++;

    appendLog(`[Manager] Spawning: ${bin} ${spawnArgs.join(' ')}`);
    const child = spawn(bin, spawnArgs, {
      cwd: cfg.dataDir,
      windowsHide: true,
      env: { ...process.env },
    });
    proc = child;

    let stdoutBuf = '';
    let stderrBuf = '';
    const onData = (isErr) => (chunk) => {
      const text = chunk.toString('utf8');
      if (isErr) stderrBuf += text; else stdoutBuf += text;
      const lines = (isErr ? stderrBuf : stdoutBuf).split('\n');
      const rem = lines.pop();
      if (isErr) stderrBuf = rem; else stdoutBuf = rem;
      for (const l of lines) {
        appendLog(l);
        if (!isErr) parseServerLine(l);
      }
    };
    child.stdout.on('data', onData(false));
    child.stderr.on('data', onData(true));

    child.on('error', (err) => {
      appendLog(`[Manager] Process error: ${err.message}`);
    });

    child.on('close', (code, signal) => {
      if (stdoutBuf) { appendLog(stdoutBuf); parseServerLine(stdoutBuf); }
      if (stderrBuf) { appendLog(stderrBuf); }
      appendLog(`[Manager] Dedicated server exited (code=${code}, signal=${signal || 'none'})`);
      if (logStream) { try { logStream.end(); } catch (_) {} logStream = null; }
      lastExit = {
        at: new Date().toISOString(),
        code,
        signal: signal || null,
        map: match ? match.map : null,
        mod: match ? match.mod : null,
        lastFrame: match ? match.frame : 0,
        manualStop,
      };
      if (proc === child) {
        proc = null;
        state = 'idle';
        match = null;
        resetLobbyReadyAfterMatch();
      }
      if (cfg.autoStart && !manualStop) {
        autoRestartTimer = setTimeout(() => {
          startMatch().catch(e => appendLog(`[Manager] Auto-restart failed: ${e.message}`));
        }, 3000);
      }
    });

    return getStatus(true);
  }

  async function startLobbyMatch(params = {}) {
    pruneStaleLobbyClients();
    const players = lobby.slots.map(slotToSpec);
    return startMatch({
      map: lobby.map,
      mod: lobby.mod,
      // TheSuperHackers @bugfix QA 2026-12-19 fresh seed per match unless an admin fixed one, so Random generals vary
      seed: lobby.seedFixed ? lobby.seed : (1 + Math.floor(Math.random() * 2147483646)),
      players,
      startTimeout: params.startTimeout ?? cfg.defaultStartTimeout,
      force: Boolean(params.force),
      ticks: params.ticks,
    });
  }

  function renderHtmlStatus() {
    const s = getStatus(false);
    const badgeColor = s.state === 'in_match' ? '#22c55e' : s.state === 'waiting' ? '#facc15' : s.state === 'starting' ? '#38bdf8' : '#94a3b8';
    const addr = s.publicHost ? `${s.publicHost}:${s.gamePort}` : `<this-host>:${s.gamePort}`;
    const slotRows = s.lobby.slots.map(sl => {
      const who = sl.role === 'human'
        ? (sl.playerName ? `<b>${escapeHtml(sl.playerName)}</b> ${sl.ready ? '✓ Ready' : '… Waiting'}` : '<i>Open Human Slot</i>')
        : `<code>${escapeHtml(sl.role.toUpperCase())}</code>`;
      return `<tr><td>#${sl.index}</td><td>${who}</td><td>${escapeHtml(sl.faction)}</td><td>${sl.team > 0 ? 'Team ' + sl.team : 'FFA'}</td></tr>`;
    }).join('');
    const matchHtml = s.match
      ? `<p><b>Map:</b> ${escapeHtml(s.match.map)}</p>
         <p><b>Mod:</b> ${escapeHtml(s.match.mod || 'Vanilla Zero Hour')}</p>
         <p><b>Players:</b> ${s.match.connectedHumans}/${s.match.humanSlots} humans connected (${escapeHtml(s.match.connectedNames.join(', ') || 'waiting')})</p>
         <p><b>Frame:</b> ${s.match.frame}</p>`
      : `<p>In Lobby — <b>${escapeHtml(s.lobby.map)}</b> (${escapeHtml(s.lobby.mod || 'Vanilla Zero Hour')})</p>`;
    return `<!doctype html><html><head><meta charset="utf-8"><meta http-equiv="refresh" content="5">
<title>${escapeHtml(s.serverName)}</title>
<style>body{background:#0f141b;color:#e5e7eb;font-family:system-ui,Segoe UI,sans-serif;max-width:720px;margin:40px auto;padding:0 16px}
.card{background:#171e29;border:1px solid #2a3441;border-radius:10px;padding:20px;margin-bottom:16px}
.pill{display:inline-block;padding:4px 10px;border-radius:999px;font-weight:700;font-size:12px;color:#0b0f14;background:${badgeColor}}
table{width:100%;border-collapse:collapse;margin-top:8px}th,td{text-align:left;padding:6px 8px;border-bottom:1px solid #243040;font-size:13px}
code{background:#0b0f14;padding:2px 6px;border-radius:4px;color:#facc15}</style></head>
<body><div class="card"><h2 style="margin-top:0;color:#facc15">${escapeHtml(s.serverName)}</h2>
<p><span class="pill">ONLINE — ${escapeHtml(s.state.toUpperCase())}</span> &nbsp; Protocol v${s.protocol} &nbsp; Uptime: ${s.uptimeSec}s</p>
<p><b>Launcher Address:</b> <code>${escapeHtml(addr)}</code></p>
<p><b>Installed Mods:</b> ${escapeHtml(s.availableMods.map(m => m.name).join(', ') || 'Vanilla only')}</p>
</div><div class="card"><h3 style="margin-top:0">Lobby &amp; Match</h3>${matchHtml}
<table><thead><tr><th>Slot</th><th>Player / Role</th><th>Faction</th><th>Team</th></tr></thead><tbody>${slotRows}</tbody></table>
</div></body></html>`;
  }

  function readJsonBody(req) {
    return new Promise((resolve, reject) => {
      let bytes = 0;
      const chunks = [];
      req.on('data', c => {
        bytes += c.length;
        if (bytes > MAX_BODY_BYTES) {
          reject(Object.assign(new Error('request body too large'), { statusCode: 413 }));
          req.destroy();
          return;
        }
        chunks.push(c);
      });
      req.on('end', () => {
        if (!chunks.length) return resolve({});
        try { resolve(JSON.parse(Buffer.concat(chunks).toString('utf8'))); }
        catch (_) { reject(Object.assign(new Error('invalid JSON body'), { statusCode: 400 })); }
      });
      req.on('error', reject);
    });
  }

  function requireAdmin(req, res) {
    if (!cfg.adminToken) {
      sendJson(res, 503, { error: 'ADMIN_TOKEN is not configured on this server' });
      return false;
    }
    const auth = req.headers.authorization || '';
    const bearer = auth.toLowerCase().startsWith('bearer ') ? auth.slice(7).trim() : '';
    const token = bearer || req.headers['x-admin-token'] || '';
    if (!timingSafeTokenEqual(token, cfg.adminToken)) {
      sendJson(res, 401, { error: 'unauthorized: invalid admin token' });
      return false;
    }
    return true;
  }

  function sendJson(res, code, obj) {
    const body = JSON.stringify(obj);
    res.writeHead(code, {
      'Content-Type': 'application/json; charset=utf-8',
      'Cache-Control': 'no-store',
      'Access-Control-Allow-Origin': '*',
      'Content-Length': Buffer.byteLength(body),
    });
    res.end(body);
  }

  const server = http.createServer(async (req, res) => {
    try {
      const url = new URL(req.url || '/', `http://${req.headers.host || 'localhost'}`);
      const p = url.pathname;

      if (req.method === 'OPTIONS') {
        res.writeHead(204, {
          'Access-Control-Allow-Origin': '*',
          'Access-Control-Allow-Methods': 'GET, POST, OPTIONS',
          'Access-Control-Allow-Headers': 'Content-Type, Authorization, X-Admin-Token',
        });
        return res.end();
      }

      if (req.method === 'GET' && p === '/health') {
        return sendJson(res, 200, { ok: true, protocol: PROTOCOL_VERSION, state });
      }
      if (req.method === 'GET' && p === '/status') {
        const cid = url.searchParams.get('clientId');
        if (cid) touchLobbyClient(cid);
        return sendJson(res, 200, getStatus(isRequestAdmin(req)));
      }
      if (req.method === 'GET' && p === '/lobby') {
        const cid = url.searchParams.get('clientId');
        if (cid) touchLobbyClient(cid);
        return sendJson(res, 200, { isAdmin: isRequestAdmin(req), state, matchId, lobby: serializeLobby() });
      }
      if (req.method === 'GET' && p === '/mods') {
        return sendJson(res, 200, { mods: listAvailableMods(cfg.modsDir) });
      }
      if (req.method === 'GET' && p === '/maps') {
        const modName = url.searchParams.get('mod') || '';
        return sendJson(res, 200, { mod: modName, maps: getMaps(modName) });
      }
      if (req.method === 'GET' && p === '/') {
        const html = renderHtmlStatus();
        res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8', 'Cache-Control': 'no-store' });
        return res.end(html);
      }

      // Public player lobby endpoints (no admin token required)
      if (req.method === 'POST' && p === '/lobby/claim') {
        const body = await readJsonBody(req);
        const st = claimLobbySlot(body);
        st.isAdmin = isRequestAdmin(req);
        return sendJson(res, 200, st);
      }
      if (req.method === 'POST' && p === '/lobby/leave') {
        const body = await readJsonBody(req);
        const st = leaveLobbySlot(body);
        st.isAdmin = isRequestAdmin(req);
        return sendJson(res, 200, st);
      }
      if (req.method === 'POST' && p === '/lobby/player') {
        const body = await readJsonBody(req);
        const st = updatePlayerLobbySlot(body);
        st.isAdmin = isRequestAdmin(req);
        return sendJson(res, 200, st);
      }

      // Admin lobby & match control endpoints
      if (req.method === 'POST' && p === '/lobby/config') {
        if (!requireAdmin(req, res)) return;
        const body = await readJsonBody(req);
        return sendJson(res, 200, updateLobbyConfig(body));
      }
      if (req.method === 'POST' && p === '/lobby/kick') {
        if (!requireAdmin(req, res)) return;
        const body = await readJsonBody(req);
        return sendJson(res, 200, kickLobbySlot(body));
      }
      if (req.method === 'POST' && p === '/lobby/start') {
        if (!requireAdmin(req, res)) return;
        const body = await readJsonBody(req);
        const st = await startLobbyMatch(body);
        return sendJson(res, 200, st);
      }
      if (req.method === 'POST' && p === '/match/start') {
        if (!requireAdmin(req, res)) return;
        const body = await readJsonBody(req);
        const st = await startMatch(body);
        return sendJson(res, 200, st);
      }
      if (req.method === 'POST' && p === '/match/stop') {
        if (!requireAdmin(req, res)) return;
        const r = await stopMatch('stopped via API');
        return sendJson(res, 200, r);
      }
      if (req.method === 'GET' && p === '/logs') {
        if (!requireAdmin(req, res)) return;
        const tail = Math.max(1, Math.min(MAX_LOG_LINES, Number(url.searchParams.get('tail')) || 200));
        return sendJson(res, 200, { lines: logLines.slice(-tail) });
      }

      return sendJson(res, 404, { error: 'not found' });
    } catch (err) {
      const code = err.statusCode || 400;
      return sendJson(res, code, { error: err.message || 'internal error' });
    }
  });

  function listen() {
    return new Promise((resolve, reject) => {
      server.once('error', reject);
      server.listen(cfg.statusPort, cfg.bindHost, () => {
        server.removeListener('error', reject);
        console.log(`[ZH-Manager] Listening on http://${cfg.bindHost}:${cfg.statusPort} (game UDP port ${cfg.gamePort}, protocol v${PROTOCOL_VERSION})`);
        if (cfg.autoStart && dataStatus().ready) {
          startMatch().catch(e => console.error(`[ZH-Manager] AUTO_START failed: ${e.message}`));
        }
        resolve(server.address());
      });
    });
  }

  async function close() {
    await stopMatch('manager shutdown');
    await new Promise(r => server.close(() => r()));
  }

  return { server, listen, close, getStatus, startMatch, stopMatch, getMaps, cfg };
}

if (require.main === module) {
  const mgr = createManager();
  mgr.listen().catch(err => {
    console.error('[ZH-Manager] Fatal startup error:', err);
    process.exit(1);
  });
  const shutdown = () => {
    mgr.close().finally(() => process.exit(0));
  };
  process.on('SIGINT', shutdown);
  process.on('SIGTERM', shutdown);
}

module.exports = { createManager, validateMapName, validatePlayers, scanBigMapCache, listAvailableMods };
