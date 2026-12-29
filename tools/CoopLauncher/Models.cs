using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;

namespace ZeroHourCoopLauncher
{
    public sealed class LauncherConfig
    {
        public string Mode { get; set; } = "local"; // "local" | "online"
        public string PlayerName { get; set; } = "Player";
        public string ClientId { get; set; } = "";
        public string OnlineServer { get; set; } = "";
        public string LocalServer { get; set; } = "";
        public int LocalHostPort { get; set; } = 8088;
        public string AdminToken { get; set; } = "";
        public string GameDir { get; set; } = "";
        public int Width { get; set; } = 1280;
        public int Height { get; set; } = 720;
        public bool Windowed { get; set; } = true;
        public bool AutoLaunch { get; set; } = true;
        public string Language { get; set; } = ""; // en, ru, uk, kk; empty = follow Windows
        public double CameraScale { get; set; } = 1.0; // client zoom-out multiplier, 1.0 = original
        public string GameLanguage { get; set; } = ""; // "" = as ticked in GenLauncher; "english"; "russian" (Contra patch)
    }

    public sealed class LobbySlotInfo
    {
        public int Index { get; set; }
        public string Role { get; set; } = "human";
        public string Faction { get; set; } = "usa";
        public int Team { get; set; } = 1;
        public string ClientId { get; set; } = "";
        public string PlayerName { get; set; } = "";
        public bool Ready { get; set; }
        public int StartPos { get; set; } // TheSuperHackers @feature QA 2026-12-20 1-based start spot, 0 = random

        public bool IsHuman { get { return string.Equals(Role, "human", StringComparison.OrdinalIgnoreCase); } }
        public bool IsClaimed { get { return IsHuman && !string.IsNullOrEmpty(ClientId); } }
    }

    public sealed class LobbyStateInfo
    {
        public int Revision { get; set; }
        public string Map { get; set; } = "Twilight Flame";
        public string Mod { get; set; } = "";
        public int Seed { get; set; } = 42;
        public bool AllowSpectators { get; set; } = true;
        public List<LobbySlotInfo> Slots { get; set; } = new List<LobbySlotInfo>();
    }

    public sealed class DiscoveredServerInfo
    {
        public string Address { get; set; } = "";
        public string Name { get; set; } = "";
        public string State { get; set; } = "idle";
        public string Map { get; set; } = "";
        public string Mod { get; set; } = "";
        public int HumansClaimed { get; set; }
        public int HumanSlots { get; set; }
        public int TotalSlots { get; set; }
        public int PingMs { get; set; }
        public bool IsSelfHosted { get; set; }

        public string DisplayLabel
        {
            get
            {
                string tag = IsSelfHosted ? " [HOST]" : "";
                string st = string.IsNullOrEmpty(State) ? "LOBBY" : (State == "idle" ? "LOBBY" : State.ToUpperInvariant());
                string shortMap = string.IsNullOrEmpty(Map) ? "" : Path.GetFileNameWithoutExtension(Map);
                return string.Format("{0}{1}  ({2})  ·  {3}  ·  {4}  ·  {5}/{6} players",
                    Name, tag, Address, st, shortMap, HumansClaimed, HumanSlots);
            }
        }
        public override string ToString() { return DisplayLabel; }
    }

    public static class ModMatcher
    {
        private static string Norm(string s)
        {
            if (string.IsNullOrWhiteSpace(s)) return "";
            var sb = new StringBuilder();
            foreach (char c in s.ToLowerInvariant())
            {
                if (char.IsLetterOrDigit(c)) sb.Append(c);
            }
            return sb.ToString();
        }

        public static string ServerModName(ModInfo mod)
        {
            if (mod == null || string.IsNullOrWhiteSpace(mod.RelativeOrFullPath)) return "";
            if (!string.IsNullOrWhiteSpace(mod.ModGroupName) && !string.IsNullOrWhiteSpace(mod.Version))
                return mod.ModGroupName + " " + mod.Version;
            return mod.DisplayName ?? "";
        }

        public static ModInfo FindLocalMod(string serverModName, List<ModInfo> localMods)
        {
            if (localMods == null || localMods.Count == 0) return null;
            if (string.IsNullOrWhiteSpace(serverModName))
                return localMods.FirstOrDefault(m => string.IsNullOrEmpty(m.RelativeOrFullPath)) ?? localMods[0];

            string needle = Norm(serverModName);
            foreach (var m in localMods)
            {
                if (string.IsNullOrEmpty(m.RelativeOrFullPath)) continue;
                if (Norm(ServerModName(m)) == needle ||
                    Norm(m.DisplayName) == needle ||
                    Norm(m.RelativeOrFullPath) == needle ||
                    Norm(m.Version) == needle)
                    return m;
            }
            foreach (var m in localMods)
            {
                if (string.IsNullOrEmpty(m.RelativeOrFullPath)) continue;
                string h = Norm(ServerModName(m) + " " + m.RelativeOrFullPath);
                if (h.Contains(needle) || needle.Contains(Norm(ServerModName(m))))
                    return m;
            }
            return null;
        }
    }

