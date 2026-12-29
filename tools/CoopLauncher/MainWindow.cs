using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Threading;
using Microsoft.Win32;

namespace ZeroHourCoopLauncher
{
    // Gary's Patch launcher window, GenLauncher layout:
    // left = tab strip + page (Host a local game / Find a lobby/server / Options / Reconnect),
    // right = title, action buttons, Options, mod tile, Exit launcher, version box.
    public sealed partial class MainWindow : Window
    {
        // Set by build-launcher.ps1: CI stamps v<VERSION>.<run number>, local builds use v<VERSION>.
        public const string LauncherVersion = BuildInfo.Version;
        private const int MaxSlots = 8;
        private const int NickMaxLength = 12; // same limit as the original game's LAN lobby

        private readonly AppPaths _paths;
        private LauncherConfig _cfg;
        private List<ModInfo> _localMods = new List<ModInfo>();
        private LocalLobbyServer _localHost;
        private Process _clientProc;

        private readonly List<string> _logBuffer = new List<string>();
        private readonly string _logFile;

        // Connection state
        private bool _isOnlineMode;
        private string _activeServerAddr = "";
        private VdsStatusResult _lastStatus;
        private List<MapEntry> _serverMaps = new List<MapEntry>();
        private string _loadedMapsKey = "";
        private bool _pollInFlight;
        private bool _discoveryInFlight;
        private bool _suppressUiEvents;
        private string _renderedLobbySig = "";
        private int _lastAutoLaunchedMatchId;
        private int _launchedMatchId;
        private readonly HashSet<int> _matchesSeenStarting = new HashSet<int>();

        // Server lists
        private List<DiscoveredServerInfo> _lanServers = new List<DiscoveredServerInfo>();
        private VdsStatusResult _onlineProbe;

        private readonly DispatcherTimer _pollTimer;
        private readonly DispatcherTimer _discoveryTimer;

        // Pages
        private string _page = "lobby";
        private Button _tabHost;
        private Button _tabFind;
        private Button _btnOptions;
        private Grid _pageLobby;
        private Grid _pageFind;
        private Grid _pageOptions;
        private Grid _pageReconnect;
        private TextBlock _txtBottomState;

        // Lobby page
        private StackPanel _pnlLobbyEmpty;
        private Grid _pnlLobby;
        private TextBlock _txtLobbyName;
        private Button _btnRename;
        private TextBlock _txtLobbySub;
        private TextBlock _txtPing;
        private Border _badgeMod;
        private TextBlock _txtModCompat;
        private ComboBox _cmbMapAdmin;
        private TextBlock _txtMapReadonly;
        private ComboBox _cmbModAdmin;
        private const double MapPreviewSize = 168;
        private Canvas _mapPreviewCanvas;
        private TextBlock _txtMapPreviewHint;
        private readonly Dictionary<string, List<MapEntry>> _mapListCache = new Dictionary<string, List<MapEntry>>(StringComparer.OrdinalIgnoreCase);
        private TextBlock _txtModReadonly;
        private Button _btnCopyInvite;
        private CheckBox _chkAllowSpec;
        private StackPanel _pnlSlotRows;

        // Find page
        private TextBox _txtPlayerName;
        private TextBox _txtServerAddr;
        private StackPanel _pnlServerList;

        // Options page
        private TextBox _txtNickOpt;
        private TextBox _txtGameDir;
        private ComboBox _cmbRes;
        private CheckBox _chkWindowed;
        private CheckBox _chkAutoLaunch;
        private PasswordBox _pwdAdmin;
        private Button _btnAdminToggle;
        private Button _btnVc;

        // Right column
        private Button _btnStartMatch;
        private Button _btnReady;
        private Button _btnRejoin;
        private Button _btnSpectate;
        private Button _btnStopMatch;
        private Button _btnLeave;
        private Border _boxActions;
        private TextBlock _txtModTileTitle;
        private TextBlock _txtModTileSub;
        private TextBlock _txtLatestVersion;
        private Button _btnUpdate;
        private Border _badgeUpdate;
        private bool _checkingUpdate;
        private Updater.ReleaseInfo _latestRelease;
        private bool _updateChecked;
        private bool _updating;
        private int _updatePct;

        public MainWindow(AppPaths paths)
        {
            _paths = paths;
            _cfg = JsonConfigStore.LoadLauncher(paths.LauncherJsonPath, paths.MatchJsonPath, paths.JoinJsonPath, paths.IsRepoMode);
            _cfg.GameDir = SystemHelper.FindZeroHourDir(_cfg.GameDir);
            _localMods = SystemHelper.ScanMods(_cfg.GameDir);
            _logFile = Path.Combine(Path.Combine(_paths.RootDir ?? AppDomain.CurrentDomain.BaseDirectory, "logs"), "launcher.log");

            Title = "Gary's Patch " + LauncherVersion;
            Width = 1000;
            Height = 720;
            MinWidth = 940;
            MinHeight = 660;
            WindowStartupLocation = WindowStartupLocation.CenterScreen;
            Background = Theme.BgWindow;
            Foreground = Theme.TextPrimary;
            FontFamily = new FontFamily("Segoe UI");

            L.SetLanguage(_cfg.Language);
            Content = BuildRootUi();
            ApplyInitialValues();
            ShowPage("lobby");
            RenderDisconnectedState();
            RenderServerList();

            _pollTimer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(1500) };
            _pollTimer.Tick += async (s, e) => await PollActiveServerAsync();

            _discoveryTimer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(4) };
            _discoveryTimer.Tick += async (s, e) =>
            {
                // Not in any lobby (e.g. the Zero Hour folder was only just picked): open your own.
                if (string.IsNullOrEmpty(_activeServerAddr) && !_previewMode) await StartOwnLobbyAsync(true);
                await RefreshServerListsAsync();
            };

            Loaded += async (s, e) =>
            {
                _pollTimer.Start();
                _discoveryTimer.Start();
                await StartOwnLobbyAsync(true);
                await RefreshServerListsAsync();
            };
            Loaded += async (s, e) => await CheckForUpdatesAsync(true);
            // TheSuperHackers @feature QA 2026-12-20 A launcher left open all day still notices a new release (badge + Update button).
            var updateTimer = new DispatcherTimer { Interval = TimeSpan.FromMinutes(20) };
            updateTimer.Tick += async (s, e) => await CheckForUpdatesAsync(false);
            Loaded += (s, e) => updateTimer.Start();

