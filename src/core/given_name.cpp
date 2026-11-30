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
// The Motria and Illia patterns use -e in the vocative (§ 143(2)).
// Для Мотрі й Іллі кличний має -е (§ 143, ч. 2).
constexpr Ending motriaEndings[] = {
    {L"", L""}, {L"я", L"Я"}, {L"і", L"І"}, {L"і", L"І"},
    {L"ю", L"Ю"}, {L"ею", L"ЕЮ"}, {L"і", L"І"}, {L"е", L"Е"},
};
// Ukrainian Orthography (2026), section 143(3), the Serhii example.
// Український правопис (2026), § 143, ч. 3, зразок імені Сергій.
constexpr Ending serhiiEndings[] = {
    {L"", L""}, {L"й", L"Й"}, {L"я", L"Я"}, {L"єві", L"ЄВІ"},
    {L"я", L"Я"}, {L"єм", L"ЄМ"}, {L"єві", L"ЄВІ"}, {L"ю", L"Ю"},
};

// Ukrainian Orthography (2026), section 68(2)(3). For dative and locative,
// use the first listed normative ending so the API returns one stable form.
// Український правопис (2026), § 68, ч. 2, п. 3. Для давального й місцевого
// вибираємо перше наведене нормативне закінчення, щоб API повертав одну форму.
constexpr Ending yevhenEndings[] = {
    {L"", L""}, {L"", L""}, {L"а", L"А"}, {L"ові", L"ОВІ"},
    {L"а", L"А"}, {L"ом", L"ОМ"}, {L"ові", L"ОВІ"}, {L"е", L"Е"},
};
constexpr Ending olesEndings[] = {
    {L"", L""}, {L"ь", L"Ь"}, {L"я", L"Я"}, {L"еві", L"ЕВІ"},
    {L"я", L"Я"}, {L"ем", L"ЕМ"}, {L"еві", L"ЕВІ"}, {L"ю", L"Ю"},
};
constexpr Ending lukashEndings[] = {
    {L"", L""}, {L"", L""}, {L"а", L"А"}, {L"еві", L"ЕВІ"},
    {L"а", L"А"}, {L"ем", L"ЕМ"}, {L"еві", L"ЕВІ"}, {L"е", L"Е"},
};

