#include <g_case/api.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

typedef GCaseStatus (G_CASE_CALL *DeclineFunction)(
    const GCaseCodeUnit *, int32_t, int32_t, GCaseCodeUnit *, uint32_t, uint32_t *);
typedef uint32_t (G_CASE_CALL *GetVersionFunction)(void);

_Static_assert(sizeof(wchar_t) == sizeof(GCaseCodeUnit), "Windows UTF-16 is required");
_Static_assert(sizeof(FARPROC) == sizeof(DeclineFunction) &&
    sizeof(FARPROC) == sizeof(GetVersionFunction), "Windows function pointers must match in size");

// Resolve a sibling DLL by absolute path. This example mirrors an FFI load.
// Завантажуємо DLL поруч із клієнтом за абсолютним шляхом, як у прикладі FFI.
static HMODULE load_g_case(void) {
    wchar_t path[32768];
    const DWORD length = GetModuleFileNameW(NULL, path, (DWORD)_countof(path));
    if (!length || length >= _countof(path)) return NULL;
    wchar_t *const separator = wcsrchr(path, L'\\');
    if (!separator || wcscpy_s(separator + 1, _countof(path) - (separator + 1 - path),
            L"g_case.dll") != 0) {
        SetLastError(ERROR_BAD_PATHNAME);
        return NULL;
    }
    return LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
}

// Use the same caller-owned buffer contract for given names and full names.
// Для імен і повних ПІБ використовується однаковий контракт буфера, яким володіє клієнт.
static int print_form(DeclineFunction decline, const GCaseCodeUnit *input,
    int32_t sex, int32_t grammatical_case, const wchar_t *label) {
    uint32_t required = 0;
    GCaseStatus status = decline(input, sex, grammatical_case, NULL, 0, &required);
    GCaseCodeUnit *output = NULL;
    while (status == G_CASE_OK || status == G_CASE_BUFFER_TOO_SMALL) {
        if (required == 0 || required > SIZE_MAX / sizeof(*output)) {
            status = G_CASE_INTERNAL_ERROR;
            break;
        }
        const uint32_t capacity = required;
        output = malloc((size_t)capacity * sizeof(*output));
        if (!output) {
            status = G_CASE_INTERNAL_ERROR;
            break;
        }
        status = decline(input, sex, grammatical_case, output, capacity, &required);
        if (status == G_CASE_OK) {
            if (required == 0 || required > capacity || output[required - 1] != 0) {
                status = G_CASE_INTERNAL_ERROR;
                break;
            }
            // Copy UTF-16 code units to the CRT's wide-text type before printing.
            // Перед виведенням копіюємо одиниці UTF-16 у тип широкого тексту CRT.
            wchar_t *text = malloc((size_t)required * sizeof(*text));
            if (!text) {
                status = G_CASE_INTERNAL_ERROR;
                break;
            }
            for (uint32_t index = 0; index < required; ++index) {
                text[index] = (wchar_t)output[index];
            }
            const int written = wprintf(L"%ls: %ls\n", label, text);
            free(text);
            free(output);
            return written >= 0 ? 0 : 1;
        }
        free(output);
        output = NULL;
    }
    free(output);
    fprintf(stderr, "Case %d failed (GCase status %d).\n", grammatical_case, status);
    return 1;
}

static int run(HMODULE library, const char *export_name, int32_t sex, const wchar_t *name) {
    static const wchar_t *const labels[] = {
        L"Називний", L"Родовий", L"Давальний", L"Знахідний",
        L"Орудний", L"Місцевий", L"Кличний",
    };
    const FARPROC version_address = GetProcAddress(library, "GCaseGetAbiVersion");
    const FARPROC decline_address = GetProcAddress(library, export_name);
    if (!version_address || !decline_address) {
        fprintf(stderr, "Required GCase exports are missing.\n");
        return 1;
    }
    GetVersionFunction get_version;
    DeclineFunction decline;
    memcpy(&get_version, &version_address, sizeof(get_version));
    memcpy(&decline, &decline_address, sizeof(decline));
    if (get_version() != G_CASE_ABI_VERSION) {
        fprintf(stderr, "Incompatible GCase ABI.\n");
        return 1;
    }
    if (_setmode(_fileno(stdout), _O_U8TEXT) == -1) {
        perror("Cannot configure Unicode output");
        return 1;
    }
    const size_t units = wcslen(name) + 1;
    if (units > SIZE_MAX / sizeof(GCaseCodeUnit)) return 1;
    GCaseCodeUnit *input = malloc(units * sizeof(*input));
    if (!input) return 1;
    for (size_t index = 0; index < units; ++index) {
        input[index] = (GCaseCodeUnit)name[index];
    }
    int exit_code = 0;
    for (int32_t grammatical_case = G_CASE_NOMINATIVE; grammatical_case <= G_CASE_VOCATIVE;
            ++grammatical_case) {
        exit_code = print_form(decline, input, sex, grammatical_case,
            labels[grammatical_case - G_CASE_NOMINATIVE]);
        if (exit_code) break;
    }
    free(input);
    return exit_code;
}

int wmain(int argc, wchar_t **argv) {
    if (argc != 4) {
        fprintf(stderr, "Usage: g_case_decline <given|full> <male|female|auto> <name>\n");
        return 2;
    }
    const int given = wcscmp(argv[1], L"given") == 0;
    const int full = wcscmp(argv[1], L"full") == 0;
    int32_t sex = -1;
    if (wcscmp(argv[2], L"male") == 0) sex = G_CASE_SEX_MALE;
    if (wcscmp(argv[2], L"female") == 0) sex = G_CASE_SEX_FEMALE;
    if (wcscmp(argv[2], L"auto") == 0) sex = G_CASE_SEX_AUTO;
    if ((!given && !full) || sex < 0 || (sex == G_CASE_SEX_AUTO && given)) {
        fprintf(stderr, "Choose a valid operation and sex. Auto needs a full name with patronymic.\n");
        return 2;
    }
    const HMODULE library = load_g_case();
    if (!library) {
        fprintf(stderr, "Cannot load g_case.dll next to the executable (Windows error %lu).\n",
            GetLastError());
        return 1;
    }
    const char *const export_name = given ? "GCaseDeclineGivenNameW" : "GCaseDeclineFullNameW";
    const int exit_code = run(library, export_name, sex, argv[3]);
    FreeLibrary(library);
    return exit_code;
}
