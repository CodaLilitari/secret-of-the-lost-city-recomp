// Shared Windows setup controller. All writable data belongs to this edition.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;

namespace Workshop {
internal sealed class Edition {
    public string key { get; set; }
    public string title { get; set; }
    public string subtitle { get; set; }
    public string titleFull { get; set; }
    public string slug { get; set; }
    public string version { get; set; }
    public string disc { get; set; }
    public string edition { get; set; }
    public string game { get; set; }
    public string kind { get; set; }
    public string scene { get; set; }
    public string accent { get; set; }
    public string pale { get; set; }
    public string baseColor { get; set; }
    public string summary { get; set; }
    public string sha256 { get; set; }
    public string pin { get; set; }
    public string project { get; set; }
    public string icon { get; set; }
    public string[] files { get; set; }
    public string ini_sha256 { get; set; }
    public long size { get; set; }
    public static Edition Read() {
        using (var s = Asset("edition.json"))
        using (var r = new StreamReader(s, Encoding.UTF8)) {
            return new JavaScriptSerializer().Deserialize<Edition>(r.ReadToEnd());
        }
    }
    public static Stream Asset(string name) {
        var s = Assembly.GetExecutingAssembly().GetManifestResourceStream(name);
        if (s == null) throw new IOException("Missing launcher component " + name);
        return s;
    }
}

internal sealed class Preferences {
    public int zoom { get; set; }
    public int sound { get; set; }
    public bool backup { get; set; }
    public bool color { get; set; }
    public bool nativePixels { get; set; }
    public string Mix { get { return new[] { "original", "speech", "night" }[sound]; } }
    public static Preferences Parse(string file) {
        try {
            var p = new JavaScriptSerializer().Deserialize<Preferences>(File.ReadAllText(file));
            if (p != null && p.sound >= 0 && p.sound <= 2 && p.zoom >= 0 && p.zoom <= 2)
                return p;
        } catch (Exception) { }
        return new Preferences();
    }
}

internal sealed class Library {
    public readonly string Root, Log, PreferencesFile;
    public readonly Edition Info;
    public Action<int, string> Progress = delegate { };
    public Action<string> Write = delegate { };
    private readonly object console = new object();
    private readonly string pointer;

    public Library(Edition info, string custom) {
        Info = info;
        string dir = String.IsNullOrEmpty(custom)
            ? Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData) : custom;
        Root = Path.GetFullPath(Path.Combine(dir, "CodaLilitari", info.slug));
        Log = Path.Combine(Root, "setup.log");
        pointer = Path.Combine(Root, "current.txt");
        PreferencesFile = Path.Combine(Root, "preferences.json");
    }

    static void Require(bool ok, string message) {
        if (!ok) throw new IOException(message);
    }

    public static void EnsureLocal(string path, bool outsideGit) {
        string full = Path.GetFullPath(path);
        Require(!full.StartsWith(@"\\") && new DriveInfo(Path.GetPathRoot(full)).DriveType == DriveType.Fixed,
                "Use a folder on a local fixed drive.");
        for (string f = full; !String.IsNullOrEmpty(f); f = Path.GetDirectoryName(f)) {
            if (File.Exists(f) || Directory.Exists(f))
                Require((File.GetAttributes(f) & FileAttributes.ReparsePoint) == 0,
                        "Choose a path without links, junctions or cloud placeholders.");
            if (outsideGit) {
                var g = Path.Combine(f, ".git");
                Require(!File.Exists(g) && !Directory.Exists(g), "Choose a library outside a Git checkout.");
            }
        }
    }

    public FileStream Lock() {
        EnsureLocal(Root, true);
        Require(Root.Length <= 126 && Encoding.Default.GetString(Encoding.Default.GetBytes(Root)) == Root,
                "Choose a shorter library path readable by legacy Windows software.");
        Directory.CreateDirectory(Root);
        string name = Path.Combine(Root, "session.lock");
        EnsureLocal(name, true);
        try { return new FileStream(name, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None); }
        catch (IOException) { throw new IOException("This edition is already running or being set up. Close it first."); }
    }

    public static string Hash(string file) {
        using (var h = SHA256.Create())
        using (var f = new FileStream(file, FileMode.Open, FileAccess.Read, FileShare.Read, 131072, FileOptions.SequentialScan))
            return BitConverter.ToString(h.ComputeHash(f)).Replace("-", "").ToLowerInvariant();
    }

    public static void Atomic(string path, string text) {
        EnsureLocal(path, true);
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        string part = path + "." + Guid.NewGuid().ToString("N").Substring(0, 10) + ".new";
        using (var f = new FileStream(part, FileMode.CreateNew, FileAccess.Write))
        using (var w = new StreamWriter(f, new UTF8Encoding(false))) w.Write(text);
        if (File.Exists(path)) File.Replace(part, path, null);
        else File.Move(part, path);
    }

