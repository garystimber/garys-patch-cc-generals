using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows;
using System.Windows.Controls;

namespace ZeroHourCoopLauncher
{
    // TheSuperHackers @feature QA 2026-12-22 Replays of Gary's Patch matches. The match server records every match in the
    // original .rep format and the game saves it into the original Replays folder. The replay's free text field holds
    // "GP|<patch version>|<mod>", so the launcher can start it with the right mod, also when a friend sent the file.
    public sealed class ReplayFile
    {
        private const string TagPrefix = "GP|";

        public string Path;
        public string Version = "";
        public string Mod = "";
        public string Map = "";
        public TimeSpan Length;
        public DateTime Saved;
        public List<string> Players = new List<string>();
        public int AiCount;

        public string Name { get { return System.IO.Path.GetFileNameWithoutExtension(Path); } }

        public static string MakeTag(string version, string mod) { return TagPrefix + version + "|" + (mod ?? "").Replace('|', ' '); }

        public static string Folder
        {
            get
            {
                return System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
                    @"Command and Conquer Generals Zero Hour Data\Replays");
            }
        }

        // Newest first. Replays of the original game or of other mods and tools have no tag and are left out.
        public static List<ReplayFile> List(string folder)
        {
            var list = new List<ReplayFile>();
            try
            {
                if (Directory.Exists(folder))
                    foreach (var f in Directory.GetFiles(folder, "*.rep"))
                    {
                        var r = TryRead(f);
                        if (r != null) list.Add(r);
                    }
            }
            catch { }
            return list.OrderByDescending(r => r.Saved).ToList();
        }

        public static ReplayFile TryRead(string path)
        {
            try
            {
                using (var fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
                using (var r = new BinaryReader(fs))
                {
                    if (Encoding.ASCII.GetString(r.ReadBytes(6)) != "GENREP") return null;
                    r.ReadInt32(); // start time
                    r.ReadInt32(); // end time
                    uint frames = r.ReadUInt32();
                    r.ReadBytes(10); // desync, quit early, 8 x disconnected
                    string tag = ReadWide(r);
                    if (!tag.StartsWith(TagPrefix, StringComparison.Ordinal)) return null;
                    var parts = tag.Split(new[] { '|' }, 3);
                    r.ReadBytes(16); // SYSTEMTIME
                    ReadWide(r); // version
                    ReadWide(r); // build time
                    r.ReadBytes(12); // version number, exe CRC, INI CRC
                    var res = new ReplayFile
                    {
                        Path = path,
                        Version = parts.Length > 1 ? parts[1] : "",
                        Mod = parts.Length > 2 ? parts[2] : "",
                        Length = TimeSpan.FromSeconds(frames / 30),
                        Saved = File.GetLastWriteTime(path)
                    };
                    foreach (var field in ReadUtf8(r).Split(';'))
                    {
                        if (field.StartsWith("M=", StringComparison.Ordinal) && field.Length > 4)
                            res.Map = field.Substring(4).Split('/', '\\').Last(); // two hex digits come before the path
                        else if (field.StartsWith("S=", StringComparison.Ordinal))
                            foreach (var slot in field.Substring(2).Split(':'))
                            {
                                if (slot.StartsWith("H", StringComparison.Ordinal)) res.Players.Add(slot.Substring(1).Split(',')[0]);
                                else if (slot.StartsWith("C", StringComparison.Ordinal)) res.AiCount++;
                            }
                    }
                    return res;
                }
            }
            catch { return null; }
        }

        private static string ReadWide(BinaryReader r)
        {
            var sb = new StringBuilder();
            for (ushort c = r.ReadUInt16(); c != 0 && sb.Length < 1024; c = r.ReadUInt16()) sb.Append((char)c);
            return sb.ToString();
        }

        private static string ReadUtf8(BinaryReader r)
        {
            var b = new List<byte>();
            for (byte c = r.ReadByte(); c != 0 && b.Count < 4096; c = r.ReadByte()) b.Add(c);
            return Encoding.UTF8.GetString(b.ToArray());
        }
    }

