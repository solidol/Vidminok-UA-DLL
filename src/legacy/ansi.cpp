#include "../core/full_name.h"
#include "../core/given_name.h"
#include "../core/name_text.h"
#include "../core/organization.h"
#include "../dictionary/dictionary.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <atomic>
#include <cstring>
#include <filesystem>
#include <limits>
#include <stdexcept>

namespace {

using Callback = void (G_CASE_CALL *)(char *);
using Operation = decltype(g_case::declineGivenName) *;
constexpr UINT legacyCodePage = 1251;
std::atomic<Callback> statusCallback{nullptr};
std::atomic<Callback> messageCallback{nullptr};

struct NameParts {
    char *surname;
    char *given;
    char *patronymic;
    int32_t surnameLength;
    int32_t givenLength;
    int32_t patronymicLength;
};
static_assert(sizeof(NameParts) == (sizeof(void *) == 4 ? 24 : 40));

std::wstring decode(const char *input) {
    if (!input || !*input) return {};
    const int size = MultiByteToWideChar(legacyCodePage, 0, input, -1, nullptr, 0);
    if (!size) throw std::runtime_error("Invalid ANSI text");
    std::wstring result(size, L'\0');
    if (!MultiByteToWideChar(legacyCodePage, 0, input, -1, result.data(), size)) {
        throw std::runtime_error("Invalid ANSI text");
    }
    result.pop_back();
    return result;
}

std::string encode(const std::wstring &input) {
    BOOL usedDefault = FALSE;
    const int size = WideCharToMultiByte(legacyCodePage, WC_NO_BEST_FIT_CHARS,
        input.c_str(), -1, nullptr, 0, nullptr, &usedDefault);
    if (!size || usedDefault) throw std::runtime_error("Text is not representable in Windows-1251");
    std::string result(size, '\0');
    if (!WideCharToMultiByte(legacyCodePage, WC_NO_BEST_FIT_CHARS,
            input.c_str(), -1, result.data(), size, nullptr, nullptr)) {
        throw std::runtime_error("Cannot encode ANSI text");
    }
    return result;
}

// Preserve legacy length semantics while enforcing the caller's capacity.
// Зберігаємо історичні одиниці довжини та дотримуємося місткості буфера.
bool writeText(const std::string &text, char *output, int32_t *length) {
    if (!length || text.size() > static_cast<size_t>((std::numeric_limits<int32_t>::max)())) {
        return false;
    }
    const auto capacity = *length;
    *length = static_cast<int32_t>(text.size() - 1);
    if (!output || capacity <= *length) return false;
    std::memcpy(output, text.data(), text.size());
    return true;
}

int32_t explicitSex(uint8_t sex) {
    return sex ? G_CASE_SEX_MALE : G_CASE_SEX_FEMALE;
}

std::wstring join(const std::wstring &left, const std::wstring &right) {
    if (left.empty()) return right;
    if (right.empty()) return left;
    return left + L" " + right;
}

void report(std::atomic<Callback> &slot, const char *message) {
    if (const auto callback = slot.load()) {
        std::string copy(message);
        callback(copy.data());
    }
}

// Return a distinct failure for unsupported input even without a callback.
// Повертаємо окремий код помилки для непідтримуваних даних навіть без callback.
int32_t run(Operation operation, std::wstring input, int32_t mode, int32_t grammaticalCase,
    char *output, int32_t *length, size_t insertedSeparator = std::wstring::npos) {
    if (operation != g_case::declineOrganization) g_case::normalizeNameApostrophes(input);
    std::wstring result;
    int32_t status = 0;
    if (grammaticalCase < G_CASE_NOMINATIVE || grammaticalCase > G_CASE_VOCATIVE) {
        status = -1;
        result = input;
    } else if (!input.empty()) {
        const auto code = operation(input, mode, grammaticalCase, result);
        if (code != G_CASE_OK) {
            status = code == G_CASE_SEX_UNDETERMINED ? -2 : -6;
            report(messageCallback, "GCase: original text retained");
            result = input;
        }
    }
    if (status != 0 && insertedSeparator != std::wstring::npos) result.erase(insertedSeparator, 1);
    return writeText(encode(result), output, length) ? status : -3;
}

template<class Body>
int32_t guard(Body &&body) noexcept {
    try { return body(); }
    catch (...) { return -1; }
}

GCaseStatus declineGivenFirst(const std::wstring &input, int32_t sex,
    int32_t grammaticalCase, std::wstring &output) {
    std::wstring given, surname;
    auto status = g_case::getFullNamePart(input, G_CASE_FULL_NAME_SURNAME, given);
    if (status == G_CASE_OK) status = g_case::getFullNamePart(input, G_CASE_FULL_NAME_GIVEN_NAME, surname);
    if (status != G_CASE_OK) return status;
    std::wstring givenResult, surnameResult;
    status = g_case::declineGivenName(given, sex, grammaticalCase, givenResult);
    if (status == G_CASE_OK) status = g_case::declineSurname(surname, sex, grammaticalCase, surnameResult);
    if (status == G_CASE_OK) output = join(givenResult, surnameResult);
    return status;
}

int32_t fullName(const char *surname, const char *given, const char *patronymic, int32_t sex,
    int32_t grammaticalCase, char *output, int32_t *length) {
    return guard([&] {
        auto familyName = decode(surname);
        size_t separator = std::wstring::npos;
        if (familyName.find_first_of(L" \t") != familyName.npos) {
            separator = familyName.size();
            familyName += L',';
        }
        return run(g_case::declineFullName, join(join(familyName, decode(given)), decode(patronymic)),
            sex, grammaticalCase, output, length, separator);
    });
}

}

