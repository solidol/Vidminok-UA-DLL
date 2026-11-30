#include "organization.h"
#include "name_text.h"
#include "../dictionary/dictionary.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string_view>

namespace g_case {
namespace {

enum class Gender { male, female, neuter };

struct Paradigm {
    const wchar_t *forms[7];
    Gender gender;
    int32_t kind;
};

// Compact reviewed vocabulary. A dependent phrase is already in its own case.
// Стислий звірений словник. Залежні слова вже мають власний відмінок.
// Ukrainian Orthography (2026), sections 68–87 and 103.
// Український правопис (2026), § 68–87 та § 103.
constexpr Paradigm heads[] = {
    {{L"бухгалтер", L"бухгалтера", L"бухгалтерові", L"бухгалтера", L"бухгалтером", L"бухгалтерові", L"бухгалтере"}, Gender::male, G_CASE_ORGANIZATION_POSITION},
    {{L"керівник", L"керівника", L"керівникові", L"керівника", L"керівником", L"керівникові", L"керівнику"}, Gender::male, G_CASE_ORGANIZATION_POSITION},
    {{L"менеджер", L"менеджера", L"менеджерові", L"менеджера", L"менеджером", L"менеджерові", L"менеджере"}, Gender::male, G_CASE_ORGANIZATION_POSITION},
    {{L"оператор", L"оператора", L"операторові", L"оператора", L"оператором", L"операторові", L"операторе"}, Gender::male, G_CASE_ORGANIZATION_POSITION},
    {{L"редактор", L"редактора", L"редакторові", L"редактора", L"редактором", L"редакторові", L"редакторе"}, Gender::male, G_CASE_ORGANIZATION_POSITION},
    {{L"секретар", L"секретаря", L"секретареві", L"секретаря", L"секретарем", L"секретареві", L"секретарю"}, Gender::male, G_CASE_ORGANIZATION_POSITION},
    {{L"бухгалтерка", L"бухгалтерки", L"бухгалтерці", L"бухгалтерку", L"бухгалтеркою", L"бухгалтерці", L"бухгалтерко"}, Gender::female, G_CASE_ORGANIZATION_POSITION},
    {{L"керівниця", L"керівниці", L"керівниці", L"керівницю", L"керівницею", L"керівниці", L"керівнице"}, Gender::female, G_CASE_ORGANIZATION_POSITION},
    {{L"менеджерка", L"менеджерки", L"менеджерці", L"менеджерку", L"менеджеркою", L"менеджерці", L"менеджерко"}, Gender::female, G_CASE_ORGANIZATION_POSITION},
    {{L"секретарка", L"секретарки", L"секретарці", L"секретарку", L"секретаркою", L"секретарці", L"секретарко"}, Gender::female, G_CASE_ORGANIZATION_POSITION},
    {{L"департамент", L"департаменту", L"департаменту", L"департамент", L"департаментом", L"департаменті", L"департаменте"}, Gender::male, G_CASE_ORGANIZATION_UNIT},
    {{L"центр", L"центру", L"центру", L"центр", L"центром", L"центрі", L"центре"}, Gender::male, G_CASE_ORGANIZATION_UNIT},
    {{L"група", L"групи", L"групі", L"групу", L"групою", L"групі", L"групо"}, Gender::female, G_CASE_ORGANIZATION_UNIT},
    {{L"комісія", L"комісії", L"комісії", L"комісію", L"комісією", L"комісії", L"комісіє"}, Gender::female, G_CASE_ORGANIZATION_UNIT},
    {{L"лабораторія", L"лабораторії", L"лабораторії", L"лабораторію", L"лабораторією", L"лабораторії", L"лабораторіє"}, Gender::female, G_CASE_ORGANIZATION_UNIT},
    {{L"філія", L"філії", L"філії", L"філію", L"філією", L"філії", L"філіє"}, Gender::female, G_CASE_ORGANIZATION_UNIT},
    {{L"відділення", L"відділення", L"відділенню", L"відділення", L"відділенням", L"відділенні", L"відділення"}, Gender::neuter, G_CASE_ORGANIZATION_UNIT},
    {{L"бюро", L"бюро", L"бюро", L"бюро", L"бюро", L"бюро", L"бюро"}, Gender::neuter, G_CASE_ORGANIZATION_UNIT},
    {{L"директор", L"директора", L"директорові", L"директора", L"директором", L"директорові", L"директоре"}, Gender::male, G_CASE_ORGANIZATION_POSITION},
    {{L"інженер", L"інженера", L"інженерові", L"інженера", L"інженером", L"інженерові", L"інженере"}, Gender::male, G_CASE_ORGANIZATION_POSITION},
    {{L"начальник", L"начальника", L"начальникові", L"начальника", L"начальником", L"начальникові", L"начальнику"}, Gender::male, G_CASE_ORGANIZATION_POSITION},
    {{L"заступник", L"заступника", L"заступникові", L"заступника", L"заступником", L"заступникові", L"заступнику"}, Gender::male, G_CASE_ORGANIZATION_POSITION},
    {{L"директорка", L"директорки", L"директорці", L"директорку", L"директоркою", L"директорці", L"директорко"}, Gender::female, G_CASE_ORGANIZATION_POSITION},
    {{L"інженерка", L"інженерки", L"інженерці", L"інженерку", L"інженеркою", L"інженерці", L"інженерко"}, Gender::female, G_CASE_ORGANIZATION_POSITION},
    {{L"відділ", L"відділу", L"відділу", L"відділ", L"відділом", L"відділі", L"відділе"}, Gender::male, G_CASE_ORGANIZATION_UNIT},
    {{L"сектор", L"сектору", L"сектору", L"сектор", L"сектором", L"секторі", L"секторе"}, Gender::male, G_CASE_ORGANIZATION_UNIT},
    {{L"служба", L"служби", L"службі", L"службу", L"службою", L"службі", L"службо"}, Gender::female, G_CASE_ORGANIZATION_UNIT},
    {{L"управління", L"управління", L"управлінню", L"управління", L"управлінням", L"управлінні", L"управління"}, Gender::neuter, G_CASE_ORGANIZATION_UNIT},
};

constexpr const wchar_t *malePerson[] = {L"ий", L"ого", L"ому", L"ого", L"им", L"ому", L"ий"};
constexpr const wchar_t *maleUnit[] = {L"ий", L"ого", L"ому", L"ий", L"им", L"ому", L"ий"};
constexpr const wchar_t *female[] = {L"а", L"ої", L"ій", L"у", L"ою", L"ій", L"а"};
constexpr const wchar_t *neuter[] = {L"е", L"ого", L"ому", L"е", L"им", L"ому", L"е"};
constexpr const wchar_t *softMalePerson[] = {L"ій", L"ього", L"ьому", L"ього", L"ім", L"ьому", L"ій"};
constexpr const wchar_t *softMaleUnit[] = {L"ій", L"ього", L"ьому", L"ій", L"ім", L"ьому", L"ій"};
constexpr const wchar_t *softFemale[] = {L"я", L"ьої", L"ій", L"ю", L"ьою", L"ій", L"я"};
constexpr const wchar_t *softNeuter[] = {L"є", L"ього", L"ьому", L"є", L"ім", L"ьому", L"є"};
constexpr const wchar_t *pluralPerson[] = {L"і", L"их", L"им", L"их", L"ими", L"их", L"і"};
constexpr const wchar_t *pluralUnit[] = {L"і", L"их", L"им", L"і", L"ими", L"их", L"і"};
constexpr const wchar_t *softPluralPerson[] = {L"і", L"іх", L"ім", L"іх", L"іми", L"іх", L"і"};
constexpr const wchar_t *softPluralUnit[] = {L"і", L"іх", L"ім", L"і", L"іми", L"іх", L"і"};

bool equal(std::wstring_view left, std::wstring_view right) {
    return left.size() == right.size() && CompareStringOrdinal(left.data(),
        static_cast<int>(left.size()), right.data(), static_cast<int>(right.size()), TRUE)
        == CSTR_EQUAL;
}

std::wstring matchCapitalization(std::wstring_view original, const wchar_t *form) {
    std::wstring result(form);
    // The vocabulary contains Ukrainian letters. The invariant case map keeps
    // all-uppercase headings and ordinary sentence capitalization distinct.
    // Словник містить українські літери. Інваріантне перетворення регістру
    // розрізняє заголовки великими літерами та звичайну початкову велику.
    const auto upper = [](wchar_t letter) {
        wchar_t converted = letter;
        LCMapStringW(LOCALE_INVARIANT, LCMAP_UPPERCASE, &letter, 1, &converted, 1);
        return converted;
    };
    if (original.front() == upper(original.front())) {
        bool allUpper = true;
        for (const auto letter : original) {
            if (letter != upper(letter)) {
                allUpper = false;
                break;
            }
        }
        if (allUpper) {
            for (auto &letter : result) {
                letter = upper(letter);
            }
        } else {
            result.front() = upper(result.front());
        }
    }
    return result;
}

const wchar_t *const *modifierEndings(const Paradigm &head, bool soft, bool plural) {
    const bool person = head.kind == G_CASE_ORGANIZATION_POSITION;
    if (plural) {
        if (soft) return person ? softPluralPerson : softPluralUnit;
        return person ? pluralPerson : pluralUnit;
    }
    if (head.gender == Gender::female) return soft ? softFemale : female;
    if (head.gender == Gender::neuter) return soft ? softNeuter : neuter;
    if (soft) return person ? softMalePerson : softMaleUnit;
    return person ? malePerson : maleUnit;
}

// Modifiers must agree with the recognized head in the input singular.
// Означення мають узгоджуватися з розпізнаним головним словом у вхідній однині.
bool inflectModifier(std::wstring_view token, const Paradigm &head, size_t index,
    bool plural, std::wstring &result) {
    for (const auto letter : token) {
        if (letter != L'-' && letter != L'’' && letter != L'\'' &&
                lowerNameLetters.find(letter) == lowerNameLetters.npos &&
                upperNameLetters.find(letter) == upperNameLetters.npos) return false;
    }
    for (const bool soft : {false, true}) {
        const std::wstring_view ending(modifierEndings(head, soft, false)[0]);
        if (token.size() <= ending.size() || !equal(token.substr(token.size() - ending.size()), ending)) continue;
        const std::wstring suffix = matchCapitalization(token.substr(token.size() - ending.size()),
            modifierEndings(head, soft, plural)[index]);
        result.append(token.substr(0, token.size() - ending.size()));
        result += suffix;
        return true;
    }
    return false;
}

GCaseStatus declinePhrase(const std::wstring &text, int32_t kind, int32_t grammaticalCase,
    bool plural, std::wstring &result) {
    if (!plural && grammaticalCase == G_CASE_NOMINATIVE) {
        result = text;
        return G_CASE_OK;
    }
    const bool person = kind == G_CASE_ORGANIZATION_POSITION;
    const auto category = plural
        ? (person ? DictionaryKind::pluralPosition : DictionaryKind::pluralUnit)
        : (person ? DictionaryKind::position : DictionaryKind::unit);
    if (findDictionaryForm(category, text, G_CASE_SEX_AUTO, grammaticalCase, result)) {
        return G_CASE_OK;
    }
    constexpr auto separators = L" \t";
    const auto first = text.find_first_not_of(separators);
    if (first == text.npos || text.find_first_of(L"\r\n") != text.npos) {
        return G_CASE_UNSUPPORTED_NAME;
    }
    const auto index = grammaticalCase - 1;
    const std::wstring_view input(text);
    for (auto start = first; start != text.npos;) {
        const auto end = text.find_first_of(separators, start);
        const auto word = input.substr(start, end == text.npos ? end : end - start);
        for (const auto &head : heads) {
            if (head.kind != kind || !equal(word, head.forms[0])) continue;
            std::wstring candidate = text.substr(0, first);
            for (auto modifier = first; modifier < start;) {
                const auto modifierEnd = text.find_first_of(separators, modifier);
                const auto next = text.find_first_not_of(separators, modifierEnd);
                const auto token = input.substr(modifier, modifierEnd - modifier);
                if (!inflectModifier(token, head, index, plural, candidate)) return G_CASE_UNSUPPORTED_NAME;
                candidate.append(text, modifierEnd, next - modifierEnd);
                modifier = next;
            }
            std::wstring headForm;
            if (plural) {
                if (!findDictionaryForm(category, head.forms[0], G_CASE_SEX_AUTO, grammaticalCase, headForm)) {
                    return G_CASE_UNSUPPORTED_NAME;
                }
            } else {
                headForm = head.forms[index];
            }
            candidate += matchCapitalization(word, headForm.c_str());
            if (end != text.npos) candidate.append(text, end, text.npos);
            result.swap(candidate);
            return G_CASE_OK;
        }
        start = end == text.npos ? end : text.find_first_not_of(separators, end);
    }
    return G_CASE_UNSUPPORTED_NAME;
}

}

GCaseStatus declineOrganization(const std::wstring &text, int32_t kind,
    int32_t grammaticalCase, std::wstring &result) {
    return declinePhrase(text, kind, grammaticalCase, false, result);
}

GCaseStatus declinePluralOrganization(const std::wstring &text, int32_t kind,
    int32_t grammaticalCase, std::wstring &result) {
    return declinePhrase(text, kind, grammaticalCase, true, result);
}

}
