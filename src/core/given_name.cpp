#include "given_name.h"
#include "name_text.h"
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
constexpr Ending firstDeclensionHardEndings[] = {
    {L"", L""}, {L"а", L"А"}, {L"и", L"И"}, {L"і", L"І"},
    {L"у", L"У"}, {L"ою", L"ОЮ"}, {L"і", L"І"}, {L"о", L"О"},
};
constexpr Ending firstDeclensionMixedEndings[] = {
    {L"", L""}, {L"а", L"А"}, {L"і", L"І"}, {L"і", L"І"},
    {L"у", L"У"}, {L"ею", L"ЕЮ"}, {L"і", L"І"}, {L"е", L"Е"},
};

// Regular masculine hard stems use the pattern in § 68(2)(3).
// Тверді чоловічі основи використовують зразок із § 68, ч. 2, п. 3.
constexpr Ending secondDeclensionHardConsonantEndings[] = {
    {L"", L""}, {L"", L""}, {L"а", L"А"}, {L"ові", L"ОВІ"},
    {L"а", L"А"}, {L"ом", L"ОМ"}, {L"ові", L"ОВІ"}, {L"е", L"Е"},
};

// The -iia and apostrophe + ia patterns have different endings from other -ia names.
// Імена на -ія та апостроф + я мають інші закінчення, ніж інші імена на -я.
// Ukrainian Orthography (2026), section 68(1)(2).
// Український правопис (2026), § 68, ч. 1, п. 2.
constexpr Ending firstDeclensionSoftYiEndings[] = {
    {L"", L""}, {L"я", L"Я"}, {L"ї", L"Ї"}, {L"ї", L"Ї"},
    {L"ю", L"Ю"}, {L"єю", L"ЄЮ"}, {L"ї", L"Ї"}, {L"є", L"Є"},
};
constexpr Ending firstDeclensionSoftEndings[] = {
    {L"", L""}, {L"я", L"Я"}, {L"і", L"І"}, {L"і", L"І"},
    {L"ю", L"Ю"}, {L"ею", L"ЕЮ"}, {L"і", L"І"}, {L"е", L"Е"},
};
constexpr Ending secondDeclensionSoftConsonantEndings[] = {
    {L"", L""}, {L"ь", L"Ь"}, {L"я", L"Я"}, {L"еві", L"ЕВІ"},
    {L"я", L"Я"}, {L"ем", L"ЕМ"}, {L"еві", L"ЕВІ"}, {L"ю", L"Ю"},
};
constexpr Ending indeclinableEndings[8] = {};
// Masculine soft stems ending in -ii follow section 143(3) of the 2026 standard.
// Чоловічі імена м’якої групи на -ій відмінюємо за § 143, ч. 3 правопису 2026.
constexpr Ending secondDeclensionSoftYEndings[] = {
    {L"", L""}, {L"й", L"Й"}, {L"я", L"Я"}, {L"єві", L"ЄВІ"},
    {L"я", L"Я"}, {L"єм", L"ЄМ"}, {L"єві", L"ЄВІ"}, {L"ю", L"Ю"},
};

// Hard stems with nominative -o replace that ending and keep the stem.
// У твердій групі з називним на -о замінюємо закінчення та зберігаємо основу.
// Ukrainian Orthography (2026), sections 83(1)(1), 87(1)(3), and 143(3).
// Український правопис (2026), § 83, ч. 1, п. 1, § 87, ч. 1, п. 3 та § 143, ч. 3.
constexpr Ending secondDeclensionHardOEndings[] = {
    {L"", L""}, {L"о", L"О"}, {L"а", L"А"}, {L"ові", L"ОВІ"},
    {L"а", L"А"}, {L"ом", L"ОМ"}, {L"ові", L"ОВІ"}, {L"е", L"Е"},
};

// Ukrainian Orthography (2026), section 143(5) and (6).
// Male forms add endings after -ич, female forms replace final -а.
// Український правопис (2026), § 143, ч. 5 і 6.
// Чоловічі форми отримують закінчення після -ич, жіночі замінюють кінцеве -а.
constexpr Ending malePatronymicEndings[] = {
    {L"", L""}, {L"", L""}, {L"а", L"А"}, {L"у", L"У"},
    {L"а", L"А"}, {L"ем", L"ЕМ"}, {L"у", L"У"}, {L"у", L"У"},
};

bool hasSuffix(const std::wstring &name, const wchar_t *suffix, size_t length) {
    return name.size() > length &&
        CompareStringOrdinal(name.c_str() + name.size() - length, -1, suffix, -1, TRUE)
            == CSTR_EQUAL;
}

wchar_t lowerLetter(wchar_t value) {
    const auto index = upperNameLetters.find(value);
    return index == upperNameLetters.npos ? value : lowerNameLetters[index];
}

