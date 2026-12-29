using System;
using System.Diagnostics;
using System.IO;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using Microsoft.Win32;

namespace Workshop {
internal sealed class Launcher {
    readonly Library lib;
    readonly Edition book;
    readonly Window win;
    readonly ComboBox zoom, sound, history;
    readonly CheckBox shadows, autosave, pixels;
    readonly Button primary, secondary;
    readonly string defaultIntro;
    string selected;
    bool installed, manage, busy, reinstall;

    T Get<T>(string id) where T : FrameworkElement { return (T)win.FindName(id); }
    TextBlock Text(string id) { return Get<TextBlock>(id); }
    Button Button(string id) { return Get<Button>(id); }
    void Click(string id, Action action) {
        Button(id).Click += delegate {
            if (busy) return;
            try { action(); } catch (Exception e) { Warn(e); }
        };
    }
    void Warn(Exception e) {
        MessageBox.Show(win, e.Message, book.titleFull, MessageBoxButton.OK, MessageBoxImage.Warning);
    }

    internal Launcher(Library library, bool ready, Preferences prefs) {
        lib = library;
        book = lib.Info;
        installed = ready;
        defaultIntro = "Choose your " + book.disc + " ISO. Setup builds the game on this computer. After that you can play offline without the disc.";
        string xaml;
        using (var r = new StreamReader(Edition.Asset("Screen.xaml"))) xaml = r.ReadToEnd();
        win = (Window)XamlReader.Parse(xaml.Replace("ACCENT", book.accent)
            .Replace("PALE", book.pale).Replace("BASE", book.baseColor));
        win.Title = book.titleFull + "  ·  Disc Edition";
        win.Width = Math.Min(win.Width, SystemParameters.WorkArea.Width);
        win.Height = Math.Min(win.Height, SystemParameters.WorkArea.Height);
        Get<Grid>("Artwork").Children.Add(new Cover(book));
        Text("Franchise").Text = book.title;
        Text("Subtitle").Text = book.subtitle;
        Text("Edition").Text = book.edition;
        Text("Stamp").Text = book.disc + "   /   WINDOWS";
        Text("Version").Text = "v" + book.version;
        zoom = Get<ComboBox>("Zoom");
        sound = Get<ComboBox>("Mix");
        shadows = Get<CheckBox>("Light");
        pixels = Get<CheckBox>("NativePixels");
        pixels.IsChecked = prefs.nativePixels;
        autosave = Get<CheckBox>("Backup");
        history = Get<ComboBox>("History");
        primary = Button("Primary");
        secondary = Button("Secondary");
        zoom.SelectedIndex = prefs.zoom;
        sound.SelectedIndex = prefs.sound;
        shadows.IsChecked = prefs.color;
        autosave.IsChecked = prefs.backup;
        zoom.SelectionChanged += delegate { Hint(); };
        sound.SelectionChanged += delegate { Hint(); };
        shadows.Checked += delegate { Hint(); };
        shadows.Unchecked += delegate { Hint(); };
        Click("Original", delegate { Preset(false); });
        Click("Enhanced", delegate { Preset(true); });
        Click("Pick", delegate { if (Playing()) Manage(""); else Browse(); });
        Click("Primary", delegate {
            if (manage) { manage = false; MainPage(); }
            else if (Playing() || selected != null || Browse()) Play();
        });
        Click("Secondary", delegate {
            if (manage) { manage = false; MainPage(); }
            else if (reinstall) { selected = null; reinstall = false; MainPage(); }
            else if (installed) Tips();
            else Instructions();
        });
        Click("Verify", delegate { Maintenance("verify"); });
        Click("Reinstall", delegate { selected = null; reinstall = true; manage = false; MainPage(); });
        Click("Snapshot", delegate { Maintenance("snapshot"); });
        Click("Restore", delegate {
            if (history.SelectedItem != null && MessageBox.Show(win,
                "Restore " + history.SelectedItem + "?\n\nYour current progress will be backed up first. " +
                "Matching saves will be replaced.", book.titleFull,
                MessageBoxButton.YesNo, MessageBoxImage.Question, MessageBoxResult.No) == MessageBoxResult.Yes)
                Maintenance("restore");
        });
        win.PreviewDragOver += (obj, e) => {
            e.Effects = CanDrop(e) ? DragDropEffects.Copy : DragDropEffects.None;
            e.Handled = true;
        };
        win.PreviewDrop += (obj, e) => {
            if (CanDrop(e)) Choose(((string[])e.Data.GetData(DataFormats.FileDrop))[0]);
            e.Handled = true;
        };
        win.Closing += (obj, e) => {
            if (busy) { e.Cancel = true; return; }
            try { lib.SavePreferences(Settings()); }
            catch (Exception ex) { Warn(ex); }
        };
        lib.Progress = (n, s) => Post(delegate { Progress(n, s); });
        lib.Write = s => Post(delegate {
            var detail = Get<TextBox>("Details");
            if (detail.Text.Length > 12000) detail.Clear();
            detail.AppendText((s.StartsWith("@") && s.Contains(" ") ? s.Substring(s.IndexOf(' ') + 1) : s)
                              + Environment.NewLine);
            detail.ScrollToEnd();
        });
        MainPage();
        Hint();
    }

