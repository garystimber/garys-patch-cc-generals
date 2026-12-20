using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using Microsoft.Win32;

namespace ZeroHourCoopLauncher
{
    public sealed class NetAddressInfo
    {
        public string Ip { get; set; }
        public string InterfaceName { get; set; }
        public bool IsZeroTier { get; set; }
        public bool IsRadmin { get; set; }
        public bool IsLan { get; set; }
    }

    public sealed class AppPaths
    {
        public string RootDir { get; set; }
        public string GeneralsExe { get; set; }
        public string MatchJsonPath { get; set; }
        public string JoinJsonPath { get; set; }
        public string LauncherJsonPath { get; set; }
        public string MakeFriendPackageScript { get; set; }
        public bool IsRepoMode { get; set; }

        public static AppPaths Discover()
        {
            string exeDir = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\', '/');

            // 1. Standalone friend package mode: generalszh.exe sits directly next to the launcher
            // (and this folder itself is not the repo root).
            string localExe = Path.Combine(exeDir, "generalszh.exe");
            if (File.Exists(localExe) && !File.Exists(Path.Combine(exeDir, @"scripts\make-friend-package.ps1")))
            {
                return new AppPaths
                {
                    RootDir = exeDir,
                    GeneralsExe = localExe,
                    MatchJsonPath = Path.Combine(exeDir, "match.json"),
                    JoinJsonPath = Path.Combine(exeDir, "join.json"),
                    LauncherJsonPath = Path.Combine(exeDir, "launcher.json"),
                    MakeFriendPackageScript = null,
                    IsRepoMode = false
                };
            }

            // 2. Repo mode (build\launcher\ZeroHourCoopLauncher.exe or repo root)
            var candidates = new List<string> { exeDir };
            try
            {
                var d1 = Directory.GetParent(exeDir);
                if (d1 != null)
                {
                    candidates.Add(d1.FullName);
                    var d2 = Directory.GetParent(d1.FullName);
                    if (d2 != null) candidates.Add(d2.FullName);
                }
            }
            catch { }

            foreach (var root in candidates)
            {
                string repoExe = Path.Combine(root, @"build\win32-netcode\GeneralsMD\Release\generalszh.exe");
                string pkgScript = Path.Combine(root, @"scripts\make-friend-package.ps1");
                if (File.Exists(repoExe) || File.Exists(pkgScript))
                {
                    return new AppPaths
                    {
                        RootDir = root,
                        GeneralsExe = File.Exists(repoExe) ? repoExe : Path.Combine(root, "generalszh.exe"),
                        MatchJsonPath = Path.Combine(root, "match.json"),
                        JoinJsonPath = Path.Combine(root, "join.json"),
                        LauncherJsonPath = Path.Combine(root, "launcher.json"),
                        MakeFriendPackageScript = File.Exists(pkgScript) ? pkgScript : null,
                        IsRepoMode = true
                    };
                }
            }

            return new AppPaths
            {
                RootDir = exeDir,
                GeneralsExe = localExe,
                MatchJsonPath = Path.Combine(exeDir, "match.json"),
                JoinJsonPath = Path.Combine(exeDir, "join.json"),
                LauncherJsonPath = Path.Combine(exeDir, "launcher.json"),
                MakeFriendPackageScript = null,
                IsRepoMode = false
            };
        }
    }

    public static class SystemHelper
    {
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        private static extern bool CreateHardLinkW(string lpFileName, string lpExistingFileName, IntPtr lpSecurityAttributes);

        public static bool IsVcRedistX86Installed()
        {
            try
            {
                string[] required = { "vcruntime140.dll", "msvcp140.dll", "msvcp140_atomic_wait.dll" };
                // Check app-local DLLs next to the launcher/game executable first (bundled in friend zip).
                string appDir = AppDomain.CurrentDomain.BaseDirectory;
                if (!string.IsNullOrEmpty(appDir) && required.All(f => File.Exists(Path.Combine(appDir, f))))
                    return true;

                // On 64-bit Windows, 32-bit system DLLs live in SysWOW64; on 32-bit Windows, System32.
                string sysWow = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "SysWOW64");
                string dir = Directory.Exists(sysWow) ? sysWow : Environment.GetFolderPath(Environment.SpecialFolder.System);
                return required.All(f => File.Exists(Path.Combine(dir, f)));
            }
            catch
            {
                return true;
            }
        }

