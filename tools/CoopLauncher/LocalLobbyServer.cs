using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;

namespace ZeroHourCoopLauncher
{
    /// <summary>
    /// Built-in zero-UAC HTTP Lobby Server + UDP LAN discovery responder for Local mode.
    /// Implements the exact same authoritative lobby API as docker/dedicated-server/manager.js
    /// so every player who downloads the launcher can host a local lobby as Admin (no Node.js needed).
    /// </summary>
    public sealed class LocalLobbyServer : IDisposable
    {
        public const int DiscoveryPort = 18089;
        public const int ProtocolVersion = 13;

        private static readonly JavaScriptSerializer Ser = new JavaScriptSerializer { MaxJsonLength = 8 * 1024 * 1024 };
        private static readonly HashSet<string> ValidRoles = new HashSet<string>(StringComparer.OrdinalIgnoreCase)
            { "human", "ai_easy", "ai_medium", "ai_hard" };
        private static readonly HashSet<string> ValidFactions = new HashSet<string>(StringComparer.OrdinalIgnoreCase)
        {
            "usa", "usa_superweapon", "usa_laser", "usa_airforce",
            "china", "china_tank", "china_infantry", "china_nuke",
            "gla", "gla_toxin", "gla_demo", "gla_stealth", "random"
        };

        private sealed class InternalSlot
        {
            public string Role = "human";
            public string Faction = "usa";
            public int Team = 1;
            public string ClientId = "";
            public string PlayerName = "";
            public bool Ready = false;
            public int StartPos = 0; // TheSuperHackers @feature QA 2026-12-20 1-based map start spot, 0 = random
            public DateTime LastSeenUtc = DateTime.MinValue;
        }

        private readonly object _lock = new object();
        private readonly string _generalsExe;
        private readonly string _gameDir;
        private readonly List<ModInfo> _localMods;
        private readonly Action<string> _onLog;
        private readonly DateTime _startedUtc = DateTime.UtcNow;

        private TcpListener _tcp;
        private UdpClient _udp;
        private CancellationTokenSource _cts;
        private Process _gameProc;
        private readonly List<string> _logRing = new List<string>();
        private readonly Dictionary<string, List<MapEntry>> _mapCache = new Dictionary<string, List<MapEntry>>(StringComparer.OrdinalIgnoreCase);

        private string _state = "idle"; // idle | starting | waiting | in_match
        private int _matchId = 0;
        private int _revision = 1;
        private string _map = "Twilight Flame";
        private string _mod = "";
        private int _seed = 42;
        // TheSuperHackers @bugfix QA 2026-12-19 A fixed seed made "Random" generals (and spawns) the same every
        // match. Each match gets a fresh seed unless an admin set one explicitly through /lobby/config.
        private bool _seedFixed = false;
        public readonly string InstanceId = Guid.NewGuid().ToString("N");
        private static readonly Random SeedRng = new Random();
        private static int NewMatchSeed() { lock (SeedRng) return SeedRng.Next(1, int.MaxValue); }
        private List<InternalSlot> _slots = new List<InternalSlot>
        {
            new InternalSlot { Role = "human", Faction = "usa_airforce", Team = 1 },
            new InternalSlot { Role = "human", Faction = "china_nuke", Team = 1 },
            new InternalSlot { Role = "ai_hard", Faction = "gla_demo", Team = 2, Ready = true }
        };

        // Active match metadata
        private List<string> _matchPlayers = new List<string>();
        private int _matchHumanSlots = 0;
        private readonly Dictionary<int, string> _connectedSlots = new Dictionary<int, string>();
        private int _matchFrame = 0;
        private string _matchMap = "";
        private string _matchMod = "";
        private int _matchSeed = 42;
        private bool _allowSpectators = true;

        public string ServerName { get; private set; }
        public int HttpPort { get; private set; }
        public int GamePort { get; private set; }
        public string AdminToken { get; private set; }
        public bool IsRunning { get; private set; }

        public LocalLobbyServer(string serverName, string generalsExe, string gameDir, List<ModInfo> localMods, int preferredPort, Action<string> onLog)
        {
            ServerName = string.IsNullOrWhiteSpace(serverName) ? "Local Zero Hour Lobby" : serverName.Trim();
            _generalsExe = generalsExe ?? "";
            _gameDir = gameDir ?? "";
            _localMods = localMods ?? new List<ModInfo>();
            _onLog = onLog;
            HttpPort = preferredPort > 1024 ? preferredPort : 8088;
            GamePort = HttpPort;
            AdminToken = "local-" + Guid.NewGuid().ToString("N").Substring(0, 16);
        }

