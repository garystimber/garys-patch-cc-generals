using System;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace ZeroHourCoopLauncher
{
    public static class Program
    {
        [STAThread]
        public static int Main(string[] args)
        {
            bool selfTest = args != null && args.Any(a => string.Equals(a, "--self-test", StringComparison.OrdinalIgnoreCase));
            string previewDir = args != null
                ? args.SkipWhile(a => !a.Equals("--render-preview", StringComparison.OrdinalIgnoreCase)).Skip(1).FirstOrDefault()
                : null;
            try
            {
                var app = new Application();
                app.Resources.MergedDictionaries.Add(Theme.BuildResourceDictionary());
                app.DispatcherUnhandledException += (s, e) =>
                {
                    if (!selfTest && string.IsNullOrEmpty(previewDir))
                    {
                        MessageBox.Show("Unexpected launcher error:\n" + e.Exception.Message,
                            "Gary's Patch", MessageBoxButton.OK, MessageBoxImage.Error);
                        e.Handled = true;
                    }
                };

                L.Forced = args != null ? args.SkipWhile(a => !a.Equals("--lang", StringComparison.OrdinalIgnoreCase)).Skip(1).FirstOrDefault() : null;
                var paths = AppPaths.Discover();
                var win = new MainWindow(paths);

                if (selfTest || !string.IsNullOrEmpty(previewDir))
                {
                    if (!string.IsNullOrEmpty(previewDir))
                    {
                        Directory.CreateDirectory(previewDir);
                        foreach (var st in new[] { "host", "guest", "find", "options", "replays", "reconnect" })
                            RenderStatePng(win, st, Path.Combine(previewDir, st + ".png"));
                    }
                    else
                    {
                        win.SetupPreview("host");
                        win.Measure(new Size(1000, 720));
                        win.Arrange(new Rect(0, 0, 1000, 720));
                    }
                    string summary = win.GetSelfTestSummary();
                    string outPath = args.SkipWhile(a => !a.Equals("--out", StringComparison.OrdinalIgnoreCase)).Skip(1).FirstOrDefault();
                    if (!string.IsNullOrEmpty(outPath))
                        File.WriteAllText(outPath, summary + Environment.NewLine);
                    Console.WriteLine("[LauncherSelfTest] PASS " + summary);
                    return 0;
                }

                win.KeepSettings();
                app.Run(win);
                return 0;
            }
            catch (Exception ex)
            {
                if (selfTest || !string.IsNullOrEmpty(previewDir))
                {
                    Console.Error.WriteLine("[LauncherSelfTest] FAIL: " + ex);
                    return 1;
                }
                MessageBox.Show("Failed to start Zero Hour Co-op Launcher:\n" + ex.Message,
                    "Startup Error", MessageBoxButton.OK, MessageBoxImage.Error);
                return 1;
            }
        }

        private static void RenderStatePng(MainWindow win, string state, string path)
        {
            win.SetupPreview(state);
            var root = win.Content as FrameworkElement;
            if (root == null) return;
            var view = new System.Windows.Controls.Border { Background = Theme.BgWindow, Width = 1000, Height = 720 };
            win.Content = null;
            view.Child = root;
            view.Measure(new Size(1000, 720));
            view.Arrange(new Rect(0, 0, 1000, 720));
            view.UpdateLayout();
            var rtb = new RenderTargetBitmap(1000, 720, 96, 96, PixelFormats.Pbgra32);
            rtb.Render(view);
            var enc = new PngBitmapEncoder();
            enc.Frames.Add(BitmapFrame.Create(rtb));
            using (var fs = File.Create(path)) enc.Save(fs);
            view.Child = null;
            win.Content = root;
        }
    }
}
