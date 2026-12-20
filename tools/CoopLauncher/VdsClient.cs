using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Net;
using System.Text;
using System.Threading.Tasks;
using System.Web.Script.Serialization;

namespace ZeroHourCoopLauncher
{
    public sealed class VdsStatusResult
    {
        public bool Online { get; set; }
        public int PingMs { get; set; }
        public int Protocol { get; set; }
        public string ServerName { get; set; } = "";
        public string LobbyMode { get; set; } = "online";
        public string State { get; set; } = "offline";
        public int MatchId { get; set; }
        public bool IsAdmin { get; set; }
        public bool AdminConfigured { get; set; }
        public bool DataReady { get; set; }
        public int UptimeSec { get; set; }
        public int GamePort { get; set; } = 8088;
        public List<string> AvailableMods { get; set; } = new List<string>();
        public LobbyStateInfo Lobby { get; set; }
        public bool HasMatch { get; set; }
        public string MatchMap { get; set; } = "";
        public string MatchMod { get; set; } = "";
        public List<string> MatchPlayers { get; set; } = new List<string>();
        public int HumanSlots { get; set; }
        public int ConnectedHumans { get; set; }
        public List<string> ConnectedNames { get; set; } = new List<string>();
        public int Frame { get; set; }
        public string Error { get; set; } = "";
    }

    public static class VdsClient
    {
        private static readonly JavaScriptSerializer Ser = new JavaScriptSerializer { MaxJsonLength = 8 * 1024 * 1024 };

        public static string BuildBaseUrl(string serverAddress)
        {
            string s = (serverAddress ?? "").Trim();
            if (string.IsNullOrEmpty(s)) return null;
            if (s.StartsWith("http://", StringComparison.OrdinalIgnoreCase) || s.StartsWith("https://", StringComparison.OrdinalIgnoreCase))
                return s.TrimEnd('/');
            if (!s.Contains(":")) s += ":8088";
            return "http://" + s;
        }

        public static string ExtractHost(string serverAddress)
        {
            string s = (serverAddress ?? "").Trim();
            if (s.StartsWith("http://", StringComparison.OrdinalIgnoreCase)) s = s.Substring(7);
            else if (s.StartsWith("https://", StringComparison.OrdinalIgnoreCase)) s = s.Substring(8);
            int slash = s.IndexOf('/');
            if (slash >= 0) s = s.Substring(0, slash);
            int colon = s.LastIndexOf(':');
            if (colon > 0) s = s.Substring(0, colon);
            return s.Trim();
        }

        public static Task<VdsStatusResult> FetchStatusAsync(string serverAddress, string clientId = "", string adminToken = "", int timeoutMs = 2500)
        {
            return Task.Run(() => FetchStatus(serverAddress, clientId, adminToken, timeoutMs));
        }

        public static VdsStatusResult FetchStatus(string serverAddress, string clientId = "", string adminToken = "", int timeoutMs = 2500)
        {
            var res = new VdsStatusResult();
            string baseUrl = BuildBaseUrl(serverAddress);
            if (string.IsNullOrEmpty(baseUrl))
            {
                res.Error = "No server address entered.";
                return res;
            }
            string url = baseUrl + "/status";
            if (!string.IsNullOrWhiteSpace(clientId))
                url += "?clientId=" + Uri.EscapeDataString(clientId.Trim());

            var sw = Stopwatch.StartNew();
            try
            {
                var req = (HttpWebRequest)WebRequest.Create(url);
                req.Method = "GET";
                req.Timeout = timeoutMs;
                req.ReadWriteTimeout = timeoutMs;
                req.AllowAutoRedirect = false;
                if (!string.IsNullOrWhiteSpace(adminToken))
                    req.Headers["X-Admin-Token"] = adminToken.Trim();
                using (var resp = (HttpWebResponse)req.GetResponse())
                using (var sr = new StreamReader(resp.GetResponseStream(), Encoding.UTF8))
                {
                    string body = sr.ReadToEnd();
                    sw.Stop();
                    res = ParseStatusJson(body);
                    res.PingMs = (int)sw.ElapsedMilliseconds;
                    return res;
                }
            }
            catch (WebException wex)
            {
                sw.Stop();
                res.Error = ExtractWebError(wex);
                return res;
            }
            catch (Exception ex)
            {
                sw.Stop();
                res.Error = ex.Message;
                return res;
            }
        }