        public void Start()
        {
            if (IsRunning) return;
            _cts = new CancellationTokenSource();

            // Bind TCP HTTP port (try preferred, then fallback +1..+8 if another lobby is already running locally)
            Exception lastErr = null;
            for (int offset = 0; offset <= 8; offset++)
            {
                int tryPort = HttpPort + offset;
                try
                {
                    var listener = new TcpListener(IPAddress.Any, tryPort);
                    listener.Start(32);
                    _tcp = listener;
                    HttpPort = tryPort;
                    GamePort = tryPort;
                    lastErr = null;
                    break;
                }
                catch (Exception ex)
                {
                    lastErr = ex;
                }
            }
            if (_tcp == null)
                throw new InvalidOperationException("Could not open local lobby port: " + (lastErr != null ? lastErr.Message : "port busy"));

            IsRunning = true;
            Log(string.Format("[LocalLobby] Hosting \"{0}\" on http://0.0.0.0:{1} (UDP game port {2}, protocol v{3})",
                ServerName, HttpPort, GamePort, ProtocolVersion));

            Task.Run(() => AcceptLoopAsync(_cts.Token));
            StartUdpDiscoveryResponder(_cts.Token);
        }

        private void StartUdpDiscoveryResponder(CancellationToken ct)
        {
            try
            {
                _udp = new UdpClient();
                _udp.Client.SetSocketOption(SocketOptionLevel.Socket, SocketOptionName.ReuseAddress, true);
                _udp.ExclusiveAddressUse = false;
                _udp.Client.Bind(new IPEndPoint(IPAddress.Any, DiscoveryPort));
                Task.Run(async () =>
                {
                    while (!ct.IsCancellationRequested)
                    {
                        try
                        {
                            var recv = await _udp.ReceiveAsync().ConfigureAwait(false);
                            string msg = Encoding.UTF8.GetString(recv.Buffer).Trim();
                            if (msg == "ZH_DISCOVER_V1")
                            {
                                byte[] reply = Encoding.UTF8.GetBytes(BuildDiscoveryReplyJson());
                                await _udp.SendAsync(reply, reply.Length, recv.RemoteEndPoint).ConfigureAwait(false);
                            }
                        }
                        catch
                        {
                            if (ct.IsCancellationRequested) break;
                            await Task.Delay(150).ConfigureAwait(false);
                        }
                    }
                });
            }
            catch (Exception ex)
            {
                Log("[LocalLobby] LAN discovery beacon unavailable (" + ex.Message + "); direct IP still works.");
            }
        }

        private string BuildDiscoveryReplyJson()
        {
            lock (_lock)
            {
                PruneStaleLocked();
                int humansClaimed = _slots.Count(s => s.Role == "human" && !string.IsNullOrEmpty(s.ClientId));
                int humanSlots = _slots.Count(s => s.Role == "human");
                var payload = new Dictionary<string, object>
                {
                    { "type", "ZH_LOBBY_V1" },
                    { "name", ServerName },
                    { "httpPort", HttpPort },
                    { "gamePort", GamePort },
                    { "state", _state },
                    { "map", _map },
                    { "mod", _mod },
                    { "humansClaimed", humansClaimed },
                    { "humanSlots", humanSlots },
                    { "totalSlots", _slots.Count },
                    { "protocol", ProtocolVersion },
                    // TheSuperHackers @bugfix QA 2026-12-19 lets discovery merge one lobby answering on several adapters
                    { "instanceId", InstanceId }
                };
                return Ser.Serialize(payload);
            }
        }

        private async Task AcceptLoopAsync(CancellationToken ct)
        {
            while (!ct.IsCancellationRequested)
            {
                TcpClient client = null;
                try
                {
                    client = await _tcp.AcceptTcpClientAsync().ConfigureAwait(false);
                }
                catch
                {
                    if (ct.IsCancellationRequested) break;
                    continue;
                }
                var c = client;
                var _ = Task.Run(() => HandleHttpClientAsync(c));
            }
        }

        private async Task HandleHttpClientAsync(TcpClient client)
        {
            using (client)
            {
                try
                {
                    client.ReceiveTimeout = 5000;
                    client.SendTimeout = 5000;
                    using (var stream = client.GetStream())
                    {
                        var req = await ReadHttpRequestAsync(stream).ConfigureAwait(false);
                        if (req == null) return;
                        int statusCode = 200;
                        string contentType = "application/json; charset=utf-8";
                        string body;
                        try
                        {
                            RouteRequest(req, out statusCode, out contentType, out body);
                        }
                        catch (HttpRouteException hex)
                        {
                            statusCode = hex.StatusCode;
                            body = Ser.Serialize(new Dictionary<string, object> { { "error", hex.Message } });
                        }
                        catch (Exception ex)
                        {
                            statusCode = 400;
                            body = Ser.Serialize(new Dictionary<string, object> { { "error", ex.Message } });
                        }
                        await WriteHttpResponseAsync(stream, statusCode, contentType, body).ConfigureAwait(false);
                    }
                }
                catch { }
            }
        }

        private sealed class HttpReq
        {
            public string Method = "GET";
            public string Path = "/";
            public Dictionary<string, string> Query = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            public Dictionary<string, string> Headers = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            public string Body = "";
        }

        private sealed class HttpRouteException : Exception
        {
            public int StatusCode { get; private set; }
            public HttpRouteException(int code, string msg) : base(msg) { StatusCode = code; }
        }