        public static string FindZeroHourDir(string configured)
        {
            var candidates = new List<string>();
            if (!string.IsNullOrWhiteSpace(configured))
                candidates.Add(configured.Trim());

            // 1. EA / Steam registry keys
            foreach (var regPath in new[]
            {
                @"SOFTWARE\WOW6432Node\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour",
                @"SOFTWARE\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour"
            })
            {
                try
                {
                    using (var key = Registry.LocalMachine.OpenSubKey(regPath))
                    {
                        var v = key != null ? key.GetValue("InstallPath") as string : null;
                        if (!string.IsNullOrWhiteSpace(v))
                            candidates.Add(v.TrimEnd('\\', '/'));
                    }
                }
                catch { }
            }

            // 2. Steam roots + libraryfolders.vdf
            var steamRoots = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            try
            {
                using (var k = Registry.CurrentUser.OpenSubKey(@"Software\Valve\Steam"))
                {
                    var sp = k != null ? k.GetValue("SteamPath") as string : null;
                    if (!string.IsNullOrWhiteSpace(sp)) steamRoots.Add(sp.Replace('/', '\\').TrimEnd('\\'));
                }
            }
            catch { }
            try
            {
                using (var k = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\WOW6432Node\Valve\Steam"))
                {
                    var sp = k != null ? k.GetValue("InstallPath") as string : null;
                    if (!string.IsNullOrWhiteSpace(sp)) steamRoots.Add(sp.Replace('/', '\\').TrimEnd('\\'));
                }
            }
            catch { }

            foreach (var fb in new[] { @"C:\Program Files (x86)\Steam", @"C:\Program Files\Steam", @"C:\Steam", @"D:\Steam", @"D:\SteamLibrary", @"E:\SteamLibrary" })
                steamRoots.Add(fb);

            var libs = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var sr in steamRoots)
            {
                if (!Directory.Exists(sr)) continue;
                libs.Add(sr);
                string vdf = Path.Combine(sr, @"steamapps\libraryfolders.vdf");
                if (File.Exists(vdf))
                {
                    try
                    {
                        string content = File.ReadAllText(vdf);
                        foreach (Match m in Regex.Matches(content, "\"path\"\\s+\"([^\"]+)\""))
                        {
                            string p = m.Groups[1].Value.Replace("\\\\", "\\").TrimEnd('\\');
                            if (!string.IsNullOrWhiteSpace(p)) libs.Add(p);
                        }
                    }
                    catch { }
                }
            }

            string[] zhNames =
            {
                "Command & Conquer Generals - Zero Hour",
                "Command and Conquer Generals Zero Hour",
                "Command and Conquer Generals - Zero Hour"
            };
            foreach (var lib in libs)
                foreach (var zn in zhNames)
                    candidates.Add(Path.Combine(lib, @"steamapps\common", zn));

            foreach (var c in candidates)
            {
                try
                {
                    if (!string.IsNullOrWhiteSpace(c) && File.Exists(Path.Combine(c, "INIZH.big")))
                        return c;
                }
                catch { }
            }
            return "";
        }