// Classify a single Ukrainian name by the final letters and the supplied sex.
// Lexical ambiguities and irregular stems are resolved by dictionaries first.
// Класифікуємо одне українське ім’я за кінцевими літерами та заданою статтю.
// Лексичні неоднозначності й нерегулярні основи спочатку перевіряємо у словниках.
const Ending *selectGivenNameEndings(const std::wstring &name, int32_t sex) {
    if (name.size() < 2) return nullptr;
    for (const auto letter : name) {
        if (letter != nameApostrophe && lowerNameLetters.find(lowerLetter(letter)) == lowerNameLetters.npos) {
            return nullptr;
        }
    }
    const auto last = lowerLetter(name.back());
    const auto previous = lowerLetter(name[name.size() - 2]);
    constexpr std::wstring_view vowels = L"аеєиіїоуюя";
    // § 140 lists these foreign-name endings and feminine consonant stems.
    // § 140 визначає ці іншомовні закінчення та жіночі основи на приголосний.
    if (std::wstring_view(L"еєиіїую").find(last) != std::wstring_view::npos ||
            ((last == L'а' || last == L'о') && vowels.find(previous) != vowels.npos) ||
            (sex == G_CASE_SEX_FEMALE &&
                std::wstring_view(L"гґджзйклмнрстхцчшщ").find(last) != std::wstring_view::npos)) {
        return indeclinableEndings;
    }
    if (last == L'а') {
        if (std::wstring_view(L"жчшщ").find(previous) != std::wstring_view::npos) {
            return firstDeclensionMixedEndings;
        }
        if (std::wstring_view(L"бвгґдзклмнпрстфхц").find(previous) != std::wstring_view::npos) {
            return firstDeclensionHardEndings;
        }
    }
    if (last == L'я') {
        if (std::wstring_view(L"аеєиіїоуюяь").find(previous) != std::wstring_view::npos ||
                previous == nameApostrophe) return firstDeclensionSoftYiEndings;
        if (std::wstring_view(L"длнрстц").find(previous) != std::wstring_view::npos) {
            return firstDeclensionSoftEndings;
        }
    }
    if (sex != G_CASE_SEX_MALE) return nullptr;
    if (last == L'й' && std::wstring_view(L"аеиіоу").find(previous) != std::wstring_view::npos) {
        return secondDeclensionSoftYEndings;
    }
    if (last == L'ь' && std::wstring_view(L"длнстц").find(previous) != std::wstring_view::npos) {
        return secondDeclensionSoftConsonantEndings;
    }
    if (last == L'о' && (previous == L'л' || previous == L'р')) return secondDeclensionHardOEndings;
    // Final consonants after -i- may require lexical vowel alternation (§ 143(3), note 1).
    // Кінцевий приголосний після -і- може потребувати словникового чергування (§ 143, ч. 3, прим. 1).
    if (previous != L'і' && std::wstring_view(L"бвдзмнпрстф").find(last) != std::wstring_view::npos) {
        return secondDeclensionHardConsonantEndings;
    }
    return nullptr;
}

}

GCaseStatus declineGivenName(
    const std::wstring &name, int32_t sex, int32_t grammaticalCase, std::wstring &result) {
    const bool found = findDictionaryForm(DictionaryKind::given, name, sex, grammaticalCase, result);
    if (grammaticalCase == G_CASE_NOMINATIVE) {
        result = name;
        return G_CASE_OK;
    }
    if (found) {
        return G_CASE_OK;
    }

    // A full dictionary entry takes priority over component rules (§ 140).
    // Повний словниковий запис має перевагу над правилами для компонентів (§ 140).
    constexpr auto separators = L"- \t";
    if (name.find_first_of(separators) != name.npos) {
        std::wstring combined;
        size_t start = 0;
        while (true) {
            const auto end = name.find_first_of(separators, start);
            if (start == end || start == name.size() || start == name.npos) return G_CASE_UNSUPPORTED_NAME;
            std::wstring component;
            const auto status = declineGivenName(name.substr(start, end == name.npos ? end : end - start),
                sex, grammaticalCase, component);
            if (status != G_CASE_OK) return status;
            combined += component;
            if (end == name.npos) break;
            combined += name[end] == L'-' ? L'-' : L' ';
            start = name[end] == L'-' ? end + 1 : name.find_first_not_of(L" \t", end);
        }
        result.swap(combined);
        return G_CASE_OK;
    }

    const auto *endings = selectGivenNameEndings(name, sex);
    if (!endings) return G_CASE_UNSUPPORTED_NAME;
    if (endings == indeclinableEndings) {
        result = name;
        return G_CASE_OK;
    }

    const bool upper = upperNameLetters.find(name.back()) != upperNameLetters.npos;
    const auto &ending = endings[grammaticalCase];
    const auto nominative = endings[G_CASE_NOMINATIVE].lower;
    result = name.substr(0, name.size() - std::char_traits<wchar_t>::length(nominative));
    if (endings == firstDeclensionHardEndings &&
        (grammaticalCase == G_CASE_DATIVE || grammaticalCase == G_CASE_LOCATIVE)) {
        // The stem-final velar alternates before -i (§ 70 and § 73).
        // Кінцевий задньоязиковий приголосний основи чергується перед -і (§ 70 і § 73).
        constexpr std::wstring_view velars = L"гкхГКХ";
        const auto index = velars.find(result.back());
        if (index != velars.npos) result.back() = L"зцсЗЦС"[index];
    }
    result += upper ? ending.upper : ending.lower;
    return G_CASE_OK;
}