    public void SavePreferences(Preferences p) {
        Atomic(PreferencesFile, new JavaScriptSerializer().Serialize(p));
    }

    public string Current() {
        EnsureLocal(pointer, true);
        if (!File.Exists(pointer)) return null;
        string id = File.ReadAllText(pointer).Trim();
        Require(Regex.IsMatch(id, @"\A[a-f0-9]{16}\z"), "Invalid library record. Check current.txt.");
        string path = Path.Combine(Root, "versions", id);
        EnsureLocal(path, true);
        return path;
    }

    public string Player(string dir) {
        return Path.Combine(dir, "play", Info.game);
    }

    public bool Ready() {
        var dir = Current();
        return dir != null && File.Exists(Player(dir)) && File.Exists(Path.Combine(dir, "player.sha256"));
    }

    public string Image(string path) {
        Require(!String.IsNullOrWhiteSpace(path), "Select the disc image first.");
        string src = Path.GetFullPath(path.Trim().Trim('"'));
        EnsureLocal(src, false);
        Require(File.Exists(src), "Could not find the disc image.");
        Require(String.Equals(Path.GetExtension(src), ".iso", StringComparison.OrdinalIgnoreCase),
                "Select the original MB9_12CD ISO file.");
        Require(new FileInfo(src).Length == Info.size,
                "Wrong disc size. This release needs " + Info.disc + " (" + Info.edition + ").");
        Require(Hash(src) == Info.sha256,
                "Disc checksum mismatch. Use the matching " + Info.disc + " image. See the guide for its SHA-256.");
        return src;
    }

    static string Inside(string dir, string name) {
        Require(!String.IsNullOrEmpty(name) && name.IndexOf(':') == -1 && !Path.IsPathRooted(name) &&
                !name.Split('/', '\\').Any(n => n == ".." || n == "." || n.Length == 0),
                "Invalid relative file name.");
        string full = Path.GetFullPath(Path.Combine(dir, name));
        Require(full.StartsWith(dir + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase),
                "A file points outside the library.");
        return full;
    }

    public void Verify(string dir) {
        Require(dir != null, "Set up the game first.");
        string manifest = Path.Combine(dir, "player.sha256");
        EnsureLocal(manifest, true);
        string folder = Path.Combine(dir, "play");
        string local = Path.Combine(folder, "game", "E2CD16.INI");
        EnsureLocal(local, true);
        Require(File.Exists(local), "Missing E2CD16.INI. Use Set up again to rebuild.");
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (string line in File.ReadAllLines(manifest)) {
            Require(line.Length > 66 && line.Substring(64, 2) == "  ", "Invalid player manifest.");
            string name = line.Substring(66), path = Inside(folder, name);
            EnsureLocal(path, false);
            Require(seen.Add(name) && File.Exists(path) && Hash(path) == line.Substring(0, 64),
                    "Missing or changed game file " + name + ". Use Set up again to rebuild.");
        }
        Require(seen.Contains(Info.game) && seen.SetEquals(Info.files), "Incomplete game installation.");
    }

    private void LogLine(string s) {
        if (s == null) return;
        try { lock (console) File.AppendAllText(Log, s + Environment.NewLine); } catch (IOException) { }
        try { Write(s); } catch (IOException) { }
        var m = Regex.Match(s, @"^@([0-9]{1,2}) (.+)$");
        if (m.Success) Progress(Int32.Parse(m.Groups[1].Value), m.Groups[2].Value);
    }

    static void ClearEnvironment(ProcessStartInfo p) {
        string[] prefixes = { "CRATER_", "E2_", "RAVE_", "RECOMP_", "PCRECOMP_", "SCHOOL_", "PYTHON", "GIT_" };
        foreach (string key in p.EnvironmentVariables.Keys.Cast<string>().ToArray())
            if (prefixes.Any(prefix => key.StartsWith(prefix, StringComparison.OrdinalIgnoreCase)))
                p.EnvironmentVariables.Remove(key);
    }