        private static async Task<HttpReq> ReadHttpRequestAsync(NetworkStream stream)
        {
            var buf = new byte[4096];
            var ms = new MemoryStream();
            int headerEnd = -1;
            while (headerEnd < 0 && ms.Length < 16384)
            {
                int n = await stream.ReadAsync(buf, 0, buf.Length).ConfigureAwait(false);
                if (n <= 0) return null;
                ms.Write(buf, 0, n);
                headerEnd = FindHeaderEnd(ms.GetBuffer(), (int)ms.Length);
            }
            if (headerEnd < 0) return null;

            byte[] all = ms.ToArray();
            string headerText = Encoding.ASCII.GetString(all, 0, headerEnd);
            string[] lines = headerText.Split(new[] { "\r\n" }, StringSplitOptions.None);
            if (lines.Length == 0) return null;
            string[] reqLine = lines[0].Split(' ');
            if (reqLine.Length < 2) return null;

            var req = new HttpReq { Method = reqLine[0].Trim().ToUpperInvariant() };
            string rawTarget = reqLine[1].Trim();
            int q = rawTarget.IndexOf('?');
            if (q >= 0)
            {
                req.Path = rawTarget.Substring(0, q);
                string qs = rawTarget.Substring(q + 1);
                foreach (var pair in qs.Split('&'))
                {
                    if (string.IsNullOrEmpty(pair)) continue;
                    int eq = pair.IndexOf('=');
                    if (eq > 0)
                        req.Query[Uri.UnescapeDataString(pair.Substring(0, eq))] = Uri.UnescapeDataString(pair.Substring(eq + 1).Replace('+', ' '));
                }
            }
            else
            {
                req.Path = rawTarget;
            }

            int contentLen = 0;
            for (int i = 1; i < lines.Length; i++)
            {
                int colon = lines[i].IndexOf(':');
                if (colon <= 0) continue;
                string k = lines[i].Substring(0, colon).Trim();
                string v = lines[i].Substring(colon + 1).Trim();
                req.Headers[k] = v;
                if (k.Equals("Content-Length", StringComparison.OrdinalIgnoreCase))
                    int.TryParse(v, out contentLen);
            }

            int bodyStart = headerEnd + 4;
            int alreadyHave = all.Length - bodyStart;
            if (contentLen > 0 && contentLen <= 65536)
            {
                byte[] bodyBytes = new byte[contentLen];
                int copied = Math.Min(alreadyHave, contentLen);
                if (copied > 0) Buffer.BlockCopy(all, bodyStart, bodyBytes, 0, copied);
                int pos = copied;
                while (pos < contentLen)
                {
                    int n = await stream.ReadAsync(bodyBytes, pos, contentLen - pos).ConfigureAwait(false);
                    if (n <= 0) break;
                    pos += n;
                }
                req.Body = Encoding.UTF8.GetString(bodyBytes, 0, pos);
            }
            return req;
        }

        private static int FindHeaderEnd(byte[] arr, int len)
        {
            for (int i = 0; i <= len - 4; i++)
                if (arr[i] == 13 && arr[i + 1] == 10 && arr[i + 2] == 13 && arr[i + 3] == 10)
                    return i;
            return -1;
        }

        private static async Task WriteHttpResponseAsync(NetworkStream stream, int code, string contentType, string body)
        {
            byte[] bodyBytes = Encoding.UTF8.GetBytes(body ?? "");
            string reason = code == 200 ? "OK" : code == 204 ? "No Content" : code == 400 ? "Bad Request" :
                code == 401 ? "Unauthorized" : code == 404 ? "Not Found" : code == 409 ? "Conflict" : "Error";
            string hdr = string.Format(
                "HTTP/1.1 {0} {1}\r\nContent-Type: {2}\r\nContent-Length: {3}\r\nCache-Control: no-store\r\nAccess-Control-Allow-Origin: *\r\nAccess-Control-Allow-Headers: Content-Type, Authorization, X-Admin-Token\r\nConnection: close\r\n\r\n",
                code, reason, contentType, bodyBytes.Length);
            byte[] hdrBytes = Encoding.ASCII.GetBytes(hdr);
            await stream.WriteAsync(hdrBytes, 0, hdrBytes.Length).ConfigureAwait(false);
            if (bodyBytes.Length > 0)
                await stream.WriteAsync(bodyBytes, 0, bodyBytes.Length).ConfigureAwait(false);
        }

        private bool IsAdmin(HttpReq req)
        {
            string tok = "";
            string h;
            if (req.Headers.TryGetValue("X-Admin-Token", out h)) tok = h.Trim();
            else if (req.Headers.TryGetValue("Authorization", out h) && h.StartsWith("Bearer ", StringComparison.OrdinalIgnoreCase))
                tok = h.Substring(7).Trim();
            return !string.IsNullOrEmpty(tok) && string.Equals(tok, AdminToken, StringComparison.Ordinal);
        }

