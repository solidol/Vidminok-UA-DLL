@echo off
setlocal
set "G_CASE_ADAPTER=%~dp0g_case_office.dll"
if not exist "%G_CASE_ADAPTER%" (
    echo g_case_office.dll is missing from the workbook folder.
    pause
    exit /b 2
)

set "G_CASE_REGSVR=%SystemRoot%\System32\regsvr32.exe"
if exist "%SystemRoot%\Sysnative\regsvr32.exe" set "G_CASE_REGSVR=%SystemRoot%\Sysnative\regsvr32.exe"
start "" /wait "%G_CASE_REGSVR%" /u /n /i:user "%G_CASE_ADAPTER%"
exit /b %errorlevel%
