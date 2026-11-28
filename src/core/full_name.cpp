#include "full_name.h"
#include "given_name.h"
#include "../dictionary/dictionary.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <array>
#include <string_view>

namespace g_case {
namespace {

using Parts = std::array<std::wstring, 3>;

// Keep the parser positional. Spaces and tabs delimit components, while
// apostrophes and hyphens inside a component remain part of that component.
// Розбираємо ПІБ за позиціями. Пробіли й табуляції розділяють компоненти,
// а внутрішні апострофи й дефіси залишаються у відповідному компоненті.
bool splitFullName(const std::wstring &name, Parts &parts) {
    constexpr auto separators = L" \t";
    size_t start = name.find_first_not_of(separators);
    size_t count = 0;
    while (start != name.npos && count < parts.size()) {
        const auto end = name.find_first_of(separators, start);
        parts[count++] = name.substr(start, end == name.npos ? end : end - start);
        start = end == name.npos ? end : name.find_first_not_of(separators, end);
    }
    return count >= 2 && start == name.npos &&
        name.find_first_of(L"\r\n\v\f") == name.npos;
}

bool endsWith(const std::wstring &name, std::wstring_view suffix) {
    return name.size() > suffix.size() &&
        CompareStringOrdinal(name.data() + name.size() - suffix.size(),
            static_cast<int>(suffix.size()), suffix.data(), static_cast<int>(suffix.size()), TRUE)
            == CSTR_EQUAL;
}

struct Ending {
    const wchar_t *lower;
    const wchar_t *upper;
};

// Ukrainian Orthography (2026), section 142(1), (2), (3), note 2, and
// section 87(1)(1) and note 3 for vocatives in -u.
// Український правопис (2026), § 142, ч. 1, 2, ч. 3, прим. 2, і § 87,
// ч. 1, п. 1 та прим. 3 для кличного на -у.
constexpr Ending maleAdjective[] = {
    {L"ого", L"ОГО"}, {L"ому", L"ОМУ"}, {L"ого", L"ОГО"},
    {L"им", L"ИМ"}, {L"ому", L"ОМУ"}, {L"ий", L"ИЙ"},
};
constexpr Ending femaleAdjective[] = {
    {L"ої", L"ОЇ"}, {L"ій", L"ІЙ"}, {L"у", L"У"},
    {L"ою", L"ОЮ"}, {L"ій", L"ІЙ"}, {L"а", L"А"},
};
constexpr Ending hardMaleNoun[] = {
    {L"а", L"А"}, {L"ові", L"ОВІ"}, {L"а", L"А"},
    {L"ом", L"ОМ"}, {L"ові", L"ОВІ"}, {L"у", L"У"},
};

bool isUpperUkrainian(wchar_t letter) {
    return (letter >= L'А' && letter <= L'Я') ||
        std::wstring_view(L"ҐЄІЇ").find(letter) != std::wstring_view::npos;
}

bool isUkrainianLetter(wchar_t letter) {
    return isUpperUkrainian(letter) || (letter >= L'а' && letter <= L'я') ||
        std::wstring_view(L"ґєії").find(letter) != std::wstring_view::npos;
}

}

GCaseStatus declineSurname(const std::wstring &name, int32_t sex, int32_t grammaticalCase,
    std::wstring &result) {
    if (name.empty()) {
        return G_CASE_UNSUPPORTED_NAME;
    }
    if (grammaticalCase == G_CASE_NOMINATIVE || isLegacyIndeclinable(name)) {
        result = name;
        return G_CASE_OK;
    }
    for (const auto letter : name) {
        if (!isUkrainianLetter(letter) && letter != L'\'' && letter != L'’') {
            return G_CASE_UNSUPPORTED_NAME;
        }
    }

    const auto last = name.back();
    const bool upper = isUpperUkrainian(last);
    const Ending *endings = nullptr;
    size_t trim = 0;
    if (sex == G_CASE_SEX_MALE && (endsWith(name, L"ський") ||
            endsWith(name, L"цький") || endsWith(name, L"зький"))) {
        endings = maleAdjective;
        trim = 2;
    } else if (sex == G_CASE_SEX_FEMALE && (endsWith(name, L"ська") ||
            endsWith(name, L"цька") || endsWith(name, L"зька") || endsWith(name, L"ишина"))) {
        endings = femaleAdjective;
        trim = 1;
    } else if (sex == G_CASE_SEX_FEMALE &&
            std::wstring_view(L"бвгґджзйклмнпрстфхцчшщьоБВГҐДЖЗЙКЛМНПРСТФХЦЧШЩЬО")
                .find(last) != std::wstring_view::npos) {
        result = name;
        return G_CASE_OK;
    } else if (sex == G_CASE_SEX_MALE && endsWith(name, L"енко")) {
        endings = hardMaleNoun;
        trim = 1;
    } else if (sex == G_CASE_SEX_MALE &&
            (endsWith(name, L"ук") || endsWith(name, L"юк") || endsWith(name, L"ник"))) {
        endings = hardMaleNoun;
    }
    if (!endings) {
        return G_CASE_UNSUPPORTED_NAME;
    }
    const auto &ending = endings[grammaticalCase - G_CASE_GENITIVE];
    result = name.substr(0, name.size() - trim);
    result += upper ? ending.upper : ending.lower;
    return G_CASE_OK;
}

GCaseStatus declineFullName(const std::wstring &name, int32_t sex, int32_t grammaticalCase,
    std::wstring &result) {
    Parts input;
    if (!splitFullName(name, input)) {
        return G_CASE_INVALID_ARGUMENT;
    }
    if (sex == G_CASE_SEX_AUTO) {
        sex = inferPatronymicSex(input[2]);
        if (sex == G_CASE_SEX_AUTO) {
            return G_CASE_SEX_UNDETERMINED;
        }
    }
    Parts declined;
    auto status = declineSurname(input[0], sex, grammaticalCase, declined[0]);
    if (status == G_CASE_OK) {
        status = declineGivenName(input[1], sex, grammaticalCase, declined[1]);
    }
    if (status == G_CASE_OK && !input[2].empty()) {
        status = declinePatronymic(input[2], sex, grammaticalCase, declined[2]);
    }
    if (status != G_CASE_OK) {
        return status;
    }
    result = declined[0] + L" " + declined[1];
    if (!declined[2].empty()) {
        result += L" " + declined[2];
    }
    return G_CASE_OK;
}

GCaseStatus getFullNamePart(const std::wstring &name, int32_t part, std::wstring &result) {
    Parts parts;
    if (!splitFullName(name, parts)) {
        return G_CASE_INVALID_ARGUMENT;
    }
    result = parts[part - G_CASE_FULL_NAME_SURNAME];
    return G_CASE_OK;
}

}
