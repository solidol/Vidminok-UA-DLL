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

## Пробні клієнти

- [C++](../examples/abi-probe/probe_client.cpp) збирається ціллю
  `g_case_probe_client` у тому самому каталозі, що й DLL.
- [Delphi](../examples/delphi-probe/GCaseDelphiProbe.dproj) збирається
  через IDE AutoBuild Delphi 13 CE, як в Only Torrent. Створіть окрему
  копію проєкту для кожної архітектури. Для Win32 задайте Win32 як
  платформу за замовчуванням у DPROJ. Для Win64 використайте наявне
  значення. Створіть підкаталог `out` і запустіть відповідний
  `bin\bds.exe` (Win32) або `bin64\bds.exe` (Win64) з аргументами
  `GCaseDelphiProbe.dpr -b -ns` із каталогу копії проєкту. Перевірте
  журнал `GCaseDelphiProbe.err` і свіжий EXE у `out`.

Передайте кожному EXE абсолютний шлях до DLL тієї самої розрядності.
Клієнти завершуються з кодом 0, якщо динамічний виклик
`GCaseGetAbiVersion` повертає 1. На поточній Windows 10 x64 обидва
клієнти пройшли цей сценарій у Win32 і Win64.

Запуск на Windows 7 SP1 та активація COM залишаються відкритими.
Потрібні оновлення Windows 7 слід зафіксувати після перевірки запуску.

## Відмінювання імен

Загальна збірка CMake також створює `g_case.dll` у каталозі `Release`
для кожної архітектури. У клієнті Delphi можна передати ім’я та стать:

```powershell
& "build/delphi-probe-Win64/out/GCaseDelphiProbe.exe" "build/probe-x64/Release/g_case.dll" "Олена" female
$client = "build/delphi-probe-Win64/out/GCaseDelphiProbe.exe"
$dll = "build/probe-x64/Release/g_case.dll"
& $client $dll surname "Шевченко" male
& $client $dll patronymic "Іванівна" auto
& $client $dll full "Шевченко Олена Іванівна" auto
& $client $dll split "Шевченко Олена Іванівна"
& $client $dll infer "Іванівна"
```

Алгоритмічні правила охоплюють Олену, Анну, Інну, Тетяну, Оксану,
Миколу, Марію, Лесю, Євгена, Олеся, Лукаша, Дмитра та Петра. Клієнт
запитує розмір буфера й друкує сім відмінків. Для непрямого відмінка
поза цією групою DLL повертає `G_CASE_UNSUPPORTED_NAME`.
Вбудований словник також охоплює імена з окремими парадигмами.
Підтримка повного набору правил
і COM Office запланована окремо. [Словник і джерела правил](dictionary.md).
