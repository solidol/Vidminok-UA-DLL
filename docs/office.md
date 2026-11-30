# GCase для Excel і Word

Пакет містить дві DLL однакової розрядності в каталозі `bin`:
`g_case_office.dll` для COM Automation і `g_case.dll` для відмінювання.
Розрядність вибирають за Office або іншим процесом COM-клієнта.
Адаптер використовує `GCase.Declension` і бібліотеку типів `GCase`
версії 1.0. Власні CLSID, IID і LIBID дають змогу встановити GCase
поруч з оригінальною Delphi-бібліотекою іншого автора.
Окрему програму з C API можна підключити без реєстрації COM.

## Реєстрація

Зберігайте обидві DLL пакета в одному постійному каталозі. Запустіть
PowerShell відповідної розрядності з правами адміністратора.
На x64 Windows для 32-бітного Office використовуйте `SysWOW64`,
для 64-бітного Office — `System32`. На 32-бітній Windows
використовуйте `System32`. Приклад із каталогу розпакованого пакета:

```powershell
$dll = (Resolve-Path .\bin\g_case_office.dll).Path
& "$env:windir\System32\regsvr32.exe" $dll
# For the x86 DLL on x64 Windows, use SysWOW64 instead of System32.
```

Для видалення реєстрації повторіть команду з параметром `/u` перед
шляхом DLL. Для оновлення закрийте Office, скасуйте реєстрацію старого
адаптера відповідної розрядності, замініть обидві DLL і зареєструйте
новий адаптер. Для переходу макроса з оригінальної бібліотеки змініть
виклик на `CreateObject("GCase.Declension")` або виберіть посилання
на бібліотеку типів `GCase`. Спільне зі збіркою іншої
розрядності зіставлення ProgID із CLSID лишається в реєстрі під час
скасування реєстрації.

Для реєстрації лише поточного користувача запустіть відповідний
`regsvr32.exe` з параметрами `/n /i:user`. Права адміністратора
для цього режиму не потрібні. Для скасування додайте `/u`.

## Виклик

Імпортуйте `examples/office/GCaseExample.bas` у редакторі VBA Excel
або Word і запустіть `GCaseExampleRun`. Введіть, наприклад,
«Шевченко Олена Іванівна». Для типізованого виклику додайте посилання
на бібліотеку типів адаптера через `Tools → References → Browse`:

```vb
Dim Engine As GCase.IDeclension
Set Engine = New GCase.Declension
Debug.Print Engine.GetFIOPadegFS(FullName, vbNullString, 2)
```

Порожня ознака статі просить визначити її за по батькові;
для явного вибору передайте «м» або «ж». Межі відмінювання такі самі,
як у ядрі GCase. Непідтримувана модель повертає COM-помилку
`E_NOTIMPL`. `DictionaryFileName` задає шлях для наступного
`UpdateDictionary` у цьому об’єкті. Після успішного оновлення
словником користуються інші виклики до тієї самої DLL у процесі.

## Пакування

Побудуйте цілі `g_case_office`, `g_case_decline` та `padeg_ua` в каталогах Win32 і x64
через Visual Studio 2022 з компонентами C++ ATL та Windows SDK.
Інсталяційний крок копіює обидві DLL, публічний заголовок, документацію
та приклад VBA без реєстрації в системі.

```powershell
cmake --build build/probe-Win32 --config Release --target g_case_office g_case_decline padeg_ua
cmake --install build/probe-Win32 --config Release --prefix build/package-x86
cmake --build build/probe-x64 --config Release --target g_case_office g_case_decline padeg_ua
cmake --install build/probe-x64 --config Release --prefix build/package-x64
```

## Перевірені конфігурації

До переходу на власні COM-ідентифікатори на Windows 10 x64 з
установленим Office x64 версії 16.0.12527.22239
перевірено реєстрацію для поточного користувача, активацію з Excel
та Word, пізнє й раннє зв’язування, відмінювання ПІБ, розбір через
`SeparateFIO`, визначення статі й оновлення типового словника.
Excel і Word повернули «Шевченко Олени Іванівни». Після перевірки
тимчасову реєстрацію прибрано та налаштування Office відновлено.
Перевірку з новим ProgID та бібліотекою типів ще потрібно повторити.

У репозиторії перевірку повторює `tests/office-smoke.ps1`. Запускайте
PowerShell розрядності Office. Параметр `-TemporaryVbaProjectAccess`
вмикає доступ до проєктів VBA на час створення незбереженого документа
або книги й відновлює попереднє значення після закриття Office.
Сценарій вимагає вільних CLSID, ProgID, LIBID та IID і закритих
Excel та Word.

Для приймання випуску залишаються Office x86, одночасна реєстрація
x86 і x64 з видаленням однієї розрядності та Windows 7 SP1.
