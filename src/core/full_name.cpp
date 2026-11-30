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

bool sameName(const std::wstring &name, const wchar_t *example) {
    return CompareStringOrdinal(name.c_str(), -1, example, -1, TRUE) == CSTR_EQUAL;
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
constexpr Ending softMaleAdjective[] = {
    {L"ього", L"ЬОГО"}, {L"ьому", L"ЬОМУ"}, {L"ього", L"ЬОГО"},
    {L"ім", L"ІМ"}, {L"ьому", L"ЬОМУ"}, {L"ій", L"ІЙ"},
};
constexpr Ending femaleAdjective[] = {
    {L"ої", L"ОЇ"}, {L"ій", L"ІЙ"}, {L"у", L"У"},
    {L"ою", L"ОЮ"}, {L"ій", L"ІЙ"}, {L"а", L"А"},
};
constexpr Ending hardMaleNoun[] = {
    {L"а", L"А"}, {L"ові", L"ОВІ"}, {L"а", L"А"},
    {L"ом", L"ОМ"}, {L"ові", L"ОВІ"}, {L"у", L"У"},
};
constexpr Ending hardMaleName[] = {
    {L"а", L"А"}, {L"ові", L"ОВІ"}, {L"а", L"А"},
    {L"ом", L"ОМ"}, {L"ові", L"ОВІ"}, {L"е", L"Е"},
};
constexpr Ending possessiveMale[] = {
    {L"а", L"А"}, {L"у", L"У"}, {L"а", L"А"},
    {L"им", L"ИМ"}, {L"і", L"І"}, {L"е", L"Е"},
};
constexpr Ending softMaleYod[] = {
    {L"я", L"Я"}, {L"єві", L"ЄВІ"}, {L"я", L"Я"},
    {L"єм", L"ЄМ"}, {L"єві", L"ЄВІ"}, {L"ю", L"Ю"},
};
constexpr Ending softMaleEtsAlternation[] = {
    {L"ця", L"ЦЯ"}, {L"цеві", L"ЦЕВІ"}, {L"ця", L"ЦЯ"},
    {L"цем", L"ЦЕМ"}, {L"цеві", L"ЦЕВІ"}, {L"че", L"ЧЕ"},
};
constexpr Ending hardMaleOkAlternation[] = {
    {L"ка", L"КА"}, {L"кові", L"КОВІ"}, {L"ка", L"КА"},
    {L"ком", L"КОМ"}, {L"кові", L"КОВІ"}, {L"ку", L"КУ"},
};

// Ukrainian Orthography (2026), section 142(1), section 74 and section 146(5).
// The lexical examples group stems with the same alternation, including in compounds.
// Український правопис (2026), § 142, ч. 1, § 74 та § 146, ч. 5.
// Словникові зразки групують основи з однаковим чергуванням, зокрема в складних прізвищах.
constexpr Ending hardFirstDeclension[] = {
    {L"и", L"И"}, {L"і", L"І"}, {L"у", L"У"},
    {L"ою", L"ОЮ"}, {L"і", L"І"}, {L"о", L"О"},
};
constexpr Ending softFirstDeclension[] = {
    {L"і", L"І"}, {L"і", L"І"}, {L"ю", L"Ю"},
    {L"ею", L"ЕЮ"}, {L"і", L"І"}, {L"е", L"Е"},
};
constexpr Ending kAlternation[] = {
    {L"ки", L"КИ"}, {L"ці", L"ЦІ"}, {L"ку", L"КУ"},
    {L"кою", L"КОЮ"}, {L"ці", L"ЦІ"}, {L"ко", L"КО"},
};
constexpr Ending hAlternation[] = {
    {L"ги", L"ГИ"}, {L"зі", L"ЗІ"}, {L"гу", L"ГУ"},
    {L"гою", L"ГОЮ"}, {L"зі", L"ЗІ"}, {L"го", L"ГО"},
};

bool isUpperUkrainian(wchar_t letter) {
    return (letter >= L'А' && letter <= L'Я') ||
        std::wstring_view(L"ҐЄІЇ").find(letter) != std::wstring_view::npos;
}

bool isUkrainianLetter(wchar_t letter) {
    return isUpperUkrainian(letter) || (letter >= L'а' && letter <= L'я') ||
        std::wstring_view(L"ґєії").find(letter) != std::wstring_view::npos;
}

GCaseStatus declineSingleSurname(const std::wstring &name, int32_t sex, int32_t grammaticalCase,
    std::wstring &result) {
    if (name.empty()) {
        return G_CASE_UNSUPPORTED_NAME;
    }
    if (findDictionaryForm(DictionaryKind::surname, name, sex, grammaticalCase, result)) {
        return G_CASE_OK;
    }
    for (const auto letter : name) {
        if (!isUkrainianLetter(letter) && letter != L'\'' && letter != L'’' && letter != L'ʼ') {
            return G_CASE_UNSUPPORTED_NAME;
        }
    }

    const auto last = name.back();
    const bool upper = isUpperUkrainian(last);
    const Ending *endings = nullptr;
    size_t trim = 0;
    if (sameName(name, L"Майборода") || sameName(name, L"Хмара") || sameName(name, L"Сачава")) {
        endings = hardFirstDeclension;
        trim = 1;
    } else if (sameName(name, L"Гмиря")) {
        endings = softFirstDeclension;
        trim = 1;
    } else if (sameName(name, L"Квітка") || sameName(name, L"Панібудьласка")) {
        endings = kAlternation;
        trim = 2;
    } else if (sameName(name, L"Мамалига")) {
        endings = hAlternation;
        trim = 2;
    } else if (sex == G_CASE_SEX_MALE && (endsWith(name, L"ський") ||
            endsWith(name, L"цький") || endsWith(name, L"зький"))) {
        endings = maleAdjective;
        trim = 2;
    } else if (sex == G_CASE_SEX_FEMALE && (endsWith(name, L"ська") ||
            endsWith(name, L"цька") || endsWith(name, L"зька") || endsWith(name, L"ова") ||
            endsWith(name, L"єва") || endsWith(name, L"ева") || endsWith(name, L"іна") ||
            endsWith(name, L"ишина") || sameName(name, L"Вербяна") ||
            sameName(name, L"Крива") || sameName(name, L"Присяжна"))) {
        endings = femaleAdjective;
        trim = 1;
    } else if (sex == G_CASE_SEX_FEMALE &&
            std::wstring_view(L"бвгґджзйклмнпрстфхцчшщьоБВГҐДЖЗЙКЛМНПРСТФХЦЧШЩЬО")
                .find(last) != std::wstring_view::npos) {
        result = name;
        return G_CASE_OK;
    } else if (sex == G_CASE_SEX_MALE && endsWith(name, L"ко")) {
        endings = hardMaleNoun;
        trim = 1;
    } else if (sex == G_CASE_SEX_MALE &&
            (endsWith(name, L"ук") || endsWith(name, L"юк") || endsWith(name, L"ник") ||
             endsWith(name, L"ик") || endsWith(name, L"няк"))) {
        endings = hardMaleNoun;
    } else if (sex == G_CASE_SEX_MALE && sameName(name, L"Батожок")) {
        // The unstressed vowel drops before case endings, as in the Motok pattern.
        // Ненаголошений голосний випадає перед закінченнями за зразком Моток.
        endings = hardMaleOkAlternation;
        trim = 2;
    } else if (sex == G_CASE_SEX_MALE && (endsWith(name, L"ов") ||
            endsWith(name, L"ев") || endsWith(name, L"єв"))) {
        endings = possessiveMale;
    } else if (sex == G_CASE_SEX_MALE && sameName(name, L"Синій")) {
        // Ukrainian Orthography (2026), § 103 and § 142(2), soft adjective.
        // Український правопис (2026), § 103 і § 142, ч. 2, м’яка група прикметників.
        endings = softMaleAdjective;
        trim = 2;
    } else if (sex == G_CASE_SEX_MALE && (endsWith(name, L"ай") || sameName(name, L"Остафій"))) {
        endings = softMaleYod;
        trim = 1;
    } else if (sex == G_CASE_SEX_MALE && sameName(name, L"Запорожець")) {
        endings = softMaleEtsAlternation;
        trim = 3;
    } else if (sex == G_CASE_SEX_MALE && (sameName(name, L"Лиман") ||
            sameName(name, L"Скакун") || sameName(name, L"Чабан") ||
            sameName(name, L"Чихун") || sameName(name, L"Шаповал"))) {
        endings = hardMaleName;
    }
    if (!endings) {
        return G_CASE_UNSUPPORTED_NAME;
    }
    const auto &ending = endings[grammaticalCase - G_CASE_GENITIVE];
    result = name.substr(0, name.size() - trim);
    result += upper ? ending.upper : ending.lower;
    return G_CASE_OK;
}

}