        public static List<ModInfo> ScanMods(string gameDir)
        {
            var mods = new List<ModInfo>
            {
                new ModInfo
                {
                    DisplayName = "Vanilla Zero Hour (No Mod)",
                    ModGroupName = "Zero Hour",
                    Version = "",
                    RelativeOrFullPath = "",
                    IsContra = false
                }
            };

            if (string.IsNullOrWhiteSpace(gameDir) || !Directory.Exists(gameDir))
                return mods;

            // Scan GenLauncher GLM\<ModName>\<Version>\*.gib|*.big
            string glmDir = Path.Combine(gameDir, "GLM");
            if (Directory.Exists(glmDir))
            {
                try
                {
                    foreach (var modGroupPath in Directory.GetDirectories(glmDir).OrderBy(d => d, StringComparer.OrdinalIgnoreCase))
                    {
                        string modGroup = Path.GetFileName(modGroupPath);
                        bool isContra = modGroup.IndexOf("contra", StringComparison.OrdinalIgnoreCase) >= 0;

                        // Discover installed Addons and Patches for this mod group
                        var groupAddons = new List<ModAddonInfo>();
                        ScanAddonCategory(gameDir, Path.Combine(modGroupPath, "Addons"), "Addon", groupAddons);
                        ScanAddonCategory(gameDir, Path.Combine(modGroupPath, "Patches"), "Patch", groupAddons);

                        foreach (var verPath in Directory.GetDirectories(modGroupPath).OrderByDescending(d => d, StringComparer.OrdinalIgnoreCase))
                        {
                            string verName = Path.GetFileName(verPath);
                            if (verName.Equals("Addons", StringComparison.OrdinalIgnoreCase) ||
                                verName.Equals("Patches", StringComparison.OrdinalIgnoreCase))
                                continue;

                            bool hasArchives = Directory.GetFiles(verPath)
                                .Any(f => f.EndsWith(".gib", StringComparison.OrdinalIgnoreCase) || f.EndsWith(".big", StringComparison.OrdinalIgnoreCase));
                            if (!hasArchives) continue;

                            string rel = MakeRelative(gameDir, verPath);
                            mods.Add(new ModInfo
                            {
                                DisplayName = string.Format("{0}  ({1})", modGroup, verName),
                                ModGroupName = modGroup,
                                Version = verName,
                                RelativeOrFullPath = rel,
                                IsContra = isContra,
                                Addons = groupAddons.Select(a => new ModAddonInfo
                                {
                                    DisplayName = a.DisplayName,
                                    Category = a.Category,
                                    RelativePath = a.RelativePath,
                                    IsSelected = false
                                }).ToList()
                            });
                        }
                    }
                }
                catch { }
            }

            return mods;
        }

        private static void ScanAddonCategory(string gameDir, string catDir, string category, List<ModAddonInfo> dst)
        {
            if (!Directory.Exists(catDir)) return;
            try
            {
                foreach (var addonDir in Directory.GetDirectories(catDir).OrderBy(d => d, StringComparer.OrdinalIgnoreCase))
                {
                    string addonName = Path.GetFileName(addonDir);
                    // Version subfolder(s) or direct files
                    var subDirs = Directory.GetDirectories(addonDir).OrderByDescending(d => d, StringComparer.OrdinalIgnoreCase).ToList();
                    if (subDirs.Count > 0)
                    {
                        foreach (var verDir in subDirs)
                        {
                            bool hasArch = Directory.GetFiles(verDir)
                                .Any(f => f.EndsWith(".gib", StringComparison.OrdinalIgnoreCase) || f.EndsWith(".big", StringComparison.OrdinalIgnoreCase));
                            if (!hasArch) continue;
                            string ver = Path.GetFileName(verDir);
                            dst.Add(new ModAddonInfo
                            {
                                DisplayName = string.Format("[{0}] {1} ({2})", category, addonName, ver),
                                Category = category,
                                RelativePath = MakeRelative(gameDir, verDir)
                            });
                        }
                    }
                    else
                    {
                        bool hasArch = Directory.GetFiles(addonDir)
                            .Any(f => f.EndsWith(".gib", StringComparison.OrdinalIgnoreCase) || f.EndsWith(".big", StringComparison.OrdinalIgnoreCase));
                        if (hasArch)
                        {
                            dst.Add(new ModAddonInfo
                            {
                                DisplayName = string.Format("[{0}] {1}", category, addonName),
                                Category = category,
                                RelativePath = MakeRelative(gameDir, addonDir)
                            });
                        }
                    }
                }
            }
            catch { }
        }