    public sealed class MatchConfig
    {
        public string GameDir { get; set; } = "";
        public string Map { get; set; } = "Twilight Flame";
        public List<string> Players { get; set; } = new List<string>
        {
            "human:china@1",
            "human:usa@1",
            "ai_hard:gla@2"
        };
        public string Name { get; set; } = "Host";
        public int Seed { get; set; } = 42;
        public int Port { get; set; } = 8088;
        public int Width { get; set; } = 1280;
        public int Height { get; set; } = 720;
        public bool Windowed { get; set; } = true;
        public bool RenderDiag { get; set; } = false;
        public string Mod { get; set; } = "";
        public List<string> ModAddons { get; set; } = new List<string>();
        public string AdminToken { get; set; } = "";
    }

    public sealed class JoinConfig
    {
        public string Server { get; set; } = "";
        public string Name { get; set; } = "Friend";
        public int Slot { get; set; } = 1;
        public bool Spectate { get; set; } = false;
        public int Width { get; set; } = 1280;
        public int Height { get; set; } = 720;
        public bool Windowed { get; set; } = true;
        public string GameDir { get; set; } = "";
        public string Mod { get; set; } = "";
        public List<string> ModAddons { get; set; } = new List<string>();
        public string AdminToken { get; set; } = "";
    }

    public sealed class PlayerSlotModel
    {
        public string Role { get; set; } = "human";   // human, ai_easy, ai_medium, ai_hard
        public string Faction { get; set; } = "china"; // canonical alias
        public int Team { get; set; } = 1;            // 1..4, or 0 for FFA

        public string ToSpec()
        {
            if (Team > 0)
                return string.Format("{0}:{1}@{2}", Role, Faction, Team);
            return string.Format("{0}:{1}", Role, Faction);
        }

        public static PlayerSlotModel FromSpec(string spec)
        {
            var m = new PlayerSlotModel();
            if (string.IsNullOrWhiteSpace(spec)) return m;
            string s = spec.Trim();
            int at = s.IndexOf('@');
            if (at >= 0)
            {
                int t;
                if (int.TryParse(s.Substring(at + 1).Trim(), out t) && t >= 1 && t <= 4)
                    m.Team = t;
                else
                    m.Team = 0;
                s = s.Substring(0, at);
            }
            else
            {
                m.Team = 0;
            }
            int colon = s.IndexOf(':');
            if (colon >= 0)
            {
                m.Role = NormalizeRole(s.Substring(0, colon));
                m.Faction = NormalizeFaction(s.Substring(colon + 1));
            }
            else
            {
                m.Role = "ai_hard";
                m.Faction = NormalizeFaction(s);
            }
            return m;
        }

        private static string NormalizeRole(string r)
        {
            string k = (r ?? "").Trim().ToLowerInvariant();
            if (k == "human" || k == "ai_easy" || k == "ai_medium" || k == "ai_hard") return k;
            if (k == "easy") return "ai_easy";
            if (k == "medium" || k == "med") return "ai_medium";
            if (k == "hard") return "ai_hard";
            return "human";
        }

        private static string NormalizeFaction(string f)
        {
            string k = (f ?? "").Trim().ToLowerInvariant();
            switch (k)
            {
                case "america": return "usa";
                case "superweapon": case "swg": return "usa_superweapon";
                case "laser": return "usa_laser";
                case "airforce": case "afg": return "usa_airforce";
                case "tank": return "china_tank";
                case "infantry": case "inf": return "china_infantry";
                case "nuke": return "china_nuke";
                case "toxin": case "tox": return "gla_toxin";
                case "demolition": case "demo": return "gla_demo";
                case "stealth": return "gla_stealth";
                default: return string.IsNullOrEmpty(k) ? "usa" : k;
            }
        }
    }

    public sealed class FactionItem
    {
        public string Code { get; set; }
        public string VanillaName { get; set; }
        public string ContraName { get; set; }
        public string Display(bool isContra) { return L.T(isContra ? ContraName : VanillaName); }
    }

    public static class FactionCatalog
    {
        public static readonly FactionItem[] All = new[]
        {
            new FactionItem { Code = "random",          VanillaName = "Random",                  ContraName = "Random" },
            new FactionItem { Code = "usa",             VanillaName = "USA (Vanilla)",           ContraName = "USA — Cybernetic General" },
            new FactionItem { Code = "usa_airforce",    VanillaName = "USA — Air Force General", ContraName = "USA — Air Force General" },
            new FactionItem { Code = "usa_laser",       VanillaName = "USA — Laser General",     ContraName = "USA — Laser General" },
            new FactionItem { Code = "usa_superweapon", VanillaName = "USA — Superweapon Gen.",  ContraName = "USA — Superweapon General" },
            new FactionItem { Code = "china",           VanillaName = "China (Vanilla)",         ContraName = "China — Flame General" },
            new FactionItem { Code = "china_tank",      VanillaName = "China — Tank General",    ContraName = "China — Tank General" },
            new FactionItem { Code = "china_infantry",  VanillaName = "China — Infantry Gen.",   ContraName = "China — Infantry General" },
            new FactionItem { Code = "china_nuke",      VanillaName = "China — Nuke General",    ContraName = "China — Nuke General" },
            new FactionItem { Code = "gla",             VanillaName = "GLA (Vanilla)",           ContraName = "GLA — Assault General" },
            new FactionItem { Code = "gla_toxin",       VanillaName = "GLA — Toxin General",     ContraName = "GLA — Toxin General" },
            new FactionItem { Code = "gla_demo",        VanillaName = "GLA — Demolition Gen.",   ContraName = "GLA — Demolition General" },
            new FactionItem { Code = "gla_stealth",     VanillaName = "GLA — Stealth General",   ContraName = "GLA — Stealth General" }
        };

