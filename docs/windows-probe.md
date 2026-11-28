# Прототип DLL для Windows

`g_case_probe.dll` експортує `GCaseGetAbiVersion` і надає пізньозв’язаний
COM-метод `GetAbiVersion()`. COM-клас має окремий CLSID
`{7A8B101A-ADEE-4F5C-BFD0-D044305358C4}`. Його можна зареєструвати в
потрібному поданні реєстру, вказавши шлях до DLL у значенні за замовчуванням
ключа `HKCU\Software\Classes\CLSID\{7A8B101A-ADEE-4F5C-BFD0-D044305358C4}\InprocServer32`
і задавши `ThreadingModel` зі значенням `Apartment`. Активація здійснюється
за CLSID. Для видалення реєстрації достатньо видалити ключ цього CLSID
у відповідному поданні. Прототип перевіряє завантаження та ABI.

## Збірка

У середовищі з Visual Studio 2022 і CMake 3.27 або новішим:

```powershell
cmake -S . -B build/probe-Win32 -G "Visual Studio 17 2022" -A Win32,version=10.0.22621.0
cmake --build build/probe-Win32 --config Release
cmake -S . -B build/probe-x64 -G "Visual Studio 17 2022" -A x64,version=10.0.22621.0
cmake --build build/probe-x64 --config Release
```

Збірки виконано з MSVC 19.39.33519, Windows SDK 10.0.22621.0 і статичною CRT
(`/MT` у Release). Статичний огляд PE підтвердив x86 і x64 машинні типи,
однакові імена трьох експортів та прямі залежності від `KERNEL32.dll` і
`OLEAUT32.dll`.

Перевірки завантаження й COM-активації залишаються відкритими для Windows 7
SP1 x86, Windows 7 SP1 x64 і сучасної Windows x64. Потрібні оновлення
Windows 7 слід зафіксувати після перевірки запуску.
