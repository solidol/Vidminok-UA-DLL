#include "given_name.h"
#include "../dictionary/dictionary.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace g_case {
namespace {

struct NameEntry {
    const wchar_t *name;
    int32_t sex;
};

// Admit only names covered by the first hard-stem group. Other -а names
// may need consonant alternation or a different paradigm.
// Перша група охоплює лише перелічені імена з твердою основою. Інші імена
// на -а можуть потребувати чергування приголосних або іншої парадигми.
constexpr NameEntry hardStemNames[] = {
    {L"Олена", G_CASE_SEX_FEMALE},
    {L"Анна", G_CASE_SEX_FEMALE},
    {L"Інна", G_CASE_SEX_FEMALE},
    {L"Тетяна", G_CASE_SEX_FEMALE},
    {L"Микола", G_CASE_SEX_MALE},
};

struct Ending {
    const wchar_t *lower;
    const wchar_t *upper;
};

// Indexed by the public case number. The nominative preserves the input.
// Індекси відповідають номерам відмінків у C API. Називний зберігає вхід.
// Ukrainian Orthography (2026), section 67(2)(1)(a) and section 68(1)(2).
// Український правопис (2026), § 67, ч. 2, п. 1, пп. «а» та § 68, ч. 1, п. 2.
constexpr Ending hardStemEndings[] = {
    {L"", L""}, {L"а", L"А"}, {L"и", L"И"}, {L"і", L"І"},
    {L"у", L"У"}, {L"ою", L"ОЮ"}, {L"і", L"І"}, {L"о", L"О"},
};

}

GCaseStatus declineGivenName(
    const std::wstring &name, int32_t sex, int32_t grammaticalCase, std::wstring &result) {
    const bool found = findDictionaryForm(name, sex, grammaticalCase, result);
    if (grammaticalCase == G_CASE_NOMINATIVE) {
        result = name;
        return G_CASE_OK;
    }
    if (found) {
        return G_CASE_OK;
    }

    for (const auto &entry : hardStemNames) {
        if (entry.sex == sex &&
            CompareStringOrdinal(name.c_str(), -1, entry.name, -1, TRUE) == CSTR_EQUAL) {
            // Keep the spelling of the stem and match the case of the replaced ending.
            // Зберігаємо написання основи й узгоджуємо регістр із заміненим закінченням.
            const auto &ending = hardStemEndings[grammaticalCase];
            result = name.substr(0, name.size() - 1);
            result += name.back() == L'А' ? ending.upper : ending.lower;
            return G_CASE_OK;
        }
    }
    return G_CASE_UNSUPPORTED_NAME;
}

}
