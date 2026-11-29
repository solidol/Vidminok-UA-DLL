#include <g_case/api.h>
#include "core/full_name.h"
#include "core/given_name.h"
#include "core/name_text.h"
#include "core/organization.h"
#include "dictionary/dictionary.h"

#include <limits>
#include <string>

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

GCaseStatus declineText(
    const GCaseCodeUnit *name, int32_t sex, int32_t grammaticalCase,
    GCaseCodeUnit *output, uint32_t capacityUnits, uint32_t *requiredUnits,
    decltype(g_case::declineGivenName) *decline, bool allowAuto, bool normalizeName = true) {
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