        public static Task<List<MapEntry>> FetchMapsAsync(string serverAddress, string modName = "", int timeoutMs = 4000)
        {
            return Task.Run(() =>
            {
                var result = new List<MapEntry>();
                string baseUrl = BuildBaseUrl(serverAddress);
                if (string.IsNullOrEmpty(baseUrl)) return result;
                string url = baseUrl + "/maps" + (string.IsNullOrWhiteSpace(modName) ? "" : ("?mod=" + Uri.EscapeDataString(modName)));
                var req = (HttpWebRequest)WebRequest.Create(url);
                req.Method = "GET";
                req.Timeout = timeoutMs;
                req.ReadWriteTimeout = timeoutMs;
                using (var resp = (HttpWebResponse)req.GetResponse())
                using (var sr = new StreamReader(resp.GetResponseStream(), Encoding.UTF8))
                {
                    var dict = Ser.Deserialize<Dictionary<string, object>>(sr.ReadToEnd());
                    object mapsObj;
                    if (dict != null && dict.TryGetValue("maps", out mapsObj) && mapsObj is IEnumerable && !(mapsObj is string))
                    {
                        foreach (var item in (IEnumerable)mapsObj)
                        {
                            var md = item as Dictionary<string, object>;
                            if (md == null) continue;
                            string p = GetStr(md, "path", "");
                            string n = GetStr(md, "name", p);
                            int pl = GetInt(md, "players", 8);
                            if (string.IsNullOrWhiteSpace(p)) p = n;
                            if (string.IsNullOrWhiteSpace(n)) continue;
                            result.Add(new MapEntry
                            {
                                Name = n,
                                CanonicalPath = p,
                                MaxPlayers = pl > 0 ? pl : 8,
                                Source = string.IsNullOrWhiteSpace(modName) ? "Zero Hour" : modName
                            });
                        }
                    }
                }
                return result;
            });
        }

        public static Task<List<string>> FetchLogsAsync(string serverAddress, string adminToken, int tail = 200)
        {
            return Task.Run(() =>
            {
                var lines = new List<string>();
                string baseUrl = BuildBaseUrl(serverAddress);
                if (string.IsNullOrEmpty(baseUrl)) return lines;
                var req = (HttpWebRequest)WebRequest.Create(baseUrl + "/logs?tail=" + tail);
                req.Method = "GET";
                req.Timeout = 4000;
                req.ReadWriteTimeout = 4000;
                if (!string.IsNullOrWhiteSpace(adminToken))
                    req.Headers["X-Admin-Token"] = adminToken.Trim();
                try
                {
                    using (var resp = (HttpWebResponse)req.GetResponse())
                    using (var sr = new StreamReader(resp.GetResponseStream(), Encoding.UTF8))
                    {
                        var dict = Ser.Deserialize<Dictionary<string, object>>(sr.ReadToEnd());
                        if (dict != null) return GetStrList(dict, "lines");
                    }
                }
                catch (WebException wex)
                {
                    throw new InvalidOperationException(ExtractWebError(wex));
                }
                return lines;
            });
        }

        public static Task<VdsStatusResult> ClaimSlotAsync(string serverAddress, string clientId, string playerName, int slotIndex, string adminToken = "")
        {
            return PostStatusAsync(serverAddress, "/lobby/claim", adminToken, new Dictionary<string, object>
            {
                { "clientId", clientId },
                { "playerName", playerName },
                { "slotIndex", slotIndex }
            });
        }

        public static Task<VdsStatusResult> LeaveSlotAsync(string serverAddress, string clientId, string adminToken = "")
        {
            return PostStatusAsync(serverAddress, "/lobby/leave", adminToken, new Dictionary<string, object>
            {
                { "clientId", clientId }
            });
        }

        public static Task<VdsStatusResult> UpdatePlayerSlotAsync(string serverAddress, string clientId, string faction, int? team, bool? ready, string playerName, string adminToken = "")
        {
            var body = new Dictionary<string, object> { { "clientId", clientId } };
            if (faction != null) body["faction"] = faction;
            if (team.HasValue) body["team"] = team.Value;
            if (ready.HasValue) body["ready"] = ready.Value;
            if (playerName != null) body["playerName"] = playerName;
            return PostStatusAsync(serverAddress, "/lobby/player", adminToken, body);
        }

        // TheSuperHackers @feature QA 2026-12-20 Pick (or clear with 0) your own start spot on the map preview.
        public static Task<VdsStatusResult> SetStartPosAsync(string serverAddress, string clientId, int startPos, string adminToken = "")
        {
            return PostStatusAsync(serverAddress, "/lobby/player", adminToken, new Dictionary<string, object>
            {
                { "clientId", clientId },
                { "startPos", startPos }
            });
        }

