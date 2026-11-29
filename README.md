# GCase

Бібліотека відмінювання українських імен, прізвищ, посад та назв підрозділів.
GCase постачається як Windows DLL для x86 і x64. Виберіть пакет
відповідно до розрядності застосунку. Підтримувані моделі відмінювання
та формат винятків описані в [документації словника](docs/dictionary.md).

## Підключення

- Для прямого виклику використовуйте `g_case.dll` і
  [прив’язки для C, C++, Delphi, C# та Python](docs/developer-api.md).
- Для COM Automation в Office використовуйте `g_case_office.dll`
  і клас `GCase.Declension`. У релізному ZIP запустіть
  `bin/register_g_case.bat` для реєстрації або `bin/unregister_g_case.bat`
  для зняття реєстрації. [Інструкція Office](docs/office.md)
- [Консольний клієнт C](docs/native-client.md) показує сім відмінків
  імені або ПІБ. [Історичні ANSI-експорти x86](docs/organization-and-ansi.md)
  призначені для наявних нативних клієнтів.

## Структура репозиторію

| Шлях | Призначення |
|---|---|
| [include/g_case/](include/g_case/) | Публічні заголовки C API |
| [bindings/](bindings/) | Прив’язки для Delphi, C# і Python |
| `src/` | Реалізація C++ та прототип DLL |
| `adapters/office/` | Адаптер COM Automation |
| [docs/](docs/) | Технічна документація та опис сумісності зі старою DLL |
| [legacy/](legacy/) | Еталонна x86 DLL, оригінальний опис і проєкт Delphi в `delphi/` |
| `TASKS.txt` | Завдання міграції та критерії приймання |

У міру реалізації COM-адаптер розміщуватиметься в `adapters/office/`,
словникові ресурси в `data/`, а тестовий застосунок
у `examples/decline-name/`. Автоматизовані тести матимуть каталог `tests/`.