            Closing += (s, e) =>
            {
                _pollTimer.Stop();
                _discoveryTimer.Stop();
                SaveConfig();
                if (_localHost != null)
                {
                    try { _localHost.Dispose(); } catch { }
                    _localHost = null;
                }
            };
        }

        // ==================== LAYOUT ====================
        private UIElement BuildRootUi()
        {
            var outer = new Grid { Background = Theme.WindowBackground() };
            outer.SetValue(TextElement.ForegroundProperty, Theme.TextPrimary);
            outer.SetValue(TextElement.FontFamilyProperty, new FontFamily("Segoe UI"));
            var frame = new Border
            {
                Margin = new Thickness(16),
                BorderBrush = Theme.Gold,
                BorderThickness = new Thickness(2)
            };
            var cols = new Grid();
            cols.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            cols.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(250) });

            var left = BuildLeftColumn();
            Grid.SetColumn(left, 0);
            cols.Children.Add(left);

            var right = BuildRightColumn();
            Grid.SetColumn(right, 1);
            cols.Children.Add(right);

            frame.Child = cols;
            outer.Children.Add(frame);
            return outer;
        }

        private UIElement BuildLeftColumn()
        {
            var wrap = new Border { BorderBrush = Theme.Gold, BorderThickness = new Thickness(0, 0, 2, 0) };
            var g = new Grid { Margin = new Thickness(12) };
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            var tabs = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 10) };
            _tabHost = MakeTab(L.T("Host a local game"), () => ShowPage("lobby"));
            _tabFind = MakeTab(L.T("Find a lobby/server"), () => ShowPage("find"));
            tabs.Children.Add(_tabHost);
            tabs.Children.Add(_tabFind);
            _tabReplays = MakeTab(L.T("Replays"), () => ShowPage("replays"));
            tabs.Children.Add(_tabReplays);
            g.Children.Add(tabs);

            var pageHost = new Border
            {
                BorderBrush = Theme.Gold,
                BorderThickness = new Thickness(2),
                Background = new SolidColorBrush(Color.FromArgb(0x8C, 0, 0, 0)),
                Padding = new Thickness(10)
            };
            var pages = new Grid();
            _pageLobby = BuildLobbyPage();
            _pageFind = BuildFindPage();
            _pageOptions = BuildOptionsPage();
            _pageReconnect = BuildReconnectPage();
            _pageReplays = BuildReplaysPage();
            pages.Children.Add(_pageLobby);
            pages.Children.Add(_pageFind);
            pages.Children.Add(_pageOptions);
            pages.Children.Add(_pageReconnect);
            pages.Children.Add(_pageReplays);
            pageHost.Child = pages;
            Grid.SetRow(pageHost, 1);
            g.Children.Add(pageHost);

            _txtBottomState = new TextBlock
            {
                FontSize = 18,
                Margin = new Thickness(4, 8, 4, 0),
                Foreground = Theme.TextPrimary,
                TextTrimming = TextTrimming.CharacterEllipsis
            };
            Grid.SetRow(_txtBottomState, 2);
            g.Children.Add(_txtBottomState);

            wrap.Child = g;
            return wrap;
        }

        private Button MakeTab(string text, Action onClick)
        {
            var b = new Button
            {
                Content = text,
                Style = Res("GoldButton"),
                Height = 30,
                Padding = new Thickness(16, 0, 16, 0),
                Margin = new Thickness(0, 0, 6, 0),
                FontSize = 13
            };
            b.Click += (s, e) => onClick();
            return b;
        }

        private UIElement BuildRightColumn()
        {
            var g = new Grid { Margin = new Thickness(12) };
            for (int i = 0; i < 6; i++) g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            var title = new StackPanel { HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 0, 0, 10) };
            title.Children.Add(new TextBlock
            {
                Text = "GARY’S PATCH",
                FontFamily = Theme.TitleFont,
                FontSize = 26,
                Foreground = Theme.TitleGold,
                HorizontalAlignment = HorizontalAlignment.Center
            });
            title.Children.Add(new TextBlock
            {
                Text = LauncherVersion.ToUpperInvariant() + " · ZERO HOUR CO-OP",
                FontSize = 12,
                Foreground = Theme.TextSoft,
                HorizontalAlignment = HorizontalAlignment.Center,
                Margin = new Thickness(0, 4, 0, 0)
            });
            Place(g, title, 0);

            var actions = new StackPanel();
            _btnStartMatch = MakeSideButton(L.T("Start match"), true, async () => await AdminStartMatchAsync());
            _btnRejoin = MakeSideButton(L.T("Rejoin match"), true, () => { LaunchClaimedGame(false); return Task.CompletedTask; });
            _btnReady = MakeSideButton(L.T("Ready up"), false, async () => await ToggleReadyAsync());
            _btnSpectate = MakeSideButton(L.T("Spectate"), false, () => { LaunchSpectator(); return Task.CompletedTask; });
            _btnStopMatch = MakeSideButton(L.T("Stop match"), false, async () => await AdminStopMatchAsync());
            _btnLeave = MakeSideButton(L.T("Leave lobby"), false, async () => await LeaveLobbyAsync());
            foreach (var b in new[] { _btnStartMatch, _btnRejoin, _btnReady, _btnSpectate, _btnStopMatch, _btnLeave })
                actions.Children.Add(b);
            _boxActions = new Border
            {
                BorderBrush = Theme.Gold,
                BorderThickness = new Thickness(2),
                Background = new SolidColorBrush(Color.FromArgb(0x66, 0, 0, 0)),
                Padding = new Thickness(8, 8, 8, 0),
                Margin = new Thickness(0, 0, 0, 10),
                Child = actions
            };
            Place(g, _boxActions, 1);

            _btnOptions = new Button { Content = L.T("Options"), Style = Res("GoldButton"), Height = 36, FontSize = 15, Margin = new Thickness(0, 0, 0, 10) };
            _btnOptions.Click += (s, e) => ShowPage(_page == "options" ? "lobby" : "options");
            Place(g, _btnOptions, 2);

            var tile = new Border
            {
                BorderBrush = Theme.Gold,
                BorderThickness = new Thickness(2),
                Background = new SolidColorBrush(Color.FromArgb(0x99, 0, 0, 0)),
                Height = 96,
                Margin = new Thickness(0, 0, 0, 10)
            };
            var tileSp = new StackPanel { VerticalAlignment = VerticalAlignment.Center };
            _txtModTileTitle = new TextBlock { FontFamily = Theme.TitleFont, FontSize = 34, Foreground = Theme.TitleGold, HorizontalAlignment = HorizontalAlignment.Center };
            _txtModTileSub = new TextBlock { FontSize = 12, Foreground = Theme.TextSoft, HorizontalAlignment = HorizontalAlignment.Center, TextTrimming = TextTrimming.CharacterEllipsis };
            tileSp.Children.Add(_txtModTileTitle);
            tileSp.Children.Add(_txtModTileSub);
            tile.Child = tileSp;
            Place(g, tile, 3);

            var exit = new Button { Content = L.T("Exit launcher"), Style = Res("GoldButton"), Height = 36, FontSize = 15 };
            exit.Click += (s, e) => Close();
            Place(g, exit, 4);

            var ver = new Border
            {
                BorderBrush = Theme.Gold,
                BorderThickness = new Thickness(2),
                Background = new SolidColorBrush(Color.FromArgb(0x99, 0, 0, 0)),
                Padding = new Thickness(8)
            };
            var verSp = new StackPanel();
            // Installed version on the left, update status badge on the right.
            var verRow = new Grid { Margin = new Thickness(0, 0, 0, 8) };
            verRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            verRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            verRow.Children.Add(new TextBlock { Text = L.F("Version: {0}", LauncherVersion), FontSize = 13, VerticalAlignment = VerticalAlignment.Center });
            _txtLatestVersion = new TextBlock { FontSize = 11, FontWeight = FontWeights.SemiBold };
            _badgeUpdate = new Border { BorderThickness = new Thickness(1), Padding = new Thickness(6, 2, 6, 2), Child = _txtLatestVersion };
            Grid.SetColumn(_badgeUpdate, 1);
            verRow.Children.Add(_badgeUpdate);
            verSp.Children.Add(verRow);
            _btnUpdate = new Button { Style = Res("GoldButton"), Height = 30 };
            _btnUpdate.Click += async (s, e) =>
            {
                if (UpdateAvailable()) await RunUpdateAsync();
                else await CheckForUpdatesAsync(false);
            };
            verSp.Children.Add(_btnUpdate);
            RenderUpdateState();
            ver.Child = verSp;
            Place(g, ver, 7);

            SetModTile("");
            return g;
        }

        private Button MakeSideButton(string text, bool primary, Func<Task> onClick)
        {
            var b = new Button
            {
                Content = text,
                Style = Res(primary ? "GoldPrimary" : "GoldButton"),
                Height = primary ? 40 : 36,
                Margin = new Thickness(0, 0, 0, 8),
                Visibility = Visibility.Collapsed
            };
            b.Click += async (s, e) => await onClick();
            return b;
        }

        private static void Place(Grid g, UIElement el, int row)
        {
            Grid.SetRow(el, row);
            g.Children.Add(el);
        }

        // ---------- Page: Host a local game (lobby) ----------
        private Grid BuildLobbyPage()
        {
            var page = new Grid();

            _pnlLobbyEmpty = new StackPanel { HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };
            _pnlLobbyEmpty.Children.Add(new TextBlock
            {
                Text = L.T("OPENING YOUR LOBBY…"),
                FontFamily = Theme.TitleFont,
                FontSize = 30,
                Foreground = Theme.TitleGold,
                HorizontalAlignment = HorizontalAlignment.Center,
                Margin = new Thickness(0, 0, 0, 20)
            });
            var hostBtn = new Button { Content = L.T("Try again"), Style = Res("GoldPrimary"), Width = 280, Height = 52, FontSize = 18 };
            hostBtn.Click += async (s, e) => await ToggleLocalHostAsync();
            _pnlLobbyEmpty.Children.Add(hostBtn);
            var findBtn = new Button { Content = L.T("Find a lobby/server"), Style = Res("GoldButton"), Width = 280, Height = 40, Margin = new Thickness(0, 10, 0, 0) };
            findBtn.Click += (s, e) => ShowPage("find");
            _pnlLobbyEmpty.Children.Add(findBtn);
            page.Children.Add(_pnlLobbyEmpty);

            _pnlLobby = new Grid { Visibility = Visibility.Collapsed };
            _pnlLobby.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            _pnlLobby.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            _pnlLobby.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            _pnlLobby.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            // Header: lobby name, details, badges
            var head = new Grid { Margin = new Thickness(0, 0, 0, 8) };
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            var headLeft = new StackPanel();
            var nameRow = new StackPanel { Orientation = Orientation.Horizontal };
            _txtLobbyName = new TextBlock { FontSize = 16, FontWeight = FontWeights.Bold, Foreground = Theme.GoldLight, VerticalAlignment = VerticalAlignment.Center };
            _btnRename = new Button
            {
                Content = L.T("Rename"),
                Style = Res("GoldButton"),
                Height = 24,
                FontSize = 12,
                BorderThickness = new Thickness(1),
                Padding = new Thickness(10, 0, 10, 0),
                Margin = new Thickness(8, 0, 0, 0),
                Visibility = Visibility.Collapsed
            };
            _btnRename.Click += async (s, e) => await RenameLobbyAsync();
            nameRow.Children.Add(_txtLobbyName);
            nameRow.Children.Add(_btnRename);
            headLeft.Children.Add(nameRow);
            _txtLobbySub = new TextBlock { FontSize = 13, Foreground = Theme.TextSoft, TextTrimming = TextTrimming.CharacterEllipsis, Margin = new Thickness(0, 2, 0, 0) };
            headLeft.Children.Add(_txtLobbySub);
            head.Children.Add(headLeft);

            var badges = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Top };
            _txtPing = new TextBlock { FontSize = 12, Foreground = Theme.AccentGreen };
            badges.Children.Add(new Border { BorderBrush = Theme.AccentGreen, BorderThickness = new Thickness(1), Padding = new Thickness(8, 3, 8, 3), Margin = new Thickness(0, 0, 8, 0), Child = _txtPing });
            _txtModCompat = new TextBlock { FontSize = 12 };
            _badgeMod = new Border { BorderThickness = new Thickness(1), Padding = new Thickness(8, 3, 8, 3), Child = _txtModCompat };
            badges.Children.Add(_badgeMod);
            Grid.SetColumn(badges, 1);
            head.Children.Add(badges);
            Place(_pnlLobby, head, 0);

            // Settings row: map, mod, invite, spectators
            var set = new WrapPanel { Margin = new Thickness(0, 0, 0, 8) };
            set.Children.Add(MakeLabel(L.T("Map"), 6));
            var mapBox = new Grid { Width = 190, Height = 30, Margin = new Thickness(0, 0, 12, 0) };
            _cmbMapAdmin = new ComboBox { Visibility = Visibility.Collapsed };
            _cmbMapAdmin.SelectionChanged += async (s, e) => { if (!_suppressUiEvents) await AdminUpdateMapAsync(); };
            _txtMapReadonly = new TextBlock { FontSize = 14, FontWeight = FontWeights.SemiBold, VerticalAlignment = VerticalAlignment.Center, TextTrimming = TextTrimming.CharacterEllipsis };
            mapBox.Children.Add(_cmbMapAdmin);
            mapBox.Children.Add(_txtMapReadonly);
            set.Children.Add(mapBox);

            set.Children.Add(MakeLabel(L.T("Mod"), 6));
            var modBox = new Grid { Width = 190, Height = 30, Margin = new Thickness(0, 0, 12, 0) };
            _cmbModAdmin = new ComboBox { Visibility = Visibility.Collapsed };
            _cmbModAdmin.SelectionChanged += async (s, e) => { if (!_suppressUiEvents) await AdminUpdateModAsync(); };
            _txtModReadonly = new TextBlock { FontSize = 14, FontWeight = FontWeights.SemiBold, VerticalAlignment = VerticalAlignment.Center, TextTrimming = TextTrimming.CharacterEllipsis };
            modBox.Children.Add(_cmbModAdmin);
            modBox.Children.Add(_txtModReadonly);
            set.Children.Add(modBox);

            _btnCopyInvite = new Button { Content = L.T("Copy invite"), Style = Res("GoldButton"), Height = 30, FontSize = 14, Margin = new Thickness(0, 0, 10, 0) };
            _btnCopyInvite.Click += (s, e) => CopyInvite();
            set.Children.Add(_btnCopyInvite);

            _chkAllowSpec = new CheckBox { Content = L.T("Allow spectators"), VerticalAlignment = VerticalAlignment.Center, Height = 30 };
            _chkAllowSpec.Checked += async (s, e) => { if (!_suppressUiEvents) await AdminSetAllowSpectatorsAsync(true); };
            _chkAllowSpec.Unchecked += async (s, e) => { if (!_suppressUiEvents) await AdminSetAllowSpectatorsAsync(false); };
            set.Children.Add(_chkAllowSpec);

            // TheSuperHackers @feature QA 2026-12-20 Map preview with clickable start spots, like the original lobby.
            var setRow = new Grid { Margin = new Thickness(0, 0, 0, 8) };
            setRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            setRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            set.Margin = new Thickness(0);
            setRow.Children.Add(set);
            var prevCol = new StackPanel { Margin = new Thickness(10, 0, 0, 0) };
            _mapPreviewCanvas = new Canvas { Width = MapPreviewSize, Height = MapPreviewSize, ClipToBounds = true, Background = Theme.BgCardAlt };
            prevCol.Children.Add(new Border { BorderBrush = Theme.Gold, BorderThickness = new Thickness(1), Child = _mapPreviewCanvas });
            _txtMapPreviewHint = new TextBlock
            {
                Text = L.T("Click a spot to start there"), FontSize = 11, Foreground = Theme.TextMuted,
                TextWrapping = TextWrapping.Wrap, Width = MapPreviewSize + 2, TextAlignment = TextAlignment.Center, Margin = new Thickness(0, 3, 0, 0)
            };
            prevCol.Children.Add(_txtMapPreviewHint);
            Grid.SetColumn(prevCol, 1);
            setRow.Children.Add(prevCol);
            Place(_pnlLobby, setRow, 1);

            var hdr = MakeSlotGrid();
            hdr.Margin = new Thickness(10, 0, 10, 4);
            string[] heads = { "#", L.T("PLAYER"), L.T("GENERAL"), L.T("TEAM"), L.T("STATUS") };
            for (int i = 0; i < heads.Length; i++)
            {
                var tb = new TextBlock { Text = heads[i], FontSize = 11, Foreground = Theme.TextMuted, HorizontalAlignment = i == 4 ? HorizontalAlignment.Center : HorizontalAlignment.Left };
                Grid.SetColumn(tb, i);
                hdr.Children.Add(tb);
            }
            Place(_pnlLobby, hdr, 2);

            _pnlSlotRows = new StackPanel();
            var scroller = new ScrollViewer { VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Content = _pnlSlotRows };
            Place(_pnlLobby, scroller, 3);

            page.Children.Add(_pnlLobby);
            return page;
        }

        private static Grid MakeSlotGrid()
        {
            var g = new Grid();
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(30) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(210) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(122) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(84) });
            return g;
        }

        private static TextBlock MakeLabel(string text, double right)
        {
            return new TextBlock
            {
                Text = text,
                FontSize = 13,
                Foreground = Theme.TextSoft,
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(0, 0, right, 0)
            };
        }

        // ---------- Page: Find a lobby/server ----------
        private Grid BuildFindPage()
        {
            var page = new Grid();
            page.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            page.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            page.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            var nickRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 8) };
            var lblNick = MakeLabel(L.T("Your Nickname:"), 8);
            lblNick.Width = 110;
            nickRow.Children.Add(lblNick);
            _txtPlayerName = MakeNickBox();
            nickRow.Children.Add(_txtPlayerName);
            Place(page, nickRow, 0);

            var addrRow = new Grid { Margin = new Thickness(0, 0, 0, 10) };
            addrRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(118) });
            addrRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            addrRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            addrRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            addrRow.Children.Add(MakeLabel(L.T("Server address"), 8));
            _txtServerAddr = new TextBox { Height = 32, Margin = new Thickness(0, 0, 8, 0), ToolTip = "IP:port" };
            _txtServerAddr.KeyDown += async (s, e) => { if (e.Key == Key.Enter) await ConnectTypedAddressAsync(); };
            Grid.SetColumn(_txtServerAddr, 1);
            addrRow.Children.Add(_txtServerAddr);
            var btnConnect = new Button { Content = L.T("Connect"), Style = Res("GoldButton"), Height = 32, Margin = new Thickness(0, 0, 8, 0) };
            btnConnect.Click += async (s, e) => await ConnectTypedAddressAsync();
            Grid.SetColumn(btnConnect, 2);
            addrRow.Children.Add(btnConnect);
            var btnRefresh = new Button { Content = L.T("Refresh"), Style = Res("GoldButton"), Height = 32 };
            btnRefresh.Click += async (s, e) => await RefreshServerListsAsync();
            Grid.SetColumn(btnRefresh, 3);
            addrRow.Children.Add(btnRefresh);
            Place(page, addrRow, 1);

            _pnlServerList = new StackPanel();
            Place(page, new ScrollViewer { VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Content = _pnlServerList }, 2);
            return page;
        }

        private TextBox MakeNickBox()
        {
            var tb = new TextBox
            {
                Width = 220,
                Height = 32,
                MaxLength = NickMaxLength,
                FontWeight = FontWeights.Bold,
                Foreground = Theme.GoldLight
            };
            tb.PreviewTextInput += (s, e) => { if (e.Text.IndexOfAny(new[] { ',', ':', ';' }) >= 0) e.Handled = true; };
            DataObject.AddPastingHandler(tb, (s, e) =>
            {
                var text = e.DataObject.GetData(typeof(string)) as string;
                e.CancelCommand();
                if (text == null) return;
                tb.SelectedText = SanitizeNick(text);
            });
            tb.TextChanged += (s, e) =>
            {
                if (_suppressUiEvents) return;
                _suppressUiEvents = true;
                var other = ReferenceEquals(tb, _txtPlayerName) ? _txtNickOpt : _txtPlayerName;
                if (other != null && other.Text != tb.Text) other.Text = tb.Text;
                _suppressUiEvents = false;
            };
            tb.LostFocus += async (s, e) => { tb.Text = SanitizeNick(tb.Text); await SyncPlayerNameAsync(); };
            tb.KeyDown += async (s, e) => { if (e.Key == Key.Enter) { tb.Text = SanitizeNick(tb.Text); await SyncPlayerNameAsync(); } };
            return tb;
        }

        // Same rules as the original game's LAN lobby: no leading spaces, no , : ; and at most 12 characters.
        public static string SanitizeNick(string raw)
        {
            var sb = new StringBuilder();
            foreach (char c in raw ?? "")
            {
                if (c == ',' || c == ':' || c == ';' || char.IsControl(c)) continue;
                if (sb.Length == 0 && char.IsWhiteSpace(c)) continue;
                sb.Append(c);
            }
            string s = sb.ToString().TrimEnd();
            return s.Length > NickMaxLength ? s.Substring(0, NickMaxLength).TrimEnd() : s;
        }

        // ---------- Page: Options ----------
        private Grid BuildOptionsPage()
        {
            var page = new Grid();
            var sp = new StackPanel();

            var nickRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 10) };
            var lbl = MakeLabel(L.T("Your Nickname:"), 8);
            lbl.Width = 130;
            nickRow.Children.Add(lbl);
            _txtNickOpt = MakeNickBox();
            nickRow.Children.Add(_txtNickOpt);
            sp.Children.Add(nickRow);

            var dirRow = new Grid { Margin = new Thickness(0, 0, 0, 10) };
            dirRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(138) });
            dirRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            dirRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            dirRow.Children.Add(MakeLabel(L.T("Zero Hour folder"), 8));
            _txtGameDir = new TextBox { Height = 32, IsReadOnly = true, Margin = new Thickness(0, 0, 8, 0), FontSize = 13 };
            Grid.SetColumn(_txtGameDir, 1);
            dirRow.Children.Add(_txtGameDir);
            var browse = new Button { Content = L.T("Browse"), Style = Res("GoldButton"), Height = 32 };
            browse.Click += (s, e) => BrowseGameDir();
            Grid.SetColumn(browse, 2);
            dirRow.Children.Add(browse);
            sp.Children.Add(dirRow);

            var resRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 10) };
            var resLbl = MakeLabel(L.T("Resolution"), 8);
            resLbl.Width = 130;
            resRow.Children.Add(resLbl);
            _cmbRes = new ComboBox { Width = 160, Height = 30 };
            foreach (var r in new[] { "1280x720", "1600x900", "1920x1080", "2560x1440" }) _cmbRes.Items.Add(r);
            _cmbRes.SelectionChanged += (s, e) => { if (!_suppressUiEvents) SaveConfig(); };
            resRow.Children.Add(_cmbRes);
            sp.Children.Add(resRow);

            // TheSuperHackers @feature QA 2026-12-19 Launcher language: English, Russian, Ukrainian, Kazakh.
            var langRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 10) };
            var langLbl = MakeLabel(L.T("Launcher language"), 8);
            langLbl.Width = 130;
            langRow.Children.Add(langLbl);
            var cmbLang = new ComboBox { Width = 160, Height = 30 };
            for (int i = 0; i < L.Codes.Length; i++) cmbLang.Items.Add(new ComboBoxItem { Content = L.Names[i], Tag = L.Codes[i] });
            cmbLang.SelectedIndex = Math.Max(0, Array.IndexOf(L.Codes, L.Lang));
            cmbLang.SelectionChanged += (s, e) =>
            {
                var item = cmbLang.SelectedItem as ComboBoxItem;
                string code = item != null ? item.Tag as string : null;
                if (!string.IsNullOrEmpty(code) && code != L.Lang)
                    Dispatcher.BeginInvoke(new Action(() => ApplyLanguage(code)));
            };
            langRow.Children.Add(cmbLang);
            sp.Children.Add(langRow);

            // TheSuperHackers @feature QA 2026-12-20 Game language: original English, or Russian through
            // Contra's GenLauncher patch. Vanilla Zero Hour only ships English, so Russian is Contra-only.
            var gLangRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 10) };
            var gLangLbl = MakeLabel(L.T("Game language"), 8);
            gLangLbl.Width = 130;
            gLangRow.Children.Add(gLangLbl);
            bool ruAvailable = SystemHelper.HasLanguagePatch(_localMods, "russian");
            var cmbGameLang = new ComboBox { Width = 160, Height = 30 };
            cmbGameLang.Items.Add(new ComboBoxItem { Content = L.T("As in GenLauncher"), Tag = "" });
            cmbGameLang.Items.Add(new ComboBoxItem { Content = "English", Tag = "english" });
            cmbGameLang.Items.Add(new ComboBoxItem { Content = "Русский", Tag = "russian", IsEnabled = ruAvailable });
            string gl = (_cfg.GameLanguage ?? "").ToLowerInvariant();
            cmbGameLang.SelectedIndex = gl == "english" ? 1 : (gl == "russian" && ruAvailable) ? 2 : 0;
            cmbGameLang.SelectionChanged += (s, e) =>
            {
                var item = cmbGameLang.SelectedItem as ComboBoxItem;
                _cfg.GameLanguage = item != null ? (item.Tag as string ?? "") : "";
                if (!_suppressUiEvents) SaveConfig();
            };
            gLangRow.Children.Add(cmbGameLang);
            gLangRow.Children.Add(new TextBlock
            {
                Text = ruAvailable ? L.T("Contra only. Vanilla Zero Hour stays English.")
                                   : L.T("Russian needs Contra's \"Russian language\" patch from GenLauncher."),
                Foreground = Theme.TextMuted, FontSize = 12, VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(10, 0, 0, 0), TextWrapping = TextWrapping.Wrap, MaxWidth = 330
            });
            sp.Children.Add(gLangRow);

            // TheSuperHackers @feature QA 2026-12-20 Camera zoom-out (GenTool-style), passed as -cameraHeightScale.
            var camRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 10) };
            var camLbl = MakeLabel(L.T("Camera zoom-out"), 8);
            camLbl.Width = 130;
            camRow.Children.Add(camLbl);
            var cmbCam = new ComboBox { Width = 160, Height = 30 };
            var camSteps = new[] { 1.0, 1.25, 1.5, 1.75, 2.0 };
            foreach (var st in camSteps)
                cmbCam.Items.Add(new ComboBoxItem { Content = st <= 1.0 ? L.T("Original") : string.Format("+{0}%", (int)Math.Round((st - 1.0) * 100)), Tag = st });
            int camIdx = 0;
            for (int i = 0; i < camSteps.Length; i++) if (Math.Abs(camSteps[i] - _cfg.CameraScale) < 0.01) camIdx = i;
            cmbCam.SelectedIndex = camIdx;
            cmbCam.SelectionChanged += (s, e) =>
            {
                var item = cmbCam.SelectedItem as ComboBoxItem;
                _cfg.CameraScale = item != null ? (double)item.Tag : 1.0;
                if (!_suppressUiEvents) SaveConfig();
            };
            camRow.Children.Add(cmbCam);
            camRow.Children.Add(new TextBlock
            {
                Text = L.T("Only your screen. Original = like the unmodded game."),
                Foreground = Theme.TextMuted, FontSize = 12, VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(10, 0, 0, 0), TextWrapping = TextWrapping.Wrap, MaxWidth = 330
            });

            // What GenLauncher has ticked for the installed mods, so players see it is picked up.
            var glPicks = _localMods.Where(m => !string.IsNullOrEmpty(m.RelativeOrFullPath))
                .SelectMany(m => SystemHelper.GetGenLauncherSelections(_cfg.GameDir, m))
                .Select(p => p.Name).Distinct(StringComparer.OrdinalIgnoreCase).ToList();
            sp.Children.Add(new TextBlock
            {
                Text = glPicks.Count > 0 ? L.F("From GenLauncher: {0}", string.Join(", ", glPicks.ToArray()))
                                         : L.T("From GenLauncher: no addons or patches ticked."),
                Foreground = Theme.TextMuted, FontSize = 12, TextWrapping = TextWrapping.Wrap,
                Margin = new Thickness(130, -4, 0, 12)
            });
            sp.Children.Add(camRow);

            _chkWindowed = new CheckBox { Content = L.T("Windowed"), Margin = new Thickness(0, 0, 0, 8) };
            _chkAutoLaunch = new CheckBox { Content = L.T("Open the game when the match starts"), Margin = new Thickness(0, 0, 0, 14) };
            foreach (var cb in new[] { _chkWindowed, _chkAutoLaunch })
            {
                cb.Checked += (s, e) => { if (!_suppressUiEvents) SaveConfig(); };
                cb.Unchecked += (s, e) => { if (!_suppressUiEvents) SaveConfig(); };
                sp.Children.Add(cb);
            }

            var adminRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 14) };
            var adminLbl = MakeLabel(L.T("Admin token"), 8);
            adminLbl.Width = 130;
            adminRow.Children.Add(adminLbl);
            _pwdAdmin = new PasswordBox { Width = 220, Height = 32, Margin = new Thickness(0, 0, 8, 0), ToolTip = L.T("ADMIN_TOKEN of an online server you run") };
            adminRow.Children.Add(_pwdAdmin);
            _btnAdminToggle = new Button { Content = L.T("Unlock admin"), Style = Res("GoldButton"), Height = 32 };
            _btnAdminToggle.Click += async (s, e) => await ToggleAdminAsync();
            adminRow.Children.Add(_btnAdminToggle);
            sp.Children.Add(adminRow);

            sp.Children.Add(new TextBlock { Text = L.T("Tools"), FontSize = 15, FontWeight = FontWeights.Bold, Foreground = Theme.GoldLight, Margin = new Thickness(0, 0, 0, 6) });
            var tools = new StackPanel { Orientation = Orientation.Horizontal };
            _btnVc = new Button { Content = L.T("Install VC++ x86"), Style = Res("GoldButton"), Height = 32, Margin = new Thickness(0, 0, 8, 0) };
            _btnVc.Click += (s, e) => { try { Process.Start("https://aka.ms/vs/17/release/vc_redist.x86.exe"); } catch { } };
            tools.Children.Add(_btnVc);
            var logs = new Button { Content = L.T("Open logs folder"), Style = Res("GoldButton"), Height = 32 };
            logs.Click += (s, e) => OpenLogsFolder();
            tools.Children.Add(logs);
            sp.Children.Add(tools);

            page.Children.Add(new ScrollViewer { VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Content = sp });
            return page;
        }

        // ---------- Page: Reconnect ----------
        private Grid BuildReconnectPage()
        {
            var page = new Grid();
            var sp = new StackPanel { HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };
            sp.Children.Add(new TextBlock
            {
                Text = L.T("CONNECTION LOST"),
                FontFamily = Theme.TitleFont,
                FontSize = 44,
                Foreground = new SolidColorBrush((Color)ColorConverter.ConvertFromString("#FFB060")),
                HorizontalAlignment = HorizontalAlignment.Center,
                Margin = new Thickness(0, 0, 0, 28)
            });
            var btn = new Button { Content = L.T("Reconnect"), Style = Res("GoldPrimary"), Width = 280, Height = 56, FontSize = 20 };
            btn.Click += (s, e) => LaunchClaimedGame(false);
            sp.Children.Add(btn);
            page.Children.Add(sp);
            return page;
        }

        private static Style Res(string key) { return (Style)Application.Current.Resources[key]; }

        // ==================== PAGES ====================
        private void ShowPage(string page)
        {
            _page = page;
            bool reconnect = page == "lobby" && IsReconnectState();
            _pageLobby.Visibility = page == "lobby" && !reconnect ? Visibility.Visible : Visibility.Collapsed;
            _pageReconnect.Visibility = reconnect ? Visibility.Visible : Visibility.Collapsed;
            _pageFind.Visibility = page == "find" ? Visibility.Visible : Visibility.Collapsed;
            _pageOptions.Visibility = page == "options" ? Visibility.Visible : Visibility.Collapsed;
            _pageReplays.Visibility = page == "replays" ? Visibility.Visible : Visibility.Collapsed;
            _tabReplays.Style = Res(page == "replays" ? "GoldTabActive" : "GoldButton");
            _tabHost.Style = Res(page == "lobby" ? "GoldTabActive" : "GoldButton");
            _tabFind.Style = Res(page == "find" ? "GoldTabActive" : "GoldButton");
            _btnOptions.Style = Res(page == "options" ? "GoldTabActive" : "GoldButton");
            if (page == "find") RenderServerList();
            if (page == "replays") RenderReplayList();
        }

        private bool GameRunning()
        {
            if (_clientProc == null) return false;
            try { return !_clientProc.HasExited; } catch { return false; }
        }

        private LobbySlotInfo MySlot(VdsStatusResult st)
        {
            if (st == null || st.Lobby == null) return null;
            return st.Lobby.Slots.FirstOrDefault(s => s.IsHuman && s.ClientId == _cfg.ClientId);
        }

        // Dropped mid-match: we hold a slot, the match runs, our game is not open, and we either played this
        // match already or opened the launcher after it started.
        private bool IsReconnectState()
        {
            var st = _lastStatus;
            if (st == null || !st.Online || st.Lobby == null || st.State != "in_match") return false;
            if (MySlot(st) == null || GameRunning()) return false;
            return _launchedMatchId == st.MatchId || !_matchesSeenStarting.Contains(st.MatchId);
        }

        // ==================== INIT ====================
        // ==================== AUTO-UPDATE ====================
        private bool UpdateAvailable()
        {
            return _latestRelease != null && !string.IsNullOrEmpty(_latestRelease.ZipUrl) &&
                Updater.IsNewer(_latestRelease.Tag, LauncherVersion) && (_previewMode || !_paths.IsRepoMode);
        }

        // Badge: UP TO DATE (green) / UPDATE vX (orange) / CHECKING… / NO CONNECTION (red) / DOWNLOADING n%.
        // Button: "Update to vX" when there is one, otherwise "Check for updates".
        private void RenderUpdateState()
        {
            if (_txtLatestVersion == null) return;
            string text;
            Brush color;
            if (_updating) { text = L.F("DOWNLOADING {0}%", _updatePct); color = Theme.AccentGold; }
            else if (_checkingUpdate || !_updateChecked) { text = L.T("CHECKING…"); color = Theme.TextMuted; }
            else if (_latestRelease == null) { text = L.T("NO CONNECTION"); color = Theme.AccentRed; }
            else if (UpdateAvailable()) { text = L.F("UPDATE {0}", _latestRelease.Tag); color = Theme.AccentOrange; }
            else { text = L.T("UP TO DATE"); color = Theme.AccentGreen; }
            _txtLatestVersion.Text = text;
            _txtLatestVersion.Foreground = color;
            _badgeUpdate.BorderBrush = color;
            _badgeUpdate.ToolTip = _latestRelease != null && !string.IsNullOrEmpty(_latestRelease.Tag) ? L.F("Latest version: {0}", _latestRelease.Tag)
                : (_updateChecked && _latestRelease == null ? L.T("Could not check for updates.") : null);

            bool available = !_updating && UpdateAvailable();
            _btnUpdate.Content = available ? L.F("Update to {0}", _latestRelease.Tag) : L.T("Check for updates");
            _btnUpdate.Style = Res(available ? "GoldPrimary" : "GoldButton");
            _btnUpdate.IsEnabled = !_updating && !_checkingUpdate;
        }

        private async Task CheckForUpdatesAsync(bool askIfNewer)
        {
            if (_previewMode || _checkingUpdate) return;
            _checkingUpdate = true;
            RenderUpdateState();
            _latestRelease = await Updater.CheckLatestAsync();
            _updateChecked = true;
            _checkingUpdate = false;
            RenderUpdateState();
            AppendLog("[Update] latest=" + (_latestRelease != null ? _latestRelease.Tag : "unknown") + " current=" + LauncherVersion);
            if (askIfNewer && UpdateAvailable())
                await RunUpdateAsync();
        }

        private async Task RunUpdateAsync()
        {
            if (_updating || !UpdateAvailable()) return;
            if (Process.GetProcessesByName("generalszh").Length > 0) { ShowActionError(L.T("Close Zero Hour before updating.")); return; }
            var ans = MessageBox.Show(L.F("Version {0} is available. Update now?\nThe launcher will close and reopen.", _latestRelease.Tag),
                "Gary's Patch", MessageBoxButton.YesNo, MessageBoxImage.Question);
            if (ans != MessageBoxResult.Yes) return;
            _updating = true; _updatePct = 0; RenderUpdateState();
            try
            {
                string dir = await Updater.DownloadAsync(_latestRelease, p => Dispatcher.BeginInvoke(new Action(() => { _updatePct = p; RenderUpdateState(); })));
                AppendLog("[Update] applying " + _latestRelease.Tag + " from " + _latestRelease.ZipName);
                Updater.ApplyAndRestart(dir, _paths.RootDir);
                Application.Current.Shutdown();
            }
            catch (Exception ex)
            {
                _updating = false; RenderUpdateState();
                ShowActionError(L.F("Update failed: {0}", ex.Message));
            }
        }

        // Rebuild the whole window in the new language; lobby state comes back from the last server status.
        private void ApplyLanguage(string code)
        {
            _cfg.Language = code;
            L.SetLanguage(code);
            SaveConfig();
            string page = _page;
            Content = BuildRootUi();
            ApplyInitialValues();
            ShowPage(page);
            if (_lastStatus != null && _lastStatus.Online) ApplyServerStatus(_lastStatus); else RenderDisconnectedState();
            RenderServerList();
        }

        private void ApplyInitialValues()
        {
            _suppressUiEvents = true;
            string nick = SanitizeNick(_cfg.PlayerName);
            _txtPlayerName.Text = nick;
            _txtNickOpt.Text = nick;
            _txtServerAddr.Text = !string.IsNullOrWhiteSpace(_cfg.OnlineServer) ? _cfg.OnlineServer : (_cfg.LocalServer ?? "");
            string resStr = string.Format("{0}x{1}", _cfg.Width, _cfg.Height);
            if (!_cmbRes.Items.Contains(resStr)) _cmbRes.Items.Add(resStr);
            _cmbRes.SelectedItem = resStr;
            _chkWindowed.IsChecked = _cfg.Windowed;
            _chkAutoLaunch.IsChecked = _cfg.AutoLaunch;
            _pwdAdmin.Password = _cfg.AdminToken ?? "";
            UpdateGameDirBox();
            bool vc = SystemHelper.IsVcRedistX86Installed();
            _btnVc.Content = vc ? L.T("VC++ x86 installed") : L.T("Install VC++ x86");
            _suppressUiEvents = false;
        }

        private void UpdateGameDirBox()
        {
            bool ok = !string.IsNullOrEmpty(_cfg.GameDir) && File.Exists(Path.Combine(_cfg.GameDir, "INIZH.big"));
            _txtGameDir.Text = ok ? _cfg.GameDir : L.T("Not found — click Browse");
            _txtGameDir.Foreground = ok ? Theme.TextPrimary : Theme.AccentOrange;
        }

        private bool RequireNick()
        {
            if (!string.IsNullOrEmpty(GetCleanPlayerName())) return true;
            ShowActionError(L.T("Enter your nickname first."));
            ShowPage("find");
            _txtPlayerName.Focus();
            return false;
        }

        private string CurrentAdminToken()
        {
            if (_localHost != null && _localHost.IsRunning &&
                string.Equals(_activeServerAddr, "127.0.0.1:" + _localHost.HttpPort, StringComparison.OrdinalIgnoreCase))
                return _localHost.AdminToken;
            if (_isOnlineMode) return (_cfg.AdminToken ?? "").Trim();
            return "";
        }

        private bool IsLocalHostActive()
        {
            return _localHost != null && _localHost.IsRunning &&
                   string.Equals(_activeServerAddr, "127.0.0.1:" + _localHost.HttpPort, StringComparison.OrdinalIgnoreCase);
        }

        // ==================== HOSTING ====================
        // Your own lobby is the first tab: it opens by itself when the launcher starts and comes back
        // when you leave someone else's game. quiet = no pop-ups (used on start-up).
        private async Task ToggleLocalHostAsync() { await StartOwnLobbyAsync(false); }

        private void StopOwnLobby()
        {
            if (_localHost == null) return;
            try { _localHost.Dispose(); } catch { }
            _localHost = null;
            AppendLog("[Launcher] Closed local lobby.");
        }

        private async Task StartOwnLobbyAsync(bool quiet)
        {
            if (_localHost != null && _localHost.IsRunning)
            {
                _activeServerAddr = "127.0.0.1:" + _localHost.HttpPort;
                _isOnlineMode = false;
                _renderedLobbySig = "";
                ShowPage("lobby");
                await PollActiveServerAsync();
                return;
            }

            if (string.IsNullOrEmpty(GetCleanPlayerName()))
            {
                if (!quiet) RequireNick();
                return;
            }
            if (string.IsNullOrEmpty(_cfg.GameDir) || !File.Exists(Path.Combine(_cfg.GameDir, "INIZH.big")))
            {
                if (!quiet) { ShowActionError(L.T("Pick your Zero Hour folder first (Options → Zero Hour folder → Browse).")); ShowPage("options"); }
                return;
            }
            if (!File.Exists(_paths.GeneralsExe))
            {
                if (!quiet) ShowActionError("generalszh.exe was not found at:\n" + _paths.GeneralsExe);
                return;
            }

            try
            {
                var host = new LocalLobbyServer(L.F("{0}'s game", GetCleanPlayerName()), _paths.GeneralsExe, _cfg.GameDir, _localMods, _cfg.LocalHostPort, AppendLog);
                host.Start();
                _localHost = host;
                _isOnlineMode = false;
                _activeServerAddr = "127.0.0.1:" + host.HttpPort;
                _renderedLobbySig = "";
                _loadedMapsKey = "";
                // The host sits in slot 1 straight away and is the admin.
                await VdsClient.ClaimSlotAsync(_activeServerAddr, _cfg.ClientId, GetCleanPlayerName(), 0, host.AdminToken);
                ShowPage("lobby");
                await PollActiveServerAsync();
                await RefreshServerListsAsync();
            }
            catch (Exception ex)
            {
                ShowActionError(L.F("Could not start the game:\n{0}", ex.Message));
            }
        }

        private async Task RenameLobbyAsync()
        {
            if (!IsLocalHostActive() || _lastStatus == null) return;
            var dlg = new Window
            {
                Title = L.T("Rename"),
                Width = 380,
                Height = 150,
                Owner = this,
                WindowStartupLocation = WindowStartupLocation.CenterOwner,
                ResizeMode = ResizeMode.NoResize,
                Background = Theme.WindowBackground(),
                Foreground = Theme.TextPrimary
            };
            var sp = new StackPanel { Margin = new Thickness(14) };
            var tb = new TextBox { Text = _lastStatus.ServerName, MaxLength = 32, Margin = new Thickness(0, 0, 0, 12) };
            sp.Children.Add(tb);
            var row = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right };
            var ok = new Button { Content = L.T("Save"), Style = Res("GoldPrimary"), Height = 32, IsDefault = true, Margin = new Thickness(0, 0, 8, 0) };
            var cancel = new Button { Content = L.T("Cancel"), Style = Res("GoldButton"), Height = 32, IsCancel = true };
            ok.Click += (s, e) => { dlg.DialogResult = true; };
            row.Children.Add(ok);
            row.Children.Add(cancel);
            sp.Children.Add(row);
            dlg.Content = sp;
            tb.SelectAll();
            tb.Focus();
            if (dlg.ShowDialog() != true) return;
            string name = (tb.Text ?? "").Trim();
            if (name.Length == 0) return;
            try
            {
                var st = await VdsClient.UpdateLobbyConfigAsync(_activeServerAddr, CurrentAdminToken(), null, null, null, null, null, name);
                _renderedLobbySig = "";
                ApplyServerStatus(st);
            }
            catch (Exception ex) { ShowActionError(ex.Message); }
        }

        private void CopyInvite()
        {
            string invite = _activeServerAddr;
            if (IsLocalHostActive())
            {
                var addrs = SystemHelper.GetLocalAddresses();
                string ip = addrs.Count > 0 ? addrs[0].Ip : "127.0.0.1";
                invite = ip + ":" + _localHost.HttpPort;
            }
            if (string.IsNullOrEmpty(invite)) return;
            try
            {
                Clipboard.SetText(invite);
                _btnCopyInvite.Content = L.T("Copied!");
                var t = new DispatcherTimer { Interval = TimeSpan.FromSeconds(2) };
                t.Tick += (s, e) => { _btnCopyInvite.Content = L.T("Copy invite"); t.Stop(); };
                t.Start();
            }
            catch { }
        }

        // ==================== FINDING SERVERS ====================
        private static bool IsLocalNetworkHost(string address)
        {
            string host = VdsClient.ExtractHost(address ?? "");
            System.Net.IPAddress ip;
            if (string.Equals(host, "localhost", StringComparison.OrdinalIgnoreCase)) return true;
            if (!System.Net.IPAddress.TryParse(host, out ip)) return false;
            var b = ip.GetAddressBytes();
            if (b.Length != 4) return ip.IsIPv6LinkLocal || ip.IsIPv6SiteLocal || System.Net.IPAddress.IsLoopback(ip);
            return b[0] == 10 || b[0] == 127 || b[0] == 25 ||               // private, loopback, Hamachi
                   (b[0] == 192 && b[1] == 168) ||
                   (b[0] == 172 && b[1] >= 16 && b[1] <= 31) ||
                   (b[0] == 100 && b[1] >= 64 && b[1] <= 127) ||             // CGNAT VPNs
                   (b[0] == 169 && b[1] == 254);
        }

        private async Task RefreshServerListsAsync()
        {
            if (_discoveryInFlight) return;
            _discoveryInFlight = true;
            try
            {
                string extra = IsLocalNetworkHost(_cfg.LocalServer) ? (_cfg.LocalServer ?? "") : "";
                _lanServers = await LanDiscovery.DiscoverAsync(_localHost, extra, 550);
                string online = (_cfg.OnlineServer ?? "").Trim();
                _onlineProbe = string.IsNullOrEmpty(online) ? null : await VdsClient.FetchStatusAsync(online, _cfg.ClientId, "", 1800);
            }
            catch { }
            finally { _discoveryInFlight = false; }
            RenderServerList();
        }

        private void RenderServerList()
        {
            if (_pnlServerList == null) return;
            _pnlServerList.Children.Clear();

            _pnlServerList.Children.Add(MakeGroupTitle(L.T("Online servers")));
            string online = (_cfg.OnlineServer ?? "").Trim();
            if (string.IsNullOrEmpty(online))
            {
                _pnlServerList.Children.Add(MakeEmptyRow(L.T("None yet. Type a server address above and press Connect.")));
            }
            else
            {
                var p = _onlineProbe;
                if (p != null && p.Online && p.Lobby != null)
                {
                    int humans = p.Lobby.Slots.Count(x => x.IsHuman), claimed = p.Lobby.Slots.Count(x => x.IsClaimed);
                    _pnlServerList.Children.Add(MakeServerRow(p.ServerName, Describe(p.Lobby.Map, p.Lobby.Mod, p.State, p.Protocol),
                        claimed + "/" + humans, p.PingMs, online, p.State, p.Lobby.AllowSpectators));
                }
                else
                {
                    _pnlServerList.Children.Add(MakeServerRow(online, L.T("Not answering"), "—", -1, online, "offline", false));
                }
            }

            _pnlServerList.Children.Add(MakeGroupTitle(L.T("Local network")));
            var lan = _lanServers.Where(x => !x.IsSelfHosted).ToList();
            if (lan.Count == 0)
                _pnlServerList.Children.Add(MakeEmptyRow(L.T("No games found on your network.")));
            foreach (var s in lan)
                _pnlServerList.Children.Add(MakeServerRow(s.Name, Describe(s.Map, s.Mod, s.State, 0),
                    s.HumansClaimed + "/" + s.HumanSlots, s.PingMs, s.Address, s.State, true));
        }

        private static string Describe(string map, string mod, string state, int protocol)
        {
            var parts = new List<string>();
            if (!string.IsNullOrEmpty(map)) parts.Add(map);
            parts.Add(string.IsNullOrEmpty(mod) ? "Vanilla" : mod);
            if (state == "in_match" || state == "waiting" || state == "starting") parts.Add(L.T("state|in match"));
            if (protocol > 0) parts.Add("v" + protocol);
            return string.Join(" · ", parts);
        }

        private static TextBlock MakeGroupTitle(string text)
        {
            return new TextBlock { Text = text.ToUpperInvariant(), FontSize = 12, Foreground = Theme.TextMuted, Margin = new Thickness(0, 6, 0, 6) };
        }

        private static Border MakeEmptyRow(string text)
        {
            return new Border
            {
                BorderBrush = Theme.BorderSub,
                BorderThickness = new Thickness(2),
                Padding = new Thickness(10, 8, 10, 8),
                Margin = new Thickness(0, 0, 0, 8),
                Child = new TextBlock { Text = text, FontSize = 13, Foreground = Theme.TextMuted }
            };
        }

        private Border MakeServerRow(string name, string sub, string players, int ping, string address, string state, bool allowSpec)
        {
            var row = new Border
            {
                BorderBrush = Theme.Gold,
                BorderThickness = new Thickness(2),
                Background = Theme.BgCardAlt,
                Padding = new Thickness(10, 8, 10, 8),
                Margin = new Thickness(0, 0, 0, 8)
            };
            var g = new Grid();
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(70) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(70) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(100) });

            var info = new StackPanel();
            info.Children.Add(new TextBlock { Text = name, FontSize = 15, FontWeight = FontWeights.Bold, Foreground = Theme.GoldLight, TextTrimming = TextTrimming.CharacterEllipsis });
            info.Children.Add(new TextBlock { Text = sub, FontSize = 13, Foreground = Theme.TextSoft, TextTrimming = TextTrimming.CharacterEllipsis });
            g.Children.Add(info);

            var pl = new TextBlock { Text = players, FontSize = 13, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };
            Grid.SetColumn(pl, 1);
            g.Children.Add(pl);
            var pg = new TextBlock
            {
                Text = ping >= 0 ? ping + " ms" : "—",
                FontSize = 13,
                Foreground = ping < 0 ? Theme.TextMuted : ping <= 120 ? Theme.AccentGreen : Theme.AccentOrange,
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(pg, 2);
            g.Children.Add(pg);

            bool connected = string.Equals(address, _activeServerAddr, StringComparison.OrdinalIgnoreCase) && _lastStatus != null && _lastStatus.Online;
            bool running = state == "in_match" || state == "waiting" || state == "starting";
            bool inMatchOnly = !connected && state != "offline" && running && !allowSpec;
            string label = connected ? L.T("btn|Open") : state == "offline" ? L.T("Retry") : running ? (allowSpec ? L.T("Watch") : L.T("In match")) : L.T("Join");
            var btn = new Button { Content = label, Style = Res("GoldButton"), Height = 30, FontSize = 13, IsEnabled = !inMatchOnly };
            string addr = address;
            btn.Click += async (s, e) =>
            {
                if (connected) { ShowPage("lobby"); return; }
                await ConnectToServerAsync(addr);
            };
            Grid.SetColumn(btn, 3);
            g.Children.Add(btn);

            row.Child = g;
            return row;
        }

        private async Task ConnectTypedAddressAsync()
        {
            string addr = (_txtServerAddr.Text ?? "").Trim();
            if (string.IsNullOrWhiteSpace(addr)) return;
            if (!addr.Contains(":")) addr += ":8088";
            _txtServerAddr.Text = addr;
            await ConnectToServerAsync(addr);
        }

        private async Task ConnectToServerAsync(string address)
        {
            if (!RequireNick()) return;
            address = (address ?? "").Trim();
            if (address.Length == 0) return;
            _isOnlineMode = !IsLocalNetworkHost(address);
            if (_isOnlineMode) _cfg.OnlineServer = address; else _cfg.LocalServer = address;
            SaveConfig();
            _activeServerAddr = address;
            _renderedLobbySig = "";
            _loadedMapsKey = "";
            _serverMaps = new List<MapEntry>();
            _lastStatus = null;
            await PollActiveServerAsync();
            if (_lastStatus != null && _lastStatus.Online && _lastStatus.Lobby != null)
            {
                // Joined someone else's game: your own lobby closes so it does not show up empty to others.
                if (_localHost != null && !string.Equals(address, "127.0.0.1:" + _localHost.HttpPort, StringComparison.OrdinalIgnoreCase))
                    StopOwnLobby();
                ShowPage("lobby");
            }
            else
            {
                string err = _lastStatus != null && !string.IsNullOrEmpty(_lastStatus.Error) ? _lastStatus.Error : L.T("no answer");
                ShowActionError(L.F("Could not reach {0} ({1}).", address, err));
                _activeServerAddr = "";
                _lastStatus = null;
                await StartOwnLobbyAsync(true);
            }
            await RefreshServerListsAsync();
        }

        private void Disconnect()
        {
            _activeServerAddr = "";
            _lastStatus = null;
            _renderedLobbySig = "";
            _serverMaps = new List<MapEntry>();
            RenderDisconnectedState();
            ShowPage(_page == "options" ? "options" : "lobby");
        }

        private async Task LeaveLobbyAsync()
        {
            if (IsLocalHostActive()) return; // your own lobby: nothing to leave
            try
            {
                if (MySlot(_lastStatus) != null && _lastStatus.State == "idle")
                    await VdsClient.LeaveSlotAsync(_activeServerAddr, _cfg.ClientId, CurrentAdminToken());
            }
            catch { }
            Disconnect();
            await StartOwnLobbyAsync(true);
        }

        // ==================== ADMIN TOKEN (online servers) ====================
        private async Task ToggleAdminAsync()
        {
            if (_lastStatus != null && _lastStatus.IsAdmin && _isOnlineMode)
            {
                _cfg.AdminToken = "";
                _pwdAdmin.Password = "";
                SaveConfig();
                _renderedLobbySig = "";
                await PollActiveServerAsync();
                return;
            }
            _cfg.AdminToken = (_pwdAdmin.Password ?? "").Trim();
            SaveConfig();
            _renderedLobbySig = "";
            await PollActiveServerAsync();
            if (_isOnlineMode && _lastStatus != null && _lastStatus.Online && !_lastStatus.IsAdmin && !string.IsNullOrEmpty(_cfg.AdminToken))
                ShowActionError(L.T("The server did not accept that admin token."));
            UpdateAdminButton();
        }

        private void UpdateAdminButton()
        {
            bool admin = _isOnlineMode && _lastStatus != null && _lastStatus.IsAdmin;
            _btnAdminToggle.Content = admin ? L.T("Lock admin") : L.T("Unlock admin");
        }

        // ==================== POLLING & RENDERING ====================
        private async Task PollActiveServerAsync()
        {
            if (_pollInFlight || string.IsNullOrWhiteSpace(_activeServerAddr)) return;
            _pollInFlight = true;
            try
            {
                string addr = _activeServerAddr;
                var st = await VdsClient.FetchStatusAsync(addr, _cfg.ClientId, CurrentAdminToken(), 2200);
                if (!string.Equals(addr, _activeServerAddr, StringComparison.OrdinalIgnoreCase)) return;
                ApplyServerStatus(st);
            }
            finally { _pollInFlight = false; }
        }

        private void ApplyServerStatus(VdsStatusResult st)
        {
            if (string.IsNullOrEmpty(_activeServerAddr)) return;
            _lastStatus = st;
            UpdateAdminButton();

            if (st == null || !st.Online || st.Lobby == null)
            {
                RenderDisconnectedState();
                _txtBottomState.Text = L.T("Lost the server — trying again…");
                _txtBottomState.Foreground = Theme.AccentOrange;
                return;
            }

            if (st.State == "waiting" || st.State == "starting") _matchesSeenStarting.Add(st.MatchId);

            string mapsKey = _activeServerAddr + "|" + (st.Lobby.Mod ?? "");
            if (st.IsAdmin && _loadedMapsKey != mapsKey)
            {
                _loadedMapsKey = mapsKey;
                LoadMapsForActiveServerAsync(st.Lobby.Mod ?? "");
            }

            var mySlot = MySlot(st);
            if (_chkAutoLaunch.IsChecked == true && mySlot != null && st.MatchId > 0 &&
                st.MatchId != _lastAutoLaunchedMatchId && (st.State == "waiting" || st.State == "in_match") &&
                _matchesSeenStarting.Contains(st.MatchId))
            {
                _lastAutoLaunchedMatchId = st.MatchId;
                LaunchClaimedGame(true);
            }

            if (AnyComboDropdownOpen())
            {
                UpdateActions(st, mySlot);
                return;
            }

            string sig = string.Format("{0}|{1}|{2}|{3}|{4}|{5}|{6}|{7}|{8}",
                _activeServerAddr, st.Lobby.Revision, st.State, st.IsAdmin, st.ConnectedHumans, _serverMaps.Count,
                st.ServerName, GameRunning(), _localMods.Count);
            if (sig != _renderedLobbySig)
            {
                _renderedLobbySig = sig;
                RenderConnectedLobby(st, mySlot);
            }
            else
            {
                UpdateActions(st, mySlot);
            }
        }

        private async void LoadMapsForActiveServerAsync(string modName)
        {
            try
            {
                var maps = await VdsClient.FetchMapsAsync(_activeServerAddr, modName);
                if (maps != null && maps.Count > 0)
                {
                    _serverMaps = maps;
                    _renderedLobbySig = "";
                    if (_lastStatus != null && _lastStatus.Online && _lastStatus.Lobby != null && !AnyComboDropdownOpen())
                        RenderConnectedLobby(_lastStatus, MySlot(_lastStatus));
                }
            }
            catch { }
        }

        private void RenderDisconnectedState()
        {
            _pnlLobbyEmpty.Visibility = Visibility.Visible;
            _pnlLobby.Visibility = Visibility.Collapsed;
            foreach (var b in new[] { _btnStartMatch, _btnReady, _btnRejoin, _btnSpectate, _btnStopMatch, _btnLeave })
                b.Visibility = Visibility.Collapsed;
            _boxActions.Visibility = Visibility.Collapsed;
            _txtBottomState.Text = "";
            SetModTile("");
            if (_page == "lobby") ShowPage("lobby");
        }

        private void SetModTile(string mod)
        {
            bool contra = !string.IsNullOrEmpty(mod) && mod.IndexOf("contra", StringComparison.OrdinalIgnoreCase) >= 0;
            if (contra)
            {
                _txtModTileTitle.Text = "CONTRA";
                string rest = mod.Trim();
                int i = rest.IndexOf("contra", StringComparison.OrdinalIgnoreCase);
                rest = (rest.Substring(0, i) + rest.Substring(i + 6)).Trim(' ', '-', '_', '·');
                _txtModTileSub.Text = rest.Length > 0 ? rest : "Contra";
            }
            else if (!string.IsNullOrEmpty(mod))
            {
                _txtModTileTitle.Text = "MOD";
                _txtModTileSub.Text = mod;
            }
            else
            {
                _txtModTileTitle.Text = "VANILLA";
                _txtModTileSub.Text = "Zero Hour";
            }
        }

        private int CurrentMapMaxPlayers(VdsStatusResult st)
        {
            var pool = _serverMaps.Count > 0 ? _serverMaps : null;
            if (pool != null)
            {
                var mp = pool.FirstOrDefault(m => string.Equals(m.CanonicalPath, st.Lobby.Map, StringComparison.OrdinalIgnoreCase) ||
                                                  string.Equals(m.Name, st.Lobby.Map, StringComparison.OrdinalIgnoreCase));
                if (mp != null && mp.MaxPlayers >= 2) return Math.Min(MaxSlots, mp.MaxPlayers);
            }
            return MaxSlots;
        }

        private void RenderConnectedLobby(VdsStatusResult st, LobbySlotInfo mySlot)
        {
            _pnlLobbyEmpty.Visibility = Visibility.Collapsed;
            _pnlLobby.Visibility = Visibility.Visible;

            bool isIdle = st.State == "idle";
            bool canAdminEdit = st.IsAdmin && isIdle;
            bool isContra = !string.IsNullOrEmpty(st.Lobby.Mod) && st.Lobby.Mod.IndexOf("contra", StringComparison.OrdinalIgnoreCase) >= 0;
            bool localHost = IsLocalHostActive();

            // Header
            _txtLobbyName.Text = string.IsNullOrEmpty(st.ServerName) ? L.T("Lobby") : st.ServerName;
            _btnRename.Visibility = localHost && canAdminEdit ? Visibility.Visible : Visibility.Collapsed;
            string where = localHost ? L.T("Hosted on this PC") : (_isOnlineMode ? L.T("Online server") : L.T("Local network"));
            _txtLobbySub.Text = L.F("{0} · Map: {1} · Mod: {2} · Seed {3}", where, st.Lobby.Map,
                string.IsNullOrEmpty(st.Lobby.Mod) ? "Vanilla" : st.Lobby.Mod, st.Lobby.Seed);
            _txtPing.Text = L.F("ONLINE · {0} MS", st.PingMs);
            SetModTile(st.Lobby.Mod);

            var localMatch = ModMatcher.FindLocalMod(st.Lobby.Mod, _localMods);
            _txtModCompat.Text = localMatch != null ? L.T("MOD READY") : L.T("MOD MISSING");
            _txtModCompat.Foreground = localMatch != null ? Theme.AccentGreen : Theme.AccentRed;
            _badgeMod.BorderBrush = _txtModCompat.Foreground;
            _badgeMod.ToolTip = localMatch != null ? null : L.F("Install \"{0}\" with GenLauncher to play in this game.", st.Lobby.Mod);

            // Settings row
            _suppressUiEvents = true;
            _cmbModAdmin.Visibility = canAdminEdit ? Visibility.Visible : Visibility.Collapsed;
            _txtModReadonly.Visibility = canAdminEdit ? Visibility.Collapsed : Visibility.Visible;
            _cmbMapAdmin.Visibility = canAdminEdit ? Visibility.Visible : Visibility.Collapsed;
            _txtMapReadonly.Visibility = canAdminEdit ? Visibility.Collapsed : Visibility.Visible;
            _txtModReadonly.Text = string.IsNullOrEmpty(st.Lobby.Mod) ? "Vanilla" : st.Lobby.Mod;
            _txtMapReadonly.Text = st.Lobby.Map;
            if (canAdminEdit)
            {
                _cmbModAdmin.Items.Clear();
                _cmbModAdmin.Items.Add("Vanilla");
                foreach (var m in st.AvailableMods)
                    if (!_cmbModAdmin.Items.Contains(m)) _cmbModAdmin.Items.Add(m);
                if (!string.IsNullOrEmpty(st.Lobby.Mod) && !_cmbModAdmin.Items.Contains(st.Lobby.Mod)) _cmbModAdmin.Items.Add(st.Lobby.Mod);
                _cmbModAdmin.SelectedItem = string.IsNullOrEmpty(st.Lobby.Mod) ? "Vanilla" : st.Lobby.Mod;

                _cmbMapAdmin.Items.Clear();
                var mapPool = _serverMaps.Count > 0 ? _serverMaps : BigMapScanner.ScanMaps(_cfg.GameDir, ModMatcher.FindLocalMod(st.Lobby.Mod, _localMods));
                MapEntry selectedMap = null;
                foreach (var mp in mapPool)
                {
                    _cmbMapAdmin.Items.Add(mp);
                    if (selectedMap == null && (string.Equals(mp.CanonicalPath, st.Lobby.Map, StringComparison.OrdinalIgnoreCase) ||
                                                string.Equals(mp.Name, st.Lobby.Map, StringComparison.OrdinalIgnoreCase)))
                        selectedMap = mp;
                }
                if (selectedMap == null && !string.IsNullOrWhiteSpace(st.Lobby.Map))
                {
                    selectedMap = new MapEntry { Name = st.Lobby.Map, CanonicalPath = st.Lobby.Map, MaxPlayers = 8, Source = "Server" };
                    _cmbMapAdmin.Items.Insert(0, selectedMap);
                }
                _cmbMapAdmin.SelectedItem = selectedMap;
            }
            _chkAllowSpec.IsChecked = st.Lobby.AllowSpectators;
            _chkAllowSpec.IsEnabled = canAdminEdit;
            _suppressUiEvents = false;

            // Slots: always 8 rows like the original game
            int mapMax = CurrentMapMaxPlayers(st);
            _pnlSlotRows.Children.Clear();
            for (int i = 0; i < MaxSlots; i++)
            {
                var slot = i < st.Lobby.Slots.Count ? st.Lobby.Slots[i] : null;
                _pnlSlotRows.Children.Add(BuildSlotRow(i, slot, st, mySlot, isContra, canAdminEdit, isIdle, i < mapMax));
            }

            UpdateActions(st, mySlot);
            RenderMapPreview(st, mySlot, canAdminEdit, isIdle);
            if (_page == "lobby") ShowPage("lobby");
        }

        // ---------- Map preview + start spots ----------
        private MapEntry FindLobbyMapEntry(VdsStatusResult st, ModInfo mod)
        {
            if (st == null || st.Lobby == null || string.IsNullOrWhiteSpace(st.Lobby.Map)) return null;
            // The server's map list has no start spots: always read them from the local MapCache scan.
            List<MapEntry> pool;
            string key = (_cfg.GameDir ?? "") + "|" + (mod != null ? mod.RelativeOrFullPath : "");
            if (!_mapListCache.TryGetValue(key, out pool))
            {
                pool = BigMapScanner.ScanMaps(_cfg.GameDir, mod);
                _mapListCache[key] = pool;
            }
            string want = st.Lobby.Map;
            Func<List<MapEntry>, MapEntry> find = list =>
                list.FirstOrDefault(m => string.Equals(m.CanonicalPath, want, StringComparison.OrdinalIgnoreCase))
                ?? list.FirstOrDefault(m => string.Equals(m.Name, want, StringComparison.OrdinalIgnoreCase))
                ?? list.FirstOrDefault(m => string.Equals(Path.GetFileNameWithoutExtension(m.CanonicalPath ?? ""), Path.GetFileNameWithoutExtension(want), StringComparison.OrdinalIgnoreCase));
            return find(pool) ?? find(_serverMaps);
        }

        private void RenderMapPreview(VdsStatusResult st, LobbySlotInfo mySlot, bool canAdminEdit, bool isIdle)
        {
            if (_mapPreviewCanvas == null) return;
            _mapPreviewCanvas.Children.Clear();
            if (st == null || st.Lobby == null) return;

            var mod = string.IsNullOrEmpty(st.Lobby.Mod) ? null : ModMatcher.FindLocalMod(st.Lobby.Mod, _localMods);
            var map = FindLobbyMapEntry(st, mod);
            double S = MapPreviewSize;

            // Keep the map's own aspect ratio inside the square, like findDrawPositions() in the original menus.
            double extW = map != null ? map.ExtentMaxX - map.ExtentMinX : 0, extH = map != null ? map.ExtentMaxY - map.ExtentMinY : 0;
            double dw = S, dh = S;
            if (extW > 0 && extH > 0)
            {
                if (extW >= extH) dh = S * extH / extW; else dw = S * extW / extH;
            }
            double ox = (S - dw) / 2, oy = (S - dh) / 2;

            var img = MapPreview.Load(_cfg.GameDir, mod, map);
            if (img != null)
            {
                var image = new Image { Source = img, Width = dw, Height = dh, Stretch = Stretch.Fill };
                RenderOptions.SetBitmapScalingMode(image, BitmapScalingMode.HighQuality);
                Canvas.SetLeft(image, ox); Canvas.SetTop(image, oy);
                _mapPreviewCanvas.Children.Add(image);
            }
            else
            {
                var q = new TextBlock { Text = "?", FontSize = 48, Foreground = Theme.TextMuted, Width = S, TextAlignment = TextAlignment.Center };
                Canvas.SetTop(q, S / 2 - 34);
                _mapPreviewCanvas.Children.Add(q);
            }

            bool hasSpots = map != null && extW > 0 && extH > 0 && map.StartSpots.Any(p => p != null);
            _txtMapPreviewHint.Text = !hasSpots ? L.T("Start positions: random")
                : canAdminEdit ? L.T("Click: place you or the next AI. Right-click: free the spot.") : L.T("Click a spot to start there");
            if (!hasSpots) return;

            bool canPick = isIdle && mySlot != null;
            for (int n = 1; n <= map.StartSpots.Count; n++)
            {
                var p = map.StartSpots[n - 1];
                if (p == null) continue;
                double px = ox + (p[0] - map.ExtentMinX) / extW * dw;
                double py = oy + (1 - (p[1] - map.ExtentMinY) / extH) * dh;
                var occupant = st.Lobby.Slots.FirstOrDefault(s => s.StartPos == n);
                bool mine = occupant != null && mySlot != null && occupant.Index == mySlot.Index;

                const double D = 22;
                var spot = new Border
                {
                    Width = D, Height = D, CornerRadius = new CornerRadius(D / 2),
                    BorderThickness = new Thickness(2),
                    BorderBrush = mine ? Theme.GoldLight : Theme.Gold,
                    Background = occupant == null ? new SolidColorBrush(Color.FromArgb(170, 0, 0, 0))
                               : mine ? Theme.Gold : new SolidColorBrush(Color.FromArgb(230, 90, 90, 90)),
                    Cursor = (canPick || canAdminEdit) ? Cursors.Hand : Cursors.Arrow,
                    Child = new TextBlock
                    {
                        Text = occupant != null ? (occupant.Index + 1).ToString() : "",
                        FontSize = 12, FontWeight = FontWeights.Bold,
                        Foreground = mine ? Brushes.Black : Brushes.White,
                        HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center
                    },
                    ToolTip = occupant == null ? L.F("Start {0}: free", n)
                        : L.F("Start {0}: {1}", n, occupant.IsHuman ? (string.IsNullOrEmpty(occupant.PlayerName) ? L.T("Open") : occupant.PlayerName) : AiName(occupant.Role))
                };
                Canvas.SetLeft(spot, Math.Max(0, Math.Min(S - D, px - D / 2)));
                Canvas.SetTop(spot, Math.Max(0, Math.Min(S - D, py - D / 2)));
                int spotNo = n;
                spot.MouseLeftButtonUp += async (s, e) =>
                {
                    if (canAdminEdit) { await HostStartSpotClickAsync(st, mySlot, spotNo, occupant, false); return; }
                    if (!canPick) return;
                    if (occupant == null) await PickStartPosAsync(spotNo);
                    else if (mine) await PickStartPosAsync(0);
                };
                spot.MouseRightButtonUp += async (s, e) =>
                {
                    if (canAdminEdit) { await HostStartSpotClickAsync(st, mySlot, spotNo, occupant, true); return; }
                    if (canPick && mine) await PickStartPosAsync(0);
                };
                _mapPreviewCanvas.Children.Add(spot);
            }
        }

        private async Task PickStartPosAsync(int pos)
        {
            try
            {
                var st = await VdsClient.SetStartPosAsync(_activeServerAddr, _cfg.ClientId, pos, CurrentAdminToken());
                ApplyServerStatus(st);
            }
            catch (Exception ex) { ShowActionError(ex.Message); }
        }

        // TheSuperHackers @feature QA 2026-12-21 Host start-spot clicks as in the original LAN/skirmish lobby
        // (LanGameOptionsMenu GBM_SELECTED / GBM_SELECTED_RIGHT): left click on a free spot places the first
        // unplaced of {host, AI armies} in slot order (or moves the host there when all are placed); left click on
        // the host's or an AI's spot frees it and places the next unplaced one after it; right click frees it.
        // Spots taken by other humans are theirs.
        internal static List<LobbySlotInfo> ApplyHostStartSpotClick(List<LobbySlotInfo> src, int myIndex, int pos, bool right)
        {
            var slots = src.Select(s => new LobbySlotInfo
            {
                Index = s.Index, Role = s.Role, Faction = s.Faction, Team = s.Team, ClientId = s.ClientId,
                PlayerName = s.PlayerName, Ready = s.Ready, StartPos = s.StartPos
            }).ToList();
            Func<LobbySlotInfo, bool> isAi = s => s.Role != null && s.Role.StartsWith("ai_", StringComparison.OrdinalIgnoreCase);
            Func<LobbySlotInfo, bool> selectable = s => s.Index == myIndex || isAi(s);
            Func<int, LobbySlotInfo> nextUnplaced = from => slots.Where(s => s.Index >= from && selectable(s) && s.StartPos == 0)
                .OrderBy(s => s.Index).FirstOrDefault();
            var occupant = slots.FirstOrDefault(s => s.StartPos == pos);
            if (occupant != null)
            {
                if (!selectable(occupant)) return null;
                var next = right ? null : nextUnplaced(occupant.Index + 1);
                occupant.StartPos = 0;
                if (next != null) next.StartPos = pos;
            }
            else
            {
                if (right) return null;
                var who = nextUnplaced(0)
                    ?? slots.FirstOrDefault(s => s.Index == myIndex)
                    ?? slots.Where(isAi).OrderBy(s => s.Index).FirstOrDefault();
                if (who == null) return null;
                who.StartPos = pos;
            }
            return slots;
        }

        private async Task HostStartSpotClickAsync(VdsStatusResult st, LobbySlotInfo mySlot, int pos, LobbySlotInfo occupant, bool right)
        {
            var slots = ApplyHostStartSpotClick(st.Lobby.Slots, mySlot != null ? mySlot.Index : -1, pos, right);
            if (slots == null) return;
            try
            {
                var res = await VdsClient.UpdateLobbyConfigAsync(_activeServerAddr, CurrentAdminToken(), null, null, null, slots);
                ApplyServerStatus(res);
            }
            catch (Exception ex) { ShowActionError(ex.Message); }
        }

        private static readonly string[] SeatRoles = { "human", "closed", "ai_easy", "ai_medium", "ai_hard" };
        private static readonly string[] SeatNames = { "Open", "Closed", "Easy Army", "Medium Army", "Hard Army" };

        private static string AiName(string role)
        {
            return role == "ai_easy" ? L.T("Easy Army") : role == "ai_medium" ? L.T("Medium Army") : L.T("Hard Army");
        }

        private Border BuildSlotRow(int index, LobbySlotInfo slot, VdsStatusResult st, LobbySlotInfo mySlot, bool isContra, bool canAdminEdit, bool isIdle, bool withinMap)
        {
            bool closed = slot == null;
            bool isMe = !closed && slot.IsHuman && slot.ClientId == _cfg.ClientId;
            bool canEditChoice = !closed && (canAdminEdit || (isMe && isIdle));

            var row = new Border
            {
                BorderBrush = closed ? Theme.BorderSub : (isMe ? Theme.GoldLight : Theme.Gold),
                BorderThickness = new Thickness(isMe ? 2 : 1),
                Background = Theme.BgCardAlt,
                Padding = new Thickness(10, 4, 10, 4),
                Margin = new Thickness(0, 0, 0, 5)
            };
            var g = MakeSlotGrid();

            var num = new TextBlock
            {
                Text = (index + 1).ToString(),
                FontFamily = Theme.TitleFont,
                FontSize = 18,
                Foreground = Theme.Gold,
                VerticalAlignment = VerticalAlignment.Center
            };
            g.Children.Add(num);

            // Player
            UIElement player;
            bool seatMenu = canAdminEdit && !isMe && (closed ? withinMap : true);
            if (seatMenu)
            {
                var cmb = new ComboBox { Height = 26, Margin = new Thickness(0, 0, 8, 0) };
                bool otherHuman = !closed && slot.IsClaimed;
                if (otherHuman) cmb.Items.Add(new ComboBoxItem { Content = slot.PlayerName, Tag = "keep" });
                if (otherHuman) cmb.Items.Add(new ComboBoxItem { Content = L.T("Kick"), Tag = "kick" });
                for (int i = 0; i < SeatRoles.Length; i++)
                {
                    if (otherHuman && SeatRoles[i] == "human") continue;
                    cmb.Items.Add(new ComboBoxItem { Content = L.T(SeatNames[i]), Tag = SeatRoles[i] });
                }
                string current = otherHuman ? "keep" : closed ? "closed" : slot.Role;
                cmb.SelectedItem = cmb.Items.Cast<ComboBoxItem>().FirstOrDefault(x => (string)x.Tag == current);
                int idx = index;
                bool wasClosed = closed;
                cmb.SelectionChanged += async (s, e) =>
                {
                    var ci = cmb.SelectedItem as ComboBoxItem;
                    if (ci == null) return;
                    string tag = (string)ci.Tag;
                    if (tag == current || tag == "keep") return;
                    await ChangeSeatAsync(idx, wasClosed, tag);
                };
                player = cmb;
            }
            else
            {
                string text;
                Brush color = Theme.TextPrimary;
                FontWeight weight = FontWeights.Normal;
                if (closed) { text = L.T("Closed"); color = Theme.TextMuted; }
                else if (slot.IsClaimed)
                {
                    text = slot.PlayerName + (index == 0 && IsHostSlotOwner(st) ? " ★" : "") + (isMe ? L.T(" (you)") : "");
                    color = Theme.GoldLight;
                    weight = FontWeights.Bold;
                }
                else if (slot.IsHuman) { text = L.T("Open"); color = Theme.TextSoft; }
                else text = AiName(slot.Role);
                player = new Border
                {
                    BorderBrush = closed ? Theme.BorderSub : Theme.Gold,
                    BorderThickness = new Thickness(1),
                    Height = 26,
                    Padding = new Thickness(8, 0, 8, 0),
                    Margin = new Thickness(0, 0, 8, 0),
                    Child = new TextBlock { Text = text, Foreground = color, FontWeight = weight, FontSize = 13, VerticalAlignment = VerticalAlignment.Center, TextTrimming = TextTrimming.CharacterEllipsis }
                };
            }
            Grid.SetColumn(player, 1);
            g.Children.Add(player);

            // General
            UIElement general;
            if (canEditChoice)
            {
                var cmb = new ComboBox { Height = 26, Margin = new Thickness(0, 0, 8, 0) };
                int match = 0;
                for (int i = 0; i < FactionCatalog.All.Length; i++)
                {
                    var fi = FactionCatalog.All[i];
                    cmb.Items.Add(new ComboBoxItem { Content = fi.Display(isContra), Tag = fi.Code });
                    if (string.Equals(fi.Code, slot.Faction, StringComparison.OrdinalIgnoreCase)) match = i;
                }
                cmb.SelectedIndex = match;
                int idx = index;
                bool asSelf = isMe && !canAdminEdit;
                cmb.SelectionChanged += async (s, e) =>
                {
                    var ci = cmb.SelectedItem as ComboBoxItem;
                    if (ci == null) return;
                    string code = Convert.ToString(ci.Tag);
                    if (asSelf) await UpdateOwnSlotAsync(code, null, null);
                    else await AdminUpdateSlotFieldAsync(idx, null, code, null);
                };
                general = cmb;
            }
            else
            {
                general = MakeCellText(closed ? "—" : FactionCatalog.GetDisplayName(slot.Faction, isContra), closed);
            }
            Grid.SetColumn(general, 2);
            g.Children.Add(general);

            // Team
            UIElement team;
            int[] teams = { 0, 1, 2, 3, 4 };
            string[] teamNames = { L.T("No team"), L.F("Team {0}", 1), L.F("Team {0}", 2), L.F("Team {0}", 3), L.F("Team {0}", 4) };
            if (canEditChoice)
            {
                var cmb = new ComboBox { Height = 26, Margin = new Thickness(0, 0, 8, 0) };
                for (int i = 0; i < teams.Length; i++) cmb.Items.Add(new ComboBoxItem { Content = teamNames[i], Tag = teams[i] });
                int t = Array.IndexOf(teams, slot.Team);
                cmb.SelectedIndex = t >= 0 ? t : 0;
                int idx = index;
                bool asSelf = isMe && !canAdminEdit;
                cmb.SelectionChanged += async (s, e) =>
                {
                    var ci = cmb.SelectedItem as ComboBoxItem;
                    if (ci == null) return;
                    int tm = Convert.ToInt32(ci.Tag);
                    if (asSelf) await UpdateOwnSlotAsync(null, tm, null);
                    else await AdminUpdateSlotFieldAsync(idx, null, null, tm);
                };
                team = cmb;
            }
            else
            {
                team = MakeCellText(closed ? "—" : (slot.Team > 0 ? L.F("Team {0}", slot.Team) : L.T("No team")), closed);
            }
            Grid.SetColumn(team, 3);
            g.Children.Add(team);

            // Status
            UIElement status;
            if (!closed && slot.IsHuman && !slot.IsClaimed && mySlot == null && isIdle)
            {
                var join = new Button { Content = L.T("Join"), Style = Res("GoldButton"), Height = 26, FontSize = 12, Padding = new Thickness(10, 0, 10, 0) };
                int idx = index;
                join.Click += async (s, e) => await ClaimSlotAsync(idx);
                status = join;
            }
            else
            {
                string text = ""; Brush color = Theme.TextMuted;
                if (!closed && slot.IsClaimed) { text = slot.Ready ? L.T("READY") : L.T("NOT READY"); color = slot.Ready ? Theme.AccentGreen : Theme.AccentOrange; }
                else if (!closed && slot.IsHuman) { text = L.T("OPEN"); color = Theme.AccentGreen; }
                else if (!closed) text = L.T("AI");
                status = new TextBlock { Text = text, FontSize = 11, FontWeight = FontWeights.Bold, Foreground = color, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };
            }
            Grid.SetColumn(status, 4);
            g.Children.Add(status);

            if (closed) g.Opacity = 0.45;
            row.Child = g;
            return row;
        }

        private bool IsHostSlotOwner(VdsStatusResult st)
        {
            return IsLocalHostActive() || (st.Lobby.Slots.Count > 0 && st.Lobby.Slots[0].IsClaimed && st.LobbyMode == "local");
        }

        private static Border MakeCellText(string text, bool dim)
        {
            return new Border
            {
                BorderBrush = dim ? Theme.BorderSub : new SolidColorBrush(Color.FromArgb(0x80, 0xE8, 0xB4, 0x00)),
                BorderThickness = new Thickness(1),
                Height = 26,
                Padding = new Thickness(8, 0, 8, 0),
                Margin = new Thickness(0, 0, 8, 0),
                Child = new TextBlock { Text = text, FontSize = 13, VerticalAlignment = VerticalAlignment.Center, TextTrimming = TextTrimming.CharacterEllipsis }
            };
        }

        private void UpdateActions(VdsStatusResult st, LobbySlotInfo mySlot)
        {
            bool isIdle = st.State == "idle";
            bool isRunning = st.State == "starting" || st.State == "waiting" || st.State == "in_match";
            bool reconnect = IsReconnectState();

            if (isIdle)
            {
                var notReady = st.Lobby.Slots.Where(s => s.IsClaimed && !s.Ready).ToList();
                if (mySlot == null) _txtBottomState.Text = L.T("Pick an open slot and press Join");
                else if (notReady.Count == 0) _txtBottomState.Text = st.IsAdmin ? L.T("Everyone is ready — start the match") : L.T("Everyone is ready — waiting for the host");
                else if (notReady.Any(s => s.ClientId == _cfg.ClientId)) _txtBottomState.Text = L.T("Waiting for you to get ready…");
                else _txtBottomState.Text = L.F("Waiting for {0} to get ready…", notReady[0].PlayerName);
                _txtBottomState.Foreground = Theme.TextPrimary;
            }
            else if (st.State == "waiting" || st.State == "starting")
            {
                _txtBottomState.Text = L.F("Match starting · {0}/{1} players in the game", st.ConnectedHumans, st.HumanSlots);
                _txtBottomState.Foreground = Theme.GoldLight;
            }
            else
            {
                _txtBottomState.Text = reconnect ? L.T("You dropped out — your slot is kept") : L.F("Match running · {0}/{1} players connected", st.ConnectedHumans, st.HumanSlots);
                _txtBottomState.Foreground = reconnect ? Theme.AccentOrange : Theme.AccentGreen;
            }

            _boxActions.Visibility = Visibility.Visible;
            _btnStartMatch.Visibility = st.IsAdmin && isIdle ? Visibility.Visible : Visibility.Collapsed;
            _btnReady.Visibility = mySlot != null && isIdle ? Visibility.Visible : Visibility.Collapsed;
            _btnReady.Content = mySlot != null && mySlot.Ready ? L.T("Not ready") : L.T("Ready up");
            _btnRejoin.Visibility = isRunning && mySlot != null && !GameRunning() ? Visibility.Visible : Visibility.Collapsed;
            _btnRejoin.Content = reconnect ? L.T("Reconnect") : (st.State == "in_match" ? L.T("Rejoin match") : "Join match");
            _btnSpectate.Visibility = isRunning && mySlot == null && st.Lobby.AllowSpectators ? Visibility.Visible : Visibility.Collapsed;
            _btnStopMatch.Visibility = st.IsAdmin && isRunning ? Visibility.Visible : Visibility.Collapsed;
            _btnLeave.Visibility = IsLocalHostActive() ? Visibility.Collapsed : Visibility.Visible;
            _btnLeave.Content = L.T("Leave lobby");

            if (_page == "lobby")
            {
                bool showingReconnect = _pageReconnect.Visibility == Visibility.Visible;
                if (showingReconnect != reconnect) ShowPage("lobby");
            }
        }

        private bool AnyComboDropdownOpen()
        {
            if (_cmbModAdmin.IsDropDownOpen || _cmbMapAdmin.IsDropDownOpen) return true;
            return HasOpenCombo(_pnlSlotRows);
        }

        private static bool HasOpenCombo(DependencyObject parent)
        {
            if (parent == null) return false;
            int n = VisualTreeHelper.GetChildrenCount(parent);
            for (int i = 0; i < n; i++)
            {
                var child = VisualTreeHelper.GetChild(parent, i);
                var cb = child as ComboBox;
                if (cb != null && cb.IsDropDownOpen) return true;
                if (HasOpenCombo(child)) return true;
            }
            return false;
        }

        // ==================== LOBBY ACTIONS ====================
        private async Task ClaimSlotAsync(int slotIndex)
        {
            if (!RequireNick()) return;
            try
            {
                SaveConfig();
                var st = await VdsClient.ClaimSlotAsync(_activeServerAddr, _cfg.ClientId, GetCleanPlayerName(), slotIndex, CurrentAdminToken());
                _renderedLobbySig = "";
                ApplyServerStatus(st);
            }
            catch (Exception ex) { ShowActionError(ex.Message); }
        }

        private async Task ToggleReadyAsync()
        {
            var me = MySlot(_lastStatus);
            if (me == null) return;
            await UpdateOwnSlotAsync(null, null, !me.Ready);
        }

        private async Task UpdateOwnSlotAsync(string faction, int? team, bool? ready)
        {
            try
            {
                var st = await VdsClient.UpdatePlayerSlotAsync(_activeServerAddr, _cfg.ClientId, faction, team, ready, GetCleanPlayerName(), CurrentAdminToken());
                _renderedLobbySig = "";
                ApplyServerStatus(st);
            }
            catch (Exception ex) { ShowActionError(ex.Message); }
        }

        private async Task SyncPlayerNameAsync()
        {
            SaveConfig();
            if (_lastStatus == null || !_lastStatus.Online || _lastStatus.Lobby == null || _lastStatus.State != "idle") return;
            var me = MySlot(_lastStatus);
            if (me != null && !string.IsNullOrEmpty(GetCleanPlayerName()) && me.PlayerName != GetCleanPlayerName())
                await UpdateOwnSlotAsync(null, null, null);
        }

        private async Task AdminUpdateModAsync()
        {
            if (_lastStatus == null || !_lastStatus.IsAdmin) return;
            string sel = Convert.ToString(_cmbModAdmin.SelectedItem) ?? "";
            string modVal = sel == "Vanilla" ? "" : sel;
            try
            {
                _loadedMapsKey = "";
                _serverMaps = new List<MapEntry>();
                var st = await VdsClient.UpdateLobbyConfigAsync(_activeServerAddr, CurrentAdminToken(), null, modVal, null, null);
                _renderedLobbySig = "";
                ApplyServerStatus(st);
            }
            catch (Exception ex) { ShowActionError(ex.Message); }
        }

        private async Task AdminUpdateMapAsync()
        {
            if (_lastStatus == null || !_lastStatus.IsAdmin) return;
            var mp = _cmbMapAdmin.SelectedItem as MapEntry;
            if (mp == null) return;
            try
            {
                var slots = CloneSlots(_lastStatus.Lobby.Slots);
                int max = mp.MaxPlayers >= 2 ? Math.Min(MaxSlots, mp.MaxPlayers) : MaxSlots;
                List<LobbySlotInfo> trimmed = null;
                if (slots.Count > max)
                {
                    // Close the slots the new map has no room for, keeping seated players first.
                    trimmed = slots.OrderByDescending(s => s.IsClaimed).ThenBy(s => s.Index).Take(max).OrderBy(s => s.Index).ToList();
                    if (trimmed.Count(s => s.IsHuman) < 1) trimmed[0].Role = "human";
                }
                var st = await VdsClient.UpdateLobbyConfigAsync(_activeServerAddr, CurrentAdminToken(), mp.CanonicalPath, null, null, trimmed);
                _renderedLobbySig = "";
                ApplyServerStatus(st);
            }
            catch (Exception ex) { ShowActionError(ex.Message); }
        }

        private async Task AdminSetAllowSpectatorsAsync(bool allow)
        {
            if (_lastStatus == null || !_lastStatus.IsAdmin) return;
            try
            {
                var st = await VdsClient.UpdateLobbyConfigAsync(_activeServerAddr, CurrentAdminToken(), null, null, null, null, allow);
                _renderedLobbySig = "";
                ApplyServerStatus(st);
            }
            catch (Exception ex) { ShowActionError(ex.Message); }
        }

        // Player box menu: Open / Closed / Easy / Medium / Hard Army / Kick
        private async Task ChangeSeatAsync(int index, bool wasClosed, string choice)
        {
            if (_lastStatus == null || !_lastStatus.IsAdmin || _lastStatus.Lobby == null) return;
            var slots = CloneSlots(_lastStatus.Lobby.Slots);

            if (choice == "kick")
            {
                try
                {
                    var st = await VdsClient.KickSlotAsync(_activeServerAddr, CurrentAdminToken(), index);
                    _renderedLobbySig = "";
                    ApplyServerStatus(st);
                }
                catch (Exception ex) { ShowActionError(ex.Message); }
                return;
            }

            if (wasClosed)
            {
                if (choice == "closed") return;
                if (slots.Count >= MaxSlots) return;
                slots.Add(new LobbySlotInfo { Index = slots.Count, Role = choice, Faction = "random", Team = 0, Ready = choice != "human" });
            }
            else if (choice == "closed")
            {
                if (slots.Count <= 2)
                {
                    ShowActionError(L.T("A game needs at least 2 slots."));
                    _renderedLobbySig = "";
                    ApplyServerStatus(_lastStatus);
                    return;
                }
                slots.RemoveAt(index);
            }
            else
            {
                slots[index].Role = choice;
                slots[index].ClientId = "";
            }

            if (slots.Count(s => s.IsHuman) < 1)
            {
                ShowActionError(L.T("Keep at least one slot for a player."));
                _renderedLobbySig = "";
                ApplyServerStatus(_lastStatus);
                return;
            }
            await PushAdminSlotsAsync(slots);
        }

        private async Task AdminUpdateSlotFieldAsync(int slotIndex, string role, string faction, int? team)
        {
            if (_lastStatus == null || !_lastStatus.IsAdmin || _lastStatus.Lobby == null) return;
            var slots = CloneSlots(_lastStatus.Lobby.Slots);
            if (slotIndex < 0 || slotIndex >= slots.Count) return;
            if (role != null)
            {
                slots[slotIndex].Role = role;
                if (role != "human") slots[slotIndex].ClientId = "";
            }
            if (faction != null) slots[slotIndex].Faction = faction;
            if (team.HasValue) slots[slotIndex].Team = team.Value;
            await PushAdminSlotsAsync(slots);
        }

        private async Task PushAdminSlotsAsync(List<LobbySlotInfo> slots)
        {
            try
            {
                var st = await VdsClient.UpdateLobbyConfigAsync(_activeServerAddr, CurrentAdminToken(), null, null, null, slots);
                _renderedLobbySig = "";
                ApplyServerStatus(st);
            }
            catch (Exception ex) { ShowActionError(ex.Message); }
        }

        private async Task AdminStartMatchAsync()
        {
            if (_lastStatus == null || !_lastStatus.IsAdmin || _lastStatus.Lobby == null) return;
            int open = _lastStatus.Lobby.Slots.Count(s => s.IsHuman && !s.IsClaimed);
            if (open > 0)
            {
                var ans = MessageBox.Show(
                    L.F("{0} open slot(s) have no player.\nThe server will wait for players to fill them.\n\nStart anyway?", open),
                    L.T("Open slots"), MessageBoxButton.YesNo, MessageBoxImage.Question);
                if (ans != MessageBoxResult.Yes) return;
            }
            try
            {
                _btnStartMatch.IsEnabled = false;
                var st = await VdsClient.StartLobbyMatchAsync(_activeServerAddr, CurrentAdminToken(), false);
                _renderedLobbySig = "";
                ApplyServerStatus(st);
            }
            catch (Exception ex) { ShowActionError(L.F("Could not start the match: {0}", ex.Message)); }
            finally { _btnStartMatch.IsEnabled = true; }
        }

        private async Task AdminStopMatchAsync()
        {
            var ans = MessageBox.Show(L.T("Stop the match for everyone?"), L.T("Stop match"), MessageBoxButton.YesNo, MessageBoxImage.Question);
            if (ans != MessageBoxResult.Yes) return;
            try
            {
                await VdsClient.StopMatchAsync(_activeServerAddr, CurrentAdminToken());
                _renderedLobbySig = "";
                await PollActiveServerAsync();
            }
            catch (Exception ex) { ShowActionError(L.F("Could not stop the match: {0}", ex.Message)); }
        }

        // ==================== LAUNCH GAME CLIENT ====================
        private void LaunchClaimedGame(bool isAutoLaunch)
        {
            var me = MySlot(_lastStatus);
            if (me == null)
            {
                if (!isAutoLaunch) ShowActionError(L.T("Take a slot first."));
                return;
            }
            LaunchGameClient(me.Index, false, isAutoLaunch);
        }

        private void LaunchSpectator()
        {
            if (_lastStatus == null || _lastStatus.Lobby == null) return;
            LaunchGameClient(0, true, false);
        }

        private bool CheckGameFiles()
        {
            if (!File.Exists(_paths.GeneralsExe))
            {
                ShowActionError("generalszh.exe not found at: " + _paths.GeneralsExe);
                return false;
            }
            if (string.IsNullOrEmpty(_cfg.GameDir) || !File.Exists(Path.Combine(_cfg.GameDir, "INIZH.big")))
            {
                ShowActionError(L.T("Pick your Zero Hour folder first (Options → Zero Hour folder → Browse)."));
                return false;
            }
            return true;
        }

        private bool StageModForGame(string modName, out string stagedMod, out string stagedClientMod)
        {
            stagedMod = "";
            stagedClientMod = "";
            var matchedMod = ModMatcher.FindLocalMod(modName, _localMods);
            if (!string.IsNullOrEmpty(modName) && matchedMod == null)
            {
                ShowActionError(L.F("You are missing the mod \"{0}\".\nInstall it with GenLauncher, then pick your Zero Hour folder again in Options.", modName));
                return false;
            }
            try
            {
                if (matchedMod != null && !string.IsNullOrEmpty(matchedMod.RelativeOrFullPath))
                {
                    // The mod itself is staged exactly like the server stages it, so the mod fingerprint in the
                    // data hash matches. GenLauncher addons/patches and the game language (art, text, hotkeys)
                    // go in a separate -clientMod layer that the game keeps out of that fingerprint.
                    stagedMod = SystemHelper.StageMod(_cfg.GameDir, matchedMod.RelativeOrFullPath, null, AppendLog);
                    var addons = SystemHelper.ResolveClientAddons(_cfg.GameDir, matchedMod, _cfg.GameLanguage, AppendLog);
                    if (addons.Count > 0)
                        stagedClientMod = SystemHelper.StageMod(_cfg.GameDir, addons[0], addons.Skip(1), AppendLog);
                }
                return true;
            }
            catch (Exception ex)
            {
                ShowActionError(L.F("Could not prepare the mod: {0}", ex.Message));
                return false;
            }
        }

        private void AppendGameArgs(StringBuilder sb, string stagedMod, string stagedClientMod)
        {
            if (_cfg.Windowed) sb.Append(" -win");
            sb.AppendFormat(" -xres {0} -yres {1}", _cfg.Width, _cfg.Height);
            if (!string.IsNullOrEmpty(stagedMod)) sb.AppendFormat(" -mod \"{0}\"", stagedMod);
            if (!string.IsNullOrEmpty(stagedClientMod)) sb.AppendFormat(" -clientMod \"{0}\"", stagedClientMod);
            if (_cfg.CameraScale > 1.001)
                sb.AppendFormat(" -cameraHeightScale {0}", _cfg.CameraScale.ToString("0.##", System.Globalization.CultureInfo.InvariantCulture));
        }

        // replayTag: what the game writes into the replay of this match (null when it only plays one).
        private Process StartGameProcess(string args, string replayTag, Action onExited)
        {
            AppendLog("[Client] Launching: generalszh.exe " + args);
            try
            {
                var psi = new ProcessStartInfo
                {
                    FileName = _paths.GeneralsExe,
                    WorkingDirectory = _cfg.GameDir,
                    Arguments = args,
                    UseShellExecute = false,
                    RedirectStandardOutput = true,
                    RedirectStandardError = true
                };
                if (replayTag != null) psi.EnvironmentVariables["ZH_REPLAY_TAG"] = replayTag;
                var proc = new Process { StartInfo = psi, EnableRaisingEvents = true };
                proc.OutputDataReceived += (s, e) => { if (e.Data != null) AppendLog("[Game] " + e.Data); };
                proc.ErrorDataReceived += (s, e) => { if (e.Data != null) AppendLog("[Game ERR] " + e.Data); };
                proc.Exited += (s, e) =>
                {
                    int ec = 0;
                    try { ec = proc.ExitCode; } catch { }
                    AppendLog("[Client] Game exited (code=" + ec + ")");
                    Dispatcher.BeginInvoke(new Action(() =>
                    {
                        if (_page == "replays") RenderReplayList();
                        if (onExited != null) onExited();
                    }));
                };
                proc.Start();
                proc.BeginOutputReadLine();
                proc.BeginErrorReadLine();
                return proc;
            }
            catch (Exception ex)
            {
                ShowActionError(L.F("Could not start Zero Hour:\n{0}", ex.Message));
                return null;
            }
        }

        private void LaunchGameClient(int slotIndex, bool spectate, bool isAutoLaunch)
        {
            if (!CheckGameFiles()) return;
            if (!spectate && GameRunning()) return;

            string serverMod = _lastStatus != null && _lastStatus.Lobby != null ? _lastStatus.Lobby.Mod : "";
            string stagedMod, stagedClientMod;
            if (!StageModForGame(serverMod, out stagedMod, out stagedClientMod)) return;

            SaveConfig();
            string host = VdsClient.ExtractHost(_activeServerAddr);
            int gamePort = (_lastStatus != null && _lastStatus.GamePort > 0) ? _lastStatus.GamePort : 8088;

            var sb = new StringBuilder();
            sb.AppendFormat("-connect {0}:{1} -name \"{2}\" {3} {4}", host, gamePort,
                GetCleanPlayerName().Replace("\"", ""), spectate ? "-spectate" : "-slot", spectate ? "all" : slotIndex.ToString()); // observer: whole map, like the original
            AppendGameArgs(sb, stagedMod, stagedClientMod);
            var proc = StartGameProcess(sb.ToString(), ReplayFile.MakeTag(LauncherVersion, serverMod),
                async () => { _renderedLobbySig = ""; await PollActiveServerAsync(); });
            if (proc != null && !spectate)
            {
                _clientProc = proc;
                if (_lastStatus != null) _launchedMatchId = _lastStatus.MatchId;
                _renderedLobbySig = "";
            }
        }

        // ==================== UTILITIES ====================
        private void BrowseGameDir()
        {
            var dlg = new OpenFileDialog
            {
                Title = L.T("Select INIZH.big inside your Zero Hour folder"),
                Filter = "Zero Hour Data (INIZH.big)|INIZH.big|All files (*.*)|*.*",
                FileName = "INIZH.big"
            };
            if (Directory.Exists(_cfg.GameDir)) dlg.InitialDirectory = _cfg.GameDir;
            if (dlg.ShowDialog(this) == true)
            {
                _cfg.GameDir = Path.GetDirectoryName(dlg.FileName);
                _localMods = SystemHelper.ScanMods(_cfg.GameDir);
                UpdateGameDirBox();
                SaveConfig();
                _renderedLobbySig = "";
                if (_lastStatus != null && _lastStatus.Online && _lastStatus.Lobby != null)
                    RenderConnectedLobby(_lastStatus, MySlot(_lastStatus));
            }
        }

        private void OpenLogsFolder()
        {
            try
            {
                string dir = Path.GetDirectoryName(_logFile);
                Directory.CreateDirectory(dir);
                Process.Start("explorer.exe", "\"" + dir + "\"");
            }
            catch (Exception ex) { ShowActionError(L.F("Could not open the logs folder: {0}", ex.Message)); }
        }

        private void AppendLog(string line)
        {
            string entry = DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss ") + line;
            lock (_logBuffer)
            {
                _logBuffer.Add(entry);
                if (_logBuffer.Count > 1000) _logBuffer.RemoveRange(0, _logBuffer.Count - 1000);
                try
                {
                    Directory.CreateDirectory(Path.GetDirectoryName(_logFile));
                    File.AppendAllText(_logFile, entry + Environment.NewLine);
                }
                catch { }
            }
        }

        private string GetCleanPlayerName()
        {
            return SanitizeNick(_txtPlayerName != null ? _txtPlayerName.Text : _cfg.PlayerName);
        }

        // At a real start: settings found in an older version's folder are kept from now on.
        public void KeepSettings()
        {
            if (!JsonConfigStore.FoundOutsideProfile) return;
            JsonConfigStore.SavePlayer(_paths.LauncherJsonPath, _cfg, _paths.IsRepoMode);
        }

        private void SaveConfig()
        {
            _cfg.Mode = _isOnlineMode ? "online" : "local";
            string nick = GetCleanPlayerName();
            if (!string.IsNullOrEmpty(nick)) _cfg.PlayerName = nick;
            string res = Convert.ToString(_cmbRes.SelectedItem) ?? "1280x720";
            var parts = res.Split('x');
            int w, h;
            if (parts.Length == 2 && int.TryParse(parts[0], out w) && int.TryParse(parts[1], out h))
            {
                _cfg.Width = w; _cfg.Height = h;
            }
            _cfg.Windowed = _chkWindowed.IsChecked == true;
            _cfg.AutoLaunch = _chkAutoLaunch.IsChecked == true;
            JsonConfigStore.SavePlayer(_paths.LauncherJsonPath, _cfg, _paths.IsRepoMode);
        }

        private static List<LobbySlotInfo> CloneSlots(List<LobbySlotInfo> src)
        {
            return src.Select(s => new LobbySlotInfo
            {
                Index = s.Index,
                Role = s.Role,
                Faction = s.Faction,
                Team = s.Team,
                ClientId = s.ClientId,
                PlayerName = s.PlayerName,
                Ready = s.Ready
            }).ToList();
        }

        private void ShowActionError(string msg)
        {
            AppendLog("[Error] " + msg);
            if (_previewMode) return;
            MessageBox.Show(msg, "Gary's Patch", MessageBoxButton.OK, MessageBoxImage.Warning);
        }

        // ==================== SELF-TEST & PREVIEW ====================
        private bool _previewMode;

        // States: host, guest, find, options, reconnect
        public void SetupPreview(string state)
        {
            _previewMode = true;
            // Previews show both update states: up to date, and an update waiting (guest).
            _updateChecked = true;
            _latestRelease = new Updater.ReleaseInfo { Tag = state == "guest" ? "v0.2" : LauncherVersion, ZipUrl = "preview" };
            _pollTimer.Stop();
            _discoveryTimer.Stop();
            _suppressUiEvents = true;
            bool host = state != "guest";
            _txtPlayerName.Text = host ? "Commander" : "Alex";
            _txtNickOpt.Text = _txtPlayerName.Text;
            RenderUpdateState();
            _suppressUiEvents = false;
            _isOnlineMode = false;
            _activeServerAddr = host ? "127.0.0.1:18970" : "192.168.1.20:8088";
            string me = _cfg.ClientId;
            var fake = new VdsStatusResult
            {
                Online = true,
                PingMs = host ? 1 : 61,
                Protocol = 16,
                ServerName = host ? "Server 1" : "Commander's game",
                LobbyMode = "local",
                State = state == "reconnect" ? "in_match" : "idle",
                MatchId = state == "reconnect" ? 7 : 0,
                IsAdmin = host && state != "reconnect",
                AvailableMods = new List<string> { "Contra 10.0.2 Beta 2 Patch 1" },
                Lobby = new LobbyStateInfo
                {
                    Revision = 4,
                    Map = "Twilight Flame",
                    Mod = "Contra 10.0.2 Beta 2 Patch 1",
                    Seed = 42,
                    AllowSpectators = true,
                    Slots = new List<LobbySlotInfo>
                    {
                        new LobbySlotInfo { Index = 0, Role = "human", Faction = "random", Team = 1, ClientId = host ? me : "host-1", PlayerName = "Commander", Ready = true, StartPos = 1 },
                        new LobbySlotInfo { Index = 1, Role = "human", Faction = "china_nuke", Team = 1, ClientId = host ? "friend-1" : me, PlayerName = "Alex", Ready = false },
                        new LobbySlotInfo { Index = 2, Role = "ai_hard", Faction = "gla_demo", Team = 2, Ready = true, StartPos = 4 },
                        new LobbySlotInfo { Index = 3, Role = "ai_medium", Faction = "usa_laser", Team = 2, Ready = true },
                        new LobbySlotInfo { Index = 4, Role = "ai_easy", Faction = "random", Team = 0, Ready = true },
                        new LobbySlotInfo { Index = 5, Role = "human", Faction = "random", Team = 0 }
                    }
                }
            };
            _renderedLobbySig = "";
            _page = "lobby";
            ApplyServerStatus(fake);
            if (state == "find")
            {
                _cfg.OnlineServer = "203.0.113.10:8088";
                _onlineProbe = new VdsStatusResult
                {
                    Online = true, PingMs = 24, Protocol = 16, ServerName = "Server 1", State = "idle",
                    Lobby = new LobbyStateInfo { Map = "Twilight Flame", Mod = "Contra 10.0.2 Beta 2 Patch 1", Slots = fake.Lobby.Slots }
                };
                _lanServers = new List<DiscoveredServerInfo>
                {
                    new DiscoveredServerInfo { Address = "192.168.1.20:8088", Name = "Alex's game", State = "idle", Map = "Tournament Desert", Mod = "", HumansClaimed = 1, HumanSlots = 3, PingMs = 3 },
                    new DiscoveredServerInfo { Address = "10.147.17.9:8088", Name = "Sam's game", State = "in_match", Map = "Twilight Flame", Mod = "", HumansClaimed = 2, HumanSlots = 2, PingMs = 61 }
                };
                ShowPage("find");
            }
            else if (state == "options") ShowPage("options");
            else if (state == "replays")
            {
                _previewReplays = new List<ReplayFile>
                {
                    new ReplayFile { Path = "2026-12-22 19-10 Twilight Flame.rep", Version = LauncherVersion, Mod = "Contra 10.0.2 Beta 2 Patch 1", Map = "twilight flame", Length = TimeSpan.FromSeconds(2714), Players = new List<string> { "Commander", "Alex" }, AiCount = 2 },
                    new ReplayFile { Path = "best comeback.rep", Version = "v0.1.3", Map = "tournament desert", Length = TimeSpan.FromSeconds(4215), Players = new List<string> { "Sam" }, AiCount = 1 }
                };
                ShowPage("replays");
            }
            else ShowPage("lobby");
        }

        public string GetSelfTestSummary()
        {
            string lobbyCheck = "FAIL";
            using (var srv = new LocalLobbyServer("SelfTest Lobby", _paths.GeneralsExe, _cfg.GameDir, _localMods, 18971, null))
            {
                srv.Start();
                string addr = "127.0.0.1:" + srv.HttpPort;
                var stAdmin = VdsClient.FetchStatus(addr, "host1", srv.AdminToken, 2000);
                var stPlayer = VdsClient.FetchStatus(addr, "friend1", "", 2000);
                if (!stAdmin.Online || !stAdmin.IsAdmin || stPlayer.IsAdmin)
                    throw new InvalidOperationException("Admin/Player role check failed");
                var claimed = VdsClient.ClaimSlotAsync(addr, "friend1", "Friend", 1).GetAwaiter().GetResult();
                if (claimed.Lobby == null || claimed.Lobby.Slots[1].PlayerName != "Friend")
                    throw new InvalidOperationException("Player claim slot failed");
                var updated = VdsClient.UpdatePlayerSlotAsync(addr, "friend1", "random", 0, true, "Friend").GetAwaiter().GetResult();
                if (!updated.Lobby.Slots[1].Ready || updated.Lobby.Slots[1].Faction != "random" || updated.Lobby.Slots[1].Team != 0)
                    throw new InvalidOperationException("Random general / No team update failed");
                // TheSuperHackers @feature QA 2026-12-20 Start spots: the host and a friend each pick one, a taken spot is refused.
                VdsClient.ClaimSlotAsync(addr, "host1", "Host", 0, srv.AdminToken).GetAwaiter().GetResult();
                var hostPick = VdsClient.SetStartPosAsync(addr, "host1", 2, srv.AdminToken).GetAwaiter().GetResult();
                if (hostPick.Lobby.Slots[0].StartPos != 2) throw new InvalidOperationException("Host start spot pick failed");
                bool taken = false;
                try { VdsClient.SetStartPosAsync(addr, "friend1", 2).GetAwaiter().GetResult(); } catch { taken = true; }
                if (!taken) throw new InvalidOperationException("Taken start spot should be refused");
                var friendPick = VdsClient.SetStartPosAsync(addr, "friend1", 1).GetAwaiter().GetResult();
                if (friendPick.Lobby.Slots[1].StartPos != 1 || friendPick.Lobby.Slots[0].StartPos != 2) throw new InvalidOperationException("Friend start spot pick failed");
                var cleared = VdsClient.SetStartPosAsync(addr, "host1", 0, srv.AdminToken).GetAwaiter().GetResult();
                if (cleared.Lobby.Slots[0].StartPos != 0) throw new InvalidOperationException("Start spot clear failed");
                // Host places AI armies like the original lobby: free spot -> next unplaced (host first), click again -> next one.
                var ss = new List<LobbySlotInfo> {
                    new LobbySlotInfo { Index = 0, Role = "human", ClientId = "host1" },
                    new LobbySlotInfo { Index = 1, Role = "human", ClientId = "friend1", StartPos = 1 },
                    new LobbySlotInfo { Index = 2, Role = "ai_hard" },
                    new LobbySlotInfo { Index = 3, Role = "ai_easy" } };
                ss = ApplyHostStartSpotClick(ss, 0, 3, false);
                if (ss[0].StartPos != 3) throw new InvalidOperationException("Host click on free spot should place the host");
                ss = ApplyHostStartSpotClick(ss, 0, 3, false);
                if (ss[0].StartPos != 0 || ss[2].StartPos != 3) throw new InvalidOperationException("Click on own spot should hand it to the next AI");
                ss = ApplyHostStartSpotClick(ss, 0, 5, false);
                if (ss[0].StartPos != 5) throw new InvalidOperationException("Free spot should take the first unplaced (host)");
                ss = ApplyHostStartSpotClick(ss, 0, 6, false);
                if (ss[3].StartPos != 6) throw new InvalidOperationException("Free spot should take the next unplaced AI");
                if (ApplyHostStartSpotClick(ss, 0, 1, false) != null) throw new InvalidOperationException("Another human's spot must not change");
                ss = ApplyHostStartSpotClick(ss, 0, 6, true);
                if (ss[3].StartPos != 0) throw new InvalidOperationException("Right click should free an AI spot");
                var cfgSlots = VdsClient.FetchStatus(addr, "host1", srv.AdminToken, 2000).Lobby.Slots;
                int aiIdx = cfgSlots.First(x => x.Role != null && x.Role.StartsWith("ai_")).Index;
                var placed = ApplyHostStartSpotClick(cfgSlots, 0, 4, false);
                placed = ApplyHostStartSpotClick(placed, 0, 4, false);
                var afterAi = VdsClient.UpdateLobbyConfigAsync(addr, srv.AdminToken, null, null, null, placed).GetAwaiter().GetResult();
                if (afterAi.Lobby.Slots[aiIdx].StartPos != 4 || afterAi.Lobby.Slots[1].PlayerName != "Friend")
                    throw new InvalidOperationException("Host AI placement via lobby config failed");
                var renamed = VdsClient.UpdateLobbyConfigAsync(addr, srv.AdminToken, null, null, null, null, false, "Server 1").GetAwaiter().GetResult();
                if (renamed.ServerName != "Server 1" || renamed.Lobby.AllowSpectators)
                    throw new InvalidOperationException("Rename / allow spectators failed");
                bool blocked = false;
                try { VdsClient.UpdateLobbyConfigAsync(addr, "", "Tournament Desert", null, null, null).GetAwaiter().GetResult(); }
                catch { blocked = true; }
                if (!blocked) throw new InvalidOperationException("Non-admin config edit should be rejected");
                // TheSuperHackers @bugfix QA 2026-12-19 one lobby must be listed once, whatever adapters answered.
                var discovered = LanDiscovery.Discover(srv, "", 900);
                Console.WriteLine("[LauncherSelfTest] Discovered: " + string.Join(" | ", discovered.Select(d => d.Name + "@" + d.Address)));
                var dupes = discovered.GroupBy(d => d.Name).Where(g => g.Count() > 1).Select(g => g.Key).ToList();
                if (dupes.Count > 0)
                    throw new InvalidOperationException("Lobby listed more than once: " + string.Join(", ", dupes));
                if (!Updater.IsNewer("v0.2", "v0.1") || !Updater.IsNewer("v0.10", "v0.9") || Updater.IsNewer("v0.1", "v0.1") || Updater.IsNewer("v0.1", "v0.2"))
                    throw new InvalidOperationException("Update version compare failed");
                if (SanitizeNick("  a,b:c;defghijklmnop") != "abcdefghijkl")
                    throw new InvalidOperationException("Nickname rules failed");
                // Replay header: tag, map, players (UTF-8), length; files without the tag are left out.
                string repDir = Path.Combine(Path.GetTempPath(), "gp-replay-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(repDir);
                try
                {
                    foreach (var tagged in new[] { true, false })
                        using (var w = new BinaryWriter(File.Create(Path.Combine(repDir, tagged ? "a.rep" : "b.rep"))))
                        {
                            w.Write(Encoding.ASCII.GetBytes("GENREP")); w.Write(1); w.Write(2); w.Write(30 * 65); w.Write(new byte[10]);
                            w.Write(Encoding.Unicode.GetBytes((tagged ? ReplayFile.MakeTag("v9", "My Mod 1") : "Last Replay") + "\0")); w.Write(new byte[16]);
                            w.Write(Encoding.Unicode.GetBytes("Version\0Build\0")); w.Write(new byte[12]);
                            w.Write(Encoding.UTF8.GetBytes("US=1;M=07maps/some map;MC=1;S=HИгрок,0,0,TT,-1,2,-1,0,1:CH,-1,9,-1,1:X:X:;\0"));
                        }
                    var reps = ReplayFile.List(repDir);
                    if (reps.Count != 1 || reps[0].Version != "v9" || reps[0].Mod != "My Mod 1" || reps[0].Map != "some map" ||
                        reps[0].Length.TotalSeconds != 65 || reps[0].AiCount != 1 || reps[0].Players.Single() != "Игрок")
                        throw new InvalidOperationException("Replay header read failed");
                }
                finally { Directory.Delete(repDir, true); }
                lobbyCheck = "OK";
            }

            return string.Format("Mode={0} GameDir={1} Mods={2} LocalLobby={3} VCx86={4}",
                _paths.IsRepoMode ? "Repo" : "Friend",
                string.IsNullOrEmpty(_cfg.GameDir) ? "Missing" : "OK",
                _localMods.Count,
                lobbyCheck,
                SystemHelper.IsVcRedistX86Installed());
        }
    }
}
