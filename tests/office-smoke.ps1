param(
    [Parameter(Mandatory = $true)][string]$Adapter,
    [switch]$TemporaryVbaProjectAccess
)

$ErrorActionPreference = 'Stop'
$path = (Resolve-Path -LiteralPath $Adapter).Path
$classId = '{B21B2752-8C41-41D8-A0DC-98A368D8296E}'
$libraryId = '{C789218C-37FF-4D22-B978-9B54C03A2D25}'
$interfaceId = '{A8E51E43-937F-414B-85DB-FC1BB7A38734}'
$progId = 'Padeg_ua.Declension'
$keys = @("CLSID\$classId", "TypeLib\$libraryId", "Interface\$interfaceId", $progId)
$view = if ([Environment]::Is64BitProcess) { [Microsoft.Win32.RegistryView]::Registry64 }
        else { [Microsoft.Win32.RegistryView]::Registry32 }
$classes = [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::ClassesRoot, $view)
$registrar = Join-Path $env:windir 'System32\regsvr32.exe'
$example = Join-Path (Split-Path $PSScriptRoot -Parent) 'examples\office\GCaseExample.bas'

function Invoke-Registrar([string[]]$Options) {
    $arguments = ($Options + ('"{0}"' -f $path)) -join ' '
    $process = Start-Process -FilePath $registrar -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru
    if ($process.ExitCode -ne 0) { throw "regsvr32 exited with code $($process.ExitCode)" }
}

function Invoke-OfficeSmoke([string]$AppName) {
    if (Get-Process -Name $(if ($AppName -eq 'Word') { 'WINWORD' } else { 'EXCEL' }) -ErrorAction SilentlyContinue) {
        throw "$AppName already running. Close it before this isolated smoke check."
    }
    $security = "HKCU:\Software\Microsoft\Office\16.0\$AppName\Security"
    $oldSetting = Get-ItemProperty -LiteralPath $security -Name AccessVBOM -ErrorAction SilentlyContinue
    $changed = $false
    $app = $null
    $document = $null
    try {
        if ($TemporaryVbaProjectAccess -and ($null -eq $oldSetting -or $oldSetting.AccessVBOM -ne 1)) {
            # Restore the exact setting after the blank Office session exits.
            # Відновлюємо початкове значення після закриття порожнього сеансу Office.
            if (-not (Test-Path -LiteralPath $security)) { New-Item -Path $security | Out-Null }
            New-ItemProperty -LiteralPath $security -Name AccessVBOM -Value 1 -PropertyType DWord -Force | Out-Null
            $changed = $true
        }
        $app = New-Object -ComObject "$AppName.Application"
        $document = if ($AppName -eq 'Excel') { $app.Workbooks.Add() } else { $app.Documents.Add() }
        $project = $document.VBProject
        $null = $project.VBComponents.Import($example)
        $null = $project.References.AddFromGuid($libraryId, 1, 0)
        $module = $project.VBComponents.Add(1)
        $module.CodeModule.AddFromString(@'
Option Explicit

Private Function U(ParamArray Units() As Variant) As String
    Dim Part As Variant
    For Each Part In Units
        U = U & ChrW(Part)
    Next
End Function

Public Function GCaseSmoke() As String
    Dim FullName As String, Expected As String
    Dim Last As String, First As String, Middle As String
    Dim Engine As padeg_ua.IDeclension
    FullName = U(&H428, &H435, &H432, &H447, &H435, &H43D, &H43A, &H43E) & " " & _
               U(&H41E, &H43B, &H435, &H43D, &H430) & " " & _
               U(&H406, &H432, &H430, &H43D, &H456, &H432, &H43D, &H430)
    Expected = U(&H428, &H435, &H432, &H447, &H435, &H43D, &H43A, &H43E) & " " & _
               U(&H41E, &H43B, &H435, &H43D, &H438) & " " & _
               U(&H406, &H432, &H430, &H43D, &H456, &H432, &H43D, &H438)
    If GCaseFullName(FullName, 2) <> Expected Then Err.Raise 513, , "Late-bound result"
    Set Engine = New padeg_ua.Declension
    If Engine.GetFIOPadegFS(FullName, vbNullString, 2) <> Expected Then Err.Raise 514, , "Early-bound result"
    Engine.SeparateFIO FullName, Last, First, Middle
    If Last & " " & First & " " & Middle <> FullName Then Err.Raise 515, , "SeparateFIO result"
    If Engine.GetSex(Middle) <> 0 Then Err.Raise 516, , "GetSex result"
    If Len(Engine.DictionaryFileName) = 0 Then Err.Raise 517, , "Dictionary path"
    If Not Engine.UpdateDictionary() Then Err.Raise 518, , "Optional dictionary"
    GCaseSmoke = Expected
End Function
'@)
        $result = $app.Run('GCaseSmoke')
        if ([string]::IsNullOrEmpty($result)) { throw "$AppName did not return a VBA result" }
        Write-Output "$AppName $($app.Version): VBA late/early binding, name parts, sex and dictionary passed: $result"
    } finally {
        try {
            if ($null -ne $document) { $document.Close(0) }
        } finally {
            try { if ($null -ne $app) { $app.Quit() } }
            finally {
                if ($changed) {
                    if ($null -eq $oldSetting) {
                        Remove-ItemProperty -LiteralPath $security -Name AccessVBOM
                    } else {
                        Set-ItemProperty -LiteralPath $security -Name AccessVBOM -Value $oldSetting.AccessVBOM
                    }
                }
            }
        }
    }
}

$attempted = $false
try {
    foreach ($key in $keys) {
        $existing = $classes.OpenSubKey($key)
        if ($null -ne $existing) {
            $existing.Dispose()
            throw "Refusing to replace existing COM registration: $key"
        }
    }
    $attempted = $true
    Invoke-Registrar @('/s', '/n', '/i:user')
    $server = $classes.OpenSubKey("CLSID\$classId\InprocServer32")
    if ($null -eq $server) { throw 'Registration did not publish InprocServer32' }
    try {
        if ($server.GetValue('') -ne $path) { throw 'Unexpected registered COM server' }
    } finally { $server.Dispose() }
    foreach ($app in 'Excel', 'Word') { Invoke-OfficeSmoke $app }
} finally {
    try {
        if ($attempted) {
            try { Invoke-Registrar @('/s', '/u', '/n', '/i:user') }
            finally {
                # The shared ProgID is retained by the adapter. This harness
                # created it from an empty registration and may remove it.
                # Адаптер зберігає спільний ProgID. Цей сценарій створив його
                # за відсутності реєстрації й може прибрати після перевірки.
                $user = [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::CurrentUser, $view)
                try { $user.DeleteSubKeyTree("Software\Classes\$progId", $false) }
                finally { $user.Dispose() }
            }
        }
    } finally { $classes.Dispose() }
}