        public static string GetDisplayName(string code, bool isContra)
        {
            foreach (var f in All)
                if (string.Equals(f.Code, code, StringComparison.OrdinalIgnoreCase))
                    return f.Display(isContra);
            return code;
        }
    }

    public sealed class ModAddonInfo
    {
        public string DisplayName { get; set; }
        public string Category { get; set; } // "Addon" or "Patch"
        public string RelativePath { get; set; }
        public bool IsSelected { get; set; }
    }

    public sealed class ModInfo
    {
        public string DisplayName { get; set; }
        public string ModGroupName { get; set; }
        public string Version { get; set; }
        public string RelativeOrFullPath { get; set; } // "" = Vanilla Zero Hour
        public bool IsContra { get; set; }
        public List<ModAddonInfo> Addons { get; set; } = new List<ModAddonInfo>();
        public override string ToString() { return DisplayName; }
    }

    public sealed class MapEntry
    {
        public string Name { get; set; }          // Clean display / short name
        public string CanonicalPath { get; set; } // What we pass to -map (e.g. "Twilight Flame" or "maps\armoredfury\armoredfury.map")
        public int MaxPlayers { get; set; }
        public string Source { get; set; }        // "Zero Hour", "Mod", "Custom"
        // TheSuperHackers @feature QA 2026-12-20 Map preview like the original lobby: extent and Player_N_Start
        // waypoints from MapCache.ini (world units; Y grows up, the preview draws it flipped).
        public double ExtentMinX, ExtentMinY, ExtentMaxX, ExtentMaxY;
        public List<double[]> StartSpots = new List<double[]>(); // index 0 = Player_1_Start
        public string DisplayLabel
        {
            get
            {
                string srcTag = Source == "Zero Hour" ? "" : (" [" + Source + "]");
                return string.Format("{0}  ({1}P){2}", Name, MaxPlayers > 0 ? MaxPlayers : 8, srcTag);
            }
        }
        public override string ToString() { return DisplayLabel; }
    }

    public static class JsonConfigStore
    {
        private static readonly JavaScriptSerializer Ser = new JavaScriptSerializer { MaxJsonLength = 4 * 1024 * 1024 };

        // The player's settings live in the patch folder and, since v0.1.20, also in the Windows profile, so that a new version
        // unpacked anywhere finds the nickname, the game folder and the rest. ZH_COOP_SETTINGS: another file, for tests.
        public static string ProfilePath
        {
            get
            {
                string test = Environment.GetEnvironmentVariable("ZH_COOP_SETTINGS");
                if (!string.IsNullOrEmpty(test)) return test;
                return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "ZeroHourCoop", "launcher.json");
            }
        }

        public static bool FoundOutsideProfile { get; private set; }

        // The file of the release ZIP has an empty clientId; one that a launcher has written has not.
        private static bool IsPlayersFile(string path)
        {
            try
            {
                if (!File.Exists(path)) return false;
                var dict = Ser.Deserialize<Dictionary<string, object>>(File.ReadAllText(path, Encoding.UTF8));
                return dict != null && GetStr(dict, "clientId", "").Length >= 4;
            }
            catch { return false; }
        }

        // The newest of profile and patch folder; if neither was ever used, the newest older version unpacked next to this one.
        private static string FindPlayersFile(string launcherPath)
        {
            string best = new[] { ProfilePath, launcherPath }.Where(IsPlayersFile).OrderByDescending(p => File.GetLastWriteTimeUtc(p)).FirstOrDefault();
            if (best != null) return best;
            try
            {
                var parent = Directory.GetParent(Path.GetDirectoryName(launcherPath));
                if (parent != null)
                    best = parent.GetDirectories()
                        .Where(d => File.Exists(Path.Combine(d.FullName, "ZeroHourCoopLauncher.exe")))
                        .Select(d => Path.Combine(d.FullName, "launcher.json"))
                        .Where(IsPlayersFile).OrderByDescending(p => File.GetLastWriteTimeUtc(p)).FirstOrDefault();
            }
            catch { }
            return best ?? launcherPath;
        }