GCaseStatus declineSurname(const std::wstring &name, int32_t sex, int32_t grammaticalCase,
    std::wstring &result) {
    if (grammaticalCase == G_CASE_NOMINATIVE) {
        result = name;
        return G_CASE_OK;
    }
    const auto firstHyphen = name.find(L'-');
    if (firstHyphen == name.npos) {
        return declineSingleSurname(name, sex, grammaticalCase, result);
    }
    if (findDictionaryForm(DictionaryKind::surname, name, sex, grammaticalCase, result)) {
        return G_CASE_OK;
    }

    // Decline each known component. The exact examples below have a fixed first part.
    // Відмінюємо кожен відомий компонент. У наведених зразках перша частина незмінна.
    const bool fixedFirst = sameName(name, L"Кос-Анатольський") ||
        sameName(name, L"Драй-Хмара");
    std::wstring combined;
    for (size_t start = 0;;) {
        const auto end = name.find(L'-', start);
        const auto component = name.substr(start, end == name.npos ? end : end - start);
        if (component.empty()) return G_CASE_UNSUPPORTED_NAME;
        std::wstring declined;
        if ((start == 0 && fixedFirst) ||
                (end != name.npos && isLegacyFixedBeforeHyphen(component))) {
            declined = component;
        } else {
            const auto status = declineSingleSurname(component, sex, grammaticalCase, declined);
            if (status != G_CASE_OK) return status;
        }
        combined += declined;
        if (end == name.npos) break;
        combined += L'-';
        start = end + 1;
    }
    result.swap(combined);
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