        // TheSuperHackers @feature QA 2026-12-20 Game text language. Zero Hour picks its text from the installed
        // language files; Contra ships Russian as a GenLauncher patch ("Russian language and Legacy hotkeys").
        // Returns that patch folder for the given mod (same version first), or null if it is not installed.
        public static string FindLanguagePatch(ModInfo mod, string gameLanguage)
        {
            if (mod == null || string.IsNullOrWhiteSpace(gameLanguage) || mod.Addons == null) return null;
            var hits = mod.Addons.Where(a => a.Category == "Patch" && a.RelativePath != null &&
                (a.DisplayName ?? "").IndexOf(gameLanguage, StringComparison.OrdinalIgnoreCase) >= 0).ToList();
            var sameVer = hits.FirstOrDefault(a => !string.IsNullOrEmpty(mod.Version) &&
                Path.GetFileName(a.RelativePath).Equals(mod.Version, StringComparison.OrdinalIgnoreCase));
            var pick = sameVer ?? hits.FirstOrDefault();
            return pick != null ? pick.RelativePath : null;
        }

        public static bool HasLanguagePatch(IEnumerable<ModInfo> mods, string gameLanguage)
        {
            return mods != null && mods.Any(m => FindLanguagePatch(m, gameLanguage) != null);
        }

        private static bool IsLanguagePatch(string relPath)
        {
            // GenLauncher language patches are named "<Language> language and <X> hotkeys".
            return (relPath ?? "").IndexOf(" language", StringComparison.OrdinalIgnoreCase) >= 0;
        }

        public sealed class GenLauncherPick
        {
            public string Category; // "Addon" or "Patch"
            public string Name;
            public string RelativePath;
        }