        public static LauncherConfig LoadLauncher(string launcherPath, string matchPath, string joinPath, bool isRepoMode)
        {
            FoundOutsideProfile = false;
            if (!isRepoMode)
            {
                launcherPath = FindPlayersFile(launcherPath);
                FoundOutsideProfile = launcherPath != ProfilePath && IsPlayersFile(launcherPath);
            }
            var cfg = new LauncherConfig
            {
                Mode = isRepoMode ? "local" : "online",
                PlayerName = isRepoMode ? "Host" : "Player",
                ClientId = "c-" + Guid.NewGuid().ToString("N").Substring(0, 10)
            };

            // Seed defaults from legacy match.json / join.json if launcher.json does not exist yet
            if (!File.Exists(launcherPath))
            {
                if (File.Exists(matchPath))
                {
                    var m = LoadMatch(matchPath);
                    if (!string.IsNullOrWhiteSpace(m.Name)) cfg.PlayerName = m.Name;
                    if (!string.IsNullOrWhiteSpace(m.GameDir)) cfg.GameDir = m.GameDir;
                    if (m.Port > 0) cfg.LocalHostPort = m.Port;
                    if (m.Width > 0) cfg.Width = m.Width;
                    if (m.Height > 0) cfg.Height = m.Height;
                    cfg.Windowed = m.Windowed;
                }
                if (File.Exists(joinPath))
                {
                    var j = LoadJoin(joinPath);
                    if (!isRepoMode && !string.IsNullOrWhiteSpace(j.Name)) cfg.PlayerName = j.Name;
                    if (!string.IsNullOrWhiteSpace(j.Server))
                    {
                        // Non-RFC1918 / non-ZeroTier or explicit join server seeds OnlineServer
                        cfg.OnlineServer = j.Server;
                    }
                    if (string.IsNullOrWhiteSpace(cfg.GameDir) && !string.IsNullOrWhiteSpace(j.GameDir))
                        cfg.GameDir = j.GameDir;
                    if (!string.IsNullOrWhiteSpace(j.AdminToken))
                        cfg.AdminToken = j.AdminToken;
                    if (!isRepoMode && j.Width > 0) { cfg.Width = j.Width; cfg.Height = j.Height; cfg.Windowed = j.Windowed; }
                }
                return cfg;
            }

            try
            {
                var dict = Ser.Deserialize<Dictionary<string, object>>(File.ReadAllText(launcherPath, Encoding.UTF8));
                if (dict == null) return cfg;
                string mode = GetStr(dict, "mode", cfg.Mode);
                cfg.Mode = string.Equals(mode, "online", StringComparison.OrdinalIgnoreCase) ? "online" : "local";
                cfg.PlayerName = GetStr(dict, "playerName", cfg.PlayerName);
                string cid = GetStr(dict, "clientId", "");
                if (!string.IsNullOrWhiteSpace(cid) && cid.Length >= 4) cfg.ClientId = cid;
                cfg.OnlineServer = GetStr(dict, "onlineServer", cfg.OnlineServer);
                cfg.LocalServer = GetStr(dict, "localServer", cfg.LocalServer);
                cfg.LocalHostPort = GetInt(dict, "localHostPort", cfg.LocalHostPort);
                cfg.AdminToken = GetStr(dict, "adminToken", cfg.AdminToken);
                cfg.GameDir = GetStr(dict, "gameDir", cfg.GameDir);
                cfg.Width = GetInt(dict, "width", cfg.Width);
                cfg.Height = GetInt(dict, "height", cfg.Height);
                cfg.Windowed = GetBool(dict, "windowed", cfg.Windowed);
                cfg.AutoLaunch = GetBool(dict, "autoLaunch", cfg.AutoLaunch);
                cfg.Language = GetStr(dict, "language", cfg.Language);
                cfg.GameLanguage = GetStr(dict, "gameLanguage", cfg.GameLanguage);
                double cs; if (double.TryParse(GetStr(dict, "cameraScale", ""), System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out cs)) cfg.CameraScale = Math.Max(1.0, Math.Min(2.0, cs));
            }
            catch { }
            return cfg;
        }

        // Both places; a folder that cannot be written (Program Files) must not cost the player the settings.
        public static void SavePlayer(string launcherPath, LauncherConfig cfg, bool isRepoMode)
        {
            try { SaveLauncher(launcherPath, cfg); } catch { }
            if (isRepoMode) return;
            try
            {
                Directory.CreateDirectory(Path.GetDirectoryName(ProfilePath));
                string fresh = ProfilePath + ".new";
                SaveLauncher(fresh, cfg);
                if (File.Exists(ProfilePath)) File.Replace(fresh, ProfilePath, null); else File.Move(fresh, ProfilePath);
            }
            catch { }
        }

