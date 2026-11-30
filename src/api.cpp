#include <g_case/api.h>
#include "core/full_name.h"
#include "core/given_name.h"
#include "core/name_text.h"
#include "core/organization.h"
#include "dictionary/dictionary.h"

#include <algorithm>
#include <limits>
#include <string>
#include <vector>

namespace {

// A Windows wchar_t stores one UTF-16 unit. Copy units explicitly because
// the public uint16_t buffer and wchar_t have distinct C++ types.
// Windows wchar_t зберігає одну одиницю UTF-16. Копіюємо одиниці явно,
// оскільки публічний uint16_t і wchar_t мають різні типи C++.
static_assert(sizeof(wchar_t) == sizeof(GCaseCodeUnit));

bool readUtf16(const GCaseCodeUnit *input, std::wstring &text) {
    while (*input != 0) {
        const auto unit = *input++;
        if (unit >= 0xD800 && unit <= 0xDBFF) {
            const auto low = *input;
            if (low < 0xDC00 || low > 0xDFFF) {
                return false;
            }
            text.push_back(static_cast<wchar_t>(unit));
            text.push_back(static_cast<wchar_t>(*input++));
        } else if (unit >= 0xDC00 && unit <= 0xDFFF) {
            return false;
        } else {
            text.push_back(static_cast<wchar_t>(unit));
        }
    }
    return true;
}

GCaseStatus declineRegularPersonalPlural(const std::wstring &input, int32_t kind, int32_t sex,
    int32_t grammaticalCase, std::wstring &result) {
    // The productive models retain their stem. Other plural stems use the TSV.
    // Продуктивні моделі зберігають основу. Інші основи множини задає TSV.
    constexpr std::wstring_view yod[] = {L"ї", L"їв", L"ям", L"їв", L"ями", L"ях", L"ї"};
    constexpr std::wstring_view feminineYod[] = {L"ї", L"й", L"ям", L"й", L"ями", L"ях", L"ї"};
    constexpr std::wstring_view adjective[] = {L"і", L"их", L"им", L"их", L"ими", L"их", L"і"};
    constexpr std::wstring_view patronymic[] = {L"і", L"ів", L"ам", L"ів", L"ами", L"ах", L"і"};
    std::wstring lower;
    for (const auto letter : input) {
        const auto index = g_case::upperNameLetters.find(letter);
        if (index == g_case::upperNameLetters.npos &&
                g_case::lowerNameLetters.find(letter) == g_case::lowerNameLetters.npos &&
                letter != g_case::nameApostrophe) return G_CASE_UNSUPPORTED_NAME;
        lower += index == g_case::upperNameLetters.npos ? letter : g_case::lowerNameLetters[index];
    }
    const auto endsWith = [&](std::wstring_view ending) {
        return lower.size() > ending.size() && lower.compare(lower.size() - ending.size(), ending.size(), ending) == 0;
    };
    const std::wstring_view *endings = nullptr;
    size_t trim = 0;
    if (kind == G_CASE_FORM_GIVEN && sex == G_CASE_SEX_MALE && endsWith(L"ій")) {
        endings = yod;
        trim = 1;
    } else if (kind == G_CASE_FORM_GIVEN && sex == G_CASE_SEX_FEMALE && endsWith(L"ія")) {
        endings = feminineYod;
        trim = 1;
    } else if (kind == G_CASE_FORM_SURNAME && sex == G_CASE_SEX_MALE && endsWith(L"ий")) {
        endings = adjective;
        trim = 2;
    } else if (kind == G_CASE_FORM_SURNAME && sex == G_CASE_SEX_FEMALE &&
            (endsWith(L"ська") || endsWith(L"цька") || endsWith(L"зька"))) {
        endings = adjective;
        trim = 1;
    } else if (kind == G_CASE_FORM_PATRONYMIC && sex == G_CASE_SEX_MALE && endsWith(L"ич")) {
        endings = patronymic;
    }
    if (!endings) return G_CASE_UNSUPPORTED_NAME;
    result = input.substr(0, input.size() - trim);
    result += endings[grammaticalCase - G_CASE_NOMINATIVE];
    g_case::matchNameCase(input, result);
    return G_CASE_OK;
}

template<class Decline>
GCaseStatus declineText(
    const GCaseCodeUnit *name, int32_t sex, int32_t grammaticalCase,
    GCaseCodeUnit *output, uint32_t capacityUnits, uint32_t *requiredUnits,
    Decline decline, bool allowAuto, bool normalizeName = true) {
    if (!requiredUnits) {
        return G_CASE_INVALID_ARGUMENT;
    }
    *requiredUnits = 0;
    if (!name || !*name ||
        (sex != G_CASE_SEX_MALE && sex != G_CASE_SEX_FEMALE && !(allowAuto && sex == G_CASE_SEX_AUTO)) ||
        grammaticalCase < G_CASE_NOMINATIVE || grammaticalCase > G_CASE_VOCATIVE ||
        (!output && capacityUnits != 0)) {
        return G_CASE_INVALID_ARGUMENT;
    }

    // Compute the full answer before touching the output buffer. No C++
    // allocation failure or exception can cross the public ABI.
    // Обчислюємо повну відповідь до запису у вихідний буфер. Помилки
    // виділення пам’яті та винятки C++ не можуть перетнути межу ABI.
    try {
        std::wstring input;
        if (!readUtf16(name, input)) {
            return G_CASE_INVALID_UTF16;
        }
        if (normalizeName) g_case::normalizeNameApostrophes(input);
        std::wstring result;
        const auto status = decline(input, sex, grammaticalCase, result);
        if (status != G_CASE_OK) {
            return status;
        }
        if (result.size() >= std::numeric_limits<uint32_t>::max()) {
            return G_CASE_INTERNAL_ERROR;
        }
        *requiredUnits = static_cast<uint32_t>(result.size()) + 1;
        if (!output) {
            return G_CASE_OK;
        }
        if (capacityUnits < *requiredUnits) {
            return G_CASE_BUFFER_TOO_SMALL;
        }
        for (size_t index = 0; index < result.size(); ++index) {
            output[index] = static_cast<GCaseCodeUnit>(result[index]);
        }
        output[result.size()] = 0;
        return G_CASE_OK;
    } catch (...) {
        return G_CASE_INTERNAL_ERROR;
    }
}

}

