using System;
using System.Runtime.InteropServices;

namespace GCase
{
    public static class Native
    {
        private const string Dll = "g_case.dll";
        public const uint AbiVersion = 1;

        public enum Status : int
        {
            Ok, InvalidArgument, InvalidUtf16, BufferTooSmall, SexUndetermined,
            DictionaryNotFound, DictionaryIoError, DictionaryInvalid, InternalError, UnsupportedName
        }
        public enum Sex : int { Auto = 0, Male = 1, Female = 2 }
        public enum Case : int { Nominative = 1, Genitive, Dative, Accusative, Instrumental, Locative, Vocative }
        public enum Part : int { Surname = 1, GivenName, Patronymic }
        public enum Organization : int { Position = 1, Unit }
        public enum FormKind : int { Given = 1, Surname, Patronymic, Position, Unit }
        public enum Number : int { Singular = 1, Plural }

        // Output is caller-owned UTF-16 storage. Counts include the final NUL.
        // Вихідний буфер UTF-16 належить клієнту. Розміри враховують кінцевий NUL.
        [DllImport(Dll, ExactSpelling = true, CallingConvention = CallingConvention.StdCall)]
        public static extern uint GCaseGetAbiVersion();

        [DllImport(Dll, ExactSpelling = true, CallingConvention = CallingConvention.StdCall, CharSet = CharSet.Unicode)]
        public static extern Status GCaseDeclineGivenNameW(string name, Sex sex, Case grammaticalCase,
            IntPtr output, uint capacity, out uint required);

        [DllImport(Dll, ExactSpelling = true, CallingConvention = CallingConvention.StdCall, CharSet = CharSet.Unicode)]
        public static extern Status GCaseDeclinePatronymicW(string name, Sex sex, Case grammaticalCase,
            IntPtr output, uint capacity, out uint required);

        [DllImport(Dll, ExactSpelling = true, CallingConvention = CallingConvention.StdCall, CharSet = CharSet.Unicode)]
        public static extern Status GCaseDeclineSurnameW(string name, Sex sex, Case grammaticalCase,
            IntPtr output, uint capacity, out uint required);

        [DllImport(Dll, ExactSpelling = true, CallingConvention = CallingConvention.StdCall, CharSet = CharSet.Unicode)]
        public static extern Status GCaseDeclineFullNameW(string name, Sex sex, Case grammaticalCase,
            IntPtr output, uint capacity, out uint required);

        [DllImport(Dll, ExactSpelling = true, CallingConvention = CallingConvention.StdCall, CharSet = CharSet.Unicode)]
        public static extern Status GCaseGetFullNamePartW(string name, Part part, IntPtr output,
            uint capacity, out uint required);

        [DllImport(Dll, ExactSpelling = true, CallingConvention = CallingConvention.StdCall, CharSet = CharSet.Unicode)]
        public static extern Status GCaseInferPatronymicSexW(string name, out Sex sex);

        [DllImport(Dll, ExactSpelling = true, CallingConvention = CallingConvention.StdCall, CharSet = CharSet.Unicode)]
        public static extern Status GCaseDeclineOrganizationW(string text, Organization kind, Case grammaticalCase,
            IntPtr output, uint capacity, out uint required);

        [DllImport(Dll, ExactSpelling = true, CallingConvention = CallingConvention.StdCall, CharSet = CharSet.Unicode)]
        public static extern Status GCaseReloadExceptionsW(string absolutePath);

        [DllImport(Dll, ExactSpelling = true, CallingConvention = CallingConvention.StdCall, CharSet = CharSet.Unicode)]
        public static extern Status GCaseDeclineFormsW(string text, FormKind kind, Sex sex, Case grammaticalCase,
            Number grammaticalNumber, IntPtr output, uint capacity, out uint required);
    }
}
