#include "given_name.h"
#include "../dictionary/dictionary.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace g_case {
namespace {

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

// The standard gives separate soft-stem patterns for Mariia and Lesia.
// Their nominatives end in the same letter, but their oblique endings differ.
// Правопис подає окремі зразки м’якої групи для Марії та Лесі.
// Однакове закінчення називного не визначає закінчень непрямих відмінків.
// Ukrainian Orthography (2026), section 68(1)(2).
// Український правопис (2026), § 68, ч. 1, п. 2.
constexpr Ending mariiaEndings[] = {
    {L"", L""}, {L"я", L"Я"}, {L"ї", L"Ї"}, {L"ї", L"Ї"},
    {L"ю", L"Ю"}, {L"єю", L"ЄЮ"}, {L"ї", L"Ї"}, {L"є", L"Є"},
};
constexpr Ending lesiaEndings[] = {
    {L"", L""}, {L"я", L"Я"}, {L"і", L"І"}, {L"і", L"І"},
    {L"ю", L"Ю"}, {L"ею", L"ЕЮ"}, {L"і", L"І"}, {L"ю", L"Ю"},
};

struct NameEntry {
    const wchar_t *name;
    int32_t sex;
    const Ending (&endings)[G_CASE_VOCATIVE + 1];
    wchar_t uppercaseNominativeEnding;
};

// Assign known names to verified paradigms. The last letter alone is
// insufficient because stem alternation and lexical exceptions can apply.
// Призначаємо відомим іменам звірені парадигми. Самої кінцевої літери
// замало, бо можливі чергування в основі й словникові винятки.
constexpr NameEntry names[] = {
    {L"Олена", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Анна", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Інна", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Тетяна", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Оксана", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Микола", G_CASE_SEX_MALE, hardStemEndings, L'А'},
    {L"Марія", G_CASE_SEX_FEMALE, mariiaEndings, L'Я'},
    {L"Леся", G_CASE_SEX_FEMALE, lesiaEndings, L'Я'},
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

    for (const auto &entry : names) {
        if (entry.sex == sex &&
            CompareStringOrdinal(name.c_str(), -1, entry.name, -1, TRUE) == CSTR_EQUAL) {
            // Keep the spelling of the stem and match the case of the replaced ending.
            // Зберігаємо написання основи й узгоджуємо регістр із заміненим закінченням.
            const auto &ending = entry.endings[grammaticalCase];
            result = name.substr(0, name.size() - 1);
            result += name.back() == entry.uppercaseNominativeEnding ? ending.upper : ending.lower;
            return G_CASE_OK;
        }
    }
    return G_CASE_UNSUPPORTED_NAME;
}

}