        // TheSuperHackers @feature QA 2026-12-20 Respect GenLauncher: the addons and patches ticked in GenLauncher
        // (.GenLauncherFolder\GenLauncherCfg.yaml, IsSelected + Installed, DependenceName = this mod) are applied on
        // top of the mod exactly like GenLauncher does when it starts the game. They are client-side (art, text,
        // hotkeys); the dedicated server keeps the plain mod and nothing here is compared between players.
        public static List<GenLauncherPick> GetGenLauncherSelections(string gameDir, ModInfo mod)
        {
            var result = new List<GenLauncherPick>();
            if (mod == null || string.IsNullOrEmpty(mod.RelativeOrFullPath) || string.IsNullOrWhiteSpace(gameDir)) return result;
            string cfgPath = Path.Combine(gameDir, ".GenLauncherFolder", "GenLauncherCfg.yaml");
            if (!File.Exists(cfgPath)) return result;

            string[] lines;
            try { lines = File.ReadAllLines(cfgPath); } catch { return result; }

            string section = "";
            bool groupSel = false;
            Dictionary<string, string> cur = null;
            var entries = new List<KeyValuePair<string, Dictionary<string, string>>>();
            Func<string, string> clean = v => v.Trim().Trim('\'', '"');
            foreach (var raw in lines)
            {
                string line = raw.TrimEnd();
                if (line.Length == 0) continue;
                if (!line.StartsWith(" ") && !line.StartsWith("-") && line.EndsWith(":"))
                {
                    section = line.TrimEnd(':'); cur = null; continue;
                }
                if (!line.StartsWith(" ") && !line.StartsWith("-")) { section = ""; cur = null; continue; }
                if (section != "Addons" && section != "Patches") continue;
                if (line.StartsWith("- IsSelected:"))
                {
                    groupSel = clean(line.Substring(13)).Equals("true", StringComparison.OrdinalIgnoreCase);
                    cur = null; continue;
                }
                if (line.StartsWith("  - IsSelected:"))
                {
                    cur = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                    cur["IsSelected"] = clean(line.Substring(15));
                    cur["GroupSelected"] = groupSel ? "true" : "false";
                    entries.Add(new KeyValuePair<string, Dictionary<string, string>>(section, cur));
                    continue;
                }
                if (cur != null && line.StartsWith("    ") && !line.StartsWith("     "))
                {
                    int c = line.IndexOf(':');
                    if (c > 0) cur[line.Substring(0, c).Trim()] = clean(line.Substring(c + 1));
                    continue;
                }
                if (line.StartsWith("  ") && !line.StartsWith("   ")) cur = null; // back at group level
            }

            string groupDir = Path.Combine(gameDir, "GLM", mod.ModGroupName ?? "");
            foreach (var kv in entries)
            {
                var e = kv.Value;
                string v;
                Func<string, bool> isTrue = k => e.TryGetValue(k, out v) && v.Equals("true", StringComparison.OrdinalIgnoreCase);
                if (!isTrue("GroupSelected") || !isTrue("IsSelected") || !isTrue("Installed")) continue;
                string dep = e.TryGetValue("DependenceName", out v) ? v : "";
                if (!dep.Equals(mod.ModGroupName ?? "", StringComparison.OrdinalIgnoreCase)) continue;
                string name = e.TryGetValue("Name", out v) ? v : "";
                string ver = e.TryGetValue("Version", out v) ? v : "";
                if (string.IsNullOrWhiteSpace(name)) continue;

                string cat = kv.Key == "Patches" ? "Patch" : "Addon";
                string baseDir = Path.Combine(groupDir, kv.Key, name);
                string dir = Path.Combine(baseDir, ver);
                if (!Directory.Exists(dir) && Directory.Exists(baseDir))
                {
                    // Fall back to whatever version of this addon is on disk, the mod's own version first.
                    dir = Directory.GetDirectories(baseDir)
                        .OrderByDescending(d => Path.GetFileName(d).Equals(mod.Version ?? "", StringComparison.OrdinalIgnoreCase))
                        .ThenByDescending(d => d, StringComparer.OrdinalIgnoreCase)
                        .FirstOrDefault() ?? "";
                }
                if (string.IsNullOrEmpty(dir) || !Directory.Exists(dir)) continue;
                result.Add(new GenLauncherPick { Category = cat, Name = name, RelativePath = MakeRelative(gameDir, dir) });
            }
            // GenLauncher lays addons first and patches over them.
            return result.OrderBy(p => p.Category == "Patch" ? 1 : 0).ToList();
        }

        // What actually goes on top of the mod: GenLauncher's ticks, with the game language from Options applied
        // ("" = keep GenLauncher's language patch, "english" = none, "russian" = Russian patch).
        public static List<string> ResolveClientAddons(string gameDir, ModInfo mod, string gameLanguage, Action<string> log)
        {
            var picks = GetGenLauncherSelections(gameDir, mod);
            var paths = picks.Select(p => p.RelativePath).ToList();
            if (!string.IsNullOrWhiteSpace(gameLanguage))
            {
                paths.RemoveAll(IsLanguagePatch);
                if (!gameLanguage.Equals("english", StringComparison.OrdinalIgnoreCase))
                {
                    string lp = FindLanguagePatch(mod, gameLanguage);
                    if (lp != null) paths.Add(lp);
                }
            }
            if (log != null && paths.Count > 0)
                log("[Client] Addons/patches on top of " + mod.DisplayName + ": " + string.Join("; ", paths.Select(Path.GetFileName).ToArray()));
            return paths;
        }