// The Dmytro pattern replaces nominative -o and keeps the rest of the stem.
// Зразок Дмитра замінює кінцеве -о називного та зберігає решту основи.
// Ukrainian Orthography (2026), section 143(3); for Petro, sections 83(1)(1) and 87(1)(3).
// Український правопис (2026), § 143, ч. 3; для Петра також § 83, ч. 1, п. 1 та § 87, ч. 1, п. 3.
constexpr Ending dmytroEndings[] = {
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

struct NameEntry {
    const wchar_t *name;
    int32_t sex;
    const Ending (&endings)[G_CASE_VOCATIVE + 1];
    wchar_t uppercaseFinalLetter;
};

// Assign known names to verified paradigms. The last letter alone is
// insufficient because stem alternation and lexical exceptions can apply.
// Призначаємо відомим іменам звірені парадигми. Самої кінцевої літери
// замало, бо можливі чергування в основі й словникові винятки.
constexpr NameEntry names[] = {
    {L"Алла", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Альона", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Ангеліна", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Іванна", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Ірина", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Олена", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Анна", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Ганна", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Інна", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Світлана", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Христина", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Тетяна", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Оксана", G_CASE_SEX_FEMALE, hardStemEndings, L'А'},
    {L"Микола", G_CASE_SEX_MALE, hardStemEndings, L'А'},
    {L"Микита", G_CASE_SEX_MALE, hardStemEndings, L'А'},
    {L"Нікіта", G_CASE_SEX_MALE, hardStemEndings, L'А'},
    {L"Марія", G_CASE_SEX_FEMALE, mariiaEndings, L'Я'},
    {L"Соломія", G_CASE_SEX_FEMALE, mariiaEndings, L'Я'},
    {L"Юлія", G_CASE_SEX_FEMALE, mariiaEndings, L'Я'},
    {L"Анастасія", G_CASE_SEX_FEMALE, mariiaEndings, L'Я'},
    {L"Ксенія", G_CASE_SEX_FEMALE, mariiaEndings, L'Я'},
    {L"Дар’я", G_CASE_SEX_FEMALE, mariiaEndings, L'Я'},
    {L"Леся", G_CASE_SEX_FEMALE, lesiaEndings, L'Я'},
    {L"Наталя", G_CASE_SEX_FEMALE, lesiaEndings, L'Я'},
    {L"Мотря", G_CASE_SEX_FEMALE, motriaEndings, L'Я'},
    {L"Ілля", G_CASE_SEX_MALE, motriaEndings, L'Я'},
    {L"Євген", G_CASE_SEX_MALE, yevhenEndings, L'Н'},
    {L"Олесь", G_CASE_SEX_MALE, olesEndings, L'Ь'},
    {L"Лукаш", G_CASE_SEX_MALE, lukashEndings, L'Ш'},
    {L"Дмитро", G_CASE_SEX_MALE, dmytroEndings, L'О'},
    {L"Петро", G_CASE_SEX_MALE, dmytroEndings, L'О'},
    {L"Данило", G_CASE_SEX_MALE, dmytroEndings, L'О'},
    {L"Михайло", G_CASE_SEX_MALE, dmytroEndings, L'О'},
    {L"Сергій", G_CASE_SEX_MALE, serhiiEndings, L'Й'},
    {L"Віталій", G_CASE_SEX_MALE, serhiiEndings, L'Й'},
    {L"Євгеній", G_CASE_SEX_MALE, serhiiEndings, L'Й'},
    {L"Андрій", G_CASE_SEX_MALE, serhiiEndings, L'Й'},
    {L"Георгій", G_CASE_SEX_MALE, serhiiEndings, L'Й'},
    {L"Тимофій", G_CASE_SEX_MALE, serhiiEndings, L'Й'},
    {L"Ярослав", G_CASE_SEX_MALE, yevhenEndings, L'В'},
    {L"Єгор", G_CASE_SEX_MALE, yevhenEndings, L'Р'},
    {L"Іван", G_CASE_SEX_MALE, yevhenEndings, L'Н'},
    {L"Артем", G_CASE_SEX_MALE, yevhenEndings, L'М'},
    {L"Борис", G_CASE_SEX_MALE, yevhenEndings, L'С'},
    {L"Владислав", G_CASE_SEX_MALE, yevhenEndings, L'В'},
    {L"Віктор", G_CASE_SEX_MALE, yevhenEndings, L'Р'},
    {L"Максим", G_CASE_SEX_MALE, yevhenEndings, L'М'},
    {L"Мирослав", G_CASE_SEX_MALE, yevhenEndings, L'В'},
    {L"Олександр", G_CASE_SEX_MALE, yevhenEndings, L'Р'},
    {L"Роман", G_CASE_SEX_MALE, yevhenEndings, L'Н'},
    {L"Станіслав", G_CASE_SEX_MALE, yevhenEndings, L'В'},
    {L"Ян", G_CASE_SEX_MALE, yevhenEndings, L'Н'},
};

bool hasSuffix(const std::wstring &name, const wchar_t *suffix, size_t length) {
    return name.size() > length &&
        CompareStringOrdinal(name.c_str() + name.size() - length, -1, suffix, -1, TRUE)
            == CSTR_EQUAL;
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

    for (const auto &entry : names) {
        if (entry.sex == sex &&
            CompareStringOrdinal(name.c_str(), -1, entry.name, -1, TRUE) == CSTR_EQUAL) {
            // Remove only the nominative ending. A zero ending leaves the full stem intact.
            // Відкидаємо лише закінчення називного. За нульового закінчення основа лишається цілою.
            const auto &ending = entry.endings[grammaticalCase];
            const auto nominative = entry.endings[G_CASE_NOMINATIVE].lower;
            const auto stemSize = name.size() - std::char_traits<wchar_t>::length(nominative);
            result = name.substr(0, stemSize);
            result += name.back() == entry.uppercaseFinalLetter ? ending.upper : ending.lower;
            return G_CASE_OK;
        }
    }
    return G_CASE_UNSUPPORTED_NAME;
}

int32_t inferPatronymicSex(const std::wstring &name) {
    if (name.find_first_of(L" \t\r\n\v\f") != name.npos) {
        return G_CASE_SEX_AUTO;
    }
    if (hasSuffix(name, L"ич", 2)) {
        return G_CASE_SEX_MALE;
    }
    if (hasSuffix(name, L"івна", 4) || hasSuffix(name, L"ївна", 4)) {
        return G_CASE_SEX_FEMALE;
    }
    return G_CASE_SEX_AUTO;
}

GCaseStatus declinePatronymic(
    const std::wstring &name, int32_t sex, int32_t grammaticalCase, std::wstring &result) {
    if (sex != G_CASE_SEX_AUTO && grammaticalCase != G_CASE_NOMINATIVE &&
        findDictionaryForm(DictionaryKind::patronymic, name, sex, grammaticalCase, result)) {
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
    const auto &ending = male ? malePatronymicEndings[grammaticalCase]
                              : hardStemEndings[grammaticalCase];
    result = name.substr(0, name.size() - (male ? 0 : 1));
    result += name.back() == (male ? L'Ч' : L'А') ? ending.upper : ending.lower;
    return G_CASE_OK;
}

}
