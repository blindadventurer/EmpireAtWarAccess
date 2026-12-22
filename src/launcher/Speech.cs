// Speech through the screen reader with Prism (the same prism.dll the access mod uses, 0.18.2,
// x64; lib/prism), so the launcher is heard even when its window is not in front. Falls back to a
// UI Automation notification when Prism cannot start.
using System.Runtime.InteropServices;
using System.Text;

namespace EawLauncher;

public static class Speech {
    [DllImport("prism", CallingConvention = CallingConvention.Cdecl)] static extern IntPtr prism_init(IntPtr cfg);
    [DllImport("prism", CallingConvention = CallingConvention.Cdecl)] static extern IntPtr prism_registry_create_best(IntPtr ctx);
    [DllImport("prism", CallingConvention = CallingConvention.Cdecl)] static extern int prism_backend_output(IntPtr backend, byte[] text, [MarshalAs(UnmanagedType.I1)] bool interrupt);

    static IntPtr backend;
    static bool tried;
    static readonly object gate = new();

    // true when the screen reader took it
    public static bool Say(string text, bool interrupt = false) {
        if (string.IsNullOrEmpty(text)) return false;
        lock (gate) {
            try {
                if (!tried) {
                    tried = true;
                    var ctx = prism_init(IntPtr.Zero);
                    if (ctx != IntPtr.Zero) backend = prism_registry_create_best(ctx);
                }
                if (backend == IntPtr.Zero) return false;
                var bytes = Encoding.UTF8.GetBytes(text + "\0");
                return prism_backend_output(backend, bytes, interrupt) == 0;
            } catch {
                backend = IntPtr.Zero;
                return false;
            }
        }
    }
}