    bool CanDrop(DragEventArgs args) {
        if (busy || manage || Playing() || !args.Data.GetDataPresent(DataFormats.FileDrop)) return false;
        var files = args.Data.GetData(DataFormats.FileDrop) as string[];
        return files != null && files.Length == 1;
    }
    bool Playing() { return installed && !reinstall; }
    void Post(Action action) { win.Dispatcher.BeginInvoke(action); }

    Preferences Settings() {
        return new Preferences { zoom = zoom.SelectedIndex, sound = sound.SelectedIndex,
                                 nativePixels = pixels.IsChecked == true, color = shadows.IsChecked == true,
                                 backup = autosave.IsChecked == true };
    }

    void Preset(bool enhanced) {
        zoom.SelectedIndex = sound.SelectedIndex = enhanced ? 1 : 0;
        shadows.IsChecked = enhanced;
        Hint();
    }

    void Hint() {
        Text("Hint").Text = (zoom.SelectedIndex > 0 ? "Hold Shift over the game to magnify. " : "") +
            (sound.SelectedIndex == 2 ? "Night softens loud sounds and keeps quiet details audible." :
             sound.SelectedIndex == 1 ? "Clear speech adds presence to the game mix." :
             shadows.IsChecked == true ? "Shadow lift brightens dark areas in the game artwork." :
             zoom.SelectedIndex > 0 ? "Release to hide the lens." :
             "Original keeps the game’s picture and sound. Enhanced adds the lens, brighter shadows and clearer speech.");
        foreach (string id in new[] {"Original", "Enhanced"}) {
            int v = id == "Original" ? 0 : 1;
            var active = zoom.SelectedIndex == v && sound.SelectedIndex == v && shadows.IsChecked == (v == 1);
            var b = Button(id);
            b.Background = active ? (Brush)win.Resources["Pale"] : Brushes.White;
            b.BorderBrush = active ? (Brush)win.Resources["Accent"] : Brushes.LightGray;
        }
    }

    void Pages(string id) {
        foreach (string name in new[] {"MainPage", "ProgressPage", "ManagePage"})
            Get<StackPanel>(name).Visibility = name == id ? Visibility.Visible : Visibility.Collapsed;
        primary.IsEnabled = !busy;
        secondary.Visibility = busy || manage ? Visibility.Collapsed : Visibility.Visible;
    }

    void MainPage() {
        Pages("MainPage");
        bool ready = Playing();
        Text("Headline").Text = ready ? "Ready to play" : reinstall ? "Set up again" : "One-time setup";
        Text("Intro").Text = ready ? book.summary : reinstall ?
            "Choose the same edition to rebuild. Your saves will carry over and your previous installation will stay on disk." : defaultIntro;
        var title = Text("DiscTitle");
        title.Text = ready ? book.titleFull : selected == null ? "Select your " + book.kind + " file" : Path.GetFileName(selected);
        title.ToolTip = ready ? book.titleFull : selected;
        Text("DiscNote").Text = ready ? "Installed locally  ·  No disc needed" :
            selected == null ? "Browse or drop one file here" : "Setup will verify this disc before use";
        Button("Pick").Content = ready ? "_Library" : selected == null ? "_Browse…" : "_Change…";
        secondary.Content = reinstall ? "_Cancel" : ready ? "Playing _tips" : "How setup _works";
        primary.Content = ready ? "_Play" : reinstall ? "Rebuild and _play" : "Set up and _play";
    }