    public sealed partial class MainWindow
    {
        private Button _tabReplays;
        private Grid _pageReplays;
        private StackPanel _pnlReplayList;
        private Process _replayProc;
        private List<ReplayFile> _previewReplays;

        private Grid BuildReplaysPage()
        {
            var page = new Grid();
            page.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            page.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            _pnlReplayList = new StackPanel();
            Place(page, new ScrollViewer { VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Content = _pnlReplayList }, 0);
            var folder = new Button
            {
                Content = L.T("Open replays folder"), Style = Res("GoldButton"), Height = 32,
                HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(0, 8, 0, 0)
            };
            folder.Click += (s, e) =>
            {
                try
                {
                    Directory.CreateDirectory(ReplayFile.Folder);
                    Process.Start("explorer.exe", "\"" + ReplayFile.Folder + "\"");
                }
                catch (Exception ex) { ShowActionError(ex.Message); }
            };
            Place(page, folder, 1);
            return page;
        }

        private void RenderReplayList()
        {
            _pnlReplayList.Children.Clear();
            var list = _previewReplays ?? ReplayFile.List(ReplayFile.Folder);
            if (list.Count == 0)
                _pnlReplayList.Children.Add(MakeEmptyRow(L.T("No replays yet. Every match you play is saved here.")));
            foreach (var r in list) _pnlReplayList.Children.Add(MakeReplayRow(r));
        }

        private Border MakeReplayRow(ReplayFile r)
        {
            var g = new Grid();
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            var text = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 10, 0) };
            text.Children.Add(new TextBlock { Text = r.Name, FontSize = 15, FontWeight = FontWeights.Bold, Foreground = Theme.GoldLight, TextTrimming = TextTrimming.CharacterEllipsis });
            var players = new List<string>(r.Players);
            if (r.AiCount > 0) players.Add(L.F("AI: {0}", r.AiCount));
            string length = r.Length.TotalHours >= 1 ? r.Length.ToString(@"h\:mm\:ss") : r.Length.ToString(@"m\:ss");
            text.Children.Add(new TextBlock
            {
                Text = string.Join(" · ", new[] { r.Map, length, string.IsNullOrEmpty(r.Mod) ? "Vanilla" : r.Mod, string.Join(", ", players) }),
                FontSize = 12, Foreground = Theme.TextSoft, TextTrimming = TextTrimming.CharacterEllipsis
            });
            if (r.Version != LauncherVersion)
                text.Children.Add(new TextBlock
                {
                    Text = L.F("Recorded in {0}: may play back wrong in this version.", r.Version),
                    FontSize = 12, Foreground = Theme.AccentOrange, TextWrapping = TextWrapping.Wrap
                });
            g.Children.Add(text);

            var watch = new Button { Content = L.T("Watch"), Style = Res("GoldPrimary"), Height = 32, MinWidth = 90, VerticalAlignment = VerticalAlignment.Center };
            watch.Click += (s, e) => WatchReplay(r);
            Grid.SetColumn(watch, 1);
            g.Children.Add(watch);
            return new Border
            {
                BorderBrush = Theme.Gold, BorderThickness = new Thickness(2), Background = Theme.BgCardAlt,
                Padding = new Thickness(10, 8, 10, 8), Margin = new Thickness(0, 0, 0, 8), Child = g
            };
        }

        private void WatchReplay(ReplayFile r)
        {
            bool watching = false;
            try { watching = _replayProc != null && !_replayProc.HasExited; } catch { }
            if (watching || GameRunning()) { ShowActionError(L.T("Close Zero Hour first.")); return; }
            string stagedMod, stagedClientMod;
            if (!CheckGameFiles() || !StageModForGame(r.Mod, out stagedMod, out stagedClientMod)) return;
            SaveConfig();
            var sb = new StringBuilder();
            // Without -useCwd the game looks for its data next to generalszh.exe instead of in the game folder.
            sb.AppendFormat("-useCwd -loadreplay \"{0}\"", r.Path);
            AppendGameArgs(sb, stagedMod, stagedClientMod);
            _replayProc = StartGameProcess(sb.ToString(), null, null);
        }
    }
}
