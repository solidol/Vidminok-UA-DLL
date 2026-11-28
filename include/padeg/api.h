#ifndef PADEG_API_H
#define PADEG_API_H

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
#define PADEG_CALL __stdcall
#else
#define PADEG_CALL
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef uint16_t PadegCodeUnit;
typedef int32_t PadegStatus;

enum {
    PADEG_ABI_VERSION = 1,
    PADEG_OK = 0,
    PADEG_INVALID_ARGUMENT = 1,
    PADEG_INVALID_UTF16 = 2,
    PADEG_BUFFER_TOO_SMALL = 3,
    PADEG_SEX_UNDETERMINED = 4,
    PADEG_DICTIONARY_NOT_FOUND = 5,
    PADEG_DICTIONARY_IO_ERROR = 6,
    PADEG_DICTIONARY_INVALID = 7,
    PADEG_INTERNAL_ERROR = 8
};

enum {
    PADEG_CASE_NOMINATIVE = 1,
    PADEG_CASE_GENITIVE = 2,
    PADEG_CASE_DATIVE = 3,
    PADEG_CASE_ACCUSATIVE = 4,
    PADEG_CASE_INSTRUMENTAL = 5,
    PADEG_CASE_LOCATIVE = 6,
    PADEG_CASE_VOCATIVE = 7
};

enum {
    PADEG_SEX_AUTO = 0,
    PADEG_SEX_MALE = 1,
    PADEG_SEX_FEMALE = 2
};

uint32_t PADEG_CALL PadegGetAbiVersion(void);

/*
 * Decline a given name using an explicit sex and a case from the constants
 * above. The input must be a nonempty, NUL-terminated UTF-16 string with
 * well-formed surrogate pairs. AUTO requires a patronymic and is invalid
 * for a standalone given name.
 *
 * Pass NULL and zero capacity to query the required size. On success or
 * PADEG_BUFFER_TOO_SMALL, required_units receives the total number of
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
 *
 * Для запиту розміру передайте NULL і нульову місткість. У разі
 * успіху або PADEG_BUFFER_TOO_SMALL параметр required_units отримує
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
PadegStatus PADEG_CALL PadegDeclineGivenNameW(
    const PadegCodeUnit *name, int32_t sex, int32_t grammatical_case,
    PadegCodeUnit *output, uint32_t capacity_units, uint32_t *required_units);

/*
 * Reload exceptions from an absolute UTF-16 filename. NULL selects
 * data\exceptions.txt relative to the main DLL. Missing default data is
 * acceptable when no external exceptions are active. A failed load leaves
 * the previous snapshot active. A successful load publishes the validated
 * snapshot to subsequent calls. Dictionary errors use the statuses above.
 *
 * Перезавантажує винятки за абсолютним шляхом у UTF-16. NULL вибирає
 * data\exceptions.txt відносно каталогу основної DLL. Відсутність
 * типового файла припустима, коли зовнішні винятки не діють. Після
 * невдалого завантаження залишається активним попередній знімок. Після
 * успішного наступні виклики використовують перевірений знімок.
 * Помилки словника повертаються наведеними вище статусами.
 */
PadegStatus PADEG_CALL PadegReloadExceptionsW(const PadegCodeUnit *absolute_path);

#ifdef __cplusplus
}
#endif

#endif