    void Instructions() {
        MessageBox.Show(win, "Use the " + book.disc + " disc (" + book.edition + "). Select the " +
            book.kind + " on a local drive. No mounting or downloads are required.\n\n" +
            "Leave 1 GiB free for setup. Keep this window open while it checks and builds the game. " +
            "You can change the options whenever you start the launcher.\n\n" +
            "Library location\n" + lib.Root + "\n\nExpected SHA-256\n" + book.sha256,
            book.titleFull, MessageBoxButton.OK, MessageBoxImage.Information);
    }

    void Tips() {
        MessageBox.Show(win, book.summary + "\n\n" +
            "Choose Library to check game files, make a backup or restore a save. " +
            "Automatic backups run before play, only when progress has changed.\n\n" +
            "The native pixels option keeps the game at 640 × 480 even on a high-DPI screen. " +
            "If the reading lens is on, hold Shift while pointing at the game. " +
            "The lens hides when you release Shift or move outside the scene. " +
            "Sound presets apply to the game’s PCM mix and leave system volume alone.",
            book.titleFull, MessageBoxButton.OK, MessageBoxImage.Information);
    }

    void Choose(string path) { selected = path; MainPage(); }

    bool Browse() {
        var pick = new OpenFileDialog {
            CheckFileExists = true, Multiselect = false, DereferenceLinks = false,
            Title = "Choose " + book.disc + "  ·  " + book.edition,
            Filter = "Disc image (*.iso)|*.iso"
        };
        if (pick.ShowDialog(win) != true) return false;
        Choose(pick.FileName);
        return true;
    }

    void Manage(string status) {
        var copies = lib.Backups();
        manage = true;
        Pages("ManagePage");
        Get<TextBox>("Location").Text = Path.Combine(lib.Current(), "play");
        history.ItemsSource = copies;
        history.IsEnabled = Button("Restore").IsEnabled = copies.Length > 0;
        history.SelectedIndex = copies.Length > 0 ? 0 : -1;
        Text("Status").Text = status != "" ? status : copies.Length == 0 ?
            "No backups yet. Save your progress in the game, then choose Back up now." :
            "Newest first. The date and time shown are local to this computer.";
        primary.Content = "_Back to game";
    }

    void Progress(int percent, string text) {
        Get<ProgressBar>("Bar").Value = percent;
        Text("Step").Text = text;
    }

    void Working(string heading, string note, string step) {
        busy = true;
        Pages("ProgressPage");
        Text("Doing").Text = heading;
        Text("ProgressNote").Text = note;
        Get<TextBox>("Details").Clear();
        Progress(0, step);
        primary.Content = "Please wait…";
    }

    async void Maintenance(string action) {
        string result = "";
        string id = history.SelectedItem as string;
        try {
            Working("Your library", "Keep the launcher open until the check finishes.", "Checking local files");
            string current = lib.Current();
            if (action == "snapshot") {
                string name = await Task.Run(() => lib.Snapshot(current));
                result = name == null ? "There are no saved files yet." : "Backup verified  ·  " + name;
            } else if (action == "restore") {
                await Task.Run(() => lib.Restore(id));
                result = "Restored  ·  " + id;
            } else {
                await Task.Run(() => lib.Verify(current));
                result = "All installed game files match the recorded checksums.";

            }
        } catch (Exception e) { Warn(e); }
        finally {
            busy = false;
            try { Manage(result); }
            catch (Exception e) { manage = false; MainPage(); Warn(e); }
        }
    }

    async void Play() {
        bool setup = !Playing();
        try {
            var settings = Settings();
            lib.SavePreferences(settings);
            Working(setup ? "Building your game" : "Starting your game",
                setup ? "Keep the launcher open. Setup reads your disc and builds the player on this computer. This can take a few minutes." :
                        "The launcher will return when you close the game.",
                setup ? "Checking your disc" : "Checking game files");
            string dir = setup ? await Task.Run(() => lib.Install(selected)) : lib.Current();
            installed = true;
            reinstall = false;
            selected = null;
            using (var child = await Task.Run(() => lib.StartGame(dir, settings))) {
                win.WindowState = WindowState.Minimized;
                using (var lens = settings.zoom == 0 ? null : new Lens(child.Id, book.scene, settings.zoom + 1)) {
                    await Task.Run(() => child.WaitForExit());
                }
                win.WindowState = WindowState.Normal;
                if (child.ExitCode != 0) throw new IOException("The player exited with code " + child.ExitCode + ".");
            }
        } catch (Exception e) {
            win.WindowState = WindowState.Normal;
            Warn(e);
        } finally {
            busy = manage = false;
            MainPage();
        }
    }

