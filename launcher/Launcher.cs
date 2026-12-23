// The launcher window: a normal, resizable Windows window (snap, maximise, edge drag, keyboard, screen readers) with its own title bar.
// It uses only the .NET Framework that ships with Windows. docs/app-design.md has the rules it follows.
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Effects;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;
using System.Windows.Shell;
using Path = System.IO.Path;

[assembly: AssemblyTitle("Uncivilized")]
[assembly: AssemblyProduct("Uncivilized")]
[assembly: AssemblyVersion("1.1.0.0")]
[assembly: System.Runtime.Versioning.TargetFramework(".NETFramework,Version=v4.8")]   // turns on per-monitor scaling in WPF

namespace Uncivilized
{
    /// <summary>The same key=value file the game reads. Unknown keys and comments are kept.</summary>
    sealed class Config
    {
        readonly string file;
        readonly List<string> lines = new List<string>();

        public Config(string path)
        {
            file = path;
            try { if (File.Exists(path)) lines.AddRange(File.ReadAllLines(path)); } catch (IOException) { } catch (UnauthorizedAccessException) { }
        }
        int Find(string key) { return lines.FindIndex(x => x.StartsWith(key + "=", StringComparison.Ordinal)); }
        public string Get(string key, string fallback) { int i = Find(key); return i < 0 ? fallback : lines[i].Substring(key.Length + 1).Trim(); }
        public double Num(string key, double fallback) { double v; return double.TryParse(Get(key, ""), NumberStyles.Float, CultureInfo.InvariantCulture, out v) ? v : fallback; }
        public void Set(string key, string value)
        {
            int i = Find(key);
            if (i < 0) lines.Add(key + "=" + value); else lines[i] = key + "=" + value;
            try { Directory.CreateDirectory(Path.GetDirectoryName(file)); File.WriteAllLines(file, lines); } catch (IOException) { } catch (UnauthorizedAccessException) { }
        }
    }

    sealed class LauncherWindow : Window
    {
        const double TitleBar = 40;
        static readonly string Root = AppDomain.CurrentDomain.BaseDirectory;
        static readonly string Saves = Environment.GetEnvironmentVariable("MONKEY_DATA")   // set by the tests
            ?? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Uncivilized");
        static LauncherWindow() {   // saves from before the rename
            try { var old = Path.Combine(Path.GetDirectoryName(Saves), "MonkeySimulator");
                if (Environment.GetEnvironmentVariable("MONKEY_DATA") == null && Directory.Exists(old) && !Directory.Exists(Saves)) Directory.Move(old, Saves); } catch { } }
        static readonly string GameExe = Path.Combine(Root, "UncivilizedGame.exe"),
            SettingsFile = Path.Combine(Saves, "settings.cfg"), WindowFile = Path.Combine(Saves, "launcher.cfg");

        readonly ResourceDictionary look;
        readonly FontFamily display;
        readonly Grid root = new Grid();
        readonly TextBlock status = new TextBlock { TextWrapping = TextWrapping.Wrap, FontSize = 12, Margin = new Thickness(0, 8, 14, 0) };
        readonly TextBlock stars = new TextBlock { FontWeight = FontWeights.SemiBold, Margin = new Thickness(0, 0, 22, 0) }, best = new TextBlock { FontWeight = FontWeights.SemiBold };
        Button max, play;
        Process running;

