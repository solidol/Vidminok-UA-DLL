program GCaseDelphiProbe;

{$APPTYPE CONSOLE}

uses
  System.SysUtils,
  Winapi.Windows;

type
  TGetAbiVersion = function: UInt32; stdcall;
  TDeclineText = function(Name: PWideChar; Sex, GrammaticalCase: Int32;
    Output: PWideChar; Capacity: UInt32; var Required: UInt32): Int32; stdcall;
  TGetNamePart = function(Name: PWideChar; Part: Int32; Output: PWideChar;
    Capacity: UInt32; var Required: UInt32): Int32; stdcall;
  TInferSex = function(Name: PWideChar; var Sex: Int32): Int32; stdcall;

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

procedure PrintDeclension(Module: HMODULE; const Name, SexArgument: string;
  const ExportName: AnsiString);
const
  CaseNames: array[1..7] of string = ('Називний', 'Родовий', 'Давальний',
    'Знахідний', 'Орудний', 'Місцевий', 'Кличний');
var
  DeclineText: TDeclineText;
  Sex, GrammaticalCase, Status: Int32;
  Required, Capacity: UInt32;
  Buffer: TArray<WideChar>;
begin
  if SameText(SexArgument, 'male') then
    Sex := 1
  else if SameText(SexArgument, 'female') then
    Sex := 2
  else if SameText(SexArgument, 'auto') then
    Sex := 0
  else
    raise Exception.Create('Sex must be male, female or auto');

  DeclineText := TDeclineText(GetProcAddress(Module, PAnsiChar(ExportName)));
  if not Assigned(DeclineText) then
    RaiseLastOSError;
  for GrammaticalCase := Low(CaseNames) to High(CaseNames) do
  begin
    // Query the capacity first. A subsequent dictionary reload may require a retry.
    // Спочатку запитуємо місткість. Перезавантаження словника може потребувати повтору.
    Status := DeclineText(PWideChar(Name), Sex, GrammaticalCase, nil, 0, Required);
    if Status = 0 then
      repeat
        Capacity := Required;
        SetLength(Buffer, Capacity);
        Status := DeclineText(PWideChar(Name), Sex, GrammaticalCase,
          @Buffer[0], Capacity, Required);
      until Status <> 3;
    if Status <> 0 then
      raise Exception.CreateFmt('Case %d failed with GCase status %d', [GrammaticalCase, Status]);
    PrintCase(CaseNames[GrammaticalCase], PWideChar(@Buffer[0]));
  end;
end;

procedure PrintFullNameParts(Module: HMODULE; const Name: string);
const
  PartNames: array[1..3] of string = ('Прізвище', 'Ім’я', 'По батькові');
var
  GetPart: TGetNamePart;
  Part, Status: Int32;
  Required, Capacity: UInt32;
  Buffer: TArray<WideChar>;
begin
  GetPart := TGetNamePart(GetProcAddress(Module, 'GCaseGetFullNamePartW'));
  if not Assigned(GetPart) then
    RaiseLastOSError;
  for Part := Low(PartNames) to High(PartNames) do
  begin
    Status := GetPart(PWideChar(Name), Part, nil, 0, Required);
    if Status = 0 then
    begin
      Capacity := Required;
      SetLength(Buffer, Capacity);
      Status := GetPart(PWideChar(Name), Part, @Buffer[0], Capacity, Required);
    end;
    if Status <> 0 then
      raise Exception.CreateFmt('Name part %d failed with GCase status %d', [Part, Status]);
    PrintCase(PartNames[Part], PWideChar(@Buffer[0]));
  end;
end;

procedure PrintInferredSex(Module: HMODULE; const Name: string);
var
  InferSex: TInferSex;
  Sex, Status: Int32;
begin
  InferSex := TInferSex(GetProcAddress(Module, 'GCaseInferPatronymicSexW'));
  if not Assigned(InferSex) then
    RaiseLastOSError;
  Status := InferSex(PWideChar(Name), Sex);
  if Status <> 0 then
    raise Exception.CreateFmt('Sex inference failed with GCase status %d', [Status]);
  Writeln('Sex = ', Sex);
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
  if (ParamCount <> 1) and (ParamCount <> 3) and (ParamCount <> 4) then
    raise Exception.Create('Usage: GCaseDelphiProbe <DLL path> ' +
      '[<name> <male|female> | <split|infer> <text> | <surname|patronymic|full> <text> <sex>]');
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
    if ParamCount > 1 then
    begin
      Flush(Output);
      if ParamCount = 3 then
      begin
        if SameText(ParamStr(2), 'split') then
          PrintFullNameParts(Module, ParamStr(3))
        else if SameText(ParamStr(2), 'infer') then
          PrintInferredSex(Module, ParamStr(3))
        else
          PrintDeclension(Module, ParamStr(2), ParamStr(3), 'GCaseDeclineGivenNameW');
      end
      else if SameText(ParamStr(2), 'surname') then
        PrintDeclension(Module, ParamStr(3), ParamStr(4), 'GCaseDeclineSurnameW')
      else if SameText(ParamStr(2), 'patronymic') then
        PrintDeclension(Module, ParamStr(3), ParamStr(4), 'GCaseDeclinePatronymicW')
      else if SameText(ParamStr(2), 'full') then
        PrintDeclension(Module, ParamStr(3), ParamStr(4), 'GCaseDeclineFullNameW')
      else
        raise Exception.Create('Unknown operation');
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