    internal void Open() {
        new Application().Run(win);
    }

    // Render the real controls offscreen. No desktop capture or save paths.
    internal void Render(string file, bool progress) {
        if (progress) {
            Working("Building your game", "Keep the launcher open. Setup reads your disc and builds the player on this computer. This can take a few minutes.", "Translating the original Windows program");
            Progress(21, "Translating the original Windows program");
        }
        var frame = (FrameworkElement)win.Content;
        var size = new Size(864, 568);
        frame.Measure(size);
        frame.Arrange(new Rect(size));
        frame.UpdateLayout();
        var bitmap = new RenderTargetBitmap(864, 568, 96, 96, PixelFormats.Pbgra32);
        bitmap.Render(frame);
        var png = new PngBitmapEncoder();
        png.Frames.Add(BitmapFrame.Create(bitmap));
        using (var output = new FileStream(file, FileMode.CreateNew)) png.Save(output);
    }
}

internal static class Program {
    [STAThread]
    internal static int Main(string[] args) {
        bool gui = args.Length == 0 || (args.Length == 2 && args[0] == "--library");
        try {
            var book = Edition.Read();
            if (args.Length == 3 && args[0] == "--preview" &&
                (args[1] == "setup" || args[1] == "ready" || args[1] == "working")) {
                bool ready = args[1] == "ready";
                var prefs = ready ? new Preferences { zoom=1, sound=1, backup=true, color=true } : new Preferences();
                new Launcher(new Library(book, null), ready, prefs).Render(args[2], args[1] == "working");
                return 0;
            }
            bool custom = args.Length >= 2 && args[0] == "--library";
            var lib = new Library(book, custom ? args[1] : null);
            int pos = custom ? 2 : 0;
            bool install = args.Length == pos+2 && args[pos] == "--install";
            bool single = args.Length == pos+1;
            string mode = single ? args[pos] : "";
            if (!gui && !install && mode != "--verify" && mode != "--backup" && mode != "--play")
                throw new ArgumentException("Use [--library folder] [--install image | --verify | --backup | --play].");
            using (lib.Lock()) {
                Library.EnsureLocal(lib.PreferencesFile, true);
                var prefs = Preferences.Parse(lib.PreferencesFile);
                if (gui) {
                    new Launcher(lib, lib.Ready(), prefs).Open();
                    return 0;
                }
                lib.Write = s => Console.WriteLine(s);
                if (install) Console.WriteLine(lib.Install(args[pos+1]));
                else if (mode == "--verify") { lib.Verify(lib.Current()); Console.WriteLine("Verified " + book.titleFull); }
                else if (mode == "--backup") {
                    if (!lib.Ready()) throw new IOException("Set up the game first.");
                    Console.WriteLine(lib.Snapshot(lib.Current()) ?? "No saved files yet.");
                } else {
                    using (var child = lib.StartGame(lib.Current(), prefs)) {
                        if (prefs.zoom == 0) child.WaitForExit();
                        else using (var lens = new Lens(child.Id, book.scene, prefs.zoom + 1)) {
                            var frame = new System.Windows.Threading.DispatcherFrame();
                            var dispatcher = System.Windows.Threading.Dispatcher.CurrentDispatcher;
                            child.Exited += delegate { dispatcher.BeginInvoke(new Action(() => frame.Continue = false)); };
                            child.EnableRaisingEvents = true;
                            if (!child.HasExited) System.Windows.Threading.Dispatcher.PushFrame(frame);
                            child.WaitForExit();
                        }
                        return child.ExitCode;
                    }
                }
            }
            return 0;
        } catch (Exception ex) {
            if (gui) MessageBox.Show(ex.Message, "Disc Edition", MessageBoxButton.OK, MessageBoxImage.Warning);
            else Console.Error.WriteLine(ex.Message);
            return 1;
        }
    }
}
}
