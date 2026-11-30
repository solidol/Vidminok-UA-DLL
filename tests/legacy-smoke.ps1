param([Parameter(Mandatory = $true)][string]$Dll, [switch]$Reference)
$ErrorActionPreference = 'Stop'
$dllPath = (Resolve-Path -LiteralPath $Dll).Path
$scratch = Join-Path (Split-Path -Parent $PSScriptRoot) ('build/legacy-smoke-' + [guid]::NewGuid())
New-Item -Path $scratch -ItemType Directory | Out-Null

Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

public static class LegacySmoke {
    [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr LoadLibraryEx(string path, IntPtr file, uint flags);
    [DllImport("kernel32")]
    private static extern bool FreeLibrary(IntPtr module);
    [DllImport("kernel32", ExactSpelling = true)]
    private static extern IntPtr GetProcAddress(IntPtr module, string name);
    [DllImport("kernel32", EntryPoint = "GetProcAddress", ExactSpelling = true)]
    private static extern IntPtr GetOrdinal(IntPtr module, IntPtr ordinal);

    [StructLayout(LayoutKind.Sequential)]
    private struct Parts {
        public IntPtr Surname, Given, Patronymic;
        public int SurnameLength, GivenLength, PatronymicLength;
    }
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate byte SetDictionary(byte[] path);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int GetPath(IntPtr output, ref int size);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate byte Update();
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate void Callback(IntPtr text);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate void SetCallback(Callback callback);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int Split(byte[] input, ref Parts parts);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int Sex(byte[] input);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int One(byte[] input, int grammaticalCase, IntPtr output, ref int size);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int Two(byte[] input, byte[] second, int grammaticalCase, IntPtr output, ref int size);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int OneSex(byte[] input, byte sex, int grammaticalCase, IntPtr output, ref int size);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int TwoSex(byte[] input, byte[] second, byte sex, int grammaticalCase, IntPtr output, ref int size);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int Three(byte[] input, byte[] second, byte[] third, int grammaticalCase, IntPtr output, ref int size);
    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate int ThreeSex(byte[] input, byte[] second, byte[] third, byte sex, int grammaticalCase, IntPtr output, ref int size);

    private static readonly Encoding Ansi = Encoding.GetEncoding(1251);
    private static byte[] Text(string value) { return Ansi.GetBytes(value + "\0"); }
    private static void Require(bool valid, string label) {
        if (!valid) throw new InvalidOperationException(label);
    }
    private static T Export<T>(IntPtr module, int ordinal) where T : class {
        return Marshal.GetDelegateForFunctionPointer(GetOrdinal(module, (IntPtr)ordinal), typeof(T)) as T;
    }
    private static void Check(int status, int size, IntPtr output, string expected, string label) {
        var bytes = new byte[Ansi.GetByteCount(expected)];
        Marshal.Copy(output, bytes, 0, bytes.Length);
        string actual = Ansi.GetString(bytes);
        Require(status == 0 && size == bytes.Length && actual == expected &&
            Marshal.ReadByte(output, bytes.Length) == 0,
            label + ": status " + status + ", length " + size + ", output " + actual);
    }

    public static void Run(string dll, string scratch, bool reference) {
        IntPtr module = LoadLibraryEx(dll, IntPtr.Zero, 8);
        Require(module != IntPtr.Zero, "LoadLibraryEx: " + Marshal.GetLastWin32Error());
        IntPtr output = Marshal.AllocHGlobal(4096);
        try {
            var names = new[] {"SetDictionary", "GetExceptionsFileName", "UpdateExceptions", "SetMessageProc",
                "SetStatusProc", "GetFIOParts", "GetSex", "GetFullAppointmentPadeg", "GetOfficePadeg",
                "GetAppointmentPadeg", "GetIFPadegFS", "GetIFPadeg", "GetFIOPadegFSAS",
                "GetFIOPadegFS", "GetFIOPadegAS", "GetFIOPadeg"};
            for (int i = 0; i < names.Length; ++i) {
                IntPtr byName = GetProcAddress(module, names[i]);
                Require(byName != IntPtr.Zero && byName == GetOrdinal(module, (IntPtr)(i + 1)), names[i]);
            }
            const string family = "Шевченко", given = "Олена", middle = "Іванівна";
            string full = family + " " + given + " " + middle;
            var last = Text(family);
            var first = Text(given);
            var patronymic = Text(middle);
            var name = Text(full);
            Require(Export<Sex>(module, 7)(patronymic) == 0, "GetSex");
            int size = 4096;
            Check(Export<ThreeSex>(module, 16)(last, first, patronymic, 0, 1, output, ref size),
                size, output, full, names[15]);
            size = 4096;
            Check(Export<Three>(module, 15)(last, first, patronymic, 1, output, ref size),
                size, output, full, names[14]);
            size = 4096;
            Check(Export<OneSex>(module, 14)(name, 0, 1, output, ref size), size, output, full, names[13]);
            size = 4096;
            Check(Export<One>(module, 13)(name, 1, output, ref size), size, output, full, names[12]);
            size = 4096;
            Check(Export<TwoSex>(module, 12)(first, last, 0, 1, output, ref size),
                size, output, family + " " + given, names[11]);
            size = 4096;
            Check(Export<OneSex>(module, 11)(Text(given + " " + family), 0, 1, output, ref size),
                size, output, given + " " + family, names[10]);
            var parts = new Parts { Surname = output, Given = IntPtr.Add(output, 256),
                Patronymic = IntPtr.Add(output, 512), SurnameLength = 256, GivenLength = 256, PatronymicLength = 256 };
            Require(Export<Split>(module, 6)(name, ref parts) == 0, "GetFIOParts");
            Check(0, parts.SurnameLength, parts.Surname, family, "surname");
            Check(0, parts.GivenLength, parts.Given, given, "given");
            Check(0, parts.PatronymicLength, parts.Patronymic, middle, "patronymic");
            if (reference) return;

            size = 4096;
            Check(Export<Three>(module, 15)(Text("де Лакруа"), first, Text("Ілліна"), 2, output, ref size),
                size, output, "де Лакруа Олени Ілліни", "multiword surname and irregular patronymic");

            size = 4096;
            Check(Export<One>(module, 10)(Text("інженер"), 2, output, ref size),
                size, output, "інженера", names[9]);
            size = 4096;
            Check(Export<One>(module, 9)(Text("відділ"), 2, output, ref size),
                size, output, "відділу", names[8]);
            size = 4096;
            Check(Export<Two>(module, 8)(Text("інженер"), Text("відділ"), 2, output, ref size),
                size, output, "інженера відділу", names[7]);
            size = 1;
            Marshal.WriteByte(output, 127);
            Require(Export<One>(module, 13)(name, 2, output, ref size) == -3 &&
                Marshal.ReadByte(output) == 127 && size > 1, "short buffer");

            int messages = 0, statuses = 0;
            Callback onMessage = p => { if (Marshal.ReadByte(p) != 0) ++messages; };
            Callback onStatus = p => { if (Marshal.ReadByte(p) != 0) ++statuses; };
            var setMessage = Export<SetCallback>(module, 4);
            var setStatus = Export<SetCallback>(module, 5);
            setMessage(onMessage);
            setStatus(onStatus);
            try {
                size = 4096;
                Require(Export<OneSex>(module, 14)(Text("Q " + given), 0, 2, output, ref size) == -6 &&
                    messages == 1, "message callback");
                Require(Export<Update>(module, 3)() == 1 && statuses == 1, "reload default dictionaries");
                size = 4096;
                Check(Export<One>(module, 13)(Text("Коваль " + given + " " + middle), 2, output, ref size),
                    size, output, "Коваль Олени Іванівни", "surname after reload");
                size = 4096;
                Check(Export<One>(module, 13)(Text("Коваль Федір Іванович"), 2, output, ref size),
                    size, output, "Коваля Федора Івановича", "both split dictionaries after reload");
                string dictionary = Path.Combine(scratch, "legacy.dic");
                File.WriteAllText(dictionary, "[НеВідмінюється]\r\nОлена\r\n", Ansi);
                Require(Export<SetDictionary>(module, 1)(Text(dictionary)) == 1, "Windows-1251 .dic");
                size = 4096;
                int status = Export<GetPath>(module, 2)(output, ref size);
                Check(status, size, output, dictionary, names[1]);
                Require(Export<Update>(module, 3)() == 1 && statuses == 2, "reload explicit dictionary");
                size = 4096;
                Check(Export<One>(module, 13)(name, 2, output, ref size),
                    size, output, "Шевченко Олена Іванівни", "legacy indeclinable section");
            } finally {
                setMessage(null);
                setStatus(null);
                GC.KeepAlive(onMessage);
                GC.KeepAlive(onStatus);
            }
        } finally {
            Marshal.FreeHGlobal(output);
            FreeLibrary(module);
        }
    }
}
'@
[LegacySmoke]::Run($dllPath, $scratch, $Reference.IsPresent)
if ($Reference) { 'Historical x86 exports and selected call contracts passed.' }
else { "All 16 legacy exports passed in $([IntPtr]::Size * 8)-bit mode." }