        public static string StageMod(string gameDir, string modSpec, IEnumerable<string> addons, Action<string> log)
        {
            if (string.IsNullOrWhiteSpace(modSpec)) return "";
            string spec = modSpec.Trim();
            string modPath = Path.IsPathRooted(spec) ? spec : Path.Combine(gameDir, spec);
            if (!File.Exists(modPath) && !Directory.Exists(modPath))
                throw new InvalidOperationException("Mod folder not found: " + modPath);

            var addonList = (addons ?? Enumerable.Empty<string>()).Where(a => !string.IsNullOrWhiteSpace(a)).ToList();
            if (File.Exists(modPath) && modPath.EndsWith(".big", StringComparison.OrdinalIgnoreCase) && addonList.Count == 0)
                return modPath;

            // Collect archives lowest -> highest priority so BIGFileSystem::loadMods (overwrite=TRUE, ascending)
            // applies !!Patch AFTER !Base and Addons/Patches AFTER Base Mod.
            var ordered = new List<string>();
            // GenLauncher installs an addon/patch by copying its files over the mod's, so an archive with the same
            // file name REPLACES the base one (e.g. the Russian patch ships an empty !..._English.gib to switch
            // the English text off). Mirror that: drop the earlier archive with the same name.
            Action<string> addArchive = f =>
            {
                string name = Path.GetFileName(f);
                ordered.RemoveAll(o => Path.GetFileName(o).Equals(name, StringComparison.OrdinalIgnoreCase));
                ordered.Add(f);
            };
            Action<string> addTier = tierPath =>
            {
                if (File.Exists(tierPath))
                {
                    if (tierPath.EndsWith(".big", StringComparison.OrdinalIgnoreCase) || tierPath.EndsWith(".gib", StringComparison.OrdinalIgnoreCase))
                        addArchive(tierPath);
                    return;
                }
                if (Directory.Exists(tierPath))
                {
                    var files = Directory.GetFiles(tierPath)
                        .Where(f => f.EndsWith(".big", StringComparison.OrdinalIgnoreCase) || f.EndsWith(".gib", StringComparison.OrdinalIgnoreCase))
                        .OrderByDescending(Path.GetFileName, StringComparer.OrdinalIgnoreCase);
                    foreach (var f in files) addArchive(f);
                }
            };

            addTier(modPath);
            foreach (var a in addonList)
            {
                string ap = Path.IsPathRooted(a.Trim()) ? a.Trim() : Path.Combine(gameDir, a.Trim());
                if (!File.Exists(ap) && !Directory.Exists(ap))
                    throw new InvalidOperationException("Mod addon not found: " + ap);
                addTier(ap);
            }

            if (ordered.Count == 0)
                throw new InvalidOperationException("No .big or .gib archives found in: " + modPath);

            var manifestLines = new List<string>();
            for (int i = 0; i < ordered.Count; i++)
            {
                var fi = new FileInfo(ordered[i]);
                string dstName = string.Format("{0:D3}_{1}.big", i + 1, Path.GetFileNameWithoutExtension(ordered[i]));
                manifestLines.Add(string.Format("{0}|{1}|{2}|{3}", dstName, fi.FullName.ToLowerInvariant(), fi.Length, fi.LastWriteTimeUtc.Ticks));
            }
            string manifestText = string.Join("\n", manifestLines);
            string sig;
            using (var sha = SHA256.Create())
            {
                byte[] hash = sha.ComputeHash(Encoding.UTF8.GetBytes(manifestText));
                sig = BitConverter.ToString(hash).Replace("-", "").Substring(0, 12).ToLowerInvariant();
            }

            string localApp = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
            string gameRoot = Path.GetPathRoot(gameDir) ?? "";
            string localRoot = Path.GetPathRoot(localApp) ?? "";
            string stageDir;
            if (gameRoot.Equals(localRoot, StringComparison.OrdinalIgnoreCase))
                stageDir = Path.Combine(localApp, "ZeroHourCoop", "ModStage", sig);
            else
                stageDir = Path.Combine(gameDir, ".ZeroHourCoopStage", sig);

            try
            {
                Directory.CreateDirectory(stageDir);
            }
            catch
            {
                stageDir = Path.Combine(localApp, "ZeroHourCoop", "ModStage", sig);
                Directory.CreateDirectory(stageDir);
            }

            // Reuse immediately if already staged with matching manifest (safe for concurrent server/client/spectator!)
            string manifestPath = Path.Combine(stageDir, "_manifest.txt");
            if (File.Exists(manifestPath))
            {
                try
                {
                    string existing = File.ReadAllText(manifestPath, Encoding.UTF8).Trim();
                    if (existing == manifestText.Trim() &&
                        manifestLines.All(l => File.Exists(Path.Combine(stageDir, l.Split('|')[0]))))
                    {
                        if (log != null) log("[Mod] Reusing cached staged mod -> " + stageDir);
                        return stageDir;
                    }
                }
                catch { }
            }

            try
            {
                foreach (var old in Directory.GetFiles(stageDir)) File.Delete(old);
            }
            catch
            {
                stageDir = stageDir + "_" + System.Diagnostics.Process.GetCurrentProcess().Id;
                Directory.CreateDirectory(stageDir);
                manifestPath = Path.Combine(stageDir, "_manifest.txt");
            }

            int idx = 1;
            int hardlinked = 0, copied = 0;
            foreach (var src in ordered)
            {
                string dst = Path.Combine(stageDir, string.Format("{0:D3}_{1}.big", idx++, Path.GetFileNameWithoutExtension(src)));
                if (CreateHardLinkW(dst, src, IntPtr.Zero))
                {
                    hardlinked++;
                }
                else
                {
                    File.Copy(src, dst, true);
                    copied++;
                }
            }
            try { File.WriteAllText(manifestPath, manifestText, Encoding.UTF8); } catch { }
            if (log != null)
                log(string.Format("[Mod] Staged {0} archive(s) ({1} hardlinked, {2} copied) -> {3}", ordered.Count, hardlinked, copied, stageDir));
            return stageDir;
        }

