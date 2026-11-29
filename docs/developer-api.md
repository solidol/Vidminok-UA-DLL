# Підключення GCase до застосунку

`g_case.dll` надає C ABI для Windows. Розрядність DLL має збігатися
з розрядністю процесу. У x86 застосовується stdcall, у x64 — стандартна
угода виклику Windows x64. Імена експортів однакові в обох збірках.
Для прямого виклику реєстрація COM не потрібна.

## Файли для розробника

| Мова | Файл | Спосіб підключення |
|---|---|---|
| C | [api.h](../include/g_case/api.h) | Декларації та константи ABI. Експорти можна отримати за іменем через `GetProcAddress`. |
| C++ | [api.hpp](../include/g_case/api.hpp) | Обгортка завантаження DLL, яка звільняє бібліотеку після виходу з області видимості. |
| Delphi / Object Pascal | [GCaseApi.pas](../bindings/delphi/GCaseApi.pas) | Додайте модуль до `uses` і покладіть DLL поруч із EXE. |
| C# / .NET | [GCaseNative.cs](../bindings/dotnet/GCaseNative.cs) | Додайте файл до проєкту. Встановіть ціль x86 або x64 і покладіть відповідну DLL поруч із застосунком. |
| Python | [g_case.py](../bindings/python/g_case.py) | Додайте модуль у шлях імпорту. Передайте шлях до DLL у `load()`. |
| Excel / Word VBA | [приклад Office](../examples/office/GCaseExample.bas) | Для COM використовуйте `GCase.Declension`. Для прямого виклику використовуйте `PtrSafe` і `LongPtr` для вказівників. |

## Контракт буфера

1. Передайте вхідний рядок UTF-16 із кінцевим NUL, нульовий вихідний
   вказівник і місткість 0. Параметр `required` має бути доступний для запису.
2. Виділіть `required` одиниць UTF-16. Лічильник включає кінцевий NUL.
3. Повторіть виклик із виділеним буфером. Якщо повернувся статус
   `G_CASE_BUFFER_TOO_SMALL`, повторіть із новою місткістю.

Статус та числові параметри мають ширину 32 біти. Вказівники мають
ширину процесу. Буфер виділяє і звільняє застосунок. Підтримувані
операції, значення статусів та інші умови описані в `api.h`.

## Приклад C++

```cpp
#include <g_case/api.hpp>

g_case::Library library(LR"(C:\Apps\GCase\g_case.dll)");
auto getVersion = library.resolve<decltype(&GCaseGetAbiVersion)>("GCaseGetAbiVersion");
auto decline = library.resolve<decltype(&GCaseDeclineGivenNameW)>("GCaseDeclineGivenNameW");
```

Зберігайте об’єкт `library` доти, доки використовуєте отримані вказівники.
Повний приклад роботи з буферами є в
[нативному клієнті C](../examples/decline-name/decline.c).

## Приклад Python

```python
from g_case import GENITIVE, SEX_FEMALE, load, read_text

dll = load(r"C:\Apps\GCase\g_case.dll")
print(read_text(dll.GCaseDeclineGivenNameW, "Олена", SEX_FEMALE, GENITIVE))
```

Мовне покриття однакове для всіх способів виклику.
[Підтримувані правила та формат словника](dictionary.md) · [Реєстрація адаптера Office](office.md)
