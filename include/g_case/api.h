#ifndef G_CASE_API_H
#define G_CASE_API_H

#include <stdint.h>

/*
 * The versioned Windows C ABI uses fixed-width integer types and buffers
 * owned by the caller. This lets native and FFI callers share one contract.
 * Named exports must use the spellings below on both architectures.
 *
 * Версійований C ABI для Windows використовує цілі типи фіксованої
 * ширини та буфери, якими володіє клієнт. Це дає спільний контракт
 * для нативних викликів і викликів через FFI. Імена експортів мають
 * відповідати наведеним нижче на обох архітектурах.
 */
#if defined(_WIN32) && !defined(_WIN64)
#define G_CASE_CALL __stdcall
#else
#define G_CASE_CALL
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef uint16_t GCaseCodeUnit;
typedef int32_t GCaseStatus;

enum {
    G_CASE_ABI_VERSION = 1,
    G_CASE_OK = 0,
    G_CASE_INVALID_ARGUMENT = 1,
    G_CASE_INVALID_UTF16 = 2,
    G_CASE_BUFFER_TOO_SMALL = 3,
    G_CASE_SEX_UNDETERMINED = 4,
    G_CASE_DICTIONARY_NOT_FOUND = 5,
    G_CASE_DICTIONARY_IO_ERROR = 6,
    G_CASE_DICTIONARY_INVALID = 7,
    G_CASE_INTERNAL_ERROR = 8,
    G_CASE_UNSUPPORTED_NAME = 9
};

enum {
    G_CASE_NOMINATIVE = 1,
    G_CASE_GENITIVE = 2,
    G_CASE_DATIVE = 3,
    G_CASE_ACCUSATIVE = 4,
    G_CASE_INSTRUMENTAL = 5,
    G_CASE_LOCATIVE = 6,
    G_CASE_VOCATIVE = 7
};

enum {
    G_CASE_SEX_AUTO = 0,
    G_CASE_SEX_MALE = 1,
    G_CASE_SEX_FEMALE = 2
};

uint32_t G_CASE_CALL GCaseGetAbiVersion(void);

/*
 * Decline a given name using an explicit sex and a case from the constants
 * above. The input must be a nonempty, NUL-terminated UTF-16 string with
 * well-formed surrogate pairs. AUTO requires a patronymic and is invalid
 * for a standalone given name.
 * The initial implementation returns G_CASE_UNSUPPORTED_NAME when no
 * implemented rule covers an oblique case for the requested name and sex.
 *
 * Pass NULL and zero capacity to query the required size. On success or
 * G_CASE_BUFFER_TOO_SMALL, required_units receives the total number of
 * UTF-16 code units including the terminator. On other errors it receives
 * zero when supplied. required_units is mandatory. An undersized buffer is
 * untouched. Input, output, and required_units must not overlap.
 *
 * Each call uses one dictionary snapshot. If a reload changes the answer
 * between a size query and a write, retry with the newly reported size.
 *
 * Відмінює ім'я за явно вказаною статтю та відмінком із наведених
 * вище констант. На вході потрібен непорожній UTF-16 рядок із кінцевим
 * NUL та коректними сурогатними парами. AUTO потребує по батькові й
 * для окремого імені є неприпустимим.
 * Початкова реалізація повертає G_CASE_UNSUPPORTED_NAME, якщо для імені
 * та статі ще немає правила для запитаного непрямого відмінка.
 *
 * Для запиту розміру передайте NULL і нульову місткість. У разі
 * успіху або G_CASE_BUFFER_TOO_SMALL параметр required_units отримує
 * кількість кодових одиниць UTF-16 разом із кінцевим NUL. За інших
 * помилок у нього записується нуль, якщо вказівник передано.
 * Параметр required_units обов'язковий. Замалий буфер лишається
 * незмінним. Вхідний і вихідний буфери та required_units не мають
 * перекриватися в пам'яті.
 *
 * Кожен виклик використовує один знімок словника. Якщо перезавантаження
 * змінило результат між запитом розміру й записом, повторіть виклик
 * із новим повідомленим розміром.
 */
GCaseStatus G_CASE_CALL GCaseDeclineGivenNameW(
    const GCaseCodeUnit *name, int32_t sex, int32_t grammatical_case,
    GCaseCodeUnit *output, uint32_t capacity_units, uint32_t *required_units);

/*
 * Decline one Ukrainian patronymic in the nominative input form.
 * The UTF-16 and buffer conventions are the same as for given names.
 * AUTO detects the paradigm from the ending. An unknown ending returns
 * G_CASE_SEX_UNDETERMINED in AUTO mode. An unsupported or conflicting
 * ending with explicit sex returns G_CASE_UNSUPPORTED_NAME.
 *
 * Відмінює одне українське ім’я по батькові, подане в називному.
 * Контракти UTF-16 і буфера такі самі, як для імені. AUTO визначає
 * парадигму за закінченням. Невідоме закінчення в режимі AUTO повертає
 * G_CASE_SEX_UNDETERMINED. За явно заданої статі непідтримуване
 * або невідповідне закінчення повертає G_CASE_UNSUPPORTED_NAME.
 */
GCaseStatus G_CASE_CALL GCaseDeclinePatronymicW(
    const GCaseCodeUnit *name, int32_t sex, int32_t grammatical_case,
    GCaseCodeUnit *output, uint32_t capacity_units, uint32_t *required_units);