    void Build(string image, string job) {
        string app = Path.Combine(job, "tools"), work = Path.Combine(job, "work");
        Progress(6, "Preparing offline tools");
        using (var payload = Edition.Asset("setup.zip"))
        using (var zip = new ZipArchive(payload, ZipArchiveMode.Read)) {
            foreach (var entry in zip.Entries) {
                string path = Inside(app, entry.FullName);
                Directory.CreateDirectory(Path.GetDirectoryName(path));
                entry.ExtractToFile(path);
            }
        }
        var psi = new ProcessStartInfo(Path.Combine(app, "py", "python.exe"));
        psi.WorkingDirectory = app;
        psi.Arguments = "-B -u prepare.py \"" + image + "\" \"" + work + "\"";
        psi.UseShellExecute = false;
        psi.RedirectStandardOutput = psi.RedirectStandardError = psi.CreateNoWindow = true;
        psi.StandardOutputEncoding = psi.StandardErrorEncoding = Encoding.UTF8;
        ClearEnvironment(psi);
        psi.EnvironmentVariables["PATH"] = Path.Combine(app, "cc", "bin") + ";" +
            Environment.SystemDirectory + ";" + Environment.GetFolderPath(Environment.SpecialFolder.Windows);
        foreach (var key in new[] {"TEMP", "TMP", "TMPDIR"}) psi.EnvironmentVariables[key] = job;
        Progress(12, "Reading and checking disc files");
        using (var p = new Process { StartInfo = psi }) {
            p.OutputDataReceived += (sender, e) => LogLine(e.Data);
            p.ErrorDataReceived += (sender, e) => LogLine(e.Data);
            p.Start();
            p.BeginOutputReadLine();
            p.BeginErrorReadLine();
            if (!p.WaitForExit(45 * 60 * 1000)) {
                if (!p.HasExited) p.Kill();
                throw new IOException("Setup timed out. Check setup.log.");
            }
            p.WaitForExit();
            Require(p.ExitCode == 0, "The local build failed. Open setup.log for details.");
        }
        Verify(work);
    }

    // The job is ours, has a freshly generated name and contains no existing saves.
    static void RemoveScratch(string parent, string path) {
        Require(Path.GetDirectoryName(path) == parent && Regex.IsMatch(Path.GetFileName(path), @"\Ajob-[a-f0-9]{16}\z"),
                "Unexpected scratch path.");
        EnsureLocal(path, true);
        var queue = new Stack<string>();
        queue.Push(path);
        while (queue.Count > 0) {
            foreach (string f in Directory.EnumerateFileSystemEntries(queue.Pop())) {
                var attr = File.GetAttributes(f);
                Require((attr & FileAttributes.ReparsePoint) == 0, "Unexpected link in setup scratch space.");
                if ((attr & FileAttributes.Directory) != 0) queue.Push(f);
            }
        }
        Directory.Delete(path, true);
    }

    public string Install(string input) {
        Progress(2, "Checking your disc image");
        string image = Image(input);
        var disk = new DriveInfo(Path.GetPathRoot(Root));
        Require(disk.AvailableFreeSpace >= 1024L * 1024 * 1024, "Allow 1 GiB free on the installation drive.");
        string previous = Current();
        string id = Guid.NewGuid().ToString("N").Substring(0, 16);
        string job = Path.Combine(Root, "job-" + id);
        string dir = Path.Combine(Root, "versions", id);
        EnsureLocal(dir, true);
        Require(!Directory.Exists(dir) && !Directory.Exists(job), "Please retry with a new setup folder.");
        Atomic(Log, Info.titleFull + "  " + Info.version + Environment.NewLine +
                    "Verified disc " + Info.sha256 + Environment.NewLine);
        Directory.CreateDirectory(job);
        try {
            using (File.Open(image, FileMode.Open, FileAccess.Read, FileShare.Read)) {
                Require(Hash(image) == Info.sha256, "The image changed while setup was starting.");
                Build(image, job);
            }
            var work = Path.Combine(job, "work");
            Directory.CreateDirectory(dir);
            Directory.Move(Path.Combine(work, "play"), Path.Combine(dir, "play"));
            foreach (string name in new[] { "player.sha256", "build.json" })
                if (File.Exists(Path.Combine(work, name))) File.Move(Path.Combine(work, name), Path.Combine(dir, name));
            if (previous != null && Directory.Exists(Path.Combine(previous, "play")))
                CopySaves(Path.Combine(previous, "play"), Path.Combine(dir, "play"), true);
            Verify(dir);
            Atomic(pointer, id + "\n");
            Progress(100, "Ready to play");
            return dir;
        } catch (Exception e) {
            LogLine(e.Message);
            throw;
        } finally {
            try { RemoveScratch(Root, job); }
            catch (Exception) { Write("Setup scratch was retained in " + job); }
        }
    }

    private IEnumerable<string> Saves(string folder) {
        // Only data written by the games. Never follow a player-provided path
        // or back up an executable, immutable file, help viewer or game asset.
        var patterns = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        // E2CD16.INI is writable. ATLAS4.INI is the immutable disc template.
        patterns.Add("game", @"\A(?:E2CD16\.ini|[^\\/:]+\.dat)\z");
        foreach (var pair in patterns) {
            string dir = Path.Combine(folder, pair.Key);
            EnsureLocal(dir, true);
            if (!Directory.Exists(dir)) continue;
            foreach (string file in Directory.EnumerateFiles(dir)) {
                string leaf = Path.GetFileName(file);
                if (!Regex.IsMatch(leaf, pair.Value, RegexOptions.IgnoreCase | RegexOptions.CultureInvariant))
                    continue;
                EnsureLocal(file, true);
                yield return Path.Combine(pair.Key, leaf);
            }
        }
    }