        public static void SaveLauncher(string path, LauncherConfig cfg)
        {
            var sb = new StringBuilder();
            sb.AppendLine("{");
            sb.AppendFormat("  \"mode\": {0},\r\n", JsonEscape(cfg.Mode ?? "local"));
            sb.AppendFormat("  \"playerName\": {0},\r\n", JsonEscape(cfg.PlayerName ?? "Player"));
            sb.AppendFormat("  \"clientId\": {0},\r\n", JsonEscape(cfg.ClientId ?? ""));
            sb.AppendFormat("  \"onlineServer\": {0},\r\n", JsonEscape(cfg.OnlineServer ?? ""));
            sb.AppendFormat("  \"localServer\": {0},\r\n", JsonEscape(cfg.LocalServer ?? ""));
            sb.AppendFormat("  \"localHostPort\": {0},\r\n", cfg.LocalHostPort > 0 ? cfg.LocalHostPort : 8088);
            sb.AppendFormat("  \"gameDir\": {0},\r\n", JsonEscape(cfg.GameDir ?? ""));
            sb.AppendFormat("  \"width\": {0},\r\n", cfg.Width);
            sb.AppendFormat("  \"height\": {0},\r\n", cfg.Height);
            sb.AppendFormat("  \"windowed\": {0},\r\n", cfg.Windowed ? "true" : "false");
            sb.AppendFormat("  \"language\": {0},\r\n", JsonEscape(cfg.Language ?? ""));
            sb.AppendFormat("  \"gameLanguage\": {0},\r\n", JsonEscape(cfg.GameLanguage ?? ""));
            sb.AppendFormat("  \"cameraScale\": {0},\r\n", JsonEscape(cfg.CameraScale.ToString("0.##", System.Globalization.CultureInfo.InvariantCulture)));
            sb.AppendFormat("  \"autoLaunch\": {0}", cfg.AutoLaunch ? "true" : "false");
            if (!string.IsNullOrWhiteSpace(cfg.AdminToken))
                sb.AppendFormat(",\r\n  \"adminToken\": {0}\r\n", JsonEscape(cfg.AdminToken));
            else
                sb.AppendLine();
            sb.AppendLine("}");
            File.WriteAllText(path, sb.ToString(), new UTF8Encoding(false));
        }

        public static MatchConfig LoadMatch(string path)
        {
            var cfg = new MatchConfig();
            if (!File.Exists(path)) return cfg;
            try
            {
                var dict = Ser.Deserialize<Dictionary<string, object>>(File.ReadAllText(path, Encoding.UTF8));
                if (dict == null) return cfg;
                cfg.GameDir = GetStr(dict, "gameDir", cfg.GameDir);
                cfg.Map = GetStr(dict, "map", cfg.Map);
                cfg.Name = GetStr(dict, "name", cfg.Name);
                cfg.Seed = GetInt(dict, "seed", cfg.Seed);
                cfg.Port = GetInt(dict, "port", cfg.Port);
                cfg.Width = GetInt(dict, "width", cfg.Width);
                cfg.Height = GetInt(dict, "height", cfg.Height);
                cfg.Windowed = GetBool(dict, "windowed", cfg.Windowed);
                cfg.RenderDiag = GetBool(dict, "renderDiag", cfg.RenderDiag);
                cfg.Mod = GetStr(dict, "mod", cfg.Mod);
                var players = GetStrList(dict, "players");
                if (players.Count > 0) cfg.Players = players;
                cfg.ModAddons = GetStrList(dict, "modAddons");
            }
            catch { }
            return cfg;
        }

        public static void SaveMatch(string path, MatchConfig cfg)
        {
            var sb = new StringBuilder();
            sb.AppendLine("{");
            sb.AppendFormat("  \"gameDir\": {0},\r\n", JsonEscape(cfg.GameDir ?? ""));
            sb.AppendFormat("  \"map\": {0},\r\n", JsonEscape(cfg.Map ?? "Twilight Flame"));
            sb.AppendFormat("  \"players\": [{0}],\r\n", string.Join(", ", cfg.Players.Select(JsonEscape)));
            sb.AppendFormat("  \"name\": {0},\r\n", JsonEscape(cfg.Name ?? "Host"));
            sb.AppendFormat("  \"seed\": {0},\r\n", cfg.Seed);
            sb.AppendFormat("  \"port\": {0},\r\n", cfg.Port);
            sb.AppendFormat("  \"width\": {0},\r\n", cfg.Width);
            sb.AppendFormat("  \"height\": {0},\r\n", cfg.Height);
            sb.AppendFormat("  \"windowed\": {0},\r\n", cfg.Windowed ? "true" : "false");
            sb.AppendFormat("  \"renderDiag\": {0},\r\n", cfg.RenderDiag ? "true" : "false");
            sb.AppendFormat("  \"mod\": {0},\r\n", JsonEscape(cfg.Mod ?? ""));
            sb.AppendFormat("  \"modAddons\": [{0}]", string.Join(", ", (cfg.ModAddons ?? new List<string>()).Select(JsonEscape)));
            if (!string.IsNullOrWhiteSpace(cfg.AdminToken))
                sb.AppendFormat(",\r\n  \"adminToken\": {0}\r\n", JsonEscape(cfg.AdminToken));
            else
                sb.AppendLine();
            sb.AppendLine("}");
            File.WriteAllText(path, sb.ToString(), new UTF8Encoding(false));
        }