        public static List<NetAddressInfo> GetLocalAddresses()
        {
            var list = new List<NetAddressInfo>();
            try
            {
                foreach (var ni in NetworkInterface.GetAllNetworkInterfaces())
                {
                    if (ni.OperationalStatus != OperationalStatus.Up) continue;
                    if (ni.NetworkInterfaceType == NetworkInterfaceType.Loopback) continue;
                    string name = ni.Name ?? "";
                    string desc = ni.Description ?? "";
                    string combined = name + " " + desc;
                    if (combined.IndexOf("vEthernet", StringComparison.OrdinalIgnoreCase) >= 0 ||
                        combined.IndexOf("WSL", StringComparison.OrdinalIgnoreCase) >= 0 ||
                        combined.IndexOf("Hyper-V", StringComparison.OrdinalIgnoreCase) >= 0)
                        continue;

                    foreach (var ua in ni.GetIPProperties().UnicastAddresses)
                    {
                        if (ua.Address.AddressFamily != AddressFamily.InterNetwork) continue;
                        string ip = ua.Address.ToString();
                        if (ip.StartsWith("127.") || ip.StartsWith("169.254.")) continue;
                        bool isZt = combined.IndexOf("ZeroTier", StringComparison.OrdinalIgnoreCase) >= 0;
                        bool isRadmin = combined.IndexOf("Radmin", StringComparison.OrdinalIgnoreCase) >= 0;
                        list.Add(new NetAddressInfo
                        {
                            Ip = ip,
                            InterfaceName = name,
                            IsZeroTier = isZt,
                            IsRadmin = isRadmin,
                            IsLan = !isZt && !isRadmin
                        });
                    }
                }
            }
            catch { }

            return list
                .OrderByDescending(a => a.IsZeroTier ? 3 : (a.IsRadmin ? 2 : 1))
                .ThenBy(a => a.InterfaceName, StringComparer.OrdinalIgnoreCase)
                .ToList();
        }

        public static string MakeRelative(string baseDir, string fullPath)
        {
            string b = baseDir.TrimEnd('\\', '/') + "\\";
            if (fullPath.StartsWith(b, StringComparison.OrdinalIgnoreCase))
                return fullPath.Substring(b.Length);
            return fullPath;
        }
    }
}
