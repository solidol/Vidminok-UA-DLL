#include "organization.h"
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
constexpr const wchar_t *modifierStems[] = {
    L"головн", L"генеральн", L"провідн", L"старш", L"молодш", L"технічн",
    L"фінансов", L"юридичн", L"кадров", L"адміністративн",
};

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

const wchar_t *const *modifierEndings(const Paradigm &head) {
    if (head.gender == Gender::female) return female;
    if (head.gender == Gender::neuter) return neuter;
    return head.kind == G_CASE_ORGANIZATION_POSITION ? malePerson : maleUnit;
}

}

GCaseStatus declineOrganization(const std::wstring &text, int32_t kind,
    int32_t grammaticalCase, std::wstring &result) {
    if (grammaticalCase == G_CASE_NOMINATIVE) {
        result = text;
        return G_CASE_OK;
    }
    const auto category = kind == G_CASE_ORGANIZATION_POSITION ? DictionaryKind::position : DictionaryKind::unit;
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
            const auto endings = modifierEndings(head);
            for (auto modifier = first; modifier < start;) {
                const auto modifierEnd = text.find_first_of(separators, modifier);
                const auto next = text.find_first_not_of(separators, modifierEnd);
                const auto token = input.substr(modifier, modifierEnd - modifier);
                bool matched = false;
                for (const auto stem : modifierStems) {
                    const std::wstring nominative = std::wstring(stem) + endings[0];
                    if (!equal(token, nominative)) continue;
                    const std::wstring inflected = std::wstring(stem) + endings[index];
                    candidate += matchCapitalization(token, inflected.c_str());
                    candidate.append(text, modifierEnd, next - modifierEnd);
                    matched = true;
                    break;
                }
                if (!matched) return G_CASE_UNSUPPORTED_NAME;
                modifier = next;
            }
            candidate += matchCapitalization(word, head.forms[index]);
            if (end != text.npos) candidate.append(text, end, text.npos);
            result.swap(candidate);
            return G_CASE_OK;
        }
        start = end == text.npos ? end : text.find_first_not_of(separators, end);
    }
    return G_CASE_UNSUPPORTED_NAME;
}

}
