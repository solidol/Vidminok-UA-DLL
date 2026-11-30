# Delphi compatibility baseline

The [v0.1.2.51 archive](https://github.com/solidol/Vidminok-UA-DLL/tree/v0.1.2.51/legacy)
contains the historical implementation by Oleksandr Tarasenkov in
`legacy/delphi/` and the reference binary at `legacy/padeg_ua.dll`,
an x86 PE (machine 0x014C) with SHA-256
`DB426C140B4E7EBD3CEE7357FED840E16EAE21BA829260E9C75C2126AA5413D5`.
The table below was read directly from its PE export directory.

| Ordinal | Name |
|---:|---|
| 1 | SetDictionary |
| 2 | GetExceptionsFileName |
| 3 | UpdateExceptions |
| 4 | SetMessageProc |
| 5 | SetStatusProc |
| 6 | GetFIOParts |
| 7 | GetSex |
| 8 | GetFullAppointmentPadeg |
| 9 | GetOfficePadeg |
| 10 | GetAppointmentPadeg |
| 11 | GetIFPadegFS |
| 12 | GetIFPadeg |
| 13 | GetFIOPadegFSAS |
| 14 | GetFIOPadegFS |
| 15 | GetFIOPadegAS |
| 16 | GetFIOPadeg |
| 17 | DllUnregisterServer |
| 18 | DllRegisterServer |
| 19 | DllCanUnloadNow |
| 20 | DllGetClassObject |

The Delphi declarations use x86 stdcall, ANSI character pointers, 32-bit
signed lengths and statuses, and Delphi Boolean for the explicit sex flag
and dictionary Boolean results. The GetFIOParts record declares three
pointers followed by three signed 32-bit lengths. Callbacks accept one ANSI
character pointer and use stdcall. Exact legacy encoding behavior and ABI
details still need confirmation against the binary before release.

The source generally uses an input capacity including the terminator and
returns a length excluding it. Some paths report insufficient capacity and
still copy the full result. This defect must be corrected and tracked as an
intentional behavior change. Record the actual behavior per export because
error paths do not follow a single consistent contract.

The source IDL declares the dual interface `IDeclension`, version 1.0.
The documented ProgID is `Padeg_ua.Declension`. The historical identifiers
below must be compared with the embedded type library before reuse.

| Identifier | Value |
|---|---|
| LIBID | C789218C-37FF-4D22-B978-9B54C03A2D25 |
| IID | A8E51E43-937F-414B-85DB-FC1BB7A38734 |
| CLSID | B21B2752-8C41-41D8-A0DC-98A368D8296E |

The archived `legacy/delphi/padeg_ua.idl` records method order and DISPIDs.
The archived `legacy/Readme.txt` identifies the original author and distribution
terms. The GCase 0.2.5.57 smoke check compared all 16 native export names
and ordinals with the archived x86 DLL and compared selected nominative
calls, name parts and sex inference. The GCase forwarder was exercised
through all 16 exports on x86 and x64, including callbacks, short buffers
and dictionary reload. This does not establish parity for every input,
legacy dictionary section or historical COM activation.