        public LauncherWindow()
        {
            using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("Theme.xaml")) look = (ResourceDictionary)XamlReader.Load(s);
            Resources = look;
            string fonts = Path.Combine(Root, "data", "fonts"); bool have = Directory.Exists(fonts); var at = new Uri(fonts + Path.DirectorySeparatorChar);
            display = have ? new FontFamily(at, "./#Baloo 2, Segoe UI") : new FontFamily("Segoe UI");
            FontFamily = have ? new FontFamily(at, "./#Plus Jakarta Sans, Segoe UI") : new FontFamily("Segoe UI");
            FontSize = 13; Foreground = Paint("Text"); Background = new SolidColorBrush(Color.FromRgb(7, 16, 10)); UseLayoutRounding = true;
            Title = "Uncivilized"; Icon = BitmapFrame.Create(new Uri(Path.Combine(Root, "data", "icon.ico")));
            Width = 1060; Height = 660; MinWidth = 820; MinHeight = 520; WindowStartupLocation = WindowStartupLocation.CenterScreen;
            WindowChrome.SetWindowChrome(this, new WindowChrome { CaptionHeight = TitleBar, ResizeBorderThickness = new Thickness(6), GlassFrameThickness = new Thickness(0, 0, 0, 1), CornerRadius = new CornerRadius(0), UseAeroCaptionButtons = false });