        public static Task<VdsStatusResult> UpdateLobbyConfigAsync(string serverAddress, string adminToken, string map, string mod, int? seed, List<LobbySlotInfo> slots, bool? allowSpectators = null, string serverName = null)
        {
            var body = new Dictionary<string, object>();
            if (allowSpectators.HasValue) body["allowSpectators"] = allowSpectators.Value;
            if (serverName != null) body["serverName"] = serverName;
            if (map != null) body["map"] = map;
            if (mod != null) body["mod"] = mod;
            if (seed.HasValue) body["seed"] = seed.Value;
            if (slots != null)
            {
                var list = new List<Dictionary<string, object>>();
                foreach (var s in slots)
                {
                    var d = new Dictionary<string, object>
                    {
                        { "role", s.Role ?? "human" },
                        { "faction", s.Faction ?? "usa" },
                        { "team", s.Team },
                        { "startPos", s.StartPos }
                    };
                    if (!string.IsNullOrEmpty(s.ClientId)) d["clientId"] = s.ClientId;
                    list.Add(d);
                }
                body["slots"] = list;
            }
            return PostStatusAsync(serverAddress, "/lobby/config", adminToken, body);
        }

        public static Task<VdsStatusResult> KickSlotAsync(string serverAddress, string adminToken, int slotIndex)
        {
            return PostStatusAsync(serverAddress, "/lobby/kick", adminToken, new Dictionary<string, object>
            {
                { "slotIndex", slotIndex }
            });
        }

        public static Task<VdsStatusResult> StartLobbyMatchAsync(string serverAddress, string adminToken, bool force = false)
        {
            return PostStatusAsync(serverAddress, "/lobby/start", adminToken, new Dictionary<string, object>
            {
                { "force", force }
            }, 10000);
        }

        public static Task<string> StopMatchAsync(string serverAddress, string adminToken)
        {
            return Task.Run(() =>
            {
                string baseUrl = BuildBaseUrl(serverAddress);
                if (string.IsNullOrEmpty(baseUrl)) throw new InvalidOperationException("No server address configured.");
                return PostJson(baseUrl + "/match/stop", adminToken, "{}", 8000);
            });
        }

        private static Task<VdsStatusResult> PostStatusAsync(string serverAddress, string path, string adminToken, Dictionary<string, object> payload, int timeoutMs = 5000)
        {
            return Task.Run(() =>
            {
                string baseUrl = BuildBaseUrl(serverAddress);
                if (string.IsNullOrEmpty(baseUrl)) throw new InvalidOperationException("No server address configured.");
                string raw = PostJson(baseUrl + path, adminToken, Ser.Serialize(payload), timeoutMs);
                return ParseStatusJson(raw);
            });
        }

        public static VdsStatusResult ParseStatusJson(string body)
        {
            var res = new VdsStatusResult();
            var dict = Ser.Deserialize<Dictionary<string, object>>(body);
            if (dict == null)
            {
                res.Error = "Invalid JSON response";
                return res;
            }
            res.Online = GetBool(dict, "online", true);
            res.Protocol = GetInt(dict, "protocol", 0);
            res.ServerName = GetStr(dict, "serverName", "Zero Hour Server");
            res.LobbyMode = GetStr(dict, "lobbyMode", "online");
            res.State = GetStr(dict, "state", "idle");
            res.MatchId = GetInt(dict, "matchId", 0);
            res.IsAdmin = GetBool(dict, "isAdmin", false);
            res.AdminConfigured = GetBool(dict, "adminConfigured", false);
            res.DataReady = GetBool(dict, "dataReady", true);
            res.UptimeSec = GetInt(dict, "uptimeSec", 0);
            res.GamePort = GetInt(dict, "gamePort", 8088);

            object modsObj;
            if (dict.TryGetValue("availableMods", out modsObj) && modsObj is IEnumerable && !(modsObj is string))
            {
                foreach (var item in (IEnumerable)modsObj)
                {
                    var md = item as Dictionary<string, object>;
                    if (md != null)
                    {
                        string mn = GetStr(md, "name", "");
                        if (!string.IsNullOrEmpty(mn)) res.AvailableMods.Add(mn);
                    }
                    else if (item != null)
                    {
                        string mn = Convert.ToString(item);
                        if (!string.IsNullOrEmpty(mn)) res.AvailableMods.Add(mn);
                    }
                }
            }

            object lobbyObj;
            if (dict.TryGetValue("lobby", out lobbyObj) && lobbyObj is Dictionary<string, object>)
            {
                var ld = (Dictionary<string, object>)lobbyObj;
                var lobby = new LobbyStateInfo
                {
                    Revision = GetInt(ld, "revision", 0),
                    Map = GetStr(ld, "map", "Twilight Flame"),
                    Mod = GetStr(ld, "mod", ""),
                    Seed = GetInt(ld, "seed", 42),
                    AllowSpectators = GetBool(ld, "allowSpectators", true)
                };
                object slotsObj;
                if (ld.TryGetValue("slots", out slotsObj) && slotsObj is IEnumerable && !(slotsObj is string))
                {
                    int idx = 0;
                    foreach (var item in (IEnumerable)slotsObj)
                    {
                        var sd = item as Dictionary<string, object>;
                        if (sd == null) continue;
                        lobby.Slots.Add(new LobbySlotInfo
                        {
                            Index = GetInt(sd, "index", idx),
                            Role = GetStr(sd, "role", "human"),
                            Faction = GetStr(sd, "faction", "usa"),
                            Team = GetInt(sd, "team", 1),
                            ClientId = GetStr(sd, "clientId", ""),
                            PlayerName = GetStr(sd, "playerName", ""),
                            Ready = GetBool(sd, "ready", false),
                            StartPos = GetInt(sd, "startPos", 0)
                        });
                        idx++;
                    }
                }
                res.Lobby = lobby;
            }

            object matchObj;
            if (dict.TryGetValue("match", out matchObj) && matchObj is Dictionary<string, object>)
            {
                var m = (Dictionary<string, object>)matchObj;
                res.HasMatch = true;
                res.MatchMap = GetStr(m, "map", "");
                res.MatchMod = GetStr(m, "mod", "");
                res.HumanSlots = GetInt(m, "humanSlots", 0);
                res.ConnectedHumans = GetInt(m, "connectedHumans", 0);
                res.Frame = GetInt(m, "frame", 0);
                res.MatchPlayers = GetStrList(m, "players");
                res.ConnectedNames = GetStrList(m, "connectedNames");
            }
            return res;
        }