uint32_t G_CASE_CALL GCaseGetAbiVersion(void) {
    return G_CASE_ABI_VERSION;
}

GCaseStatus G_CASE_CALL GCaseDeclineGivenNameW(
    const GCaseCodeUnit *name, int32_t sex, int32_t grammaticalCase,
    GCaseCodeUnit *output, uint32_t capacityUnits, uint32_t *requiredUnits) {
    return declineText(name, sex, grammaticalCase, output, capacityUnits, requiredUnits,
        g_case::declineGivenName, false);
}

GCaseStatus G_CASE_CALL GCaseDeclinePatronymicW(
    const GCaseCodeUnit *name, int32_t sex, int32_t grammaticalCase,
    GCaseCodeUnit *output, uint32_t capacityUnits, uint32_t *requiredUnits) {
    return declineText(name, sex, grammaticalCase, output, capacityUnits, requiredUnits,
        g_case::declinePatronymic, true);
}

GCaseStatus G_CASE_CALL GCaseDeclineSurnameW(
    const GCaseCodeUnit *name, int32_t sex, int32_t grammaticalCase,
    GCaseCodeUnit *output, uint32_t capacityUnits, uint32_t *requiredUnits) {
    return declineText(name, sex, grammaticalCase, output, capacityUnits, requiredUnits,
        g_case::declineSurname, false);
}

GCaseStatus G_CASE_CALL GCaseDeclineFullNameW(
    const GCaseCodeUnit *name, int32_t sex, int32_t grammaticalCase,
    GCaseCodeUnit *output, uint32_t capacityUnits, uint32_t *requiredUnits) {
    return declineText(name, sex, grammaticalCase, output, capacityUnits, requiredUnits,
        g_case::declineFullName, true);
}

GCaseStatus G_CASE_CALL GCaseGetFullNamePartW(
    const GCaseCodeUnit *name, int32_t part, GCaseCodeUnit *output,
    uint32_t capacityUnits, uint32_t *requiredUnits) {
    if (part < G_CASE_FULL_NAME_SURNAME || part > G_CASE_FULL_NAME_PATRONYMIC) {
        if (requiredUnits) {
            *requiredUnits = 0;
        }
        return G_CASE_INVALID_ARGUMENT;
    }
    return declineText(name, G_CASE_SEX_AUTO, part, output, capacityUnits, requiredUnits,
        [](const std::wstring &input, int32_t, int32_t index, std::wstring &result) {
            return g_case::getFullNamePart(input, index, result);
        }, true);
}

GCaseStatus G_CASE_CALL GCaseInferPatronymicSexW(const GCaseCodeUnit *name, int32_t *sex) {
    if (!sex) {
        return G_CASE_INVALID_ARGUMENT;
    }
    *sex = G_CASE_SEX_AUTO;
    if (!name || !*name) {
        return G_CASE_INVALID_ARGUMENT;
    }
    try {
        std::wstring input;
        if (!readUtf16(name, input)) {
            return G_CASE_INVALID_UTF16;
        }
        *sex = g_case::inferPatronymicSex(input);
        return *sex == G_CASE_SEX_AUTO ? G_CASE_SEX_UNDETERMINED : G_CASE_OK;
    } catch (...) {
        return G_CASE_INTERNAL_ERROR;
    }
}

