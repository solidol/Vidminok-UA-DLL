program GCaseDelphiProbe;

{$APPTYPE CONSOLE}

uses
  System.SysUtils,
  Winapi.Windows;

type
  TGetAbiVersion = function: UInt32; stdcall;
  TDeclineGivenName = function(Name: PWideChar; Sex, GrammaticalCase: Int32;
    Output: PWideChar; Capacity: UInt32; var Required: UInt32): Int32; stdcall;

procedure PrintCase(const CaseName, Value: string);
var
  Line: string;
  ConsoleMode, Written: DWORD;
  OutputHandle: THandle;
begin
  // Write Unicode directly to a console and use UTF-8 for redirected output.
  // До консолі пишемо Unicode напряму, для перенаправленого виводу використовуємо UTF-8.
  Line := CaseName + ' ' + Value;
  OutputHandle := GetStdHandle(STD_OUTPUT_HANDLE);
  if GetConsoleMode(OutputHandle, ConsoleMode) then
  begin
    Line := Line + sLineBreak;
    if not WriteConsoleW(OutputHandle, PWideChar(Line), Length(Line), Written, nil) then
      RaiseLastOSError;
  end
  else
    Writeln(Line);
end;

procedure PrintDeclension(Module: HMODULE; const Name, SexArgument: string);
const
  CaseNames: array[1..7] of string = ('Називний', 'Родовий', 'Давальний',
    'Знахідний', 'Орудний', 'Місцевий', 'Кличний');
var
  DeclineGivenName: TDeclineGivenName;
  Sex, GrammaticalCase, Status: Int32;
  Required, Capacity: UInt32;
  Buffer: TArray<WideChar>;
begin
  if SameText(SexArgument, 'male') then
    Sex := 1
  else if SameText(SexArgument, 'female') then
    Sex := 2
  else
    raise Exception.Create('Sex must be male or female');

  DeclineGivenName := TDeclineGivenName(GetProcAddress(Module, 'GCaseDeclineGivenNameW'));
  if not Assigned(DeclineGivenName) then
    RaiseLastOSError;
  for GrammaticalCase := Low(CaseNames) to High(CaseNames) do
  begin
    // Query the capacity first. A subsequent dictionary reload may require a retry.
    // Спочатку запитуємо місткість. Перезавантаження словника може потребувати повтору.
    Status := DeclineGivenName(PWideChar(Name), Sex, GrammaticalCase, nil, 0, Required);
    if Status = 0 then
      repeat
        Capacity := Required;
        SetLength(Buffer, Capacity);
        Status := DeclineGivenName(PWideChar(Name), Sex, GrammaticalCase,
          @Buffer[0], Capacity, Required);
      until Status <> 3;
    if Status <> 0 then
      raise Exception.CreateFmt('Case %d failed with GCase status %d', [GrammaticalCase, Status]);
    PrintCase(CaseNames[GrammaticalCase], PWideChar(@Buffer[0]));
  end;
end;

procedure Run;
const
  ExpectedAbiVersion = 1;
var
  Module: HMODULE;
  GetAbiVersion: TGetAbiVersion;
  DllPath: string;
  Version: UInt32;
begin
  if (ParamCount <> 1) and (ParamCount <> 3) then
    raise Exception.Create('Usage: GCaseDelphiProbe <DLL path> [<name> <male|female>]');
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
    if ParamCount = 3 then
    begin
      Flush(Output);
      PrintDeclension(Module, ParamStr(2), ParamStr(3));
    end;
  finally
    FreeLibrary(Module);
  end;
end;

begin
  SetTextCodePage(Output, CP_UTF8);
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