        private static string PostJson(string url, string adminToken, string json, int timeoutMs)
        {
            var req = (HttpWebRequest)WebRequest.Create(url);
            req.Method = "POST";
            req.ContentType = "application/json; charset=utf-8";
            req.Timeout = timeoutMs;
            req.ReadWriteTimeout = timeoutMs;
            if (!string.IsNullOrWhiteSpace(adminToken))
                req.Headers["X-Admin-Token"] = adminToken.Trim();
            byte[] bytes = Encoding.UTF8.GetBytes(json);
            req.ContentLength = bytes.Length;
            using (var s = req.GetRequestStream())
                s.Write(bytes, 0, bytes.Length);
            try
            {
                using (var resp = (HttpWebResponse)req.GetResponse())
                using (var sr = new StreamReader(resp.GetResponseStream(), Encoding.UTF8))
                    return sr.ReadToEnd();
            }
            catch (WebException wex)
            {
                throw new InvalidOperationException(ExtractWebError(wex));
            }
        }

        private static string ExtractWebError(WebException wex)
        {
            try
            {
                var resp = wex.Response as HttpWebResponse;
                if (resp != null)
                {
                    using (var sr = new StreamReader(resp.GetResponseStream(), Encoding.UTF8))
                    {
                        string raw = sr.ReadToEnd();
                        var d = Ser.Deserialize<Dictionary<string, object>>(raw);
                        if (d != null && d.ContainsKey("error") && d["error"] != null)
                            return string.Format("HTTP {0}: {1}", (int)resp.StatusCode, d["error"]);
                        return string.Format("HTTP {0}: {1}", (int)resp.StatusCode, resp.StatusDescription);
                    }
                }
            }
            catch { }
            return wex.Message;
        }

        private static string GetStr(Dictionary<string, object> d, string k, string def)
        {
            object v;
            return d.TryGetValue(k, out v) && v != null ? Convert.ToString(v) : def;
        }

        private static int GetInt(Dictionary<string, object> d, string k, int def)
        {
            object v;
            int n;
            return d.TryGetValue(k, out v) && v != null && int.TryParse(Convert.ToString(v), out n) ? n : def;
        }

        private static bool GetBool(Dictionary<string, object> d, string k, bool def)
        {
            object v;
            if (!d.TryGetValue(k, out v) || v == null) return def;
            if (v is bool) return (bool)v;
            bool b;
            return bool.TryParse(Convert.ToString(v), out b) ? b : def;
        }

        private static List<string> GetStrList(Dictionary<string, object> d, string k)
        {
            var res = new List<string>();
            object v;
            if (!d.TryGetValue(k, out v) || !(v is IEnumerable) || v is string) return res;
            foreach (var item in (IEnumerable)v)
                if (item != null) res.Add(Convert.ToString(item));
            return res;
        }
    }
}
