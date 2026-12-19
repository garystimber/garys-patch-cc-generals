using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Text;
using System.Threading.Tasks;
using System.Web.Script.Serialization;

namespace ZeroHourCoopLauncher
{
    // Auto-update from GitHub Releases: the latest release's tag is the version ("v0.2"), and its .zip asset is
    // the friend package. The update is applied by a small PowerShell script after the launcher exits, so the
    // running exe can be replaced. User files (launcher.json, logs) are never overwritten.
    public static class Updater
    {
        public const string Repo = "garystimber/garys-patch-cc-generals";
        private static readonly string[] KeepUserFiles = { "launcher.json", "logs" };

        public sealed class ReleaseInfo
        {
            public string Tag;
            public string ZipUrl;
            public string ZipName;
        }

        public static Task<ReleaseInfo> CheckLatestAsync()
        {
            return Task.Run(() =>
            {
                try
                {
                    ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
                    using (var wc = new WebClient())
                    {
                        wc.Headers[HttpRequestHeader.UserAgent] = "GarysPatch-Launcher";
                        wc.Headers[HttpRequestHeader.Accept] = "application/vnd.github+json";
                        string json = wc.DownloadString("https://api.github.com/repos/" + Repo + "/releases/latest");
                        var root = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(json);
                        var info = new ReleaseInfo { Tag = Convert.ToString(root["tag_name"]) };
                        object assetsObj;
                        // JavaScriptSerializer returns JSON arrays as ArrayList (sometimes object[]): accept any list.
                        var assets = root.TryGetValue("assets", out assetsObj) ? assetsObj as System.Collections.IEnumerable : null;
                        if (assets != null && !(assetsObj is string))
                        {
                            foreach (var a in assets)
                            {
                                var d = a as Dictionary<string, object>;
                                string name = d != null ? Convert.ToString(d["name"]) : "";
                                if (name.EndsWith(".zip", StringComparison.OrdinalIgnoreCase))
                                {
                                    info.ZipName = name;
                                    info.ZipUrl = Convert.ToString(d["browser_download_url"]);
                                    break;
                                }
                            }
                        }
                        return info;
                    }
                }
                catch (WebException ex)
                {
                    // 404 = the repo has no release yet: nothing newer exists, so this install is up to date.
                    var resp = ex.Response as HttpWebResponse;
                    if (resp != null && resp.StatusCode == HttpStatusCode.NotFound) return new ReleaseInfo { Tag = "" };
                    return null;
                }
                catch { return null; }
            });
        }

        // "v0.10" > "v0.9"; non-numeric parts are ignored.
        public static bool IsNewer(string tag, string current)
        {
            var a = ParseVersion(tag);
            var b = ParseVersion(current);
            for (int i = 0; i < Math.Max(a.Length, b.Length); i++)
            {
                int x = i < a.Length ? a[i] : 0, y = i < b.Length ? b[i] : 0;
                if (x != y) return x > y;
            }
            return false;
        }

        private static int[] ParseVersion(string v)
        {
            return (v ?? "").TrimStart('v', 'V').Split('.', '-', '+')
                .Select(p => { int n; return int.TryParse(new string(p.TakeWhile(char.IsDigit).ToArray()), out n) ? n : 0; })
                .ToArray();
        }

        public static Task<string> DownloadAsync(ReleaseInfo rel, Action<int> progress)
        {
            string dir = Path.Combine(Path.GetTempPath(), "GarysPatchUpdate");
            if (Directory.Exists(dir)) Directory.Delete(dir, true);
            Directory.CreateDirectory(dir);
            string zip = Path.Combine(dir, "update.zip");
            var tcs = new TaskCompletionSource<string>();
            var wc = new WebClient();
            wc.Headers[HttpRequestHeader.UserAgent] = "GarysPatch-Launcher";
            wc.DownloadProgressChanged += (s, e) => progress(e.ProgressPercentage);
            wc.DownloadFileCompleted += (s, e) =>
            {
                wc.Dispose();
                if (e.Error != null) { tcs.TrySetException(e.Error); return; }
                try
                {
                    string extracted = Path.Combine(dir, "files");
                    ZipFile.ExtractToDirectory(zip, extracted);
                    // Accept either a flat ZIP or one with a single top-level folder.
                    var top = Directory.GetDirectories(extracted);
                    if (top.Length == 1 && Directory.GetFiles(extracted).Length == 0) extracted = top[0];
                    if (!File.Exists(Path.Combine(extracted, "ZeroHourCoopLauncher.exe")))
                        throw new InvalidDataException("ZeroHourCoopLauncher.exe is not in the update");
                    tcs.TrySetResult(extracted);
                }
                catch (Exception ex) { tcs.TrySetException(ex); }
            };
            wc.DownloadFileAsync(new Uri(rel.ZipUrl), zip);
            return tcs.Task;
        }

        // Writes and starts the apply script; the caller must exit right after.
        public static void ApplyAndRestart(string extractedDir, string installDir)
        {
            string script = Path.Combine(Path.GetTempPath(), "GarysPatchUpdate", "apply.ps1");
            var sb = new StringBuilder();
            sb.AppendLine("param([int]$LauncherPid, [string]$From, [string]$To)");
            sb.AppendLine("try { Wait-Process -Id $LauncherPid -Timeout 60 -ErrorAction SilentlyContinue } catch {}");
            sb.AppendLine("Start-Sleep -Milliseconds 500");
            sb.AppendLine("$keep = @(" + string.Join(",", KeepUserFiles.Select(k => "'" + k + "'")) + ")");
            sb.AppendLine("Get-ChildItem -LiteralPath $From | Where-Object { $keep -notcontains $_.Name } | ForEach-Object {");
            sb.AppendLine("  for ($i = 0; $i -lt 10; $i++) { try { Copy-Item -LiteralPath $_.FullName -Destination $To -Recurse -Force -ErrorAction Stop; break } catch { Start-Sleep -Seconds 1 } }");
            sb.AppendLine("}");
            sb.AppendLine("$cfg = Join-Path $To 'launcher.json'");
            sb.AppendLine("if (-not (Test-Path -LiteralPath $cfg) -and (Test-Path -LiteralPath (Join-Path $From 'launcher.json'))) { Copy-Item -LiteralPath (Join-Path $From 'launcher.json') -Destination $cfg }");
            sb.AppendLine("Start-Process -FilePath (Join-Path $To 'ZeroHourCoopLauncher.exe') -WorkingDirectory $To");
            File.WriteAllText(script, sb.ToString(), new UTF8Encoding(true));

            var psi = new ProcessStartInfo("powershell.exe",
                string.Format("-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"{0}\" -LauncherPid {1} -From \"{2}\" -To \"{3}\"",
                    script, Process.GetCurrentProcess().Id, extractedDir.TrimEnd('\\'), installDir.TrimEnd('\\')))
            {
                UseShellExecute = false,
                CreateNoWindow = true
            };
            Process.Start(psi);
        }
    }
}