        private void RequireAdmin(HttpReq req)
        {
            if (!IsAdmin(req)) throw new HttpRouteException(401, "unauthorized: only the local lobby host is Admin");
        }

        private void RouteRequest(HttpReq req, out int code, out string contentType, out string body)
        {
            code = 200;
            contentType = "application/json; charset=utf-8";

            if (req.Method == "OPTIONS")
            {
                code = 204;
                body = "";
                return;
            }

            if (req.Method == "GET" && req.Path == "/health")
            {
                lock (_lock)
                    body = Ser.Serialize(new Dictionary<string, object> { { "ok", true }, { "protocol", ProtocolVersion }, { "state", _state } });
                return;
            }

            if (req.Method == "GET" && req.Path == "/status")
            {
                string cid;
                if (req.Query.TryGetValue("clientId", out cid) && !string.IsNullOrEmpty(cid))
                    TouchClient(cid);
                body = Ser.Serialize(BuildStatusObject(IsAdmin(req)));
                return;
            }

            if (req.Method == "GET" && req.Path == "/lobby")
            {
                string cid;
                if (req.Query.TryGetValue("clientId", out cid) && !string.IsNullOrEmpty(cid))
                    TouchClient(cid);
                var st = BuildStatusObject(IsAdmin(req));
                body = Ser.Serialize(new Dictionary<string, object>
                {
                    { "isAdmin", st["isAdmin"] },
                    { "state", st["state"] },
                    { "matchId", st["matchId"] },
                    { "lobby", st["lobby"] }
                });
                return;
            }

            if (req.Method == "GET" && req.Path == "/mods")
            {
                body = Ser.Serialize(new Dictionary<string, object> { { "mods", BuildModsList() } });
                return;
            }

            if (req.Method == "GET" && req.Path == "/maps")
            {
                string modName = "";
                req.Query.TryGetValue("mod", out modName);
                var maps = GetMapsForMod(modName);
                var list = maps.Select(m => new Dictionary<string, object>
                {
                    { "path", m.CanonicalPath },
                    { "name", m.Name },
                    { "players", m.MaxPlayers }
                }).ToList();
                body = Ser.Serialize(new Dictionary<string, object> { { "mod", modName ?? "" }, { "maps", list } });
                return;
            }

            if (req.Method == "GET" && req.Path == "/logs")
            {
                RequireAdmin(req);
                lock (_lock)
                    body = Ser.Serialize(new Dictionary<string, object> { { "lines", _logRing.ToList() } });
                return;
            }

            if (req.Method == "GET" && req.Path == "/")
            {
                contentType = "text/html; charset=utf-8";
                body = string.Format("<html><body style='background:#11151b;color:#f1f5f9;font-family:Segoe UI,sans-serif;padding:24px'><h2 style='color:#eab308'>{0}</h2><p>Local Zero Hour Lobby · Protocol v{1} · Port {2}</p></body></html>",
                    WebUtility.HtmlEncode(ServerName), ProtocolVersion, HttpPort);
                return;
            }

            var json = string.IsNullOrWhiteSpace(req.Body)
                ? new Dictionary<string, object>()
                : (Ser.Deserialize<Dictionary<string, object>>(req.Body) ?? new Dictionary<string, object>());

            if (req.Method == "POST" && req.Path == "/lobby/claim")
            {
                ClaimSlot(json);
                body = Ser.Serialize(BuildStatusObject(IsAdmin(req)));
                return;
            }
            if (req.Method == "POST" && req.Path == "/lobby/leave")
            {
                LeaveSlot(json);
                body = Ser.Serialize(BuildStatusObject(IsAdmin(req)));
                return;
            }
            if (req.Method == "POST" && req.Path == "/lobby/player")
            {
                UpdatePlayerSlot(json);
                body = Ser.Serialize(BuildStatusObject(IsAdmin(req)));
                return;
            }
            if (req.Method == "POST" && req.Path == "/lobby/config")
            {
                RequireAdmin(req);
                UpdateLobbyConfig(json);
                body = Ser.Serialize(BuildStatusObject(true));
                return;
            }
            if (req.Method == "POST" && req.Path == "/lobby/kick")
            {
                RequireAdmin(req);
                KickSlot(json);
                body = Ser.Serialize(BuildStatusObject(true));
                return;
            }
            if (req.Method == "POST" && (req.Path == "/lobby/start" || req.Path == "/match/start"))
            {
                RequireAdmin(req);
                bool force = GetBool(json, "force", false);
                StartDedicatedMatch(force);
                body = Ser.Serialize(BuildStatusObject(true));
                return;
            }
            if (req.Method == "POST" && req.Path == "/match/stop")
            {
                RequireAdmin(req);
                StopDedicatedMatch();
                body = Ser.Serialize(new Dictionary<string, object> { { "ok", true }, { "state", "idle" } });
                return;
            }

            throw new HttpRouteException(404, "not found");
        }