enum {
    G_CASE_FULL_NAME_SURNAME = 1,
    G_CASE_FULL_NAME_GIVEN_NAME = 2,
    G_CASE_FULL_NAME_PATRONYMIC = 3
};

/*
 * Surname uses an explicit sex. Full-name input is surname, given name,
 * and optional patronymic in that order, separated by spaces or tabs.
 * AUTO in the full-name operation requires a recognizable patronymic.
 * Output uses a single space between components and the given-name buffer
 * convention. An unsupported component prevents partial output.
 *
 * Для прізвища стать указують явно. На вході ПІБ ідуть прізвище, ім’я
 * та необов’язкове по батькові, розділені пробілами або табуляціями.
 * AUTO для ПІБ потребує розпізнаваного імені по батькові. Результат
 * з’єднує компоненти одним пробілом і використовує контракт буфера
 * для імені. Непідтримуваний компонент унеможливлює частковий результат.
 */
GCaseStatus G_CASE_CALL GCaseDeclineSurnameW(
    const GCaseCodeUnit *name, int32_t sex, int32_t grammatical_case,
    GCaseCodeUnit *output, uint32_t capacity_units, uint32_t *required_units);
GCaseStatus G_CASE_CALL GCaseDeclineFullNameW(
    const GCaseCodeUnit *name, int32_t sex, int32_t grammatical_case,
    GCaseCodeUnit *output, uint32_t capacity_units, uint32_t *required_units);

/*
 * Extract a positional component using the same buffer convention.
 * A missing optional patronymic is returned as an empty string.
 *
 * Повертає компонент за його позицією, використовуючи той самий контракт
 * буфера. Відсутнє необов’язкове по батькові повертається порожнім рядком.
 */
GCaseStatus G_CASE_CALL GCaseGetFullNamePartW(
    const GCaseCodeUnit *name, int32_t part, GCaseCodeUnit *output,
    uint32_t capacity_units, uint32_t *required_units);

/*
 * Identify the patronymic paradigm by its suffix. Sets sex to AUTO when
 * inference fails and returns G_CASE_SEX_UNDETERMINED for unknown suffixes.
 *
 * Визначає парадигму імені по батькові за суфіксом. Якщо це неможливо,
 * записує AUTO. Для невідомого суфікса повертає G_CASE_SEX_UNDETERMINED.
 */
GCaseStatus G_CASE_CALL GCaseInferPatronymicSexW(const GCaseCodeUnit *name, int32_t *sex);

enum {
    G_CASE_ORGANIZATION_POSITION = 1,
    G_CASE_ORGANIZATION_UNIT = 2
};

/*
 * Decline a position or organizational unit. Supported governing nouns
 * and preceding modifiers inflect together. Dependent text stays intact.
 * Uses the given-name UTF-16 and buffer conventions.
 *
 * Відмінює назву посади або підрозділу. Підтримувані головні слова та
 * попередні означення відмінюються разом. Залежний текст зберігається.
 * Використовує контракт UTF-16 і буфера для імені.
 */
GCaseStatus G_CASE_CALL GCaseDeclineOrganizationW(
    const GCaseCodeUnit *text, int32_t kind, int32_t grammatical_case,
    GCaseCodeUnit *output, uint32_t capacity_units, uint32_t *required_units);

/*
 * Reload exceptions from an absolute UTF-16 filename. NULL selects
 * data/given_names.tsv and data/surnames.tsv relative to the main DLL,
 * falling back to data/exceptions.txt if both are absent. Missing default data is
 * acceptable when no external exceptions are active. A failed load leaves
 * the previous snapshot active. A successful load publishes the validated
 * snapshot to subsequent calls. Dictionary errors use the statuses above.
 *
 * Перезавантажує винятки за абсолютним шляхом у UTF-16. NULL вибирає
 * data/given_names.tsv та data/surnames.tsv відносно каталогу основної
 * DLL, а за відсутності обох пробує data/exceptions.txt. Відсутність
 * типових файлів припустима, коли зовнішні винятки не діють. Після
 * невдалого завантаження залишається активним попередній знімок. Після
 * успішного наступні виклики використовують перевірений знімок.
 * Помилки словника повертаються наведеними вище статусами.
 */
GCaseStatus G_CASE_CALL GCaseReloadExceptionsW(const GCaseCodeUnit *absolute_path);

enum {
    G_CASE_FORM_GIVEN = 1,
    G_CASE_FORM_SURNAME = 2,
    G_CASE_FORM_PATRONYMIC = 3,
    G_CASE_FORM_POSITION = 4,
    G_CASE_FORM_UNIT = 5,
    G_CASE_NUMBER_SINGULAR = 1,
    G_CASE_NUMBER_PLURAL = 2
};

/*
 * Return the primary form followed by available alternatives, separated by LF.
 * Input is singular nominative. For positions and units pass SEX_AUTO.
 * The same sizing and UTF-16 buffer contract applies as for GCaseDeclineGivenNameW.
 *
 * Повертає основну форму та доступні варіанти, розділені символом LF.
 * Вхід — називний однини. Для посад і підрозділів передавайте SEX_AUTO.
 * Одиниці розміру й контракт буфера такі самі, як у GCaseDeclineGivenNameW.
 */
GCaseStatus G_CASE_CALL GCaseDeclineFormsW(
    const GCaseCodeUnit *text, int32_t kind, int32_t sex, int32_t grammatical_case,
    int32_t grammatical_number, GCaseCodeUnit *output, uint32_t capacity_units,
    uint32_t *required_units);

#ifdef __cplusplus
}
#endif

#endif
