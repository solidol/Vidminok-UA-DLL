param([Parameter(Mandatory = $true)][string]$Dll, [string]$Dictionaries)

$ErrorActionPreference = 'Stop'
$source = (Resolve-Path -LiteralPath $Dll).Path
$directory = Join-Path (Split-Path $PSScriptRoot -Parent) ("build/native-smoke-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $directory | Out-Null
Copy-Item -LiteralPath $source -Destination (Join-Path $directory 'g_case.dll')
if ($Dictionaries) {
    $data = New-Item -Path (Join-Path $directory 'data') -ItemType Directory
    foreach ($name in 'given_names.tsv', 'surnames.tsv') {
        Copy-Item -LiteralPath (Join-Path $Dictionaries $name) -Destination $data.FullName
    }
}

Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

public static class NativeSmoke {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr LoadLibraryEx(string path, IntPtr file, uint flags);
    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool FreeLibrary(IntPtr module);
    [DllImport("g_case.dll", ExactSpelling = true)]
    private static extern uint GCaseGetAbiVersion();
    [DllImport("g_case.dll", ExactSpelling = true, CharSet = CharSet.Unicode)]
    private static extern int GCaseDeclineGivenNameW(string name, int sex, int grammaticalCase,
        IntPtr output, uint capacity, out uint required);
    [DllImport("g_case.dll", ExactSpelling = true, CharSet = CharSet.Unicode)]
    private static extern int GCaseDeclineFullNameW(string name, int sex, int grammaticalCase,
        IntPtr output, uint capacity, out uint required);
    [DllImport("g_case.dll", ExactSpelling = true, CharSet = CharSet.Unicode)]
    private static extern int GCaseReloadExceptionsW(string path);
    [DllImport("g_case.dll", ExactSpelling = true)]
    private static extern int GetFIOPadegFS(byte[] name, byte sex, int grammaticalCase,
        IntPtr output, ref int length);

    private static void Require(bool condition, string description) {
        if (!condition) throw new InvalidOperationException(description);
    }

    private static string Genitive(string name) {
        uint size;
        Require(GCaseDeclineGivenNameW(name, 2, 2, IntPtr.Zero, 0, out size) == 0 && size > 0,
            "UTF-16 size query");
        IntPtr output = Marshal.AllocHGlobal(checked((int)size * 2));
        try {
            Marshal.WriteInt16(output, 100);
            uint required;
            Require(GCaseDeclineGivenNameW(name, 2, 2, output, size - 1, out required) == 3 &&
                required == size && Marshal.ReadInt16(output) == 100, "UTF-16 short buffer");
            Require(GCaseDeclineGivenNameW(name, 2, 2, output, size, out required) == 0 &&
                required == size, "UTF-16 output");
            return Marshal.PtrToStringUni(output);
        } finally { Marshal.FreeHGlobal(output); }
    }

    public static string Run(string directory) {
        IntPtr module = LoadLibraryEx(Path.Combine(directory, "g_case.dll"), IntPtr.Zero, 8);
        Require(module != IntPtr.Zero, "LoadLibraryEx: " + Marshal.GetLastWin32Error());
        try {
            const string name = "\u041e\u043b\u0435\u043d\u0430";
            const string expected = "\u041e\u043b\u0435\u043d\u0438";
            Require(GCaseGetAbiVersion() == 1 && Genitive(name) == expected, "built-in rule");
            Require(GCaseReloadExceptionsW(null) == 0, "optional default dictionary");
            string data = Path.Combine(directory, "data");
            if (Directory.Exists(data)) CheckSplit(data);
            string custom = Path.Combine(directory, "custom.txt");
            File.WriteAllText(custom, "female\t" + name + "\toverride\tx\tx\tx\tx\tx\n",
                new UTF8Encoding(false));
            Require(GCaseReloadExceptionsW(custom) == 0 && Genitive(name) == "override",
                "external dictionary takes precedence");
            File.WriteAllText(custom, "invalid\n", new UTF8Encoding(false));
            Require(GCaseReloadExceptionsW(custom) == 7 && Genitive(name) == "override",
                "invalid reload preserves active dictionary");
            Require(GCaseReloadExceptionsW(Path.Combine(directory, "missing.txt")) == 5 &&
                Genitive(name) == "override", "missing explicit file preserves active dictionary");
            File.WriteAllText(custom, "", new UTF8Encoding(false));
            Require(GCaseReloadExceptionsW(custom) == 0 && Genitive(name) == expected,
                "empty dictionary restores built-in rules");
            if (IntPtr.Size == 4) CheckAnsi(name, expected);
            return String.Format("{0}-bit ABI, UTF-16, buffer and dictionary checks passed{1}.",
                IntPtr.Size * 8, IntPtr.Size == 4 ? "; ANSI checks passed" : "");
        } finally { FreeLibrary(module); }
    }

    private delegate int Decline(string name, int sex, int grammaticalCase, IntPtr output,
        uint capacity, out uint required);

    private static void CheckSplit(string data) {
        string given = Path.Combine(data, "given_names.tsv");
        string surname = Path.Combine(data, "surnames.tsv");
        string givenText = File.ReadAllText(given);
        string surnameText = File.ReadAllText(surname);
        int checkedForms = 0;
        IntPtr buffer = Marshal.AllocHGlobal(2048);
        try {
            // Verify every published form through the same exports clients use.
            // Перевіряємо кожну опубліковану форму через експортовані функції.
            foreach (string line in (givenText + "\n" + surnameText).Split('\n')) {
                string record = line.TrimEnd('\r');
                if (record.Length == 0 || record[0] == '#') continue;
                string[] fields = record.Split('\t');
                Require(fields.Length == 9, "TSV column count");
                int sex = fields[1] == "male" ? 1 : 2;
                bool isSurname = fields[0] == "surname";
                Decline decline = isSurname ? (Decline)GCaseDeclineFullNameW : GCaseDeclineGivenNameW;
                string companion = sex == 1 ? " \u0406\u0432\u0430\u043d" : " \u041e\u043b\u0435\u043d\u0430";
                for (int grammaticalCase = 1; grammaticalCase <= 7; ++grammaticalCase) {
                    uint required;
                    string name = fields[2] + (isSurname ? companion : "");
                    int status = decline(name, sex, grammaticalCase, buffer, 1024, out required);
                    string expected = fields[grammaticalCase + 1];
                    Require(status == 0, name + " status " + status + ", case " + grammaticalCase);
                    string actual = Marshal.PtrToStringUni(buffer);
                    Require(isSurname ? actual.StartsWith(expected + " ", StringComparison.Ordinal)
                        : actual == expected, name + ", case " + grammaticalCase + ": " + actual + " != " + expected);
                    ++checkedForms;
                }
            }
        } finally { Marshal.FreeHGlobal(buffer); }
        Require(checkedForms > 0, "Published dictionaries contain records");
        Console.WriteLine("{0}-bit default dictionaries: {1} forms verified.", IntPtr.Size * 8, checkedForms);

        const string foreign = "\u0411\u0435\u0430\u0442\u0440\u0456\u0441";
        File.WriteAllText(surname, "invalid");
        Require(GCaseReloadExceptionsW(null) == 7 && Genitive(foreign) == foreign,
            "invalid split reload retains the previous snapshot");
        File.Delete(surname);
        Require(GCaseReloadExceptionsW(null) == 0 && Genitive(foreign) == foreign,
            "load when only one split file exists");
        File.Delete(given);
        File.WriteAllText(Path.Combine(data, "exceptions.txt"), givenText + "\n" + surnameText);
        Require(GCaseReloadExceptionsW(null) == 0 && Genitive(foreign) == foreign,
            "fallback to combined dictionary");
        File.WriteAllText(given, givenText);
        File.WriteAllText(surname, surnameText);
        Require(GCaseReloadExceptionsW(null) == 0, "restore split dictionaries");
    }

    private static void CheckAnsi(string name, string genitive) {
        const string surname = "\u0428\u0435\u0432\u0447\u0435\u043d\u043a\u043e";
        Encoding encoding = Encoding.GetEncoding(1251);
        byte[] input = encoding.GetBytes(surname + " " + name + "\0");
        IntPtr output = Marshal.AllocHGlobal(128);
        try {
            Marshal.WriteByte(output, 0x7f);
            int length = 1;
            Require(GetFIOPadegFS(input, 0, 2, output, ref length) == -3 &&
                Marshal.ReadByte(output) == 0x7f, "ANSI short buffer");
            length = 128;
            Require(GetFIOPadegFS(input, 0, 2, output, ref length) == 0, "ANSI name");
            byte[] bytes = new byte[length];
            Marshal.Copy(output, bytes, 0, length);
            Require(encoding.GetString(bytes) == surname + " " + genitive, "Windows-1251 output");
        } finally { Marshal.FreeHGlobal(output); }
    }
}
'@

[NativeSmoke]::Run($directory)