        private List<Dictionary<string, object>> BuildModsList()
        {
            var list = new List<Dictionary<string, object>>();
            foreach (var m in _localMods)
            {
                string sn = ModMatcher.ServerModName(m);
                if (string.IsNullOrEmpty(sn)) continue;
                list.Add(new Dictionary<string, object> { { "name", sn }, { "archives", 1 } });
            }
            return list;
        }

        private List<MapEntry> GetMapsForMod(string modName)
        {
            string key = string.IsNullOrWhiteSpace(modName) ? "__vanilla__" : modName.Trim();
            lock (_lock)
            {
                List<MapEntry> cached;
                if (_mapCache.TryGetValue(key, out cached)) return cached;
            }
            var mod = ModMatcher.FindLocalMod(modName, _localMods);
            var scanned = BigMapScanner.ScanMaps(_gameDir, mod);
            lock (_lock) _mapCache[key] = scanned;
            return scanned;
        }

        private void PruneStaleLocked()
        {
            if (_state != "idle") return;
            var now = DateTime.UtcNow;
            bool changed = false;
            foreach (var s in _slots)
            {
                if (s.Role == "human" && !string.IsNullOrEmpty(s.ClientId) &&
                    s.LastSeenUtc != DateTime.MinValue && (now - s.LastSeenUtc).TotalSeconds > 45)
                {
                    s.ClientId = "";
                    s.PlayerName = "";
                    s.Ready = false;
                    s.LastSeenUtc = DateTime.MinValue;
                    changed = true;
                }
            }
            if (changed) _revision++;
        }

        private void TouchClient(string clientId)
        {
            lock (_lock)
            {
                var now = DateTime.UtcNow;
                foreach (var s in _slots)
                    if (s.ClientId == clientId) s.LastSeenUtc = now;
            }
        }

        private Dictionary<string, object> BuildStatusObject(bool isAdmin)
        {
            lock (_lock)
            {
                PruneStaleLocked();
                var slotList = new List<Dictionary<string, object>>();
                for (int i = 0; i < _slots.Count; i++)
                {
                    var s = _slots[i];
                    slotList.Add(new Dictionary<string, object>
                    {
                        { "index", i },
                        { "role", s.Role },
                        { "faction", s.Faction },
                        { "team", s.Team },
                        { "clientId", s.ClientId ?? "" },
                        { "playerName", s.PlayerName ?? "" },
                        { "ready", s.Role == "human" ? s.Ready : true },
                        { "startPos", s.StartPos }
                    });
                }

                Dictionary<string, object> matchObj = null;
                if (_state != "idle")
                {
                    matchObj = new Dictionary<string, object>
                    {
                        { "matchId", _matchId },
                        { "map", _matchMap },
                        { "mod", _matchMod },
                        { "seed", _matchSeed },
                        { "players", _matchPlayers.ToList() },
                        { "humanSlots", _matchHumanSlots },
                        { "connectedHumans", _connectedSlots.Count },
                        { "connectedNames", _connectedSlots.Values.ToList() },
                        { "frame", _matchFrame }
                    };
                }

                return new Dictionary<string, object>
                {
                    { "online", true },
                    { "service", "zh-local-lobby" },
                    { "lobbyMode", "local" },
                    { "protocol", ProtocolVersion },
                    { "serverName", ServerName },
                    { "gamePort", GamePort },
                    { "statusPort", HttpPort },
                    { "state", _state },
                    { "matchId", _matchId },
                    { "isAdmin", isAdmin },
                    { "adminConfigured", true },
                    { "dataReady", File.Exists(_generalsExe) && Directory.Exists(_gameDir) },
                    { "uptimeSec", (int)(DateTime.UtcNow - _startedUtc).TotalSeconds },
                    { "availableMods", BuildModsList() },
                    { "lobby", new Dictionary<string, object>
                        {
                            { "revision", _revision },
                            { "map", _map },
                            { "mod", _mod },
                            { "seed", _seed },
                            { "allowSpectators", _allowSpectators },
                            { "slots", slotList }
                        }
                    },
                    { "match", matchObj }
                };
            }
        }

        private void ClaimSlot(Dictionary<string, object> body)
        {
            string cid = GetStr(body, "clientId", "").Trim();
            string pname = SanitizeName(GetStr(body, "playerName", "Player"));
            int idx = GetInt(body, "slotIndex", -1);
            if (cid.Length < 3) throw new HttpRouteException(400, "invalid clientId");

            lock (_lock)
            {
                PruneStaleLocked();
                if (idx < 0 || idx >= _slots.Count) throw new HttpRouteException(400, "invalid slotIndex");
                var target = _slots[idx];
                if (target.Role != "human") throw new HttpRouteException(409, "slot is an AI slot");
                if (!string.IsNullOrEmpty(target.ClientId) && target.ClientId != cid)
                    throw new HttpRouteException(409, "slot already taken by " + target.PlayerName);

                foreach (var s in _slots)
                {
                    if (s.ClientId == cid && s != target)
                    {
                        if (_state != "idle") throw new HttpRouteException(409, "cannot switch slots during a match");
                        s.ClientId = ""; s.PlayerName = ""; s.Ready = false; s.LastSeenUtc = DateTime.MinValue;
                    }
                }
                target.ClientId = cid;
                target.PlayerName = pname;
                if (_state == "idle") target.Ready = false;
                target.LastSeenUtc = DateTime.UtcNow;
                _revision++;
            }
        }