int32_t patronymicParticleSex(std::wstring_view particle) {
    if (particle.size() != 4) return G_CASE_SEX_AUTO;
    if (CompareStringOrdinal(particle.data(), 4, L"огли", 4, TRUE) == CSTR_EQUAL) return G_CASE_SEX_MALE;
    if (CompareStringOrdinal(particle.data(), 4, L"кизи", 4, TRUE) == CSTR_EQUAL) return G_CASE_SEX_FEMALE;
    return G_CASE_SEX_AUTO;
}

int32_t inferPatronymicSex(const std::wstring &name) {
    const auto separator = name.find_last_of(L"- \t");
    if (separator != name.npos && separator != 0 && name.find_first_of(L"- \t") == separator &&
            name.find_first_of(L"\r\n\v\f") == name.npos) {
        const auto inferred = patronymicParticleSex(std::wstring_view(name).substr(separator + 1));
        if (inferred != G_CASE_SEX_AUTO) return inferred;
    }
    if (name.find_first_of(L" \t\r\n\v\f") != name.npos) {
        return G_CASE_SEX_AUTO;
    }
    if (hasSuffix(name, L"ич", 2)) {
        return G_CASE_SEX_MALE;
    }
    if (hasSuffix(name, L"івна", 4) || hasSuffix(name, L"ївна", 4)) {
        return G_CASE_SEX_FEMALE;
    }
    // A specific paradigm can establish sex for an irregular patronymic.
    // Словникова парадигма може визначити стать для нерегулярного по батькові.
    return dictionaryPatronymicSex(name);
}

GCaseStatus declinePatronymic(
    const std::wstring &name, int32_t sex, int32_t grammaticalCase, std::wstring &result) {
    if (sex != G_CASE_SEX_AUTO &&
        findDictionaryForm(DictionaryKind::patronymic, name, sex, grammaticalCase, result)) {
        if (grammaticalCase == G_CASE_NOMINATIVE) result = name;
        return G_CASE_OK;
    }
    // Match only established suffixes. AUTO identifies the paradigm from the input.
    // Розпізнаємо лише встановлені суфікси. AUTO визначає парадигму за входом.
    const int32_t inferred = inferPatronymicSex(name);
    if (inferred == G_CASE_SEX_AUTO) {
        return sex == G_CASE_SEX_AUTO ? G_CASE_SEX_UNDETERMINED : G_CASE_UNSUPPORTED_NAME;
    }
    if (sex != G_CASE_SEX_AUTO && sex != inferred) {
        return G_CASE_UNSUPPORTED_NAME;
    }
    if (grammaticalCase == G_CASE_NOMINATIVE) {
        result = name;
        return G_CASE_OK;
    }
    const bool male = inferred == G_CASE_SEX_MALE;
    if (sex == G_CASE_SEX_AUTO &&
        findDictionaryForm(DictionaryKind::patronymic, name, inferred, grammaticalCase, result)) {
        return G_CASE_OK;
    }
    // § 140(4): the male first component inflects, the female form remains fixed.
    // § 140, ч. 4: чоловічий перший компонент відмінюється, жіноча форма незмінна.
    const auto separator = name.find_last_of(L"- \t");
    if (separator != name.npos &&
            patronymicParticleSex(std::wstring_view(name).substr(separator + 1)) == inferred) {
        if (inferred == G_CASE_SEX_FEMALE) {
            result = name;
            return G_CASE_OK;
        }
        const auto status = declineGivenName(name.substr(0, separator), inferred, grammaticalCase, result);
        if (status == G_CASE_OK) result += name.substr(separator);
        return status;
    }
    const auto &ending = male ? malePatronymicEndings[grammaticalCase]
                              : firstDeclensionHardEndings[grammaticalCase];
    result = name.substr(0, name.size() - (male ? 0 : 1));
    result += name.back() == (male ? L'Ч' : L'А') ? ending.upper : ending.lower;
    return G_CASE_OK;
}

}
