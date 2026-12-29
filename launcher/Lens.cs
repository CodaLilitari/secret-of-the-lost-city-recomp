// A temporary, non-activating DWM thumbnail of this player's drawing surface.
// No desktop capture, key hooks, clipboard access or file output.
using System;
using System.Drawing;
using System.Text;
using System.Runtime.InteropServices;
using System.Windows.Forms;
using System.Windows.Threading;

namespace Workshop {
internal sealed class Lens : Form {
    [StructLayout(LayoutKind.Sequential)]
    internal struct Box {
        internal int left, top, right, bottom;
        internal Box(int x, int y, int w, int h) { left=x; top=y; right=x+w; bottom=y+h; }
    }
    // dwmapi.h packs DWM_THUMBNAIL_PROPERTIES on byte boundaries.
    [StructLayout(LayoutKind.Sequential, Pack = 1)]
    struct Options {
        public uint flags;
        public Box dest, src;
        public byte opacity;
        public int visible, client;
    }
    [DllImport("dwmapi.dll")] static extern int DwmRegisterThumbnail(IntPtr dest, IntPtr src, out IntPtr handle);
    [DllImport("dwmapi.dll")] static extern int DwmUpdateThumbnailProperties(IntPtr handle, ref Options opts);
    [DllImport("dwmapi.dll")] static extern int DwmUnregisterThumbnail(IntPtr handle);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr handle, out uint id);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr handle, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern short GetAsyncKeyState(int key);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr window, out Box rect);
    [DllImport("user32.dll")] static extern bool GetCursorPos(out Point p);
    [DllImport("user32.dll")] static extern bool ScreenToClient(IntPtr window, ref Point p);

    readonly int pid, zoom;
    readonly string scene;
    readonly DispatcherTimer timer = new DispatcherTimer();
    IntPtr thumbnail, source;

    internal Lens(int processId, string className, int power) {
        pid = processId;
        scene = className;
        zoom = power;
        FormBorderStyle = FormBorderStyle.None;
        StartPosition = FormStartPosition.Manual;
        ShowInTaskbar = false;
        TopMost = true;
        BackColor = Color.FromArgb(28, 33, 37);
        timer.Interval = TimeSpan.FromMilliseconds(33);
        timer.Tick += Tick;
        timer.Start();
    }

    protected override bool ShowWithoutActivation { get { return true; } }
    protected override CreateParams CreateParams {
        get {
            var p = base.CreateParams;
            p.ExStyle |= 0x08000000 | 0x80 | 0x20; // NOACTIVATE | TOOLWINDOW | TRANSPARENT
            return p;
        }
    }
    protected override void WndProc(ref Message msg) {
        if (msg.Msg == 0x84) { msg.Result = new IntPtr(-1); return; } // HTTRANSPARENT
        base.WndProc(ref msg);
    }

    static int Bound(int n, int low, int high) { return Math.Max(low, Math.Min(n, high)); }

    internal static Box RegionFor(int x, int y, int width, int height, int power) {
        int w = Math.Min(width, 360 / power), h = Math.Min(height, 180 / power);
        return new Box(Bound(x-w/2, 0, width-w), Bound(y-h/2, 0, height-h), w, h);
    }

    internal static Rectangle Place(Rectangle area, Point cursor, int w, int h) {
        int x = cursor.X + 26;
        if (x + w > area.Right) x = cursor.X - w - 26;
        return new Rectangle(Bound(x, area.Left, area.Right-w),
                             Bound(cursor.Y-h/2, area.Top, area.Bottom-h), w, h);
    }

    void Tick(object sender, EventArgs args) {
        try { if (!RefreshLens()) Detach(); }
        catch (ExternalException) { Detach(); }
    }

    bool RefreshLens() {
        IntPtr fg = GetForegroundWindow();
        uint id;
        if (fg == IntPtr.Zero || GetWindowThreadProcessId(fg, out id) == 0 || id != pid) return false;
        var name = new StringBuilder(160);
        if (GetClassName(fg, name, name.Capacity) == 0 ||
            !String.Equals(name.ToString(), scene, StringComparison.OrdinalIgnoreCase) ||
            GetAsyncKeyState(0x10) >= 0) return false; // VK_SHIFT
        Point screen;
        Box client;
        if (!GetCursorPos(out screen) || !GetClientRect(fg, out client)) return false;
        Point p = screen;
        if (!ScreenToClient(fg, ref p) || p.X < 0 || p.Y < 0 ||
            p.X >= client.right || p.Y >= client.bottom) return false;
        if (source != fg) {
            Detach();
            if (DwmRegisterThumbnail(Handle, fg, out thumbnail) != 0) return false;
            source = fg;
        }
        Box crop = RegionFor(p.X, p.Y, client.right, client.bottom, zoom);
        int w = (crop.right - crop.left) * zoom, h = (crop.bottom - crop.top) * zoom;
        Bounds = Place(Screen.FromPoint(screen).WorkingArea, screen, w + 8, h + 8);
        var options = new Options { flags = 0x1f, dest = new Box(4, 4, w, h),
            src = crop, opacity = 255, visible = 1, client = 1 };
        if (DwmUpdateThumbnailProperties(thumbnail, ref options) != 0) return false;
        if (!Visible) Show();
        return true;
    }

    void Detach() {
        if (Visible) Hide();
        if (thumbnail != IntPtr.Zero) DwmUnregisterThumbnail(thumbnail);
        source = thumbnail = IntPtr.Zero;
    }

    protected override void Dispose(bool disposing) {
        if (disposing) {
            timer.Stop();
            timer.Tick -= Tick;
            Detach();
        }
        base.Dispose(disposing);
    }
}
}