        private void LeaveSlot(Dictionary<string, object> body)
        {
            string cid = GetStr(body, "clientId", "").Trim();
            lock (_lock)
            {
                foreach (var s in _slots)
                {
                    if (s.ClientId == cid)
                    {
                        s.ClientId = ""; s.PlayerName = ""; s.Ready = false; s.LastSeenUtc = DateTime.MinValue;
                        _revision++;
                    }
                }
            }
        }

        private void UpdatePlayerSlot(Dictionary<string, object> body)
        {
            string cid = GetStr(body, "clientId", "").Trim();
            lock (_lock)
            {
                if (_state != "idle") throw new HttpRouteException(409, "match is already running");
                var s = _slots.FirstOrDefault(x => x.Role == "human" && x.ClientId == cid);
                if (s == null) throw new HttpRouteException(404, "claim a human slot first");
                if (body.ContainsKey("faction"))
                {
                    string f = GetStr(body, "faction", s.Faction).Trim().ToLowerInvariant();
                    if (!ValidFactions.Contains(f)) throw new HttpRouteException(400, "invalid faction");
                    s.Faction = f;
                }
                if (body.ContainsKey("team"))
                {
                    int t = GetInt(body, "team", s.Team);
                    if (t < 0 || t > 4) throw new HttpRouteException(400, "invalid team");
                    s.Team = t;
                }
                if (body.ContainsKey("startPos"))
                {
                    int p = GetInt(body, "startPos", s.StartPos);
                    if (p < 0 || p > 8) throw new HttpRouteException(400, "invalid startPos");
                    if (p > 0 && _slots.Any(x => x != s && x.StartPos == p)) throw new HttpRouteException(409, "start position taken");
                    s.StartPos = p;
                }
                if (body.ContainsKey("ready")) s.Ready = GetBool(body, "ready", s.Ready);
                if (body.ContainsKey("playerName")) s.PlayerName = SanitizeName(GetStr(body, "playerName", s.PlayerName));
                s.LastSeenUtc = DateTime.UtcNow;
                _revision++;
            }
        }

        private void UpdateLobbyConfig(Dictionary<string, object> body)
        {
            lock (_lock)
            {
                if (_state != "idle") throw new HttpRouteException(409, "stop running match before editing lobby");
                if (body.ContainsKey("map"))
                {
                    string m = GetStr(body, "map", "").Trim();
                    if (!string.IsNullOrEmpty(m) && !string.Equals(m, _map, StringComparison.OrdinalIgnoreCase))
                    {
                        _map = m;
                        foreach (var sl in _slots) sl.StartPos = 0; // spots belong to the old map
                    }
                }
                if (body.ContainsKey("mod"))
                {
                    string nextMod = GetStr(body, "mod", "").Trim();
                    bool modChanged = !string.Equals(nextMod, _mod, StringComparison.OrdinalIgnoreCase);
                    _mod = nextMod;
                    if (modChanged && !body.ContainsKey("map"))
                    {
                        var avail = GetMapsForMod(_mod);
                        if (!avail.Any(x => string.Equals(x.CanonicalPath, _map, StringComparison.OrdinalIgnoreCase) ||
                                            string.Equals(x.Name, _map, StringComparison.OrdinalIgnoreCase)))
                        {
                            _map = "Twilight Flame";
                        }
                    }
                }
                if (body.ContainsKey("seed"))
                {
                    _seed = GetInt(body, "seed", _seed);
                    _seedFixed = true;
                }
                if (body.ContainsKey("allowSpectators"))
                {
                    _allowSpectators = GetBool(body, "allowSpectators", _allowSpectators);
                }
                if (body.ContainsKey("serverName"))
                {
                    string nm = GetStr(body, "serverName", "").Trim();
                    if (nm.Length > 32) nm = nm.Substring(0, 32);
                    if (nm.Length > 0) ServerName = nm;
                }
                object slotsObj;
                if (body.TryGetValue("slots", out slotsObj) && slotsObj is IEnumerable && !(slotsObj is string))
                {
                    var prevByCid = _slots.Where(x => !string.IsNullOrEmpty(x.ClientId)).ToDictionary(x => x.ClientId, x => x);
                    var next = new List<InternalSlot>();
                    int humans = 0;
                    int i = 0;
                    foreach (var item in (IEnumerable)slotsObj)
                    {
                        var sd = item as Dictionary<string, object>;
                        if (sd == null) continue;
                        string role = GetStr(sd, "role", "human").Trim().ToLowerInvariant();
                        if (!ValidRoles.Contains(role)) throw new HttpRouteException(400, "invalid role");
                        string fac = GetStr(sd, "faction", "usa").Trim().ToLowerInvariant();
                        if (!ValidFactions.Contains(fac)) throw new HttpRouteException(400, "invalid faction");
                        int team = Math.Max(0, Math.Min(4, GetInt(sd, "team", 1)));
                        if (role == "human") humans++;

                        var ns = new InternalSlot { Role = role, Faction = fac, Team = team, Ready = role != "human" };
                        int prevPos = i < _slots.Count ? _slots[i].StartPos : 0;
                        ns.StartPos = Math.Max(0, Math.Min(8, GetInt(sd, "startPos", prevPos)));
                        if (ns.StartPos > 0 && next.Any(x => x.StartPos == ns.StartPos)) ns.StartPos = 0;
                        if (role == "human")
                        {
                            string reqCid = GetStr(sd, "clientId", "");
                            InternalSlot prev = null;
                            if (!string.IsNullOrEmpty(reqCid) && prevByCid.TryGetValue(reqCid, out prev))
                            {
                                ns.ClientId = prev.ClientId; ns.PlayerName = prev.PlayerName; ns.Ready = prev.Ready; ns.LastSeenUtc = prev.LastSeenUtc;
                            }
                            else if (!sd.ContainsKey("clientId") && i < _slots.Count && _slots[i].Role == "human" && !string.IsNullOrEmpty(_slots[i].ClientId))
                            {
                                prev = _slots[i];
                                ns.ClientId = prev.ClientId; ns.PlayerName = prev.PlayerName; ns.Ready = prev.Ready; ns.LastSeenUtc = prev.LastSeenUtc;
                            }
                        }
                        next.Add(ns);
                        i++;
                    }
                    if (next.Count < 2 || next.Count > 8) throw new HttpRouteException(400, "lobby requires 2..8 slots");
                    if (humans < 1) throw new HttpRouteException(400, "at least 1 human slot required");
                    _slots = next;
                }
                _revision++;
            }
        }