        public static JoinConfig LoadJoin(string path)
        {
            var cfg = new JoinConfig();
            if (!File.Exists(path)) return cfg;
            try
            {
                var dict = Ser.Deserialize<Dictionary<string, object>>(File.ReadAllText(path, Encoding.UTF8));
                if (dict == null) return cfg;
                cfg.Server = GetStr(dict, "server", cfg.Server);
                cfg.Name = GetStr(dict, "name", cfg.Name);
                cfg.Slot = GetInt(dict, "slot", cfg.Slot);
                cfg.Spectate = GetBool(dict, "spectate", cfg.Spectate);
                cfg.Width = GetInt(dict, "width", cfg.Width);
                cfg.Height = GetInt(dict, "height", cfg.Height);
                cfg.Windowed = GetBool(dict, "windowed", cfg.Windowed);
                cfg.GameDir = GetStr(dict, "gameDir", cfg.GameDir);
                cfg.Mod = GetStr(dict, "mod", cfg.Mod);
                cfg.ModAddons = GetStrList(dict, "modAddons");
                cfg.AdminToken = GetStr(dict, "adminToken", cfg.AdminToken);
            }
            catch { }
            return cfg;
        }

        public static void SaveJoin(string path, JoinConfig cfg)
        {
            var sb = new StringBuilder();
            sb.AppendLine("{");
            sb.AppendFormat("  \"server\": {0},\r\n", JsonEscape(cfg.Server ?? ""));
            sb.AppendFormat("  \"name\": {0},\r\n", JsonEscape(cfg.Name ?? "Friend"));
            sb.AppendFormat("  \"slot\": {0},\r\n", cfg.Slot);
            sb.AppendFormat("  \"spectate\": {0},\r\n", cfg.Spectate ? "true" : "false");
            sb.AppendFormat("  \"width\": {0},\r\n", cfg.Width);
            sb.AppendFormat("  \"height\": {0},\r\n", cfg.Height);
            sb.AppendFormat("  \"windowed\": {0},\r\n", cfg.Windowed ? "true" : "false");
            sb.AppendFormat("  \"gameDir\": {0},\r\n", JsonEscape(cfg.GameDir ?? ""));
            sb.AppendFormat("  \"mod\": {0},\r\n", JsonEscape(cfg.Mod ?? ""));
            sb.AppendFormat("  \"modAddons\": [{0}]", string.Join(", ", (cfg.ModAddons ?? new List<string>()).Select(JsonEscape)));
            if (!string.IsNullOrWhiteSpace(cfg.AdminToken))
                sb.AppendFormat(",\r\n  \"adminToken\": {0}\r\n", JsonEscape(cfg.AdminToken));
            else
                sb.AppendLine();
            sb.AppendLine("}");
            File.WriteAllText(path, sb.ToString(), new UTF8Encoding(false));
        }

        private static string GetStr(Dictionary<string, object> d, string key, string def)
        {
            object v;
            return d.TryGetValue(key, out v) && v != null ? Convert.ToString(v) : def;
        }

        private static int GetInt(Dictionary<string, object> d, string key, int def)
        {
            object v;
            int n;
            if (d.TryGetValue(key, out v) && v != null && int.TryParse(Convert.ToString(v), out n)) return n;
            return def;
        }

        private static bool GetBool(Dictionary<string, object> d, string key, bool def)
        {
            object v;
            if (!d.TryGetValue(key, out v) || v == null) return def;
            if (v is bool) return (bool)v;
            bool b;
            return bool.TryParse(Convert.ToString(v), out b) ? b : def;
        }

        private static List<string> GetStrList(Dictionary<string, object> d, string key)
        {
            var res = new List<string>();
            object v;
            if (!d.TryGetValue(key, out v) || v == null) return res;
            var arr = v as System.Collections.IEnumerable;
            if (arr == null || v is string) return res;
            foreach (var item in arr)
            {
                if (item != null)
                {
                    string s = Convert.ToString(item).Trim();
                    if (!string.IsNullOrEmpty(s)) res.Add(s);
                }
            }
            return res;
        }