extern "C" int32_t G_CASE_CALL GCaseLegacyFullName(const char *surname, const char *given,
    const char *patronymic, uint8_t sex, int32_t grammaticalCase, char *output, int32_t *length) {
    return fullName(surname, given, patronymic, explicitSex(sex), grammaticalCase, output, length);
}

extern "C" int32_t G_CASE_CALL GCaseLegacyFullNameAuto(const char *surname, const char *given,
    const char *patronymic, int32_t grammaticalCase, char *output, int32_t *length) {
    return fullName(surname, given, patronymic, G_CASE_SEX_AUTO, grammaticalCase, output, length);
}

extern "C" int32_t G_CASE_CALL GCaseLegacyFullNameText(const char *text, uint8_t sex,
    int32_t grammaticalCase, char *output, int32_t *length) {
    return guard([&] { return run(g_case::declineFullName, decode(text), explicitSex(sex),
        grammaticalCase, output, length); });
}

extern "C" int32_t G_CASE_CALL GCaseLegacyFullNameTextAuto(const char *text,
    int32_t grammaticalCase, char *output, int32_t *length) {
    return guard([&] { return run(g_case::declineFullName, decode(text), G_CASE_SEX_AUTO,
        grammaticalCase, output, length); });
}

extern "C" int32_t G_CASE_CALL GCaseLegacyGivenSurname(const char *given, const char *surname,
    uint8_t sex, int32_t grammaticalCase, char *output, int32_t *length) {
    // The historical two-argument export produces surname-first output.
    // Історичний експорт із двома аргументами повертає спочатку прізвище.
    return fullName(surname, given, nullptr, explicitSex(sex), grammaticalCase, output, length);
}

extern "C" int32_t G_CASE_CALL GCaseLegacyGivenSurnameText(const char *text, uint8_t sex,
    int32_t grammaticalCase, char *output, int32_t *length) {
    return guard([&] { return run(declineGivenFirst, decode(text), explicitSex(sex),
        grammaticalCase, output, length); });
}

extern "C" int32_t G_CASE_CALL GCaseLegacyPosition(const char *text,
    int32_t grammaticalCase, char *output, int32_t *length) {
    return guard([&] { return run(g_case::declineOrganization, decode(text),
        G_CASE_ORGANIZATION_POSITION, grammaticalCase, output, length); });
}