        private void KickSlot(Dictionary<string, object> body)
        {
            int idx = GetInt(body, "slotIndex", -1);
            lock (_lock)
            {
                if (idx < 0 || idx >= _slots.Count) throw new HttpRouteException(400, "invalid slotIndex");
                var s = _slots[idx];
                s.ClientId = ""; s.PlayerName = ""; s.Ready = s.Role != "human"; s.LastSeenUtc = DateTime.MinValue;
                _revision++;
            }
        }

        private void StartDedicatedMatch(bool force)
        {
            if (!File.Exists(_generalsExe))
                throw new HttpRouteException(400, "generalszh.exe not found at " + _generalsExe);
            if (!Directory.Exists(_gameDir))
                throw new HttpRouteException(400, "Zero Hour game folder not configured");

            string map, modName, playersCsv;
            int seed, humanSlots;
            List<string> playersList;

            lock (_lock)
            {
                if (_gameProc != null && !_gameProc.HasExited)
                {
                    if (!force) throw new HttpRouteException(409, "match is already running");
                }
            }
            if (force) StopDedicatedMatch();

            lock (_lock)
            {
                map = _map;
                modName = _mod;
                seed = _seedFixed ? _seed : NewMatchSeed();
                playersList = _slots.Select(s => (s.Team > 0
                    ? string.Format("{0}:{1}@{2}", s.Role, s.Faction, s.Team)
                    : string.Format("{0}:{1}", s.Role, s.Faction))
                    + (s.StartPos > 0 ? "#" + s.StartPos : "")).ToList();
                playersCsv = string.Join(",", playersList);
                humanSlots = _slots.Count(s => s.Role == "human");
            }

            string stagedMod = "";
            if (!string.IsNullOrWhiteSpace(modName))
            {
                var localMod = ModMatcher.FindLocalMod(modName, _localMods);
                if (localMod == null || string.IsNullOrEmpty(localMod.RelativeOrFullPath))
                    throw new HttpRouteException(400, "Mod not installed locally: " + modName);
                stagedMod = SystemHelper.StageMod(_gameDir, localMod.RelativeOrFullPath, null, Log);
            }

            var argSb = new StringBuilder();
            argSb.AppendFormat("-dedicated -map \"{0}\" -players {1} -seed {2} -port {3} -startTimeout 900",
                map.Replace("\"", ""), playersCsv, seed, GamePort);
            if (!string.IsNullOrEmpty(stagedMod))
                argSb.AppendFormat(" -mod \"{0}\"", stagedMod);

            var psi = new ProcessStartInfo
            {
                FileName = _generalsExe,
                WorkingDirectory = _gameDir,
                Arguments = argSb.ToString(),
                UseShellExecute = false,
                CreateNoWindow = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true
            };

            lock (_lock)
            {
                _matchId++;
                _state = "starting";
                _matchMap = map;
                _matchMod = modName;
                _matchSeed = seed;
                _matchPlayers = playersList;
                _matchHumanSlots = humanSlots;
                _connectedSlots.Clear();
                _matchFrame = 0;
                _revision++;
            }

            Log("[LocalLobby] Starting dedicated server: generalszh.exe " + psi.Arguments);
            var proc = new Process { StartInfo = psi, EnableRaisingEvents = true };
            proc.OutputDataReceived += (s, e) => { if (e.Data != null) HandleGameLine(e.Data); };
            proc.ErrorDataReceived += (s, e) => { if (e.Data != null) Log("[Server ERR] " + e.Data); };
            proc.Exited += (s, e) =>
            {
                int exitCode = 0;
                try { exitCode = proc.ExitCode; } catch { }
                Log("[LocalLobby] Dedicated server exited (code=" + exitCode + ")");
                lock (_lock)
                {
                    if (_gameProc == proc)
                    {
                        _gameProc = null;
                        _state = "idle";
                        _connectedSlots.Clear();
                        foreach (var sl in _slots)
                        {
                            if (sl.Role == "human")
                            {
                                sl.Ready = false;
                                if (!string.IsNullOrEmpty(sl.ClientId)) sl.LastSeenUtc = DateTime.UtcNow;
                            }
                        }
                        _revision++;
                    }
                }
            };

            proc.Start();
            proc.BeginOutputReadLine();
            proc.BeginErrorReadLine();
            lock (_lock) _gameProc = proc;
        }