    private string[] SaveHashes(string source) {
        return Saves(source).OrderBy(name => name, StringComparer.OrdinalIgnoreCase)
            .Select(name => Hash(Path.Combine(source, name)) + "  " + name).ToArray();
    }

    private void CopySaves(string source, string dest, bool replace) {
        foreach (string name in Saves(source)) {
            var src = Inside(source, name);
            var to = Inside(dest, name);
            EnsureLocal(to, true);
            Directory.CreateDirectory(Path.GetDirectoryName(to));
            var temp = to + "." + Guid.NewGuid().ToString("N").Substring(0, 8) + ".new";
            File.Copy(src, temp, false);
            Require(Hash(src) == Hash(temp), "Save changed during copy. Close the game before continuing.");
            if (replace && File.Exists(to)) File.Replace(temp, to, null);
            else File.Move(temp, to);
        }
    }

    static bool ValidBackup(string id) {
        return id != null && Regex.IsMatch(id, @"\A[0-9]{4}-[0-9]{2}-[0-9]{2}_[0-9]{6}-[0-9]{3}_[a-f0-9]{4}\z");
    }

    public string[] Backups() {
        var folder = Path.Combine(Root, "backups");
        EnsureLocal(folder, true);
        if (!Directory.Exists(folder)) return new string[0];
        return Directory.EnumerateDirectories(folder).Select(Path.GetFileName).Where(ValidBackup)
            .Where(s => File.Exists(Path.Combine(folder, s, "saves.sha256")))
            .OrderByDescending(s => s, StringComparer.Ordinal).ToArray();
    }

    public string Snapshot(string dir) {
        string folder = Path.Combine(dir, "play");
        string[] source = SaveHashes(folder);
        if (source.Length == 0) return null;
        // The default INI exists even before the first sign-in.
        if (source.Length == 1 && source[0].StartsWith(Info.ini_sha256, StringComparison.Ordinal) &&
            source[0].EndsWith(@"  game\E2CD16.INI",
                                                    StringComparison.OrdinalIgnoreCase))
            return null;
        string last = Backups().FirstOrDefault();
        if (last != null) {
            string prev = Path.Combine(Root, "backups", last);
            EnsureLocal(Path.Combine(prev, "saves.sha256"), true);
            if (File.ReadAllLines(Path.Combine(prev, "saves.sha256")).SequenceEqual(source) &&
                SaveHashes(prev).SequenceEqual(source)) return last;
        }
        var id = DateTime.Now.ToString("yyyy-MM-dd_HHmmss-fff", System.Globalization.CultureInfo.InvariantCulture)
            + "_" + Guid.NewGuid().ToString("N").Substring(0, 4);
        string target = Path.Combine(Root, "backups", id);
        Require(!Directory.Exists(target), "A backup already exists. Try again.");
        CopySaves(folder, target, false);
        Require(SaveHashes(target).SequenceEqual(source), "Save backup did not verify.");
        Atomic(Path.Combine(target, "saves.sha256"), String.Join("\n", source) + "\n");
        return id;
    }

    public void Restore(string id) {
        Require(ValidBackup(id), "Choose a backup first.");
        string source = Path.Combine(Root, "backups", id);
        string list = Path.Combine(source, "saves.sha256");
        EnsureLocal(list, true);
        string[] files = File.ReadAllLines(list);
        Require(files.Length > 0 && SaveHashes(source).SequenceEqual(files),
                "The backup is incomplete or changed. No progress was replaced.");
        string dir = Current();
        Verify(dir);
        Snapshot(dir);
        CopySaves(source, Path.Combine(dir, "play"), true);
    }

    public Process StartGame(string dir, Preferences settings) {
        Progress(0, "Checking installed files");
        Verify(dir);
        if (settings.backup) Snapshot(dir);
        var psi = new ProcessStartInfo(Player(dir)) {
            WorkingDirectory = Path.Combine(dir, "play"), UseShellExecute = false
        };
        ClearEnvironment(psi);
        psi.EnvironmentVariables["SCHOOL_SOUND"] = settings.Mix;
        if (settings.color) psi.EnvironmentVariables["SCHOOL_COLOR"] = "light";
        if (settings.nativePixels) psi.EnvironmentVariables["E2_NATIVE_PIXELS"] = "1";
        var child = Process.Start(psi);
        if (child == null) throw new IOException("The game did not start.");
        return child;
    }
}
}