GCaseStatus G_CASE_CALL GCaseReloadExceptionsW(const GCaseCodeUnit *absolutePath) {
    try {
        if (!absolutePath) {
            return g_case::reloadDictionary(nullptr);
        }
        std::wstring path;
        if (!readUtf16(absolutePath, path)) {
            return G_CASE_INVALID_UTF16;
        }
        return g_case::reloadDictionary(&path);
    } catch (...) {
        return G_CASE_INTERNAL_ERROR;
    }
}

GCaseStatus G_CASE_CALL GCaseDeclineOrganizationW(
    const GCaseCodeUnit *text, int32_t kind, int32_t grammaticalCase,
    GCaseCodeUnit *output, uint32_t capacityUnits, uint32_t *requiredUnits) {
    return declineText(text, kind, grammaticalCase, output, capacityUnits, requiredUnits,
        g_case::declineOrganization, false, false);
}

GCaseStatus G_CASE_CALL GCaseDeclineFormsW(
    const GCaseCodeUnit *text, int32_t kind, int32_t sex, int32_t grammaticalCase,
    int32_t number, GCaseCodeUnit *output, uint32_t capacityUnits, uint32_t *requiredUnits) {
    using g_case::DictionaryKind;
    const bool organization = kind >= G_CASE_FORM_POSITION;
    if (kind < G_CASE_FORM_GIVEN || kind > G_CASE_FORM_UNIT ||
            (number != G_CASE_NUMBER_SINGULAR && number != G_CASE_NUMBER_PLURAL) ||
            (organization && sex != G_CASE_SEX_AUTO)) {
        if (requiredUnits) *requiredUnits = 0;
        return G_CASE_INVALID_ARGUMENT;
    }
    return declineText(text, sex, grammaticalCase, output, capacityUnits, requiredUnits,
        [=](const std::wstring &input, int32_t mode, int32_t requestedCase, std::wstring &result) -> GCaseStatus {
            if (input.find_first_of(L"\r\n") != input.npos) return G_CASE_INVALID_ARGUMENT;
            if (kind == G_CASE_FORM_PATRONYMIC && mode == G_CASE_SEX_AUTO) {
                mode = g_case::inferPatronymicSex(input);
                if (mode == G_CASE_SEX_AUTO) return G_CASE_SEX_UNDETERMINED;
            }
            const int32_t organizationKind = kind == G_CASE_FORM_POSITION
                ? G_CASE_ORGANIZATION_POSITION : G_CASE_ORGANIZATION_UNIT;
            constexpr DictionaryKind plurals[] = {
                DictionaryKind::pluralGiven, DictionaryKind::pluralSurname, DictionaryKind::pluralPatronymic,
                DictionaryKind::pluralPosition, DictionaryKind::pluralUnit,
            };
            if (number == G_CASE_NUMBER_PLURAL) {
                if (organization) return g_case::declinePluralOrganization(input, organizationKind, requestedCase, result);
                if (g_case::findDictionaryForm(plurals[kind - 1], input, mode, requestedCase, result)) return G_CASE_OK;
                return declineRegularPersonalPlural(input, kind, mode, requestedCase, result);
            }

            using Operation = decltype(g_case::declineGivenName) *;
            constexpr Operation operations[] = {
                g_case::declineGivenName, g_case::declineSurname, g_case::declinePatronymic,
                g_case::declineOrganization, g_case::declineOrganization,
            };
            const auto status = operations[kind - 1](input, organization ? organizationKind : mode, requestedCase, result);
            if (status != G_CASE_OK) return status;

            // Keep the original ABI's preferred form first and avoid duplicates.
            // Ставимо основну форму чинного ABI першою й відкидаємо дублікати.
            constexpr DictionaryKind variants[] = {
                DictionaryKind::variantGiven, DictionaryKind::variantSurname, DictionaryKind::variantPatronymic,
                DictionaryKind::variantPosition, DictionaryKind::variantUnit,
            };
            std::wstring alternatives;
            if (g_case::findDictionaryForm(variants[kind - 1], input, mode, requestedCase, alternatives)) {
                std::vector<std::wstring> forms{result};
                size_t start = 0;
                while (start < alternatives.size()) {
                    const auto end = alternatives.find(L'|', start);
                    auto form = alternatives.substr(start, end == alternatives.npos ? end : end - start);
                    if (!form.empty() && form != L"-" && std::find(forms.begin(), forms.end(), form) == forms.end()) {
                        result += L"\n" + form;
                        forms.push_back(std::move(form));
                    }
                    if (end == alternatives.npos) break;
                    start = end + 1;
                }
            }
            return G_CASE_OK;
        }, organization || kind == G_CASE_FORM_PATRONYMIC, !organization);
}