        private void HandleGameLine(string line)
        {
            Log("[Server] " + line);
            lock (_lock)
            {
                if (line.Contains("Waiting for ") && line.Contains("human player"))
                {
                    _state = "waiting";
                    _revision++;
                }
                else if (line.Contains("All human slots filled") || line.Contains("Broadcast MatchStart"))
                {
                    _state = "in_match";
                    _revision++;
                }
                var hs = Regex.Match(line, @"Handshake accepted:.*name=""([^""]*)""\s*->\s*slot=(\d+)");
                if (hs.Success)
                {
                    int slotNum;
                    if (int.TryParse(hs.Groups[2].Value, out slotNum))
                        _connectedSlots[slotNum] = string.IsNullOrEmpty(hs.Groups[1].Value) ? ("Slot " + slotNum) : hs.Groups[1].Value;
                }
                var dc = Regex.Match(line, @"Client disconnected:.*slot=(\d+)");
                if (dc.Success)
                {
                    int slotNum;
                    if (int.TryParse(dc.Groups[1].Value, out slotNum)) _connectedSlots.Remove(slotNum);
                }
                var fr = Regex.Match(line, @"\[Dedicated\]\s+Frame\s+(\d+):");
                if (fr.Success)
                {
                    int f;
                    if (int.TryParse(fr.Groups[1].Value, out f)) _matchFrame = f;
                    if (_state != "in_match") _state = "in_match";
                }
            }
        }

        public void StopDedicatedMatch()
        {
            Process p;
            lock (_lock) p = _gameProc;
            if (p != null)
            {
                try { if (!p.HasExited) p.Kill(); } catch { }
                try { p.WaitForExit(2000); } catch { }
            }
            lock (_lock)
            {
                _gameProc = null;
                _state = "idle";
                _connectedSlots.Clear();
                foreach (var sl in _slots)
                {
                    if (sl.Role == "human")
                    {
                        sl.Ready = false;
                        if (!string.IsNullOrEmpty(sl.ClientId)) sl.LastSeenUtc = DateTime.UtcNow;
                    }
                }
                _revision++;
            }
        }

        private void Log(string msg)
        {
            lock (_lock)
            {
                _logRing.Add(msg);
                if (_logRing.Count > 400) _logRing.RemoveRange(0, _logRing.Count - 400);
            }
            if (_onLog != null) _onLog(msg);
        }

        private static string SanitizeName(string s)
        {
            string clean = Regex.Replace(s ?? "", @"[\r\n\t""\\]", "").Trim();
            if (clean.Length > 24) clean = clean.Substring(0, 24);
            return string.IsNullOrEmpty(clean) ? "Player" : clean;
        }

        private static string GetStr(Dictionary<string, object> d, string k, string def)
        {
            object v;
            return d.TryGetValue(k, out v) && v != null ? Convert.ToString(v) : def;
        }

        private static int GetInt(Dictionary<string, object> d, string k, int def)
        {
            object v; int n;
            return d.TryGetValue(k, out v) && v != null && int.TryParse(Convert.ToString(v), out n) ? n : def;
        }

        private static bool GetBool(Dictionary<string, object> d, string k, bool def)
        {
            object v; bool b;
            if (!d.TryGetValue(k, out v) || v == null) return def;
            if (v is bool) return (bool)v;
            return bool.TryParse(Convert.ToString(v), out b) ? b : def;
        }

        public void Dispose()
        {
            IsRunning = false;
            try { if (_cts != null) _cts.Cancel(); } catch { }
            StopDedicatedMatch();
            try { if (_tcp != null) _tcp.Stop(); } catch { }
            try { if (_udp != null) _udp.Close(); } catch { }
        }
    }
}
