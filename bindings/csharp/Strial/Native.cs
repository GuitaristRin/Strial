using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

[assembly: InternalsVisibleTo("Strial.Smoke")]

namespace Strial;

internal static unsafe class Native
{
    private const string Library = "strial";
    private static readonly object Gate = new();
    private static IntPtr library;
    private static string? loadedPath;

    static Native() => NativeLibrary.SetDllImportResolver(typeof(Native).Assembly, Resolve);

    private static IntPtr Resolve(string name, Assembly assembly, DllImportSearchPath? searchPath)
        => name == Library ? library : IntPtr.Zero;

    /// <summary>没有显式给路径时的解析顺序：环境变量 → runtimes/&lt;rid&gt;/native → 程序目录。</summary>
    internal static string ResolveDefaultPath()
    {
        string? fromEnvironment = Environment.GetEnvironmentVariable("STRIAL_DLL");
        if (!string.IsNullOrEmpty(fromEnvironment) && File.Exists(fromEnvironment)) return fromEnvironment;
        string rid = RuntimeInformation.ProcessArchitecture switch
        {
            Architecture.X64 => "win-x64",
            Architecture.X86 => "win-x86",
            Architecture.Arm64 => "win-arm64",
            _ => throw new PlatformNotSupportedException(
                $"Unsupported architecture {RuntimeInformation.ProcessArchitecture}."),
        };
        string baseDirectory = AppContext.BaseDirectory;
        string[] probes =
        [
            Path.Combine(baseDirectory, "runtimes", rid, "native", "strial.dll"),
            Path.Combine(baseDirectory, "strial.dll"),
            Path.Combine(Path.GetDirectoryName(typeof(Native).Assembly.Location) ?? baseDirectory,
                "strial.dll"),
        ];
        foreach (string probe in probes)
            if (File.Exists(probe)) return probe;
        throw new StrialException(Status.InvalidState,
            $"strial.dll not found. Probed: {string.Join(", ", probes)}. Set STRIAL_DLL to override.");
    }
    internal static void Load(string path)
    {
        if (!OperatingSystem.IsWindows() || RuntimeInformation.ProcessArchitecture != Architecture.X64)
            throw new PlatformNotSupportedException("M1 requires Windows x64.");
        if (!Path.IsPathFullyQualified(path)) throw new ArgumentException("Absolute DLL path required.", nameof(path));
        path = Path.GetFullPath(path);
        lock (Gate)
        {
            if (library != IntPtr.Zero && !string.Equals(path, loadedPath, StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException("A different SDK is already loaded in this process.");
            if (library == IntPtr.Zero)
            {
                library = NativeLibrary.Load(path);
                loadedPath = path;
            }
            // 库保持到进程结束，避免 finalizer 或在途调用访问已卸载代码。
            if (AbiVersion() != 1) throw new NotSupportedException("Expected Strial ABI 1.");
        if (!NativeLibrary.TryGetExport(library, "st_features", out _) || (Features() & 131071) != 131071)
            throw new NotSupportedException("SDK does not support M2 brush, M3 page/viewport, M4 hit/erase, M5 partial erase, M6 selection, M7 transform, M8 shape, M9 viewport rotation, M10 prediction, M11 stylus axes, M12 page extent, M13 brush preset, M14 resample, M15 prediction refresh, M16 atomic cut, M17 cut mark or M18 host alloc.");
        }
    }

    [DllImport(Library, EntryPoint = "st_abi_version", CallingConvention = CallingConvention.Cdecl)]
    internal static extern uint AbiVersion();
    [DllImport(Library, EntryPoint = "st_features", CallingConvention = CallingConvention.Cdecl)]
    internal static extern ulong Features();
    [DllImport(Library, EntryPoint = "st_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Create(out ulong handle);
    [DllImport(Library, EntryPoint = "st_destroy", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Destroy(ulong handle);
    [DllImport(Library, EntryPoint = "st_begin", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Begin(ulong handle, double width, uint color);
    [DllImport(Library, EntryPoint = "st_append", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Append(ulong handle, Sample* samples, uint count);
    [DllImport(Library, EntryPoint = "st_finish", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Finish(ulong handle);
    [DllImport(Library, EntryPoint = "st_cancel", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Cancel(ulong handle);
    [DllImport(Library, EntryPoint = "st_undo", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Undo(ulong handle);
    [DllImport(Library, EntryPoint = "st_redo", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Redo(ulong handle);
    [DllImport(Library, EntryPoint = "st_get_state", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status GetState(ulong handle, out State state);
    [DllImport(Library, EntryPoint = "st_get_stroke", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status GetStroke(ulong handle, ulong revision, uint index, out StrokeInfo info);
    [DllImport(Library, EntryPoint = "st_read_points", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status ReadPoints(ulong handle, ulong revision, uint index, uint start,
        Sample* points, uint capacity, uint* written);
    [DllImport(Library, EntryPoint = "st_save", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Save(ulong handle, byte* bytes, uint capacity, out uint required);
    [DllImport(Library, EntryPoint = "st_load", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status LoadSnapshot(ulong handle, byte* bytes, uint length);
    [DllImport(Library, EntryPoint = "st_read_brush_points", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status ReadBrushPoints(ulong handle, ulong revision, uint index, uint start,
        BrushOptions* options, BrushPoint* points, uint capacity, uint* written);
    [DllImport(Library, EntryPoint = "st_get_page_id", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status GetPageId(ulong handle, out ulong pageId);
    [DllImport(Library, EntryPoint = "st_set_page_id", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status SetPageId(ulong handle, ulong pageId);
    [DllImport(Library, EntryPoint = "st_hit_test", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status HitTest(ulong handle, ulong revision, double x, double y, double tolerance,
        out uint index, out uint found);
    [DllImport(Library, EntryPoint = "st_erase_stroke", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status EraseStroke(ulong handle, ulong revision, uint index);
    [DllImport(Library, EntryPoint = "st_erase_path", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status ErasePath(ulong handle, ulong revision, Point* path, uint count, double radius);
    [DllImport(Library, EntryPoint = "st_lasso_hits", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status LassoHits(ulong handle, ulong revision, Point* path, uint count,
        uint* indices, uint capacity, out uint written);
    [DllImport(Library, EntryPoint = "st_erase_indices", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status EraseIndices(ulong handle, ulong revision, uint* indices, uint count);
    [DllImport(Library, EntryPoint = "st_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Clear(ulong handle, ulong revision);
    [DllImport(Library, EntryPoint = "st_transform_strokes", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status TransformStrokes(ulong handle, ulong revision, uint* indices, uint count, in Transform transform);
    [DllImport(Library, EntryPoint = "st_copy_strokes", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status CopyStrokes(ulong handle, ulong revision, uint* indices, uint count,
        byte* data, uint capacity, out uint required);
    [DllImport(Library, EntryPoint = "st_paste", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Paste(ulong handle, ulong revision, byte* data, uint length, in Transform transform);
    [DllImport(Library, EntryPoint = "st_paste", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status PasteIdentity(ulong handle, ulong revision, byte* data, uint length, IntPtr transform);
    [DllImport(Library, EntryPoint = "st_regularize_stroke", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status RegularizeStroke(ulong handle, ulong revision, uint index, uint kind, uint flags, out ShapeInfo info);
    [DllImport(Library, EntryPoint = "st_page_to_viewport", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status PageToViewport(in Viewport viewport, in Point input, out Point output);
    [DllImport(Library, EntryPoint = "st_viewport_to_page", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status ViewportToPage(in Viewport viewport, in Point input, out Point output);
    [DllImport(Library, EntryPoint = "st_width_page_to_viewport", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status WidthPageToViewport(in Viewport viewport, double width, out double output);
    [DllImport(Library, EntryPoint = "st_width_viewport_to_page", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status WidthViewportToPage(in Viewport viewport, double width, out double output);
    [DllImport(Library, EntryPoint = "st_bounds_page_to_viewport", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status BoundsPageToViewport(in Viewport viewport, in Bounds input, out Bounds output);
    [DllImport(Library, EntryPoint = "st_page_to_viewport_ex", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status PageToViewportEx(in ViewportEx viewport, in Point input, out Point output);
    [DllImport(Library, EntryPoint = "st_viewport_to_page_ex", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status ViewportToPageEx(in ViewportEx viewport, in Point input, out Point output);
    [DllImport(Library, EntryPoint = "st_width_page_to_viewport_ex", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status WidthPageToViewportEx(in ViewportEx viewport, double width, out double output);
    [DllImport(Library, EntryPoint = "st_width_viewport_to_page_ex", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status WidthViewportToPageEx(in ViewportEx viewport, double width, out double output);
    [DllImport(Library, EntryPoint = "st_bounds_page_to_viewport_ex", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status BoundsPageToViewportEx(in ViewportEx viewport, in Bounds input, out Bounds output);
    [DllImport(Library, EntryPoint = "st_viewport_ex_zoom_at", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status ViewportExZoomAt(in ViewportEx viewport, in Point anchor, double factor, out ViewportEx output);
    [DllImport(Library, EntryPoint = "st_viewport_ex_fit", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status ViewportExFit(in Bounds page, double viewWidth, double viewHeight, double angle, double padding, out ViewportEx output);
    [DllImport(Library, EntryPoint = "st_predict", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status Predict(ulong handle, ulong revision, in PredictionOptions options,
        BrushPoint* points, uint capacity, out uint written);
    [DllImport(Library, EntryPoint = "st_append_axes", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status AppendAxes(ulong handle, Sample* samples, SampleAxes* axes, uint count);
    [DllImport(Library, EntryPoint = "st_read_axes", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status ReadAxes(ulong handle, ulong revision, uint index, uint start,
        SampleAxes* axes, uint capacity, uint* written);
    [DllImport(Library, EntryPoint = "st_document_bounds", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status DocumentBounds(ulong handle, ulong revision, out Bounds bounds,
        out uint strokes, out uint found);
    [DllImport(Library, EntryPoint = "st_translate_all", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status TranslateAll(ulong handle, ulong revision, double dx, double dy);
    [DllImport(Library, EntryPoint = "st_brush_preset", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status BrushPreset(uint kind, uint level, out double ratio);
    [DllImport(Library, EntryPoint = "st_brush_preset_width", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status BrushPresetWidth(uint kind, uint level, double maxWidth, out double width);
    [DllImport(Library, EntryPoint = "st_resample_stroke", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status ResampleStroke(ulong handle, ulong revision, uint index,
        in ResampleOptions options, BrushPoint* points, uint capacity, out uint written);
    [DllImport(Library, EntryPoint = "st_predict_ex", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status PredictEx(ulong handle, ulong revision, in PredictionOptionsEx options,
        BrushPoint* points, uint capacity, out uint written);
    [DllImport(Library, EntryPoint = "st_cut_strokes", CallingConvention = CallingConvention.Cdecl)]
    internal static extern Status CutStrokes(ulong handle, ulong revision, uint* indices, uint count,
        byte* data, uint capacity, out uint written);
}