            Content = root;
            AddArt();
            var page = new Grid { Margin = new Thickness(44, TitleBar + 6, 28, 26) };
            page.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star), MaxWidth = 640 });
            page.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.05, GridUnitType.Star), MinWidth = 28 });   // takes up the slack in a wide window
            page.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.62, GridUnitType.Star), MinWidth = 300, MaxWidth = 400 });
            root.Children.Add(page);
            page.Children.Add(LeftSide());
            var options = OptionsPanel(); Grid.SetColumn(options, 2); page.Children.Add(options);
            root.Children.Add(TitleBarRow());

            StateChanged += delegate { Dispatcher.BeginInvoke(new Action(FitState)); };   // once Windows has placed it
            PreviewMouseDown += (s, e) =>   // pressing anywhere but on the control that has keyboard focus lets go of it, so its highlight does not linger
            {
                var has = Keyboard.FocusedElement as DependencyObject; if (has == null || has == this) return;
                for (var at = e.OriginalSource as DependencyObject; at != null; at = at is Visual ? VisualTreeHelper.GetParent(at) : LogicalTreeHelper.GetParent(at))
                    if (at == has) return;
                Keyboard.ClearFocus(); FocusManager.SetFocusedElement(this, null);
            };
            Closing += delegate { RememberPlace(); };
            Loaded += delegate
            {
                FitState(); Refresh(); play.Focus();
                if (!File.Exists(GameExe)) { Say("UncivilizedGame.exe is missing. Keep it in the same folder as this launcher.", true); play.IsEnabled = false; }
            };
            RestorePlace();
        }
        Brush Paint(string key) { return (Brush)look[key]; }
        TextBlock Heading(string text, double size) { return new TextBlock { Text = text, FontFamily = display, FontWeight = FontWeights.ExtraBold, FontSize = size, TextTrimming = TextTrimming.CharacterEllipsis }; }
        Button TextButton(string text, double size, RoutedEventHandler click)
        {
            var b = new Button { Style = (Style)look["BaseButton"], Content = Heading(text, size), Margin = new Thickness(4, 0, 4, 0) };
            AutomationProperties.SetName(b, text); b.Click += click; return b;
        }

        // ------------------------------------------------------------------ layout
        UIElement LeftSide()
        {
            var left = new Grid(); left.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            for (int i = 0; i < 3; i++) left.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            var name = new StackPanel { Effect = new DropShadowEffect { BlurRadius = 24, ShadowDepth = 4, Opacity = 0.5, Direction = 270 } };
            var line = Heading("", 92); line.LineHeight = 78; line.LineStackingStrategy = LineStackingStrategy.BlockLineHeight; line.TextTrimming = TextTrimming.None;
            line.Inlines.Add(new System.Windows.Documents.Run("UN") { Foreground = Paint("Text") });   // the name: UN white, CIVILIZED in the accent
            line.Inlines.Add(new System.Windows.Documents.Run("CIVILIZED") { Foreground = Paint("Accent") }); name.Children.Add(line);
            var top = new StackPanel { VerticalAlignment = VerticalAlignment.Center, HorizontalAlignment = HorizontalAlignment.Left, MaxWidth = 620 };
            top.Children.Add(new Viewbox { Child = name, MaxHeight = 110, HorizontalAlignment = HorizontalAlignment.Left });
            top.Children.Add(new TextBlock { Text = "Four limbs, one wild world. Climb cliffs, swing through the canopy, crack coconuts, and try to survive the night.", FontSize = 15, LineHeight = 22,
                TextWrapping = TextWrapping.Wrap, MaxWidth = 420, HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(2, 14, 0, 14), Opacity = 0.88 });
            left.Children.Add(top);

            play = new Button { Style = (Style)look["PlayButton"], Content = Heading("PLAY", 30), Height = 72, IsDefault = true };
            AutomationProperties.SetName(play, "Play"); play.Click += delegate { Launch(null); }; Grid.SetRow(play, 1); left.Children.Add(play);

            var quick = new UniformGrid { Rows = 1, Margin = new Thickness(-4, 10, -4, 0) };
            foreach (var q in new[] { new[] { "Training", "training" }, new[] { "Missions", "missions" }, new[] { "Survival", "survival" }, new[] { "Free Roam", "free" } }) { string id = q[1]; quick.Children.Add(TextButton(q[0], 15, delegate { Launch(id); })); }
            foreach (Button b in quick.Children) b.Padding = new Thickness(6, 9, 6, 9);
            Grid.SetRow(quick, 2); left.Children.Add(quick);

            var foot = new WrapPanel { Margin = new Thickness(2, 14, 0, 0) }; foot.Children.Add(stars); foot.Children.Add(best); Grid.SetRow(foot, 3); left.Children.Add(foot);
            return left;
        }
        Border OptionsPanel()
        {
            var dock = new DockPanel(); var head = Heading("Options", 22); DockPanel.SetDock(head, Dock.Top); dock.Children.Add(head);
            var links = new UniformGrid { Rows = 1, Margin = new Thickness(-4, 10, 10, 0) }; DockPanel.SetDock(links, Dock.Bottom); dock.Children.Add(links);
            links.Children.Add(TextButton("Desktop shortcut", 12.5, delegate { Shortcut(); }));
            links.Children.Add(TextButton("Saves folder", 12.5, delegate { Directory.CreateDirectory(Saves); Process.Start("explorer.exe", "\"" + Saves + "\""); }));
            foreach (Button b in links.Children) b.Padding = new Thickness(6, 7, 6, 7);
            AutomationProperties.SetLiveSetting(status, AutomationLiveSetting.Polite); DockPanel.SetDock(status, Dock.Bottom); dock.Children.Add(status);

            var list = new StackPanel { Margin = new Thickness(0, 4, 12, 0) }; dock.Children.Add(new SmoothScroll { Content = list });   // scrolls when the window is short
            var c = new Config(SettingsFile); Func<string, string, bool> on = (key, usual) => c.Get(key, usual) == "1";
            Pick(list, "Graphics", "quality", c.Get("quality", "ultra"), "Photo", "Ultra", "High", "Low");
            Slide(list, "Volume", "vol", c.Num("vol", 0.7), 0, 1, 0.05, v => (v * 100).ToString("0") + "%");
            Slide(list, "Look sensitivity", "sens", c.Num("sens", 1), 0.3, 2.5, 0.05, v => v.ToString("0.00") + "×");
            Toggle(list, "Invert look up and down", "inv", on("inv", "0"));
            Toggle(list, "Motion comfort", "comfort", on("comfort", "0"));
            Toggle(list, "Controller vibration", "haptics", on("haptics", "1"));
            Toggle(list, "V-sync", "vsync", on("vsync", "1"));
            return new Border { Background = Paint("Panel"), BorderBrush = Paint("Line"), BorderThickness = new Thickness(1), CornerRadius = new CornerRadius(16), Padding = new Thickness(20, 14, 6, 16), Child = dock };
        }
        UIElement TitleBarRow()
        {
            var bar = new DockPanel { Height = TitleBar, VerticalAlignment = VerticalAlignment.Top, LastChildFill = false };
            var close = CaptionButton("\uE8BB", "Close", "#C42B1C", delegate { Close(); });
            max = CaptionButton("\uE922", "Maximise", "#26FFFFFF", delegate { ToggleMax(); });
            var min = CaptionButton("\uE921", "Minimise", "#26FFFFFF", delegate { WindowState = WindowState.Minimized; });
            foreach (var b in new[] { close, max, min }) { DockPanel.SetDock(b, Dock.Right); bar.Children.Add(b); }
            var label = new StackPanel { Orientation = Orientation.Horizontal, IsHitTestVisible = false };
            label.Children.Add(new Image { Source = Icon, Width = 16, Margin = new Thickness(14, 0, 9, 0) });
            label.Children.Add(new TextBlock { Text = Title, FontSize = 12, VerticalAlignment = VerticalAlignment.Center, Opacity = 0.85 });
            bar.Children.Add(label); return bar;
        }
        Button CaptionButton(string glyph, string name, string hot, RoutedEventHandler click)
        {
            var b = new Button { Style = (Style)look["CaptionButton"], Content = glyph, ToolTip = name, Tag = new BrushConverter().ConvertFromString(hot) };
            AutomationProperties.SetName(b, name); WindowChrome.SetIsHitTestVisibleInChrome(b, true); b.Click += click; return b;
        }
        void AddArt()
        {
            string art = Path.Combine(Root, "data", "keyart.jpg");
            if (File.Exists(art))
            {
                var bi = new BitmapImage(); bi.BeginInit(); bi.CacheOption = BitmapCacheOption.OnLoad; bi.UriSource = new Uri(art); bi.EndInit(); bi.Freeze();
                var move = new TranslateTransform(); var img = new Image { Source = bi, Stretch = Stretch.UniformToFill, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center,
                    RenderTransformOrigin = new Point(0.5, 0.5), RenderTransform = new TransformGroup { Children = { new ScaleTransform(1.06, 1.06), move } } };
                RenderOptions.SetBitmapScalingMode(img, BitmapScalingMode.HighQuality); root.Children.Add(new Border { ClipToBounds = true, Child = img });
                if (SystemParameters.ClientAreaAnimation)   // respects "show animations in Windows"
                    move.BeginAnimation(TranslateTransform.XProperty, new DoubleAnimation(-20, 20, TimeSpan.FromSeconds(18)) { AutoReverse = true, RepeatBehavior = RepeatBehavior.Forever, EasingFunction = new SineEase { EasingMode = EasingMode.EaseInOut } });
            }
            Func<byte, Color> night = a => Color.FromArgb(a, 5, 12, 7);
            root.Children.Add(new Rectangle { IsHitTestVisible = false, Fill = new LinearGradientBrush(new GradientStopCollection { new GradientStop(night(0xEC), 0), new GradientStop(night(0xA8), 0.42), new GradientStop(night(0x30), 0.85), new GradientStop(night(0x50), 1) }, 0) });
            root.Children.Add(new Rectangle { IsHitTestVisible = false, Height = TitleBar * 1.8, VerticalAlignment = VerticalAlignment.Top, Fill = new LinearGradientBrush(night(0xA0), night(0), 90) });
        }

        // ------------------------------------------------------------------ option rows. Every change is saved at once.
        static void Save(string key, string value) { new Config(SettingsFile).Set(key, value); }
        void Pick(Panel list, string title, string key, string now, params string[] names)
        {
            list.Children.Add(new TextBlock { Text = title, FontWeight = FontWeights.SemiBold, Margin = new Thickness(0, 8, 0, 6) });
            var box = new ListBox { Style = (Style)look["Segments"], ItemsSource = names, SelectedIndex = Math.Max(0, Array.FindIndex(names, n => n.Equals(now, StringComparison.OrdinalIgnoreCase))) };
            AutomationProperties.SetName(box, title); box.SelectionChanged += delegate { if (box.SelectedItem != null) Save(key, ((string)box.SelectedItem).ToLowerInvariant()); }; list.Children.Add(box);
        }
        void Slide(Panel list, string title, string key, double now, double lo, double hi, double step, Func<double, string> show)
        {
            var value = new TextBlock { Text = show(now), Foreground = Paint("Muted") }; var head = new DockPanel { Margin = new Thickness(0, 14, 0, 0) };
            DockPanel.SetDock(value, Dock.Right); head.Children.Add(value); head.Children.Add(new TextBlock { Text = title, FontWeight = FontWeights.SemiBold }); list.Children.Add(head);
            var s = new Slider { Minimum = lo, Maximum = hi, SmallChange = step, LargeChange = step * 5, TickFrequency = step, IsSnapToTickEnabled = true, Value = now, Margin = new Thickness(-10, 0, -10, 0) };
            AutomationProperties.SetName(s, title); s.ValueChanged += delegate { value.Text = show(s.Value); Save(key, Math.Round(s.Value, 3).ToString(CultureInfo.InvariantCulture)); }; list.Children.Add(s);
        }
        void Toggle(Panel list, string title, string key, bool now)
        {
            var sw = new Switch(now, (Style)look["Focus"]); AutomationProperties.SetName(sw, title); sw.Checked += delegate { Save(key, "1"); }; sw.Unchecked += delegate { Save(key, "0"); };
            var row = new DockPanel { Margin = new Thickness(0, 9, 0, 3), Background = Brushes.Transparent }; DockPanel.SetDock(sw, Dock.Right); row.Children.Add(sw);
            row.Children.Add(new TextBlock { Text = title, FontWeight = FontWeights.SemiBold, VerticalAlignment = VerticalAlignment.Center });
            row.MouseLeftButtonUp += (o, e) => { if (!e.Handled && !sw.IsMouseOver) sw.IsChecked = sw.IsChecked != true; };   // clicking the words works too
            list.Children.Add(row);
        }

        // ------------------------------------------------------------------ window behaviour
        void ToggleMax() { WindowState = WindowState == WindowState.Maximized ? WindowState.Normal : WindowState.Maximized; }
        void FitState()
        {
            bool m = WindowState == WindowState.Maximized; max.Content = m ? "\uE923" : "\uE922"; max.ToolTip = m ? "Restore" : "Maximise"; AutomationProperties.SetName(max, (string)max.ToolTip);
            root.Margin = new Thickness(0); IntPtr h = new WindowInteropHelper(this).Handle; if (!m || h == IntPtr.Zero) return;
            Box w; var screen = new MonitorInfo { Size = 40 }; GetWindowRect(h, out w); GetMonitorInfo(MonitorFromWindow(h, 2), ref screen); double s = VisualTreeHelper.GetDpi(this).DpiScaleX;   // a maximised window hangs over the screen edge
            root.Margin = new Thickness(Math.Max(0, screen.Work.L - w.L) / s, Math.Max(0, screen.Work.T - w.T) / s, Math.Max(0, w.R - screen.Work.R) / s, Math.Max(0, w.B - screen.Work.B) / s);
        }
        void RememberPlace()
        {
            var b = RestoreBounds; if (b.IsEmpty) return;
            new Config(WindowFile).Set("place", string.Format(CultureInfo.InvariantCulture, "{0:0} {1:0} {2:0} {3:0}{4}", b.Left, b.Top, b.Width, b.Height, WindowState == WindowState.Maximized ? " max" : ""));
        }
        void RestorePlace()
        {
            var p = new Config(WindowFile).Get("place", "").Split(' '); var v = new double[4]; if (p.Length < 4) return;
            for (int i = 0; i < 4; i++) if (!double.TryParse(p[i], NumberStyles.Float, CultureInfo.InvariantCulture, out v[i])) return;
            var screen = new Rect(SystemParameters.VirtualScreenLeft, SystemParameters.VirtualScreenTop, SystemParameters.VirtualScreenWidth, SystemParameters.VirtualScreenHeight);
            if (!screen.Contains(new Point(v[0] + v[2] / 2, v[1] + 20))) return;   // that screen is gone
            WindowStartupLocation = WindowStartupLocation.Manual; Left = v[0]; Top = v[1]; Width = v[2]; Height = v[3]; if (p.Length > 4) WindowState = WindowState.Maximized;
        }
        protected override void OnSourceInitialized(EventArgs e)
        {
            base.OnSourceInitialized(e); IntPtr h = new WindowInteropHelper(this).Handle; int round = 2, dark = 1;
            DwmSetWindowAttribute(h, 33, ref round, 4); DwmSetWindowAttribute(h, 20, ref dark, 4); HwndSource.FromHwnd(h).AddHook(Hook);
        }
        // Telling Windows where the maximise button is makes Windows 11 show its snap layouts when the pointer rests on it.
        // For the window test only (it sets MONKEY_DATA): a press at a point of the window, in pixels, raised as the same event a real press raises. Windows presentation code
        // ignores a posted mouse message unless the real pointer is over the window, and the test must never depend on, or move, the owner's pointer.
        static readonly int TestPress = RegisterWindowMessage("Uncivilized.Test.Press");
        [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int RegisterWindowMessage(string name);
        IntPtr Hook(IntPtr h, int msg, IntPtr w, IntPtr l, ref bool handled)
        {
            if (msg == TestPress && Environment.GetEnvironmentVariable("MONKEY_DATA") != null)
            {
                var at = PresentationSource.FromVisual(this).CompositionTarget.TransformFromDevice.Transform(new Point((short)((long)l & 0xffff), (short)((long)l >> 16)));
                var hit = InputHitTest(at) as UIElement ?? this; handled = true;
                hit.RaiseEvent(new MouseButtonEventArgs(Mouse.PrimaryDevice, Environment.TickCount, MouseButton.Left) { RoutedEvent = Mouse.PreviewMouseDownEvent });
                return IntPtr.Zero;
            }
            const int HitTest = 0x84, Leave = 0x2A2, Down = 0xA1, Up = 0xA2, MaxButton = 9;
            if (max == null || !max.IsVisible) return IntPtr.Zero;
            bool onMax = w.ToInt64() == MaxButton;
            if (msg == HitTest)
            {
                long p = l.ToInt64(); var q = max.PointFromScreen(new Point((short)(p & 0xffff), (short)(p >> 16 & 0xffff)));
                bool over = q.X >= 0 && q.X < max.ActualWidth && q.Y >= (WindowState == WindowState.Maximized ? 0 : 5) && q.Y < max.ActualHeight;
                var at = root.PointFromScreen(new Point((short)(p & 0xffff), (short)(p >> 16 & 0xffff)));   // the caption buttons must not block the top edge and corner
                if (WindowState == WindowState.Normal && at.Y < 6 && at.X > root.ActualWidth - 150) { max.Background = Brushes.Transparent; handled = true; return (IntPtr)(at.X > root.ActualWidth - 10 ? 14 : 12); }
                max.Background = over ? (Brush)max.Tag : Brushes.Transparent; if (over) { handled = true; return (IntPtr)MaxButton; }
            }
            else if (msg == Leave) max.Background = Brushes.Transparent;
            else if (msg == Down && onMax) handled = true;
            else if (msg == Up && onMax) { handled = true; ToggleMax(); }
            return IntPtr.Zero;
        }

        // ------------------------------------------------------------------ starting the game
        void Say(string text, bool bad) { status.Text = text; status.Foreground = bad ? new SolidColorBrush(Color.FromRgb(0xff, 0x8a, 0x7a)) : Paint("Muted"); }
        void Refresh()
        {
            var p = new Config(Path.Combine(Saves, "progress.cfg")); double d = p.Num("survBest", 0);
            stars.Text = "★  " + new[] { "climb", "bananas", "canopy", "vines" }.Sum(m => p.Num(m + ".stars", 0)).ToString("0") + " / 12 mission stars"; best.Text = d > 0 ? "☾  Best survival: " + d.ToString("0.#") + " days" : "";
        }
        void Launch(string start)
        {
            if (running != null || !File.Exists(GameExe)) return;
            try { running = Process.Start(new ProcessStartInfo(GameExe, start == null ? "" : "--start " + start) { WorkingDirectory = Root, UseShellExecute = false }); }
            catch (Win32Exception e) { Say("Windows could not start the game: " + e.Message, true); return; }
            AllowSetForegroundWindow(running.Id); RememberPlace(); Hide();
            running.EnableRaisingEvents = true; running.Exited += delegate { Dispatcher.BeginInvoke(new Action(Returned)); }; if (running.HasExited) Returned();
        }
        void Returned()
        {
            if (running == null) return;
            int code = running.ExitCode; running.Dispose(); running = null; if (code == 0) { Close(); return; }
            Show(); Refresh(); Activate(); Say("The game stopped unexpectedly (code 0x" + code.ToString("X") + "). Details are in game.log in the saves folder. Try the High or Low graphics setting.", true);
        }
        void Shortcut()
        {
            try
            {
                string exe = Assembly.GetExecutingAssembly().Location; var link = (IShellLinkW)new ShellLink(); link.SetPath(exe); link.SetWorkingDirectory(Root); link.SetIconLocation(exe, 0); link.SetDescription(Title);
                ((System.Runtime.InteropServices.ComTypes.IPersistFile)link).Save(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "Uncivilized.lnk"), true); Say("Added Uncivilized to your desktop.", false);
            }
            catch (Exception e) { Say("The shortcut could not be created: " + e.Message, true); }
        }

        [StructLayout(LayoutKind.Sequential)] struct Box { public int L, T, R, B; }
        [StructLayout(LayoutKind.Sequential)] struct MonitorInfo { public int Size; public Box Monitor, Work; public int Flags; }
        [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out Box r);
        [DllImport("user32.dll")] static extern IntPtr MonitorFromWindow(IntPtr h, int flags);
        [DllImport("user32.dll")] static extern bool GetMonitorInfo(IntPtr m, ref MonitorInfo info);
        [DllImport("user32.dll")] static extern bool AllowSetForegroundWindow(int pid);
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int attribute, ref int value, int size);
        [ComImport, Guid("00021401-0000-0000-C000-000000000046")] class ShellLink { }
        [ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("000214F9-0000-0000-C000-000000000046")]
        interface IShellLinkW   // the order of these methods is fixed by Windows
        {
            void GetPath(IntPtr f, int c, IntPtr d, uint fl); void GetIDList(out IntPtr p); void SetIDList(IntPtr p);
            void GetDescription(IntPtr n, int c); void SetDescription([MarshalAs(UnmanagedType.LPWStr)] string n);
            void GetWorkingDirectory(IntPtr d, int c); void SetWorkingDirectory([MarshalAs(UnmanagedType.LPWStr)] string d);
            void GetArguments(IntPtr a, int c); void SetArguments([MarshalAs(UnmanagedType.LPWStr)] string a);
            void GetHotkey(out short k); void SetHotkey(short k); void GetShowCmd(out int s); void SetShowCmd(int s);
            void GetIconLocation(IntPtr p, int c, out int i); void SetIconLocation([MarshalAs(UnmanagedType.LPWStr)] string p, int i);
            void SetRelativePath([MarshalAs(UnmanagedType.LPWStr)] string p, uint r); void Resolve(IntPtr h, uint f); void SetPath([MarshalAs(UnmanagedType.LPWStr)] string f);
        }
    }

    static class Program
    {
        [STAThread]
        static int Main()
        {
            bool first; string name = "UncivilizedLauncher" + (Environment.GetEnvironmentVariable("MONKEY_DATA") == null ? "" : "Test");
            using (new Mutex(true, name, out first))
            {
                if (first) return new Application().Run(new LauncherWindow());
                foreach (var p in Process.GetProcessesByName("Uncivilized")) if (p.MainWindowHandle != IntPtr.Zero) { ShowWindow(p.MainWindowHandle, 9); SetForegroundWindow(p.MainWindowHandle); }   // already open: bring it forward
                return 0;
            }
        }
        [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
        [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int how);
    }
}
