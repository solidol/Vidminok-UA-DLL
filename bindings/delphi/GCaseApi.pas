unit GCaseApi;

interface

const
  GCaseAbiVersion = 1;
  GCaseDllName = 'g_case.dll';

  GCaseOk = 0;
  GCaseInvalidArgument = 1;
  GCaseInvalidUtf16 = 2;
  GCaseBufferTooSmall = 3;
  GCaseSexUndetermined = 4;
  GCaseDictionaryNotFound = 5;
  GCaseDictionaryIoError = 6;
  GCaseDictionaryInvalid = 7;
  GCaseInternalError = 8;
  GCaseUnsupportedName = 9;

  GCaseNominative = 1;
  GCaseGenitive = 2;
  GCaseDative = 3;
  GCaseAccusative = 4;
  GCaseInstrumental = 5;
  GCaseLocative = 6;
  GCaseVocative = 7;

  GCaseSexAuto = 0;
  GCaseSexMale = 1;
  GCaseSexFemale = 2;

  GCasePartSurname = 1;
  GCasePartGivenName = 2;
  GCasePartPatronymic = 3;
  GCasePosition = 1;
  GCaseUnit = 2;
  GCaseFormGiven = 1;
  GCaseFormSurname = 2;
  GCaseFormPatronymic = 3;
  GCaseFormPosition = 4;
  GCaseFormUnit = 5;
  GCaseNumberSingular = 1;
  GCaseNumberPlural = 2;

// Pass nil and zero capacity to query UTF-16 units including the terminator.
// Передайте nil і нульову місткість, щоб отримати розмір UTF-16 разом із NUL.
function GCaseGetAbiVersion: UInt32; stdcall;
function GCaseDeclineGivenNameW(Name: PWideChar; Sex, CaseNumber: Int32;
  Output: PWideChar; Capacity: UInt32; out Required: UInt32): Int32; stdcall;
function GCaseDeclinePatronymicW(Name: PWideChar; Sex, CaseNumber: Int32;
  Output: PWideChar; Capacity: UInt32; out Required: UInt32): Int32; stdcall;
function GCaseDeclineSurnameW(Name: PWideChar; Sex, CaseNumber: Int32;
  Output: PWideChar; Capacity: UInt32; out Required: UInt32): Int32; stdcall;
function GCaseDeclineFullNameW(Name: PWideChar; Sex, CaseNumber: Int32;
  Output: PWideChar; Capacity: UInt32; out Required: UInt32): Int32; stdcall;
function GCaseGetFullNamePartW(Name: PWideChar; Part: Int32; Output: PWideChar;
  Capacity: UInt32; out Required: UInt32): Int32; stdcall;
function GCaseInferPatronymicSexW(Name: PWideChar; out Sex: Int32): Int32; stdcall;
function GCaseDeclineOrganizationW(Text: PWideChar; Kind, CaseNumber: Int32;
  Output: PWideChar; Capacity: UInt32; out Required: UInt32): Int32; stdcall;
function GCaseReloadExceptionsW(AbsolutePath: PWideChar): Int32; stdcall;
function GCaseDeclineFormsW(Text: PWideChar; Kind, Sex, CaseNumber, GrammaticalNumber: Int32;
  Output: PWideChar; Capacity: UInt32; out Required: UInt32): Int32; stdcall;

implementation

function GCaseGetAbiVersion; external GCaseDllName name 'GCaseGetAbiVersion';
function GCaseDeclineGivenNameW; external GCaseDllName name 'GCaseDeclineGivenNameW';
function GCaseDeclinePatronymicW; external GCaseDllName name 'GCaseDeclinePatronymicW';
function GCaseDeclineSurnameW; external GCaseDllName name 'GCaseDeclineSurnameW';
function GCaseDeclineFullNameW; external GCaseDllName name 'GCaseDeclineFullNameW';
function GCaseGetFullNamePartW; external GCaseDllName name 'GCaseGetFullNamePartW';
function GCaseInferPatronymicSexW; external GCaseDllName name 'GCaseInferPatronymicSexW';
function GCaseDeclineOrganizationW; external GCaseDllName name 'GCaseDeclineOrganizationW';
function GCaseReloadExceptionsW; external GCaseDllName name 'GCaseReloadExceptionsW';
function GCaseDeclineFormsW; external GCaseDllName name 'GCaseDeclineFormsW';

end.