extern "C" int32_t G_CASE_CALL GCaseLegacyUnit(const char *text,
    int32_t grammaticalCase, char *output, int32_t *length) {
    return guard([&] { return run(g_case::declineOrganization, decode(text),
        G_CASE_ORGANIZATION_UNIT, grammaticalCase, output, length); });
}

extern "C" int32_t G_CASE_CALL GCaseLegacyPositionAndUnit(const char *position, const char *unit,
    int32_t grammaticalCase, char *output, int32_t *length) {
    return guard([&] {
        const auto title = decode(position);
        const auto division = decode(unit);
        if (title.empty()) return GCaseLegacyUnit(unit, grammaticalCase, output, length);
        if (division.empty()) return GCaseLegacyPosition(position, grammaticalCase, output, length);
        std::wstring dependent;
        if (grammaticalCase >= G_CASE_NOMINATIVE && grammaticalCase <= G_CASE_VOCATIVE &&
            g_case::declineOrganization(division, G_CASE_ORGANIZATION_UNIT,
                G_CASE_GENITIVE, dependent) == G_CASE_OK) {
            return run(g_case::declineOrganization, join(title, dependent),
                G_CASE_ORGANIZATION_POSITION, grammaticalCase, output, length);
        }
        return run(g_case::declineOrganization, join(title, division),
            G_CASE_ORGANIZATION_POSITION, grammaticalCase, output, length);
    });
}

extern "C" int32_t G_CASE_CALL GCaseLegacySex(const char *text) {
    return guard([&] {
        const auto sex = g_case::inferPatronymicSex(decode(text));
        return sex == G_CASE_SEX_AUTO ? -1 : sex == G_CASE_SEX_MALE ? 1 : 0;
    });
}

extern "C" int32_t G_CASE_CALL GCaseLegacyNameParts(const char *text, NameParts *parts) {
    return guard([&] {
        if (!parts) return -1;
        auto input = decode(text);
        g_case::normalizeNameApostrophes(input);
        std::wstring surname, given, patronymic;
        if (g_case::getFullNamePart(input, G_CASE_FULL_NAME_SURNAME, surname) != G_CASE_OK ||
            g_case::getFullNamePart(input, G_CASE_FULL_NAME_GIVEN_NAME, given) != G_CASE_OK ||
            g_case::getFullNamePart(input, G_CASE_FULL_NAME_PATRONYMIC, patronymic) != G_CASE_OK) return -1;
        int32_t status = 0;
        if (!writeText(encode(given), parts->given, &parts->givenLength)) status = -4;
        if (!writeText(encode(surname), parts->surname, &parts->surnameLength)) status = -3;
        if (!writeText(encode(patronymic), parts->patronymic, &parts->patronymicLength)) status = -5;
        return status;
    });
}

extern "C" int32_t G_CASE_CALL GCaseLegacyDictionaryPath(char *output, int32_t *length) {
    return guard([&] { return writeText(encode(g_case::dictionaryPath()), output, length) ? 0 : -3; });
}

extern "C" uint8_t G_CASE_CALL GCaseLegacySetDictionary(const char *path) {
    return static_cast<uint8_t>(guard([&] {
        const auto input = decode(path);
        if (input.empty()) return 0;
        const auto absolute = std::filesystem::absolute(std::filesystem::path(input)).native();
        return g_case::reloadDictionary(&absolute) == G_CASE_OK ? 1 : 0;
    }) == 1);
}

extern "C" uint8_t G_CASE_CALL GCaseLegacyUpdateDictionary() {
    return static_cast<uint8_t>(guard([&] {
        const auto status = g_case::reloadCurrentDictionary();
        if (status == G_CASE_OK) report(statusCallback, "GCase: exceptions reloaded");
        return status == G_CASE_OK ? 1 : 0;
    }) == 1);
}

extern "C" void G_CASE_CALL GCaseLegacySetStatus(Callback callback) {
    statusCallback.store(callback);
}

extern "C" void G_CASE_CALL GCaseLegacySetMessage(Callback callback) {
    messageCallback.store(callback);
}
