#pragma once

#include <g_case/api.h>
#include <string>

namespace g_case {

// Inputs have already been validated by the ABI layer. The result is written only on success.
// Вхідні дані вже перевірені шаром ABI. Результат записується лише в разі успіху.
GCaseStatus declineGivenName(
    const std::wstring &name, int32_t sex, int32_t grammaticalCase, std::wstring &result);
GCaseStatus declinePatronymic(
    const std::wstring &name, int32_t sex, int32_t grammaticalCase, std::wstring &result);
int32_t inferPatronymicSex(const std::wstring &name);

}