        private static string JsonEscape(string s)
        {
            var sb = new StringBuilder("\"");
            foreach (char c in s ?? "")
            {
                switch (c)
                {
                    case '\\': sb.Append("\\\\"); break;
                    case '"': sb.Append("\\\""); break;
                    case '\r': sb.Append("\\r"); break;
                    case '\n': sb.Append("\\n"); break;
                    case '\t': sb.Append("\\t"); break;
                    default:
                        if (c < 0x20) sb.AppendFormat("\\u{0:X4}", (int)c);
                        else sb.Append(c);
                        break;
                }
            }
            sb.Append("\"");
            return sb.ToString();
        }
    }

    public static class BigMapScanner
    {
        private static readonly Regex HexEsc = new Regex("_([0-9A-Fa-f]{2})", RegexOptions.Compiled);

        public static List<MapEntry> ScanMaps(string gameDir, ModInfo activeMod)
        {
            var byKey = new Dictionary<string, MapEntry>(StringComparer.OrdinalIgnoreCase);

            // 1. Base Zero Hour MapsZH.big
            if (!string.IsNullOrEmpty(gameDir))
            {
                string baseMapsBig = Path.Combine(gameDir, "MapsZH.big");
                if (File.Exists(baseMapsBig))
                    ParseArchiveMapCache(baseMapsBig, "Zero Hour", byKey);
            }

            // 2. Active mod archives (higher priority overrides MapCache entries)
            if (activeMod != null && !string.IsNullOrEmpty(activeMod.RelativeOrFullPath) && !string.IsNullOrEmpty(gameDir))
            {
                string modRoot = Path.IsPathRooted(activeMod.RelativeOrFullPath)
                    ? activeMod.RelativeOrFullPath
                    : Path.Combine(gameDir, activeMod.RelativeOrFullPath);
                if (Directory.Exists(modRoot))
                {
                    // Reverse alphabetical so !!Patch overrides !Base
                    var archives = Directory.GetFiles(modRoot)
                        .Where(f => f.EndsWith(".gib", StringComparison.OrdinalIgnoreCase) || f.EndsWith(".big", StringComparison.OrdinalIgnoreCase))
                        .OrderByDescending(Path.GetFileName, StringComparer.OrdinalIgnoreCase)
                        .ToList();
                    string label = string.IsNullOrEmpty(activeMod.ModGroupName) ? "Mod" : activeMod.ModGroupName;
                    foreach (var arch in archives)
                        ParseArchiveMapCache(arch, label, byKey);
                }
                else if (File.Exists(modRoot))
                {
                    ParseArchiveMapCache(modRoot, "Mod", byKey);
                }
            }

            // 3. User custom maps in Documents\Command and Conquer Generals Zero Hour Data\Maps
            try
            {
                string docsMaps = Path.Combine(
                    Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
                    "Command and Conquer Generals Zero Hour Data",
                    "Maps");
                if (Directory.Exists(docsMaps))
                {
                    string userCache = Path.Combine(docsMaps, "MapCache.ini");
                    if (File.Exists(userCache))
                        ParseMapCacheText(File.ReadAllText(userCache, Encoding.ASCII), "Custom", byKey);
                    foreach (var sub in Directory.GetDirectories(docsMaps))
                    {
                        string folderName = Path.GetFileName(sub);
                        string mapFile = Path.Combine(sub, folderName + ".map");
                        if (File.Exists(mapFile))
                        {
                            string key = mapFile.ToLowerInvariant();
                            if (!byKey.ContainsKey(key))
                            {
                                byKey[key] = new MapEntry
                                {
                                    Name = folderName,
                                    CanonicalPath = mapFile,
                                    MaxPlayers = 8,
                                    Source = "Custom"
                                };
                            }
                        }
                    }
                }
            }
            catch { }

            // Fallback defaults if scan returned empty
            if (byKey.Count == 0)
            {
                byKey["twilight flame"] = new MapEntry { Name = "Twilight Flame", CanonicalPath = "Twilight Flame", MaxPlayers = 8, Source = "Zero Hour" };
                byKey["tournament desert"] = new MapEntry { Name = "Tournament Desert", CanonicalPath = "Tournament Desert", MaxPlayers = 2, Source = "Zero Hour" };
            }

            return byKey.Values
                .OrderByDescending(m => m.Source != "Zero Hour" ? 1 : 0) // mod/custom maps easy to spot, or alphabetical
                .ThenBy(m => m.Name, StringComparer.OrdinalIgnoreCase)
                .ToList();
        }

        private static uint ReadBE32(BinaryReader br)
        {
            byte[] b = br.ReadBytes(4);
            if (b.Length < 4) return 0;
            return ((uint)b[0] << 24) | ((uint)b[1] << 16) | ((uint)b[2] << 8) | b[3];
        }

        private static void ParseArchiveMapCache(string archivePath, string sourceLabel, Dictionary<string, MapEntry> byKey)
        {
            try
            {
                using (var fs = File.OpenRead(archivePath))
                using (var br = new BinaryReader(fs))
                {
                    if (fs.Length < 16) return;
                    string magic = Encoding.ASCII.GetString(br.ReadBytes(4));
                    if (magic != "BIGF" && magic != "BIG4") return;
                    br.ReadUInt32();
                    uint numFiles = ReadBE32(br);
                    ReadBE32(br);
                    if (numFiles > 200000) return;

                    for (uint i = 0; i < numFiles; i++)
                    {
                        uint off = ReadBE32(br);
                        uint sz = ReadBE32(br);
                        var sb = new StringBuilder(64);
                        byte c;
                        while (fs.Position < fs.Length && (c = br.ReadByte()) != 0)
                            sb.Append((char)c);
                        string entryName = sb.ToString();
                        if (entryName.EndsWith("MapCache.ini", StringComparison.OrdinalIgnoreCase) && sz > 0 && sz < 8 * 1024 * 1024)
                        {
                            long savedPos = fs.Position;
                            fs.Seek(off, SeekOrigin.Begin);
                            byte[] raw = br.ReadBytes((int)sz);
                            string text = Encoding.ASCII.GetString(raw);
                            ParseMapCacheText(text, sourceLabel, byKey);
                            fs.Seek(savedPos, SeekOrigin.Begin);
                        }
                    }
                }
            }
            catch { }
        }

        private static void ParseMapCacheText(string text, string sourceLabel, Dictionary<string, MapEntry> byKey)
        {
            string currentPath = null;
            bool isMulti = false;
            int numPlayers = 0;
            double[] extMin = null, extMax = null;
            var starts = new SortedDictionary<int, double[]>();

            Action commit = () =>
            {
                if (string.IsNullOrEmpty(currentPath) || !isMulti || numPlayers < 2) return;
                // Extract clean map folder name from "maps\twilight flame\twilight flame.map"
                string norm = currentPath.Replace('/', '\\');
                string cleanName = Path.GetFileNameWithoutExtension(norm);
                if (string.IsNullOrWhiteSpace(cleanName)) return;
                // Skip obvious internal/test maps
                if (cleanName.StartsWith("_", StringComparison.Ordinal)) return;

                string niceName = ToTitleClean(cleanName);
                string key = norm.ToLowerInvariant();
                byKey[key] = new MapEntry
                {
                    Name = niceName,
                    CanonicalPath = norm,
                    MaxPlayers = numPlayers,
                    Source = sourceLabel,
                    ExtentMinX = extMin != null ? extMin[0] : 0, ExtentMinY = extMin != null ? extMin[1] : 0,
                    ExtentMaxX = extMax != null ? extMax[0] : 0, ExtentMaxY = extMax != null ? extMax[1] : 0,
                    StartSpots = Enumerable.Range(1, numPlayers).Select(n => starts.ContainsKey(n) ? starts[n] : null).ToList()
                };
            };

            using (var sr = new StringReader(text))
            {
                string line;
                while ((line = sr.ReadLine()) != null)
                {
                    string t = line.Trim();
                    if (t.StartsWith("MapCache ", StringComparison.OrdinalIgnoreCase))
                    {
                        commit();
                        string encoded = t.Substring(9).Trim();
                        currentPath = DecodeMapCacheKey(encoded);
                        isMulti = false;
                        numPlayers = 0;
                        extMin = null; extMax = null; starts.Clear();
                    }
                    else if (t.Equals("END", StringComparison.OrdinalIgnoreCase))
                    {
                        commit();
                        currentPath = null;
                    }
                    else if (currentPath != null)
                    {
                        if (t.StartsWith("isMultiplayer", StringComparison.OrdinalIgnoreCase))
                        {
                            int eq = t.IndexOf('=');
                            if (eq > 0)
                                isMulti = t.Substring(eq + 1).Trim().Equals("yes", StringComparison.OrdinalIgnoreCase);
                        }
                        else if (t.StartsWith("extentMin", StringComparison.OrdinalIgnoreCase)) extMin = ParseCoord(t);
                        else if (t.StartsWith("extentMax", StringComparison.OrdinalIgnoreCase)) extMax = ParseCoord(t);
                        else if (t.StartsWith("Player_", StringComparison.OrdinalIgnoreCase) && t.IndexOf("_Start", StringComparison.OrdinalIgnoreCase) > 0)
                        {
                            int n;
                            string num = t.Substring(7, t.IndexOf("_Start", StringComparison.OrdinalIgnoreCase) - 7);
                            var c = ParseCoord(t);
                            if (int.TryParse(num, out n) && c != null) starts[n] = c;
                        }
                        else if (t.StartsWith("numPlayers", StringComparison.OrdinalIgnoreCase))
                        {
                            int eq = t.IndexOf('=');
                            int p;
                            if (eq > 0 && int.TryParse(t.Substring(eq + 1).Trim(), out p))
                                numPlayers = p;
                        }
                    }
                }
            }
            commit();
        }

        // "extentMax = X:3000.00 Y:3000.00 Z:0.00" -> { 3000, 3000 }
        private static double[] ParseCoord(string line)
        {
            int eq = line.IndexOf('=');
            if (eq < 0) return null;
            double x = double.NaN, y = double.NaN;
            foreach (var part in line.Substring(eq + 1).Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries))
            {
                if (part.Length < 3 || part[1] != ':') continue;
                double v;
                if (!double.TryParse(part.Substring(2), NumberStyles.Float, CultureInfo.InvariantCulture, out v)) continue;
                if (part[0] == 'X' || part[0] == 'x') x = v;
                else if (part[0] == 'Y' || part[0] == 'y') y = v;
            }
            return double.IsNaN(x) || double.IsNaN(y) ? null : new[] { x, y };
        }

        private static string DecodeMapCacheKey(string encoded)
        {
            return HexEsc.Replace(encoded, m =>
            {
                int code;
                if (int.TryParse(m.Groups[1].Value, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out code))
                    return ((char)code).ToString();
                return m.Value;
            });
        }

        private static string ToTitleClean(string raw)
        {
            // Keep existing capitalization if it already has uppercase letters; otherwise Title Case words
            if (raw.Any(char.IsUpper)) return raw;
            var words = raw.Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            for (int i = 0; i < words.Length; i++)
            {
                if (words[i].Length > 0)
                    words[i] = char.ToUpperInvariant(words[i][0]) + words[i].Substring(1);
            }
            return string.Join(" ", words);
        }
    }
}
