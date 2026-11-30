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
    if (name.find_first_of(L"\r\n\v\f") != name.npos) return false;
    size_t start = name.find_first_not_of(separators);
    size_t count = 0;
    // An explicit comma makes multiword surnames unambiguous.
    // Кома однозначно позначає межу багатослівного прізвища.
    const auto comma = name.find(L',');
    if (comma != name.npos) {
        if (start == name.npos || start >= comma || name.find(L',', comma + 1) != name.npos) return false;
        const auto last = name.find_last_not_of(separators, comma - 1);
        parts[count++] = name.substr(start, last - start + 1);
        start = name.find_first_not_of(separators, comma + 1);
    }
    while (start != name.npos && count < parts.size()) {
        const auto end = name.find_first_of(separators, start);
        parts[count++] = name.substr(start, end == name.npos ? end : end - start);
        start = end == name.npos ? end : name.find_first_not_of(separators, end);
    }
    return count >= 2 && start == name.npos;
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
constexpr Ending possessiveMale[] = {
    {L"а", L"А"}, {L"у", L"У"}, {L"а", L"А"},
    {L"им", L"ИМ"}, {L"і", L"І"}, {L"е", L"Е"},
};
constexpr Ending softMaleYod[] = {
    {L"я", L"Я"}, {L"єві", L"ЄВІ"}, {L"я", L"Я"},
    {L"єм", L"ЄМ"}, {L"єві", L"ЄВІ"}, {L"ю", L"Ю"},
};
constexpr Ending firstHard[] = {
    {L"и", L"И"}, {L"і", L"І"}, {L"у", L"У"},
    {L"ою", L"ОЮ"}, {L"і", L"І"}, {L"о", L"О"},
};
constexpr Ending firstMixed[] = {
    {L"і", L"І"}, {L"і", L"І"}, {L"у", L"У"},
    {L"ею", L"ЕЮ"}, {L"і", L"І"}, {L"е", L"Е"},
};
constexpr Ending firstSoft[] = {
    {L"і", L"І"}, {L"і", L"І"}, {L"ю", L"Ю"},
    {L"ею", L"ЕЮ"}, {L"і", L"І"}, {L"е", L"Е"},
};
constexpr Ending firstSoftVowel[] = {
    {L"ї", L"Ї"}, {L"ї", L"Ї"}, {L"ю", L"Ю"},
    {L"єю", L"ЄЮ"}, {L"ї", L"Ї"}, {L"є", L"Є"},
};
constexpr Ending softMaleNoun[] = {
    {L"я", L"Я"}, {L"еві", L"ЕВІ"}, {L"я", L"Я"},
    {L"ем", L"ЕМ"}, {L"еві", L"ЕВІ"}, {L"ю", L"Ю"},
};
constexpr Ending mixedMaleNoun[] = {
    {L"а", L"А"}, {L"еві", L"ЕВІ"}, {L"а", L"А"},
    {L"ем", L"ЕМ"}, {L"еві", L"ЕВІ"}, {L"е", L"Е"},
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
    if (sex == G_CASE_SEX_MALE && endsWith(name, L"ий")) {
        endings = maleAdjective;
        trim = 2;
    } else if (sex == G_CASE_SEX_FEMALE && (endsWith(name, L"ська") ||
            endsWith(name, L"цька") || endsWith(name, L"зька") || endsWith(name, L"ова") ||
            endsWith(name, L"єва") || endsWith(name, L"ева") || endsWith(name, L"іна") ||
            endsWith(name, L"ишина"))) {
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
    } else if (sex == G_CASE_SEX_MALE && (endsWith(name, L"ов") ||
            endsWith(name, L"ев") || endsWith(name, L"єв"))) {
        endings = possessiveMale;
    } else if (sex == G_CASE_SEX_MALE &&
            (endsWith(name, L"ай") || endsWith(name, L"ій") ||
             endsWith(name, L"уй") || endsWith(name, L"ой"))) {
        endings = softMaleYod;
        trim = 1;
    } else if (name.size() > 1) {
        const auto stemEnd = name[name.size() - 2];
        // Sections 68 and 142 define first-declension surname groups.
        // § 68 і § 142 визначають групи прізвищ першої відміни.
        if (std::wstring_view(L"аА").find(last) != std::wstring_view::npos &&
                std::wstring_view(L"бвгґджзклмнпрстфхцчшщБВГҐДЖЗКЛМНПРСТФХЦЧШЩ").find(stemEnd) != std::wstring_view::npos) {
            endings = std::wstring_view(L"жчшщЖЧШЩ").find(stemEnd) != std::wstring_view::npos
                ? firstMixed : firstHard;
            trim = 1;
        } else if (std::wstring_view(L"аА").find(last) != std::wstring_view::npos &&
                std::wstring_view(L"аеєиіїоуюяАЕЄИІЇОУЮЯ").find(stemEnd) != std::wstring_view::npos) {
            // Foreign stems with final -a after a vowel are indeclinable (§ 140).
            // Іншомовні основи на -а після голосного не відмінюємо (§ 140).
            result = name;
            return G_CASE_OK;
        } else if (std::wstring_view(L"яЯ").find(last) != std::wstring_view::npos) {
            if (std::wstring_view(L"аеиіоуяюєїь’АЕИІОУЯЮЄЇЬ").find(stemEnd) != std::wstring_view::npos) {
                endings = firstSoftVowel;
            } else if (std::wstring_view(L"длнрстцДЛНРСТЦ").find(stemEnd) != std::wstring_view::npos) {
                endings = firstSoft;
            }
            trim = 1;
        } else if (sex == G_CASE_SEX_MALE && std::wstring_view(L"ьЬ").find(last) != std::wstring_view::npos &&
                std::wstring_view(L"длнстДЛНСТ").find(stemEnd) != std::wstring_view::npos) {
            endings = softMaleNoun;
            trim = 1;
        } else if (sex == G_CASE_SEX_MALE && std::wstring_view(L"жчшщЖЧШЩ").find(last) != std::wstring_view::npos &&
                std::wstring_view(L"іІ").find(stemEnd) == std::wstring_view::npos) {
            endings = mixedMaleNoun;
        }
    }
    if (!endings) {
        return G_CASE_UNSUPPORTED_NAME;
    }
    const auto &ending = endings[grammaticalCase - G_CASE_GENITIVE];
    result = name.substr(0, name.size() - trim);
    if (endings == firstHard &&
            (grammaticalCase == G_CASE_DATIVE || grammaticalCase == G_CASE_LOCATIVE)) {
        constexpr std::wstring_view velars = L"гкхГКХ";
        const auto index = velars.find(result.back());
        if (index != velars.npos) result.back() = L"зцсЗЦС"[index];
    }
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
    constexpr auto separators = L"- \t";
    if (name.find_first_of(separators) == name.npos) {
        return declineSingleSurname(name, sex, grammaticalCase, result);
    }
    if (findDictionaryForm(DictionaryKind::surname, name, sex, grammaticalCase, result)) {
        return G_CASE_OK;
    }

    std::wstring combined;
    for (size_t start = 0;;) {
        const auto end = name.find_first_of(separators, start);
        const auto component = name.substr(start, end == name.npos ? end : end - start);
        if (component.empty()) return G_CASE_UNSUPPORTED_NAME;
        std::wstring declined;
        constexpr std::wstring_view particles[] = {L"де", L"дель", L"да", L"ді", L"ван", L"фон", L"ла", L"ле"};
        bool fixedParticle = false;
        if (end != name.npos && name[end] != L'-') {
            for (const auto particle : particles) {
                if (CompareStringOrdinal(component.c_str(), static_cast<int>(component.size()),
                        particle.data(), static_cast<int>(particle.size()), TRUE) == CSTR_EQUAL) {
                    fixedParticle = true;
                    break;
                }
            }
        }
        if (fixedParticle || (end != name.npos && name[end] == L'-' && isLegacyFixedBeforeHyphen(component))) {
            declined = component;
        } else {
            const auto status = declineSingleSurname(component, sex, grammaticalCase, declined);
            if (status != G_CASE_OK) return status;
        }
        combined += declined;
        if (end == name.npos) break;
        if (name[end] == L'-') {
            combined += L'-';
            start = end + 1;
        } else {
            combined += L' ';
            start = name.find_first_not_of(L" \t", end);
            if (start == name.npos) return G_CASE_UNSUPPORTED_NAME;
        }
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
