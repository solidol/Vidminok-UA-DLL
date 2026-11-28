program GCaseDelphiProbe;

{$APPTYPE CONSOLE}

uses
  System.SysUtils,
  Winapi.Windows;

type
  TGetAbiVersion = function: UInt32; stdcall;

procedure Run;
const
  ExpectedAbiVersion = 1;
var
  Module: HMODULE;
  GetAbiVersion: TGetAbiVersion;
  DllPath: string;
  Version: UInt32;
begin
  if ParamCount <> 1 then
    raise Exception.Create('Usage: GCaseDelphiProbe <DLL path>');
  DllPath := ExpandFileName(ParamStr(1));

  // Resolve the C ABI dynamically and keep the DLL loaded through the call.
  // Отримуємо C ABI динамічно та тримаємо DLL завантаженою протягом виклику.
  Module := LoadLibraryW(PWideChar(DllPath));
  if Module = 0 then
    RaiseLastOSError;
  try
    GetAbiVersion := TGetAbiVersion(GetProcAddress(Module, 'GCaseGetAbiVersion'));
    if not Assigned(GetAbiVersion) then
      RaiseLastOSError;
    Version := GetAbiVersion();
    Writeln('Delphi ', SizeOf(Pointer) * 8, '-bit: GCaseGetAbiVersion = ', Version);
    if Version <> ExpectedAbiVersion then
      raise Exception.CreateFmt('Expected ABI %d, received %d', [ExpectedAbiVersion, Version]);
  finally
    FreeLibrary(Module);
  end;
end;

begin
  try
    Run;
  except
    on E: Exception do
    begin
      Writeln(ErrOutput, E.Message);
      ExitCode := 1;
    end;
  end;
end.
